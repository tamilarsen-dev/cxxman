"""Evidence for the claims on cards (PLAN §5.10, §6.2, §6.7).

    python tools/upstream/evidence.py [--offline] [--budget N] <command>

    hash <source> <text>       check [<id> ...]      parked
    show <id>                  review [--count 10] [--seed N]

--offline (read only cached pages) and --budget come before the command:
`evidence.py --offline check sort`, not `evidence.py check sort --offline`.

A `quote` is the SHA-256 of 1-3 whole sentences of a source, whitespace
collapsed. The sentence itself is never stored: `hash` finds a text in a
source and prints the sentences around it with their hash; `show` and
`check` find every stored hash again in the source.

What a sentence is, per source (probe of 2026-12-22, PLAN §14):
- std:<label>/<n> — eel.is/c++draft/<label> marks every sentence of the
  draft (`<div id='7.sentence-1' class='sentence'>`). Paragraph `7` gives
  the sentences of paragraph 7; an item `3.1` with no sentences of its own
  is one unit. `std:<label>/code` gives every line of the section's
  declarations and code blocks.
- cppref:<path>#<Section> — the section under the heading whose id is
  <Section> (`top`: before the first heading). Its blocks (paragraphs,
  list items, table cells, code lines) are split after . ! or ? followed
  by a space and a capital, digit or bracket.
- doc:<url> — the whole page, split like cppreference.

Pages come through the shared cache and fetch rules (upstream.Fetcher):
at least 1 s apart, the cxxman User-Agent, conditional GETs. Nothing is
written in the repo.
"""

from __future__ import annotations

import argparse
import datetime
import email.utils
import hashlib
import json
import random
import re
import sys
import urllib.parse
from dataclasses import dataclass, field
from pathlib import Path

import upstream as up

STD_BASE = "https://eel.is/c++draft/"
# doc: sources are the official manuals only (PLAN §5.10), over https.
DOC_HOSTS = {"gcc.gnu.org", "libcxx.llvm.org", "learn.microsoft.com"}
EVIDENCE = up.DATA / "evidence"
WINDOW = 3  # a quote is 1-3 sentences


def collapse(s: str) -> str:
    return " ".join(s.replace("\xad", "").replace("\u200b", "").replace("\xa0", " ").split())


def quote_hash(text: str) -> str:
    return "sha256:" + hashlib.sha256(collapse(text).encode("utf-8")).hexdigest()


# --- sources -> sentences ---------------------------------------------------

class SourceError(Exception):
    """A source cannot be read: malformed, missing page, or missing section."""


# Margin numbers and source links (eel.is); navigation and the hidden TeX of
# formulas, whose text fallback follows it (cppreference).
_SKIP_CLASSES = {"marginalizedparent", "sourceLinkParent", "itemDeclLink", "t-navbar",
                 "editsection", "toc", "mjax"}
_BLOCK = {"p", "div", "tr", "td", "th", "li", "dd", "dt", "h1", "h2", "h3", "h4", "h5",
          "pre", "table", "br", "ul", "ol"}
_SPLIT = re.compile(r"(?<=[.!?])\s+(?=[A-Z0-9(\[`\"'])")


def _text(node) -> str:
    out: list[str] = []

    def walk(n):
        for c in n.children:
            if isinstance(c, str):
                out.append(c)
            elif c.tag not in ("script", "style") and not _SKIP_CLASSES & set(c.classes):
                walk(c)
    walk(node)
    return "".join(out)


def _lines(node) -> list[str]:
    """Block-level text lines of an HTML subtree."""
    out: list[str] = []

    def walk(n):
        for c in n.children:
            if isinstance(c, str):
                out.append(c)
                continue
            if c.tag in ("script", "style") or _SKIP_CLASSES & set(c.classes):
                continue
            block = c.tag in _BLOCK
            if block:
                out.append("\n")
            walk(c)
            if block:
                out.append("\n")
    walk(node)
    return [collapse(l) for l in "".join(out).split("\n") if collapse(l)]


