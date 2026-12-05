"""Shared helpers for the maintainer scripts in tools/upstream (PLAN §6).

Standard library only. Never shipped. Stores no cppreference prose in the
repo: page bodies live only in the gitignored on-disk cache.

Fetch rules (PLAN §6.1): requests are at least 1 s apart, carry the cxxman
User-Agent, revalidate through the cache with If-Modified-Since / If-None-Match,
and a run makes at most `budget` requests. A page fetched less than
`FRESH_HOURS` ago is served from the cache without a request, so a run that
hit the budget can simply be started again and goes on where it stopped.

Upstream facts found by the M8 probe (2026-12-04, PLAN §14): MediaWiki 1.43
at the site root; pages at /cpp/<path>; /index.php?action=raw serves
wikitext; /api.php answers single-title queries but refuses multi-title
ones (HTTP 403). Rendered pages carry "wgCurRevisionId", which is the
revision we lock to.
"""

from __future__ import annotations

import calendar
import gzip
import hashlib
import html
import json
import os
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass
from html.parser import HTMLParser
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CACHE = ROOT / ".upstream-cache"
NAMES_TSV = ROOT / "data" / "index" / "names.tsv"
LOCK = ROOT / "data" / "index" / "upstream.lock"
DATA = ROOT / "data"

SITE = "https://en.cppreference.com"
PAGE_BASE = SITE + "/cpp/"  # same constant as model.hpp cppreference_base
FRESH_HOURS = 20.0
MIN_GAP_S = 1.0
DEFAULT_BUDGET = 600


def version() -> str:
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m = re.search(r"project\(cxxman VERSION (\S+)", text)
    return m.group(1) if m else "0"


def latest_std() -> str:
    """model.hpp's latest_std: the newest standard data may name."""
    text = (ROOT / "src" / "model" / "model.hpp").read_text(encoding="utf-8")
    m = re.search(r"latest_std = Std::Cpp(\d\d)", text)
    return f"C++{m.group(1)}" if m else "C++26"


def std_key(std: str) -> int:
    """Order of "C++98" … "C++29" (98 sorts first)."""
    n = int(std[3:5])
    return n - 100 if n >= 90 else n


USER_AGENT = f"cxxman-upstream/{version()} (+https://github.com/tamilarsen-dev/cxxman)"


class BudgetExceeded(Exception):
    """The run used its request budget; start it again to continue."""


class Unavailable(BudgetExceeded):
    """Upstream refused or failed a request (e.g. HTTP 403 for a CI runner's
    address). Callers stop like at the budget and report it."""


