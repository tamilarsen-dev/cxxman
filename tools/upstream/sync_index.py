"""Sync data/index/names.tsv with cppreference's header pages (PLAN §6.2).

Reads cpp/header (the list of headers and the standard each arrived in) and
every header page's description tables. For each listed name it finds the
index rows of the same header and page URL and:

- fills an empty `since` (the name's own mark, else the header's, else
  C++98) and corrects a `since` that disagrees with upstream;
- fills an empty `kind` from the row's "(class template)"-style mark
  (a kind we already have is never changed: ours is finer, e.g. algorithm);
- adds names the index does not have yet.

Index rows that no header page lists are only reported; `--prune` removes
them. Rewrites names.tsv in place: `git diff` is the review.

    python tools/upstream/sync_index.py [--budget N] [--offline] [--prune]
                                        [--header NAME ...] [--check]

`--check` writes nothing and prints the diff summary (used by report.py).
"""

from __future__ import annotations

import argparse
import re
import sys
from collections import defaultdict
from dataclasses import dataclass, field

import upstream as up

# Description-table marks -> our kinds (model.hpp kind_names).
KIND_OF_MARK = {
    "class": "class", "class template": "class", "struct": "class",
    "class template specialization": "class", "class specialization": "class",
    "class template partial specialization": "class", "union": "class",
    "typedef": "alias", "alias template": "alias", "type alias": "alias",
    "function": "function", "function template": "function",
    "member function": "member", "concept": "concept",
    "constant": "constant", "variable template": "constant",
    "macro constant": "macro", "function macro": "macro", "macro": "macro",
    "enum": "enum", "enumeration": "enum", "scoped enum": "enum",
    "object": "object", "global object": "object", "variable": "object",
    "customization point object": "object", "range adaptor object": "object",
    "range adaptor closure object": "object", "function object": "object",
    "niebloid": "algorithm", "algorithm function object": "algorithm",
}
ALGORITHM_HEADERS = {"algorithm", "numeric"}
TRAIT_HEADERS = {"type_traits"}


@dataclass
class Listed:
    """One name as a header page lists it."""
    name: str          # display name, `std::` and the overload note removed
    qualified: str     # with its namespace (`chrono::day`), as a new row's name
    header: str
    url: str
    since: str
    kind: str
    gone: bool = False  # marked "(removed in C++NN)" / "(until C++NN)"
    marked: bool = True  # since comes from the name's own mark


@dataclass
class Result:
    added: list[up.IndexRow] = field(default_factory=list)
    changed: list[tuple[up.IndexRow, str]] = field(default_factory=list)
    unlisted: list[up.IndexRow] = field(default_factory=list)
    pruned: list[up.IndexRow] = field(default_factory=list)
    skipped_headers: list[str] = field(default_factory=list)
    too_new: list[Listed] = field(default_factory=list)
    guessed: int = 0  # since from the header alone: the name's page was not cached


def parse_header_list(page_html: str) -> dict[str, str]:
    """{header: since} from cpp/header."""
    out: dict[str, str] = {}
    root = up.content(page_html)
    for row in root.iter("tr", "t-dsc"):
        tds = row.kids("td")
        if not tds:
            continue
        link = tds[0].find("a")
        path = up.path_of_href(link.attrs.get("href", "")) if link else None
        if not path or not path.startswith("header/"):
            continue
        header = path[len("header/"):]
        if "/" in header or header in out:
            continue
        mark = tds[0].find(cls="t-mark-rev")
        out[header] = (up.std_of(mark.text()) if mark else None) or "C++98"
    return out


def _clean_name(span: up.Node) -> str:
    parts = []
    for c in span.children:
        if isinstance(c, up.Node) and "t-dsc-small" in c.classes and c.text().strip().startswith("("):
            continue  # "(std::vector)": which overload, not part of the name
        parts.append(c if isinstance(c, str) else c.text())
    name = " ".join("".join(parts).split())
    name = name[5:] if name.startswith("std::") else name
    # std::views is the standard's alias for std::ranges::views, and what code writes
    return "views::" + name[len("ranges::views::"):] if name.startswith("ranges::views::") else name


def _is_name(name: str) -> bool:
    """False for display text that is not one name: `_1, _2, ...`, a cut
    `ns::`, or an exposition-only `pair-or-tuple`."""
    if not name or name == "operator" or name.endswith("::") or ", " in name or "..." in name or " " in name.replace("operator ", ""):
        return False
    return not re.search(r"[A-Za-z]-[A-Za-z]", name)