def _split(lines: list[str]) -> list[str]:
    units: list[str] = []
    for line in lines:
        units += [collapse(s) for s in _SPLIT.split(line) if collapse(s)]
    return units


def std_units(page_html: str, para: str) -> list[str]:
    root = up.parse_html(page_html)
    if para == "code":
        units: list[str] = []
        for n in root.iter():
            if (n.tag == "code" and "itemdeclcode" in n.classes) or "codeblock" in n.classes:
                units += [collapse(l) for l in _text(n).split("\n") if collapse(l)]
        return units
    target = next((n for n in root.iter() if n.attrs.get("id") == para), None)
    if target is None:
        raise SourceError(f"no paragraph {para}")
    prefix = para + ".sentence-"
    sentences = [n for n in target.iter() if (n.attrs.get("id") or "").startswith(prefix)]
    if sentences:
        return [collapse(_text(n)) for n in sentences]
    return [collapse(_text(target))]


def _heading_id(n) -> str | None:
    if n.tag not in ("h2", "h3", "h4", "h5"):
        return None
    span = n.find("span", "mw-headline")
    return span.attrs.get("id") if span is not None else None


def cppref_units(page_html: str, section: str) -> list[str]:
    sections: dict[str, list[str]] = {"top": []}
    current = ["top"]
    buf: list[str] = []

    def flush():
        text = "".join(buf)
        buf.clear()
        sections.setdefault(current[0], []).extend(
            collapse(l) for l in text.split("\n") if collapse(l))

    def walk(n):
        for c in n.children:
            if isinstance(c, str):
                buf.append(c)
                continue
            if c.tag in ("script", "style") or _SKIP_CLASSES & set(c.classes):
                continue
            hid = _heading_id(c)
            if hid is not None:
                flush()
                current[0] = hid
                continue
            block = c.tag in _BLOCK
            if block:
                buf.append("\n")
            walk(c)
            if block:
                buf.append("\n")
    walk(up.content(page_html))
    flush()
    if section not in sections:
        raise SourceError(f"no section #{section} (have: {', '.join(sorted(sections))})")
    return _split(sections[section])


def doc_url(url: str) -> str:
    """`url` if it is an https page of an official manual, else SourceError."""
    parts = urllib.parse.urlsplit(url)
    if parts.scheme != "https" or parts.hostname not in DOC_HOSTS:
        raise SourceError(f"doc: must be an https page on {', '.join(sorted(DOC_HOSTS))}: {url}")
    return url


@dataclass
class Source:
    ref: str
    kind: str   # std, cppref, doc
    url: str
    part: str   # paragraph, section or ""


def parse_source(ref: str) -> Source:
    if ref.startswith("std:"):
        label, _, para = ref[4:].partition("/")
        if not label or not para:
            raise SourceError(f"malformed source {ref}")
        return Source(ref, "std", STD_BASE + label, para)
    if ref.startswith("cppref:"):
        path, _, section = ref[7:].partition("#")
        if not path or not section:
            raise SourceError(f"malformed source {ref}")
        return Source(ref, "cppref", up.PAGE_BASE + path, section)
    if ref.startswith("doc:"):
        return Source(ref, "doc", doc_url(ref[4:]), "")
    raise SourceError(f"malformed source {ref}")


class Sources:
    """Sentences of sources, read once per run."""

    def __init__(self, fetch: up.Fetcher):
        self.fetch = fetch
        self.cache: dict[str, list[str]] = {}

    def units(self, ref: str) -> list[str]:
        if ref in self.cache:
            return self.cache[ref]
        s = parse_source(ref)
        page = self.fetch.get(s.url)
        if page is None:
            raise SourceError(f"page not found: {s.url}")
        if s.kind == "std":
            units = std_units(page, s.part)
        elif s.kind == "cppref":
            units = cppref_units(page, s.part)
        else:
            units = _split(_lines(up.parse_html(page)))
        self.cache[ref] = units
        return units

    def windows(self, ref: str):
        units = self.units(ref)
        for i in range(len(units)):
            for n in range(1, WINDOW + 1):
                if i + n <= len(units):
                    yield " ".join(units[i:i + n])

    def find_hash(self, ref: str, h: str) -> str | None:
        """The sentences whose hash is `h`, or None (a stale quote)."""
        for w in self.windows(ref):
            if quote_hash(w) == h:
                return w
        return None

    def find_text(self, ref: str, text: str) -> str | None:
        """The fewest whole sentences that contain `text`."""
        want = collapse(text)
        best = None
        for w in self.windows(ref):
            if want in w and (best is None or len(w) < len(best)):
                best = w
        return best