class Fetcher:
    def __init__(self, budget: int = DEFAULT_BUDGET, offline: bool = False,
                 fresh_hours: float = FRESH_HOURS, log=sys.stderr):
        self.budget = budget
        self.offline = offline
        self.fresh_s = fresh_hours * 3600
        self.requests = 0
        self.last = 0.0
        self.log = log
        self.rc_latest: dict[str, float] = {}  # page title -> newest change
        self.rc_from: float | None = None      # changes are known from here on
        CACHE.mkdir(exist_ok=True)

    def use_recent_changes(self, days: float = 90) -> None:
        """Trust cached pages that no edit touched since they were fetched.

        Reads the wiki's recent-changes list (a few requests, newest first)
        back to the oldest cached page or `days`, whichever is newer. A page
        fetched before that point is revalidated as usual. Edits to templates
        a page uses are not seen here; drift uses page revisions anyway.
        """
        if self.offline:
            return
        oldest = time.time() - days * 86400
        fetched = [json.loads(p.read_text()).get("fetched", 0) for p in CACHE.glob("*.json")]
        if fetched:
            oldest = max(oldest, min(fetched))
        end = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(oldest))
        params = {"action": "query", "list": "recentchanges", "rcnamespace": "0",
                  "rclimit": "500", "rcend": end, "format": "json"}
        cont: dict[str, str] = {}
        earliest = time.time()
        while True:
            url = SITE + "/api.php?" + urllib.parse.urlencode({**params, **cont})
            data = json.loads(self._request(url))
            for ch in data.get("query", {}).get("recentchanges", []):
                ts = calendar.timegm(time.strptime(ch["timestamp"], "%Y-%m-%dT%H:%M:%SZ"))
                title = _title_key(ch["title"])
                self.rc_latest[title] = max(ts, self.rc_latest.get(title, 0))
                earliest = min(earliest, ts)
            if "continue" not in data:
                break
            cont = {k: v for k, v in data["continue"].items()}
        # the list may stop short of `oldest` (the wiki keeps a limited window)
        self.rc_from = oldest if not data.get("continue") else earliest

    def _request(self, url: str) -> str:
        """One polite uncached GET (used for API queries)."""
        if self.requests >= self.budget:
            raise BudgetExceeded(f"request budget ({self.budget}) used")
        wait = MIN_GAP_S - (time.monotonic() - self.last)
        if wait > 0:
            time.sleep(wait)
        self.requests += 1
        try:
            req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read().decode("utf-8", "replace")
        except (urllib.error.URLError, TimeoutError) as e:
            raise Unavailable(f"{getattr(e, 'code', e)} for {url}") from e
        finally:
            self.last = time.monotonic()

    def _unchanged(self, url: str, meta: dict) -> bool:
        if self.rc_from is None or meta.get("fetched", 0) < self.rc_from:
            return False
        if not url.startswith(PAGE_BASE):
            return False
        title = _title_key("cpp/" + urllib.parse.unquote(url[len(PAGE_BASE):]))
        return self.rc_latest.get(title, 0) < meta["fetched"]

    @staticmethod
    def _paths(url: str) -> tuple[Path, Path]:
        key = hashlib.sha256(url.encode()).hexdigest()[:32]
        return CACHE / f"{key}.body", CACHE / f"{key}.json"

    def cached(self, url: str) -> str | None:
        body, _ = self._paths(url)
        return _read_body(body)

    def get(self, url: str) -> str | None:
        """Body of `url`, or None for a 404. Raises BudgetExceeded."""
        body_p, meta_p = self._paths(url)
        meta = json.loads(meta_p.read_text()) if meta_p.exists() else None
        if meta is not None:
            fresh = self.offline or time.time() - meta["fetched"] < self.fresh_s or self._unchanged(url, meta)
            if meta.get("status") == 404 and fresh:
                return None
            if _has_body(body_p) and fresh:
                return _read_body(body_p)
        if self.offline:
            raise BudgetExceeded(f"offline and not cached: {url}")
        if self.requests >= self.budget:
            raise BudgetExceeded(f"request budget ({self.budget}) used")

        headers = {"User-Agent": USER_AGENT}
        if meta is not None and _has_body(body_p):
            if meta.get("etag"):
                headers["If-None-Match"] = meta["etag"]
            if meta.get("last_modified"):
                headers["If-Modified-Since"] = meta["last_modified"]
        wait = MIN_GAP_S - (time.monotonic() - self.last)
        if wait > 0:
            time.sleep(wait)
        self.requests += 1
        req = urllib.request.Request(url, headers=headers)
        status, text, resp_headers = 200, None, {}
        try:
            for attempt in range(3):
                try:
                    with urllib.request.urlopen(req, timeout=60) as r:
                        text = r.read().decode("utf-8", "replace")
                        resp_headers = r.headers
                    break
                except urllib.error.HTTPError as e:
                    if e.code in (304, 404):
                        status = e.code
                        resp_headers = e.headers
                        break
                    if e.code in (429, 500, 502, 503, 504) and attempt < 2:
                        time.sleep(10 * (attempt + 1))
                        continue
                    raise Unavailable(f"HTTP {e.code} for {url}") from e
                except (urllib.error.URLError, TimeoutError) as e:
                    if attempt < 2:
                        time.sleep(10 * (attempt + 1))
                        continue
                    raise Unavailable(f"{e} for {url}") from e
        finally:
            self.last = time.monotonic()

        new_meta = {"url": url, "fetched": time.time(), "status": status}
        if status == 304:
            new_meta.update({k: meta.get(k) for k in ("etag", "last_modified")})
            text = _read_body(body_p)
        elif status == 200:
            new_meta["etag"] = resp_headers.get("ETag")
            new_meta["last_modified"] = resp_headers.get("Last-Modified")
            _write_body(body_p, text)
        meta_p.write_text(json.dumps(new_meta))
        if self.requests % 50 == 0:
            print(f"  … {self.requests} requests", file=self.log)
        return None if status == 404 else text

    def page(self, path: str) -> str | None:
        """Rendered HTML of cppreference page `cpp/<path>`."""
        return self.get(PAGE_BASE + path)