def _namespace_prefix(ns: str) -> str:
    ns = ns.strip()
    if "literals" in ns or ns in ("", "std"):
        return ""
    if ns.startswith("std::"):
        ns = ns[5:]
    if ns == "ranges::views":
        ns = "views"  # std::views is the standard's alias, and what code writes
    return ns + "::"


def parse_header_page(header: str, header_since: str, page_html: str) -> list[Listed]:
    out: list[Listed] = []
    root = up.content(page_html)
    ns_prefix = ""
    other_header = False
    section = ""
    shared_kind: list[str] = []  # a rowspan kind cell: "function template & algorithm function object"
    for row in root.iter("tr"):
        cls = row.classes
        heading = next((h for h in (row.find(t) for t in ("h2", "h3", "h4", "h5")) if h is not None), None)
        if heading is not None:
            ns_prefix, other_header = "", False  # a new section starts in std
            section = " ".join(heading.text().split())
            continue
        # Container headers repeat <iterator>'s range access (begin, size, …).
        if section == "Range access" and header != "iterator":
            continue
        if "t-dsc-header" in cls:
            text = " ".join(row.text().split())
            if "Defined in header" in text:
                link = row.find("a")
                path = up.path_of_href(link.attrs.get("href", "")) if link else None
                other_header = path is not None and path != f"header/{header}"
            elif "namespace" in text:
                ns_prefix = _namespace_prefix(text.split("namespace", 1)[1])
            continue
        if "t-dsc" not in cls or other_header:
            continue
        tds = row.kids("td")
        if len(tds) < 2:
            continue
        member = tds[0].find(cls="t-dsc-member-div")
        if member is None:
            alias = _typedef_row(tds, header, header_since, ns_prefix, out)
            if alias is not None:
                out.append(alias)
            continue
        divs = member.kids("div")
        link = divs[0].find("a") if divs else None
        url = up.path_of_href(link.attrs.get("href", "")) if link else None
        if not url or url.startswith("header/") or "/" not in url and url in ("language",):
            continue
        names_box = divs[0].find(cls="t-lines")
        if names_box is None:
            continue
        names = [_clean_name(s) for s in names_box.kids("span")]
        marks: list[str | None] = [None] * len(names)
        gone = [False] * len(names)
        if len(divs) > 1:
            mark_box = divs[1].find(cls="t-lines")
            spans = mark_box.kids("span") if mark_box is not None else []
            if len(spans) == 1 and len(names) > 1:
                spans = spans * len(names)  # one mark for the whole row
            for i, s in enumerate(spans[: len(names)]):
                rev = s.find(cls="t-mark-rev")
                if rev is None:
                    continue
                t = rev.text()
                # "(removed in C++20)", "(until C++11)": not when it came
                if "removed" in t or "until" in t:
                    gone[i] = True
                elif "deprecated" not in t:
                    marks[i] = up.std_of(t)
        kind_cell = tds[1]
        if "display: none" in kind_cell.attrs.get("style", ""):
            kind_text = shared_kind[1] if len(shared_kind) > 1 else (shared_kind[0] if shared_kind else "")
        else:
            kind_mark = kind_cell.find(cls="t-mark")
            text = kind_mark.text().strip().strip("()").strip() if kind_mark else ""
            parts = [p.strip() for p in text.split("&")]
            shared_kind = parts if kind_cell.attrs.get("rowspan") else []
            kind_text = parts[0]
        kind = KIND_OF_MARK.get(kind_text, "")
        if kind == "class" and header in TRAIT_HEADERS:
            kind = "trait"
        if kind == "function" and header in ALGORITHM_HEADERS:
            kind = "algorithm"
        for name, mark, g in zip(names, marks, gone):
            if not _is_name(name):
                continue
            qualified = name if name.startswith((ns_prefix, "views::")) else ns_prefix + name
            out.append(Listed(name, qualified, header, url, mark or header_since, kind, g, mark is not None))
    # No name is older than its header: <stdatomic.h> (C++23) marks its
    # names C++11, the year they came to <atomic>.
    for item in out:
        if header_since and up.std_key(item.since) < up.std_key(header_since):
            item.since = header_since
    return out