# --- cards and their evidence -----------------------------------------------

@dataclass
class ClaimField:
    field: str
    value: str
    level: str | None = None


@dataclass
class Target:
    id: str
    path: Path            # the card, recipe or compare
    evidence_path: Path
    fields: list[ClaimField] = field(default_factory=list)
    verified: bool = False
    evidence: dict | None = None


def _fields_of_entry(d: dict) -> list[ClaimField]:
    out: list[ClaimField] = []

    def add(name: str, value, level=None):
        if isinstance(value, str) and value:
            out.append(ClaimField(name, value, level))
    add("summary", d.get("summary"))
    add("complexity", d.get("complexity"))
    for i, s in enumerate(d.get("signature", [])):
        add(f"signature[{i}].note", s.get("note"))
    for i, g in enumerate(d.get("gotcha", [])):
        add(f"gotcha[{i}]", g.get("text"), g.get("level"))
    p = d.get("page", {})
    add("page.description", p.get("description"))
    add("page.invalidates", p.get("invalidates"))
    for key in ("returns", "throws", "requires", "notes"):
        for i, v in enumerate(p.get(key, [])):
            add(f"page.{key}[{i}]", v)
    for i, v in enumerate(p.get("param", [])):
        add(f"page.param[{i}]", v.get("text"))
    for i, v in enumerate(p.get("history", [])):
        add(f"page.history[{i}]", v.get("text"))
    return out


def targets() -> list[Target]:
    out: list[Target] = []
    for p in up.toml_files("entries"):
        d = up.load_toml(p)
        ev = EVIDENCE / p.relative_to(up.DATA / "entries")
        out.append(Target(d["id"], p, ev, _fields_of_entry(d), "verified" in d))
    for p in up.toml_files("recipes"):
        d = up.load_toml(p)
        fields = _fields_of_entry({"summary": d.get("summary"), "gotcha": d.get("gotcha", [])})
        out.append(Target(d["id"], p, EVIDENCE / "recipes" / p.name, fields))
    for p in up.toml_files("compare"):
        d = up.load_toml(p)
        fields = [ClaimField(f"row[{i}].values[{j}]", v)
                  for i, r in enumerate(d.get("row", [])) for j, v in enumerate(r.get("values", []))]
        out.append(Target(d["id"], p, EVIDENCE / "compare" / p.name, fields))
    for t in out:
        if t.evidence_path.exists():
            t.evidence = up.load_toml(t.evidence_path)
    return out


def claims(t: Target) -> list[dict]:
    return t.evidence.get("claim", []) if t.evidence else []


def uncovered(f: ClaimField, rows: list[dict]) -> str:
    """Letters and digits of a field no evidence row covers (as cxxman-gen)."""
    v = collapse(f.value)
    done = [False] * len(v)
    for c in rows:
        if c.get("field") != f.field:
            continue
        t = collapse(c.get("text", ""))
        if not t:
            continue
        pos = v.find(t)
        while pos != -1:
            for k in range(pos, pos + len(t)):
                done[k] = True
            pos = v.find(t, pos + 1)
    left = "".join(ch if not done[i] else " " for i, ch in enumerate(v))
    return collapse(left) if any(ch.isalnum() for ch in left) else ""


def missing(t: Target) -> list[str]:
    """Claim fields of `t` without full evidence."""
    rows = claims(t)
    return [f"{f.field}: {left}" for f in t.fields if (left := uncovered(f, rows))]