def _gz(body: Path) -> Path:
    return body.with_suffix(".body.gz")


def _has_body(body: Path) -> bool:
    return _gz(body).exists() or body.exists()


def _read_body(body: Path) -> str | None:
    """Bodies are stored gzip-compressed (the weekly workflow caches them);
    plain files from older runs are still read."""
    if _gz(body).exists():
        return gzip.decompress(_gz(body).read_bytes()).decode("utf-8")
    return body.read_text(encoding="utf-8") if body.exists() else None


def _write_body(body: Path, text: str) -> None:
    _gz(body).write_bytes(gzip.compress(text.encode("utf-8"), mtime=0))
    body.unlink(missing_ok=True)


def _title_key(title: str) -> str:
    """Wiki titles use spaces where URLs use underscores."""
    return title.replace("_", " ")


# --- HTML -----------------------------------------------------------------

def revision(page_html: str) -> str | None:
    m = re.search(r'"wgCurRevisionId":(\d+)', page_html)
    return m.group(1) if m else None


def content_hash(page_html: str) -> str:
    """Fallback when a page has no revision id: SHA-256 of the main text."""
    m = re.search(r'<div id="mw-content-text".*?(?=<div class="printfooter")', page_html, re.S)
    text = strip_tags(m.group(0) if m else page_html)
    return "sha256:" + hashlib.sha256(" ".join(text.split()).encode()).hexdigest()


def rev_or_hash(page_html: str) -> str:
    rev = revision(page_html)
    return f"rev:{rev}" if rev else content_hash(page_html)


def strip_tags(fragment: str) -> str:
    return html.unescape(re.sub(r"<[^>]+>", "", fragment))


class Node:
    __slots__ = ("tag", "attrs", "children", "parent")

    def __init__(self, tag, attrs, parent):
        self.tag, self.attrs, self.children, self.parent = tag, dict(attrs), [], parent

    @property
    def classes(self) -> list[str]:
        return (self.attrs.get("class") or "").split()

    def text(self) -> str:
        out = []
        for c in self.children:
            out.append(c if isinstance(c, str) else c.text())
        return "".join(out)

    def iter(self, tag=None, cls=None):
        for c in self.children:
            if isinstance(c, Node):
                if (tag is None or c.tag == tag) and (cls is None or cls in c.classes):
                    yield c
                yield from c.iter(tag, cls)

    def kids(self, tag=None):
        return [c for c in self.children if isinstance(c, Node) and (tag is None or c.tag == tag)]

    def find(self, tag=None, cls=None):
        return next(self.iter(tag, cls), None)


VOID = {"br", "img", "hr", "meta", "link", "input", "wbr", "col", "area", "base", "source"}


