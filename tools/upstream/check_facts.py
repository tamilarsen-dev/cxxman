"""Compare each card's header, `since` and badges with the page's declaration
box (PLAN §6.2, M10.6).

For every card it reads the cached cppreference page of the card's `url`,
keeps the declaration rows of the card's header that spell the card's name
(as sync_synopsis.py does; exposition-only rows never count), and compares:

- `header`: the page must list it above those rows (when it lists any);
- `since`: the oldest form of any overload, never older than the header;
- `parallel C++NN`: the oldest overload that takes an execution policy;
- `deprecated C++NN` / `removed C++NN`: only when every overload is;
- `constexpr C++NN` (a bare `constexpr` means since the card's `since`):
  - functions, algorithms and members: the oldest `constexpr` among the
    overloads without an execution policy, from a mark or, for a form
    without one, from `constexpr` in its text (sync_synopsis._group_marks).
    Variables in the box (`constexpr bool enable_view<…>`) do not count. A
    member whose page says nothing takes its class page's note;
  - classes: the class page's "all member functions are constexpr" note, or
    a `__cpp_lib_constexpr_*` row naming the class. When the card has the
    badge and the page neither, every function on the member pages it links
    to (`<url>/…`, those in the cache, not those of a helper class) must be
    constexpr (`expected`, `vector<bool>`);
  - range adaptors (`views::`), objects, aliases, concepts, constants, enums
    and macros: not compared. Every adaptor and object of <ranges> is
    constexpr from its first standard (PLAN §14).

    python tools/upstream/check_facts.py [--online] [<id> ...]

Reads the cache only, unless --online. Prints one line per difference and
exits 1 when there is any, 3 when a page is missing from the cache.
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass

import upstream as up
from sync_synopsis import _group_marks, _mentions, _name_paren, _norm, _token

_POLICY = re.compile(r"ExecutionPolicy|execution-policy|\bEp\b")
_CONSTEXPR_KINDS = {"function", "algorithm", "member"}
_CLASS = re.compile(r"(template<.*?>\s*)?(class|struct)\s+[\w:]+\s*[;:{<]")


@dataclass
class Card:
    id: str
    name: str
    kind: str
    header: str
    since: str
    badges: list[str]
    url: str
    parent: str


def read_cards() -> list[Card]:
    out = []
    for p in up.toml_files("entries"):
        d = up.load_toml(p)
        out.append(Card(d["id"], d.get("name", d["id"]), d.get("kind", ""), d.get("header", ""),
                        d.get("since", "C++98"), list(d.get("badges", [])), d.get("url", ""),
                        d.get("parent", "")))
    return out


def _std(s: str | None) -> str:
    return s or "C++98"


def _max(a: str, b: str) -> str:
    return a if up.std_key(a) >= up.std_key(b) else b


def _min(stds: list[str]) -> str | None:
    return min(stds, key=up.std_key) if stds else None


def _short(name: str) -> str:
    return name[5:] if name.startswith("std::") else name


def groups(rows: list[up.DeclRow]) -> list[list[up.DeclRow]]:
    """Rows of one overload together: a row without a number whose since is
    the until of the row above replaces it (as in sync_synopsis.select)."""
    out: list[list[up.DeclRow]] = []
    for r in rows:
        if out and not r.num and r.since and out[-1][-1].until == r.since:
            out[-1].append(r)
        else:
            out.append([r])
    return out


def _is_function(text: str) -> bool:
    return _name_paren(_norm(text.replace("\n", " "))) > 0


@dataclass
class Facts:
    headers: set[str]
    since: str
    constexpr: str | None   # functions only; see class_constexpr
    parallel: str | None
    deprecated: str | None
    removed: str | None


def facts(page_html: str, card: Card, floor: str) -> Facts | None:
    rows = [r for r in up.declarations(page_html)
            if not any(m.startswith("exposition only") for m in r.marks)]
    if not rows:
        return None
    headers = {h for r in rows for h in r.headers}
    mine = [r for r in rows if not r.headers or card.header in r.headers] or rows
    token = _token(_short(card.name))
    mine = [r for r in mine if _mentions(r.text, token)] or mine
    gs = groups(mine)
    since = _max(_min([_std(g[0].since) for g in gs]) or "C++98", floor)

    plain = [g for g in gs if not _POLICY.search(g[0].text) and _is_function(g[-1].text)]
    policy = [g for g in gs if _POLICY.search(g[0].text)]
    cx = [_max(std, since) for g in plain for word, std in _group_marks(g) if word == "constexpr"]
    parallel = _min([_max(_std(g[0].since), since) for g in policy])

    deprecated, removed = [], []
    for g in gs:
        deprecated.append(_min([std for word, std in _group_marks(g) if word == "deprecated"]))
        last = g[-1]
        gone = [m.split()[-1] for m in last.marks if re.fullmatch(r"removed in C\+\+\d\d", m)]
        removed.append(gone[0] if gone else last.until)
    return Facts(headers, since, _min(cx), parallel,
                 max(deprecated, key=up.std_key) if deprecated and all(deprecated) else None,
                 max(removed, key=up.std_key) if removed and all(removed) else None)


def class_constexpr(page_html: str | None, card_name: str) -> str | None:
    """The standard from which a class page says every member is constexpr:
    its "All member functions of std::X are constexpr" revision row, else a
    feature-test macro row `__cpp_lib_constexpr_*` that names std::X."""
    if not page_html:
        return None
    root = up.content(page_html)
    for tr in root.iter("tr", "t-rev"):
        text = " ".join(tr.text().split())
        if re.search(r"All member functions of \S+ are constexpr", text):
            m = re.search(r"t-since-cxx(\d\d)", " ".join(tr.classes))
            if m:
                return f"C++{m.group(1)}"
    want = re.compile(r"constexpr\s+std::" + re.escape(_short(card_name)) + r"\b", re.I)
    for tr in root.iter("tr"):
        text = " ".join(tr.text().split())
        if "__cpp_lib_constexpr" in text and want.search(text):
            return up.std_of(text)
    return None


def members_constexpr(class_html: str, url: str, page) -> str | None:
    """The newest standard from which the member pages of a class (linked from
    its page as `<url>/<member>`, those `page` returns) mark every function
    constexpr; None if one is not, or none could be read."""
    found: list[str] = []
    seen: set[str] = set()
    for a in up.content(class_html).iter("a"):
        path = up.path_of_href(a.attrs.get("href", ""))
        if not path or not path.startswith(url + "/") or path in seen:
            continue
        seen.add(path)
        html = page(path)
        if html is None:
            continue
        rows = up.declarations(html)
        if any(_CLASS.match(_norm(r.text.replace("\n", " "))) for r in rows):
            continue  # a helper class with a page of its own, not a member
        for g in groups([r for r in rows if _is_function(r.text)]):
            cx = [std for word, std in _group_marks(g) if word == "constexpr"]
            if not cx:
                return None
            found.append(_max(cx[0], _std(g[0].since)))
    return max(found, key=up.std_key) if found else None


def badge(card: Card, word: str) -> str | None:
    for b in card.badges:
        parts = b.split()
        if parts[0] == word:
            return parts[1] if len(parts) > 1 else card.since
    return None


def check(card: Card, f: Facts, page_cx: str | None, cx_checked: bool) -> list[str]:
    out = []
    if f.headers and card.header not in f.headers:
        out.append(f"header {card.header}, page lists {', '.join(sorted(f.headers))}")
    if f.since != card.since:
        out.append(f"since {card.since}, page {f.since}")
    if page_cx and up.std_key(page_cx) <= up.std_key(card.since):
        page_cx = card.since
    words = [("parallel", f.parallel), ("deprecated", f.deprecated), ("removed", f.removed)]
    if cx_checked:
        words.insert(0, ("constexpr", page_cx))
    for word, page in words:
        mine = badge(card, word)
        if mine != page:
            out.append(f"{word} {mine or '-'}, page {page or '-'}")
    return out


def run(fetch: up.Fetcher, ids: list[str] | None = None) -> tuple[list[str], int]:
    """(lines, pages missing): one `<id>\t<difference>` line per difference,
    `! <id>\t…` for a card that could not be compared."""
    import sync_index

    def page(url: str) -> str | None:
        try:
            return fetch.page(url)
        except up.BudgetExceeded:
            return None

    header_since = sync_index.parse_header_list(page("header") or "")
    cards = read_cards()
    by_id = {c.id: c for c in cards}
    if ids:
        unknown = [i for i in ids if i not in by_id]
        if unknown:
            raise SystemExit("not a card id: " + ", ".join(unknown))
        cards = [by_id[i] for i in ids]
    lines: list[str] = []
    missing = 0
    for c in cards:
        html = page(c.url)
        if html is None:
            lines.append(f"! {c.id}\t{c.url}: page not in the cache")
            missing += 1
            continue
        f = facts(html, c, header_since.get(c.header, "C++98"))
        if f is None:
            lines.append(f"! {c.id}\t{c.url}: no declaration box")
            continue
        cx, checked = None, True
        if c.id.startswith("views::") or c.kind not in _CONSTEXPR_KINDS | {"class"}:
            checked = False
        elif c.kind == "class":
            cx = class_constexpr(html, c.name)
            if cx is None and badge(c, "constexpr"):
                cx = members_constexpr(html, c.url, page)
        else:
            cx = f.constexpr
            if cx is None and c.kind == "member" and c.parent in by_id:
                p = by_id[c.parent]
                cx = class_constexpr(page(p.url), p.name)
        lines += [f"{c.id}\t{d}" for d in check(c, f, cx, checked)]
    return lines, missing


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("ids", nargs="*")
    ap.add_argument("--online", action="store_true", help="fetch pages missing from the cache")
    a = ap.parse_args()
    lines, missing = run(up.Fetcher(offline=not a.online), a.ids)
    for line in lines:
        print(line)
    found = sum(1 for l in lines if not l.startswith("!"))
    print(f"{found} differences", file=sys.stderr)
    return 3 if missing else (1 if found else 0)


if __name__ == "__main__":
    sys.exit(main())