def stale(t: Target, src: Sources) -> list[str]:
    """Quotes of `t` that are no longer in their source."""
    out: list[str] = []
    for c in claims(t):
        for ref, h in zip(c.get("source", []), c.get("quote", [])):
            try:
                if src.find_hash(ref, h) is None:
                    out.append(f"{c.get('field')}\t{ref}\tquote not found")
            except SourceError as e:
                out.append(f"{c.get('field')}\t{ref}\t{e}")
    return out


# --- commands ---------------------------------------------------------------

def cmd_hash(src: Sources, ref: str, text: str) -> int:
    w = src.find_text(ref, text)
    if w is None:
        print(f"not found in {ref}: {collapse(text)!r}", file=sys.stderr)
        return 1
    if collapse(text) != w:
        print("Quote whole sentences; the fewest that contain the text are:", file=sys.stderr)
    print(w)
    print(quote_hash(w))
    return 0


def by_id(ids: list[str]) -> list[Target]:
    all_targets = {t.id: t for t in targets()}
    unknown = [i for i in ids if i not in all_targets]
    if unknown:
        raise SystemExit("not a card, recipe or compare id: " + ", ".join(unknown))
    return [all_targets[i] for i in ids]


def cmd_show(src: Sources, ident: str) -> int:
    t = by_id([ident])[0]
    if not t.evidence:
        print(f"{ident}: no evidence file ({t.evidence_path.relative_to(up.ROOT).as_posix()})")
        return 1
    for c in claims(t):
        print(f"{c.get('field')}: {c.get('text')}")
        for ref, h in zip(c.get("source", []), c.get("quote", [])):
            try:
                w = src.find_hash(ref, h)
            except SourceError as e:
                w = None
                print(f"  {ref}: {e}")
                continue
            print(f"  {ref}: {w if w is not None else 'STALE: quote not found'}")
        if c.get("observed"):
            print("  observed: no source; the proof ran on the libraries")
        if c.get("conflict"):
            print(f"  conflict: {c['conflict']}")
        print()
    return 0


def check(ids: list[str], src: Sources) -> tuple[list[str], list[str], bool]:
    """(stale lines, missing lines, complete): every card when ids is empty."""
    chosen = by_id(ids) if ids else [t for t in targets() if t.evidence]
    stale_lines: list[str] = []
    missing_lines: list[str] = []
    for t in chosen:
        try:
            stale_lines += [f"{t.id}\t{s}" for s in stale(t, src)]
        except up.BudgetExceeded as e:
            stale_lines.append(f"! stopped at {t.id}: {e}")
            return stale_lines, missing_lines, False
        missing_lines += [f"{t.id}\t{m}" for m in missing(t)]
    return stale_lines, missing_lines, True


def cmd_check(src: Sources, ids: list[str]) -> int:
    stale_lines, missing_lines, complete = check(ids, src)
    for s in stale_lines:
        print("stale\t" + s)
    for m in missing_lines:
        print("missing\t" + m)
    print(f"{len(stale_lines)} stale, {len(missing_lines)} missing", file=sys.stderr)
    return 0 if complete and not stale_lines and not missing_lines else 1


def cmd_review(src: Sources, count: int, seed: int | None) -> int:
    """Ten ub claims the owner has not read, each next to its sentences."""
    pool = []
    for t in targets():
        levels = {f.field: f.level for f in t.fields}
        for c in claims(t):
            if levels.get(c.get("field")) == "ub" and c.get("by") != "owner":
                pool.append((t, c))
    random.Random(seed).shuffle(pool)
    if not pool:
        print("No ub claim waits for the owner.")
        return 0
    for n, (t, c) in enumerate(pool[:count], 1):
        print(f"{n}. {t.id} {c.get('field')} ({t.evidence_path.relative_to(up.ROOT).as_posix()})")
        print(f"   claim: {c.get('text')}")
        for ref, h in zip(c.get("source", []), c.get("quote", [])):
            try:
                w = src.find_hash(ref, h)
            except SourceError as e:
                w = f"({e})"
            print(f"   {ref}: {w if w is not None else 'STALE: quote not found'}")
        print()
    print(f"{min(count, len(pool))} of {len(pool)} unread ub claims. For each: does the claim "
          "follow from the sentences? Yes -> by = \"owner\".")
    return 0