class _Builder(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.root = Node("root", {}, None)
        self.cur = self.root

    def handle_starttag(self, tag, attrs):
        node = Node(tag, attrs, self.cur)
        self.cur.children.append(node)
        if tag not in VOID:
            self.cur = node

    def handle_startendtag(self, tag, attrs):
        self.cur.children.append(Node(tag, attrs, self.cur))

    def handle_endtag(self, tag):
        n = self.cur
        while n is not None and n.tag != tag:
            n = n.parent
        if n is not None and n.parent is not None:
            self.cur = n.parent

    def handle_data(self, data):
        self.cur.children.append(data)


def parse_html(text: str) -> Node:
    b = _Builder()
    b.feed(text)
    b.close()
    return b.root


def content(page_html: str) -> Node:
    """The parsed main content (div#mw-content-text) of a page."""
    root = parse_html(page_html)
    for n in root.iter("div"):
        if n.attrs.get("id") == "mw-content-text":
            return n
    return root


STD_RE = re.compile(r"C\+\+(\d\d)")


def std_of(text: str) -> str | None:
    m = STD_RE.search(text)
    return f"C++{m.group(1)}" if m else None


def path_of_href(href: str) -> str | None:
    """`/cpp/container/vector#x` -> `container/vector` (None for other pages)."""
    href = href.split("#", 1)[0]
    for prefix in ("/cpp/", "/w/cpp/", PAGE_BASE, SITE + "/w/cpp/"):
        if href.startswith(prefix):
            return html.unescape(href[len(prefix):])
    return None


# --- repo data ------------------------------------------------------------

@dataclass
class IndexRow:
    name: str
    header: str
    kind: str
    since: str
    url: str

    def line(self) -> str:
        return "\t".join((self.name, self.header, self.kind, self.since, self.url))


def read_index() -> list[IndexRow]:
    rows = []
    with NAMES_TSV.open(encoding="utf-8", newline="") as f:
        next(f)
        for line in f:
            parts = line.rstrip("\r\n").split("\t")
            parts += [""] * (5 - len(parts))
            rows.append(IndexRow(*parts[:5]))
    return rows


def write_index(rows: list[IndexRow]) -> None:
    rows = sorted(rows, key=lambda r: (r.name, r.header, r.url))
    with NAMES_TSV.open("w", encoding="utf-8", newline="\n") as f:
        f.write("name\theader\tkind\tsince\turl\n")
        for r in rows:
            f.write(r.line() + "\n")


@dataclass
class LockRow:
    url: str
    rev_or_hash: str
    checked: str
    verified_by: str


def read_lock() -> list[LockRow]:
    rows = []
    with LOCK.open(encoding="utf-8", newline="") as f:
        next(f)
        for line in f:
            if line.strip():
                rows.append(LockRow(*line.rstrip("\r\n").split("\t")[:4]))
    return rows


def write_lock(rows: list[LockRow]) -> None:
    with LOCK.open("w", encoding="utf-8", newline="\n") as f:
        f.write("url\trev_or_hash\tchecked\tverified_by\n")
        for r in sorted(rows, key=lambda r: r.url):
            f.write(f"{r.url}\t{r.rev_or_hash}\t{r.checked}\t{r.verified_by}\n")


def toml_files(sub: str) -> list[Path]:
    return sorted((DATA / sub).rglob("*.toml"))


def load_toml(path: Path) -> dict:
    import tomllib
    with path.open("rb") as f:
        return tomllib.load(f)


# --- declaration boxes ----------------------------------------------------

@dataclass
class DeclRow:
    """One row of a page's declaration box (table.t-dcl-begin)."""
    text: str                # the code as upstream lays it out
    headers: list[str]       # "Defined in header" above it; [] when none
    num: str                 # "1", "3,4" or ""
    since: str | None        # from the row's t-since-cxxNN class
    until: str | None        # from t-until-cxxNN
    marks: list[str]         # third-column marks without parentheses


_SINCE_CLS = re.compile(r"t-since-cxx(\d\d)")
_UNTIL_CLS = re.compile(r"t-until-cxx(\d\d)")


def declarations(page_html: str) -> list[DeclRow]:
    out: list[DeclRow] = []
    root = content(page_html)
    for box in root.iter("table", "t-dcl-begin"):
        headers: list[str] = []
        last_was_header = False
        for row in box.iter("tr"):
            cls = row.classes
            if "t-dsc-header" in cls:
                link = row.find("a")
                path = path_of_href(link.attrs.get("href", "")) if link else None
                if not last_was_header:
                    headers = []
                if path and path.startswith("header/"):
                    headers.append(path[len("header/"):])
                last_was_header = True
                continue
            if "t-dcl" not in cls:
                continue
            last_was_header = False
            tds = row.kids("td")
            if not tds:
                continue
            text = tds[0].text().replace("\xa0", " ").strip("\n")
            lines = [l.rstrip() for l in text.split("\n")]
            while lines and not lines[0].strip():
                lines.pop(0)
            while lines and not lines[-1].strip():
                lines.pop()
            if not lines:
                continue
            num = ""
            if len(tds) > 1:
                m = re.search(r"\(([\d,\s\-]+)\)", tds[1].text())
                num = re.sub(r"\s", "", m.group(1)) if m else ""
            marks = []
            if len(tds) > 2:
                marks = [" ".join(m.split()) for m in re.findall(r"\(([^()]*)\)", tds[2].text())]
            joined = " ".join(cls)
            s, u = _SINCE_CLS.search(joined), _UNTIL_CLS.search(joined)
            out.append(DeclRow("\n".join(lines), list(headers), num,
                               f"C++{s.group(1)}" if s else None,
                               f"C++{u.group(1)}" if u else None, marks))
    return out