# Namespaces inside std: `pmr::basic_string` is not a misspelled
# `basic_string`, unlike the legacy `basic_string::getline`.
NAMESPACES = {"pmr", "ranges", "views", "chrono", "filesystem", "execution", "this_thread",
              "literals", "placeholders", "regex_constants", "rel_ops", "numbers", "meta",
              "contracts", "simd", "linalg", "experimental", "chrono_literals",
              "string_literals", "string_view_literals", "complex_literals"}


def _qualifier(name: str) -> str:
    last = _last(name)
    q = name[: len(name) - len(last)].rstrip(":")
    return q.split("::")[-1] if q else ""


def _last(name: str) -> str:
    depth, cut = 0, 0
    for i, ch in enumerate(name):
        depth += ch == "<"
        depth -= ch == ">" and depth > 0
        if depth == 0 and name.startswith("::", i) and not name.startswith("operator", cut):
            cut = i + 2
    return name[cut:]


def strip_marks(cell: up.Node) -> str:
    """A cell's text without its (C++11)-style marks."""
    return "".join(c if isinstance(c, str) else ("" if "t-mark-rev" in c.classes else strip_marks(c))
                   for c in cell.children)


def _typedef_row(tds, header: str, header_since: str, ns_prefix: str,
                 listed: list[Listed]) -> Listed | None:
    """`ifstream | std::basic_ifstream<char> (typedef)`: a row without a
    link. It gets the page of the class it names, when this header page
    lists that class above it."""
    mark = tds[1].find(cls="t-mark")
    if mark is None or mark.text().strip() not in ("(typedef)", "(alias template)"):
        return None
    name = " ".join(strip_marks(tds[0]).split())
    name = name[5:] if name.startswith("std::") else name
    if not _is_name(name):
        return None
    link = tds[0].find("a")
    url = up.path_of_href(link.attrs.get("href", "")) if link else None
    if url is None:
        # `<code>ifstream</code>`: the page of the class it names
        target = tds[1].find("code")
        if target is None:
            return None
        t = " ".join(target.text().split())
        t = (t[5:] if t.startswith("std::") else t).split("<", 1)[0]
        url = next((x.url for x in listed if x.name == t or x.qualified == t), None)
        if url is None:
            return None
    rev = tds[0].find(cls="t-mark-rev")
    since = (up.std_of(rev.text()) if rev is not None else None) or header_since
    qualified = name if name.startswith(ns_prefix) else ns_prefix + name
    return Listed(name, qualified, header, url, since, "alias")


def _since_from_page(fetch: up.Fetcher, item: Listed, header_since: str) -> tuple[str, bool]:
    """Header pages leave many marks out (std::make_shared shows none in
    <memory>), so an unmarked name takes the oldest of its own declarations,
    when its page is in the cache (sync_synopsis fetches them all), but
    never older than its header (<stdatomic.h> is C++23 while the
    atomic/atomic page lists the C++11 <atomic> forms). Never makes a
    request."""
    import sync_synopsis
    page = fetch.cached(up.PAGE_BASE + item.url)
    if page is None:
        return header_since, False
    decls, _ = sync_synopsis.select(up.declarations(page), item.header, item.qualified,
                                    header_since, "C++29")
    if not decls:
        return header_since, False
    oldest = min((d.since for d in decls), key=up.std_key)
    return max(oldest, header_since, key=up.std_key), True


def _matches(row_name: str, listed: Listed) -> bool:
    n = row_name
    if n in (listed.name, listed.qualified):
        return True
    # `basic_string::stoi` is a legacy spelling of `stoi`; `pmr::string` is
    # its own name, listed next to `string`.
    return n.endswith("::" + listed.name) and _qualifier(n) not in NAMESPACES