def parked() -> list[dict]:
    p = EVIDENCE / "parked.toml"
    return up.load_toml(p).get("parked", []) if p.exists() else []


def _tried_url(ref: str) -> str | None:
    """The page of a `tried` source, whose paragraph or section is optional."""
    if ref.startswith("std:"):
        return STD_BASE + ref[4:].split("/")[0]
    if ref.startswith("cppref:"):
        return up.PAGE_BASE + ref[7:].split("#")[0]
    if ref.startswith("doc:"):
        try:
            return doc_url(ref[4:])
        except SourceError:
            return None
    return None


_LASTMOD = re.compile(r"last modified on (\d{1,2} \w+ \d{4})")


def _modified(fetch: up.Fetcher, url: str, page: str) -> datetime.date | None:
    """When a page last changed: cppreference's footer, else Last-Modified."""
    m = _LASTMOD.search(page)
    if m:
        try:
            return datetime.datetime.strptime(m.group(1), "%d %B %Y").date()
        except ValueError:
            pass
    meta_p = fetch._paths(url)[1]
    if meta_p.exists():
        lm = json.loads(meta_p.read_text()).get("last_modified")
        if lm:
            return email.utils.parsedate_to_datetime(lm).date()
    return None


def parked_changed(fetch: up.Fetcher) -> list[str]:
    """Parked claims one of whose tried pages changed after they were parked."""
    out: list[str] = []
    for r in parked():
        since = r.get("date")
        for ref in r.get("tried", []):
            url = _tried_url(ref)
            if url is None or since is None:
                continue
            page = fetch.get(url)
            if page is None:
                out.append(f"{r.get('id')}\t{r.get('field')}\t{ref}\tpage gone")
                continue
            day = _modified(fetch, url, page)
            if day is not None and day > since:
                out.append(f"{r.get('id')}\t{r.get('field')}\t{ref}\tchanged {day.isoformat()}")
    return out


def cmd_parked() -> int:
    rows = parked()
    for r in rows:
        level = f" [{r['level']}]" if r.get("level") else ""
        print(f"{r.get('id')} {r.get('field')}{level}: {r.get('text')}")
        print(f"   tried: {', '.join(r.get('tried', []))}")
        print(f"   missing: {r.get('missing')}  (parked {r.get('date')}, misses {r.get('misses')})")
    print(f"{len(rows)} parked")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(
        description=__doc__.split("\n\n")[0],
        epilog="--offline and --budget come before the command, e.g. --offline check sort.")
    ap.add_argument("--offline", action="store_true", help="read only cached pages")
    ap.add_argument("--budget", type=int, default=up.DEFAULT_BUDGET)
    sub = ap.add_subparsers(dest="cmd", required=True)
    h = sub.add_parser("hash", help="find a text in a source; print its sentences and hash")
    h.add_argument("source")
    h.add_argument("text", nargs="+")
    s = sub.add_parser("show", help="each claim of a card next to its sentences")
    s.add_argument("id")
    c = sub.add_parser("check", help="stale quotes and claims without evidence")
    c.add_argument("ids", nargs="*")
    r = sub.add_parser("review", help="unread ub claims for the owner")
    r.add_argument("--count", type=int, default=10)
    r.add_argument("--seed", type=int)
    sub.add_parser("parked", help="list parked claims")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    src = Sources(up.Fetcher(budget=a.budget, offline=a.offline))
    try:
        if a.cmd == "hash":
            return cmd_hash(src, a.source, " ".join(a.text))
        if a.cmd == "show":
            return cmd_show(src, a.id)
        if a.cmd == "check":
            return cmd_check(src, a.ids)
        if a.cmd == "review":
            return cmd_review(src, a.count, a.seed)
        return cmd_parked()
    except (SourceError, up.BudgetExceeded) as e:
        print(f"evidence.py: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