def sync(fetch: up.Fetcher, only: set[str] | None = None, prune: bool = False,
         log=sys.stderr) -> tuple[list[up.IndexRow], Result]:
    rows = up.read_index()
    res = Result()
    headers = parse_header_list(fetch.page("header") or "")
    if not headers:
        raise SystemExit("cpp/header lists no headers; the page layout changed")
    index_headers = {r.header for r in rows}
    todo = sorted(h for h in headers if only is None or h in only)
    for h in sorted(index_headers - set(headers)):
        if only is None or h in only:
            res.skipped_headers.append(h)

    by_key: dict[tuple[str, str], list[up.IndexRow]] = defaultdict(list)
    for r in rows:
        by_key[(r.header, r.url)].append(r)
    newest = up.latest_std()
    seen: set[int] = set()
    done_headers: set[str] = set()
    listed_urls: dict[tuple[str, str], set[str]] = {}
    dropped: set[int] = set()  # bare duplicates of a namespaced row

    for header in todo:
        try:
            page = fetch.page(f"header/{header}")
        except up.BudgetExceeded as e:
            print(f"stopped at <{header}>: {e}; run again to continue", file=log)
            break
        done_headers.add(header)
        if page is None:
            res.skipped_headers.append(header)
            continue
        for item in parse_header_page(header, headers[header], page):
            if not item.marked:
                item.since, ok = _since_from_page(fetch, item, headers[header])
                res.guessed += not ok
            candidates = by_key.get((header, item.url), [])
            hit = [r for r in candidates if _matches(r.name, item)]
            if up.std_key(item.since) > up.std_key(newest):
                res.too_new.append(item)  # the app rejects reserved standards
                continue
            if not hit:
                if item.gone:
                    continue
                exists = any(r.name == item.qualified and r.header == header and r.url == item.url
                             for r in res.added)
                if not exists:
                    new = up.IndexRow(item.qualified, header, item.kind, item.since, item.url)
                    res.added.append(new)
                continue
            listed_urls.setdefault((header, item.url), set()).add(_last(item.name))
            for r in hit:
                seen.add(id(r))
                notes = []
                if r.name != item.qualified:
                    # Header pages list namespace-scope names, so the legacy
                    # spellings `path` (std::filesystem::path), `basic_string::stoi`
                    # and `vector::operator==` all become the listed name.
                    if any(o is not r and o.name == item.qualified and id(o) not in dropped
                           for o in candidates):
                        dropped.add(id(r))
                        res.pruned.append(r)
                        continue
                    notes.append(f"name {r.name} -> {item.qualified}")
                    r.name = item.qualified
                if r.since != item.since:
                    notes.append(f"since {r.since or '-'} -> {item.since}")
                    r.since = item.since
                if not r.kind and item.kind:
                    notes.append(f"kind - -> {item.kind}")
                    r.kind = item.kind
                if notes:
                    res.changed.append((r, ", ".join(notes)))

    rows = [r for r in rows if id(r) not in dropped]
    res.unlisted = [r for r in rows if r.header in done_headers and id(r) not in seen]
    if prune:
        # Only a row that spells a listed name differently (legacy `contains`
        # for `ranges::contains`, same page): rows for members, enumerators
        # and other names the header page does not list stay.
        gone = {id(r) for r in res.unlisted
                if _last(r.name) in listed_urls.get((r.header, r.url), set())
                and _qualifier(r.name) not in NAMESPACES}
        res.pruned = [r for r in res.unlisted if id(r) in gone]
        res.unlisted = [r for r in res.unlisted if id(r) not in gone]
        rows = [r for r in rows if id(r) not in gone]
    return rows + res.added, res


def summary(res: Result, prune: bool) -> list[str]:
    out = [f"added {len(res.added)}, changed {len(res.changed)}, removed {len(res.pruned)}, "
           f"kept but not listed upstream {len(res.unlisted)}; since from the header alone "
           f"for {res.guessed} (run sync_synopsis.py first to fetch their pages)"]
    for r in res.added:
        out.append(f"+ {r.name}\t<{r.header}>\t{r.kind or '-'}\t{r.since}\t{r.url}")
    for r, what in res.changed:
        out.append(f"~ {r.name}\t<{r.header}>\t{what}")
    for r in res.pruned:
        out.append(f"- {r.name}	<{r.header}>	{r.url}")
    for r in res.unlisted:
        out.append(f"? {r.name}\t<{r.header}>\t{r.url}")
    for item in res.too_new:
        out.append(f"> {item.qualified}	<{item.header}>	{item.since} is newer than latest_std (skipped)")
    for h in res.skipped_headers:
        out.append(f"! <{h}> has no header page upstream")
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--budget", type=int, default=up.DEFAULT_BUDGET)
    ap.add_argument("--offline", action="store_true", help="use only the cache")
    ap.add_argument("--prune", action="store_true", help="drop rows no header page lists")
    ap.add_argument("--header", action="append", help="only these headers")
    ap.add_argument("--check", action="store_true", help="print the diff, write nothing")
    a = ap.parse_args()
    fetch = up.Fetcher(budget=a.budget, offline=a.offline)
    rows, res = sync(fetch, set(a.header) if a.header else None, a.prune)
    for line in summary(res, a.prune):
        print(line)
    if not a.check:
        up.write_index(rows)
    print(f"{fetch.requests} requests", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
