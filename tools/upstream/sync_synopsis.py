"""Write data/synopsis/<header>.toml from cppreference's declaration boxes
(PLAN §5.9, §6.2).

For every index name it reads the declaration box of the name's page(s),
keeps the rows of the name's header that mention the name, and stores them
re-formatted to our style. Only declarations (code) are stored, never prose.

Rules (PLAN §14, 2026-12-05):
- One declaration per upstream number: a row that replaces the one above it
  (`(until C++11)` followed by `(since C++11)`) keeps only the newer form, so
  our (1), (2) match the page's. A number whose every form was removed keeps
  its last form with `removed`.
- `since` is the first form's mark, but never older than the header's standard
  or the name's own `since` in names.tsv (a page may leave a mark out), else
  C++98; rows newer than model.hpp's latest_std are left out. Attributes kept:
  `constexpr C++NN` and `deprecated C++NN`, the earliest over every form of
  the number (a newer form often drops the older form's marks); `constexpr`
  in a form's text without a mark dates from that form's standard.
- Formatting: no spaces inside `< >` and `( )`, one space between words,
  `template<…>` on its own line, continuation lines re-aligned; a
  declaration over 6 lines × 76 columns after re-wrapping is left out.
- At most 16 declarations per name (the linter's budget), in page order.

    python tools/upstream/sync_synopsis.py [--budget N] [--offline]
                                           [--header NAME ...] [--check]

Rewrites data/synopsis/<header>.toml for every header it reaches (`git diff`
is the review) and prints added, changed and removed declarations. With
`--check` it writes nothing (report.py uses this).
"""

from __future__ import annotations

import argparse
import re
import sys
from collections import defaultdict
from dataclasses import dataclass

import upstream as up

MAX_DECLS = 16
MAX_LINES = 6
MAX_WIDTH = 76
SYNOPSIS = up.DATA / "synopsis"


@dataclass
class Decl:
    text: str
    since: str
    removed: str | None
    attrs: list[str]

    def key(self) -> tuple:
        return (self.text, self.since, self.removed, tuple(self.attrs))


# --- formatting -------------------------------------------------------------

def _norm(s: str) -> str:
    """Our spacing for code on one line (no indentation)."""
    s = re.sub(r"\s+", " ", s)
    s = re.sub(r"<\s+", "<", s)
    s = re.sub(r"(?<!operator)(?<![<-])\s+>", ">", s)
    s = re.sub(r"(\w) <(?=[\w:])", r"\1<", s)  # `predicate <T>` from a line break
    s = re.sub(r"\(\s+", "(", s)
    s = re.sub(r"\s+\)", ")", s)
    s = re.sub(r"\[\s+", "[", s)
    s = re.sub(r"\s+\]", "]", s)
    s = re.sub(r"([\w>\]\)\"]) \(", r"\1(", s)  # `sin (` -> `sin(`
    s = re.sub(r"\b(decltype|noexcept|requires|sizeof|alignas|explicit)\(", r"\1(", s)
    s = re.sub(r"\s+,", ",", s)
    s = re.sub(r",(?=\S)", ", ", s)
    s = re.sub(r"\s+;", ";", s)
    return s.strip()


_OPEN, _CLOSE = "<([{", ">)]}"


def _scan(s: str):
    """(index, char, depth before the char) for brackets and `,` `;` `&`,
    skipping operator names (`operator<`) and `->`."""
    depth = 0
    i = 0
    while i < len(s):
        if s.startswith("operator", i) and (i == 0 or not (s[i - 1].isalnum() or s[i - 1] == "_")):
            j = i + len("operator")
            while j < len(s) and s[j] in " <>=!+-*/%^&|~[]()\"": # the operator's symbols
                if s[j] == "(" and s.startswith("()", j):
                    j += 2
                    break
                if s[j] == "(":
                    break
                j += 1
            i = j
            continue
        c = s[i]
        if c == ">" and i > 0 and s[i - 1] == "-":
            i += 1
            continue
        if c in _OPEN:
            yield i, c, depth
            depth += 1
        elif c in _CLOSE:
            depth = max(depth - 1, 0)
            yield i, c, depth
        elif c in ",;":
            yield i, c, depth
        i += 1


def _match(s: str, start: int) -> int:
    """Index after the bracket that closes the one at `start`."""
    for i, c, d in _scan(s[start:]):
        if c in _CLOSE and d == 0:
            return start + i + 1
    return len(s)


def _wrap(line: str) -> list[str]:
    """Break a line over MAX_WIDTH after commas, each time at the shallowest
    bracket depth that fits, continuing aligned after that bracket."""
    if len(line) <= MAX_WIDTH:
        return [line]
    indent0 = len(line) - len(line.lstrip())
    text = line[indent0:]
    # (pos, depth, 0 for a comma / 1 for a space, position of the open bracket)
    cands: list[tuple[int, int, int, int]] = []
    opens: list[int] = []
    events = {i: (c, d) for i, c, d in _scan(text)}
    depth = 0
    for i, ch in enumerate(text):
        if i in events:
            c, d = events[i]
            if c in _OPEN:
                opens.append(i)
                depth = d + 1
                if i + 1 < len(text) and text[i + 1] not in _CLOSE:
                    cands.append((i, d + 1, 2, i))  # after `<` / `(`: last resort
            elif c in _CLOSE:
                if opens:
                    opens.pop()
                depth = d
            elif c == "," and d >= 1 and opens:
                cands.append((i, d, 0, opens[-1]))
        elif (ch == " " and depth >= 1 and opens and text[i - 1] not in ",="
              and not text.startswith("=", i + 1)):
            cands.append((i - 1, depth, 1, opens[-1]))
    segs: list[tuple[int, int]] = [(0, indent0)]  # (start in text, indent)

    def column(pos: int) -> int:
        start, ind = next((s, i) for s, i in reversed(segs) if s <= pos)
        return ind + pos - start

    out: list[str] = []
    while True:
        start, ind = segs[-1]
        if ind + len(text) - start <= MAX_WIDTH:
            break
        fits = [c for c in cands if c[0] > start and ind + c[0] + 1 - start <= MAX_WIDTH]
        if not fits:
            break
        # shallowest comma, else shallowest space, else the rightmost open bracket
        pos, _, kind, open_pos = min(fits, key=lambda c: (c[2] == 2, c[1] if c[2] < 2 else 0, c[2], -c[0]))
        # after a comma: under the first item; elsewhere: 4 further in
        align = column(open_pos) + 1 if kind == 0 else ind + 4
        nxt = pos + 1
        while nxt < len(text) and text[nxt] == " ":
            nxt += 1
        rest = len(text) - nxt
        if align > 48 or (align + rest > MAX_WIDTH and indent0 + 4 + rest <= MAX_WIDTH):
            align = indent0 + 4  # the rest fits on one line only if less indented
        out.append(" " * ind + text[start : pos + 1])
        segs.append((nxt, align))
    start, ind = segs[-1]
    out.append(" " * ind + text[start:])
    return out


def _statements(s: str) -> list[str]:
    out, start = [], 0
    for i, c, d in _scan(s):
        if c == ";" and d == 0:
            out.append(s[start : i + 1].strip())
            start = i + 1
    if s[start:].strip():
        out.append(s[start:].strip())
    return out


def _requires_end(s: str) -> int:
    """`requires A<T> && (B) constexpr int f();` -> index where the
    declaration starts."""
    i = len("requires ")
    while True:
        while i < len(s) and s[i] == " ":
            i += 1
        if i < len(s) and s[i] == "(":
            i = _match(s, i)
        else:
            while i < len(s) and (s[i].isalnum() or s[i] in "_:"):
                i += 1
            if i < len(s) and s[i] == "<":
                i = _match(s, i)
            if i < len(s) and s[i] == "(":
                i = _match(s, i)
        j = i
        while j < len(s) and s[j] == " ":
            j += 1
        if s.startswith(("&&", "||"), j):
            i = j + 2
            continue
        return i


def _name_paren(s: str) -> int:
    """Index of the `(` that opens the parameters of the declared function,
    or -1."""
    for i, c, d in _scan(s):
        if c == "(" and d == 0:
            before = s[:i]
            word = re.search(r"[\w~]*$", before).group(0)
            if word in ("decltype", "noexcept", "requires", "sizeof", "alignas", "explicit", ""):
                if word == "" and before.rstrip().endswith(("operator()", ">", "]")):
                    return i
                if word == "" and re.search(r"operator\S*$", before):
                    return i
                continue
            return i
    return -1


def _layout(stmt: str) -> list[str]:
    out: list[str] = []
    s = stmt
    if s.startswith("namespace ") and "{" in s and s.endswith("}"):
        head = s[: s.index("{") + 1]
        inner = s[len(head) : -1].strip()
        body: list[str] = []
        for st in _statements(inner):
            body += _layout(st)
        return [head] + body + ["}"]
    while s.startswith("template<"):
        end = _match(s, len("template"))
        out += _wrap(s[:end])
        s = s[end:].lstrip()
        if s.startswith("requires "):
            end = _requires_end(s)
            out += _wrap("  " + s[:end].strip())
            s = s[end:].lstrip()
    if len(s) <= MAX_WIDTH:
        return out + [s]
    p = _name_paren(s)
    if p <= 0:
        return out + _wrap(s)
    name_start = s.rfind(" ", 0, p) + 1
    # a space inside template arguments of the name is not the split point
    head, call = s[:name_start].rstrip(), s[name_start:]
    # `void sort(...,` stays together; a long return type goes on its own
    # line when the call then fits (as in the seeds)
    together = not head or len(head) <= 16 or (
        len(call) > MAX_WIDTH and len(head) + 1 + (p - name_start) + 1 <= 40)
    return out + (_wrap(s) if together else _wrap(head) + _wrap(call))


def format_decl(text: str) -> str | None:
    """Our layout of an upstream declaration, or None if it cannot fit
    MAX_LINES x MAX_WIDTH."""
    if "//" in text:
        # a comment ends at the line break: keep upstream's lines
        lines = [_norm(l) if not l.startswith(" ") else " " * (len(l) - len(l.lstrip())) + _norm(l)
                 for l in text.split("\n") if l.strip()]
    else:
        flat = _norm(text.replace("\n", " "))
        lines = []
        for st in _statements(flat):
            lines += _layout(st)
    lines = [l.rstrip() for l in lines]
    if not lines or len(lines) > MAX_LINES or any(len(l) > MAX_WIDTH for l in lines):
        return None
    return "\n".join(lines)


# --- selection --------------------------------------------------------------

def _token(name: str) -> str:
    """The part of an index name a declaration spells: `filesystem::path` ->
    `path`, `hash<std::vector<bool>>` -> `hash`, `operator==` stays."""
    depth, cut = 0, 0
    for i, ch in enumerate(name):
        if ch == "<" and not name.startswith("operator", cut):
            depth += 1
        elif ch == ">" and depth:
            depth -= 1
        elif depth == 0 and name.startswith("::", i):
            cut = i + 2
    last = name[cut:]
    if last.startswith("operator"):
        return last
    return last.split("<", 1)[0]


def _mentions(text: str, token: str) -> bool:
    flat = _norm(text.replace("\n", " "))
    if token.startswith("operator"):
        return token in flat.replace("operator ", "operator")
    return re.search(r"(?<![\w])" + re.escape(token) + r"(?!\w)", flat) is not None


def _std(s: str | None) -> str:
    return s or "C++98"


def _later(a: str, b: str) -> str:
    return a if up.std_key(a) >= up.std_key(b) else b


_MARK = re.compile(r"(constexpr) since (C\+\+\d\d)|(deprecated) in (C\+\+\d\d)")
_CONSTEXPR = re.compile(r"(?<![\w])constexpr(?!\w)")


def _group_marks(g: list[up.DeclRow]) -> list[tuple[str, str]]:
    """(`constexpr` | `deprecated`, standard) for one overload, earliest
    first. A replacing row often drops the marks of the row it replaces, so
    every row counts; a row with `constexpr` in its text and no mark makes
    the overload constexpr since that row's standard."""
    first: dict[str, str] = {}

    def note(word: str, std: str) -> None:
        if word not in first or up.std_key(std) < up.std_key(first[word]):
            first[word] = std

    for r in g:
        for m in r.marks:
            mm = _MARK.fullmatch(m)
            if mm:
                note(*((mm.group(1), mm.group(2)) if mm.group(1) else (mm.group(3), mm.group(4))))
        if _CONSTEXPR.search(r.text) and "constexpr" not in first:
            note("constexpr", r.since or "C++98")  # no since: constexpr from the start
    return sorted(first.items(), key=lambda kv: kv[0])


def select(rows: list[up.DeclRow], header: str, name: str, header_since: str,
           newest: str) -> tuple[list[Decl], list[str]]:
    """Declarations for (header, name) from one page's rows, and notes."""
    notes: list[str] = []
    mine = [r for r in rows if not r.headers or header in r.headers]
    if not mine:
        mine = rows
    token = _token(name)
    named = [r for r in mine if _mentions(r.text, token)]
    if named:
        mine = named

    # group replacements: a row without a number whose since is the until of
    # the row above replaces it
    groups: list[list[up.DeclRow]] = []
    for r in mine:
        if groups and not r.num and r.since and groups[-1][-1].until == r.since:
            groups[-1].append(r)
        else:
            groups.append([r])

    out: list[Decl] = []
    for g in groups:
        current = [r for r in g if r.until is None or up.std_key(r.until) > up.std_key(newest)]
        row = current[-1] if current else g[-1]
        # the overload exists since its first form; the text is its newest
        since = _later(_std(g[0].since), header_since)
        if up.std_key(since) > up.std_key(newest):
            continue
        removed = row.until if row.until and up.std_key(row.until) <= up.std_key(newest) else None
        if removed and up.std_key(removed) <= up.std_key(since):
            continue  # gone before the header (or the name) arrived
        attrs = []
        for word, std in _group_marks(g):
            if up.std_key(std) <= up.std_key(newest) and up.std_key(std) > up.std_key(since):
                attrs.append(f"{word} {std}")
        text = format_decl(row.text)
        if text is None:
            notes.append(f"too long, left out: {' '.join(row.text.split())[:60]}…")
            continue
        out.append(Decl(text, since, removed, attrs))
    return out, notes


# --- TOML -------------------------------------------------------------------

def _toml_str(s: str) -> str:
    if "\n" not in s:
        if '"' not in s and "\\" not in s:
            return f'"{s}"'
        if "'" not in s:
            return f"'{s}'"
        return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
    if "'''" not in s and not s.endswith("'"):
        return "'''\n" + s + "'''"
    return '"""\n' + s.replace("\\", "\\\\").replace('"""', '""\\"') + '"""'


def render(header: str, names: dict[str, list[Decl]]) -> str:
    out = [f"# Declarations of <{header}> (PLAN §5.9), generated by",
           "# tools/upstream/sync_synopsis.py: edit by hand only to fix, and",
           "# check the next run's diff. Source: cppreference.com, re-formatted;",
           "# see data/LICENSE.", ""]
    for name in sorted(names):
        decls = names[name]
        if not decls:
            continue
        out += ["[[name]]", f"name = {_toml_str(name)}", ""]
        for d in decls:
            out.append("[[name.decl]]")
            out.append(f"text  = {_toml_str(d.text)}")
            out.append(f'since = "{d.since}"')
            if d.removed:
                out.append(f'removed = "{d.removed}"')
            if d.attrs:
                out.append("attrs = [" + ", ".join(f'"{a}"' for a in d.attrs) + "]")
            out.append("")
    while out and out[-1] == "":
        out.pop()
    return "\n".join(out) + "\n"


def read_existing(header: str) -> dict[str, list[Decl]]:
    path = SYNOPSIS / f"{header}.toml"
    if not path.exists():
        return {}
    data = up.load_toml(path)
    out: dict[str, list[Decl]] = {}
    for n in data.get("name", []):
        out[n["name"]] = [Decl(d["text"], d.get("since", ""), d.get("removed"), d.get("attrs", []))
                          for d in n.get("decl", [])]
    return out


# --- run --------------------------------------------------------------------

def sync(fetch: up.Fetcher, only: set[str] | None, log=sys.stderr):
    """Returns ({header: {name: decls}}, report lines, complete?)."""
    import sync_index
    rows = up.read_index()
    header_since = sync_index.parse_header_list(fetch.page("header") or "")
    newest = up.latest_std()
    by_header: dict[str, dict[str, list[str]]] = defaultdict(lambda: defaultdict(list))
    name_since: dict[tuple[str, str], str] = {}
    for r in rows:
        if r.since:
            name_since[(r.header, r.name)] = _later(name_since.get((r.header, r.name), r.since),
                                                     r.since)
        if only is None or r.header in only:
            if r.url not in by_header[r.header][r.name]:
                by_header[r.header][r.name].append(r.url)

    result: dict[str, dict[str, list[Decl]]] = {}
    report: list[str] = []
    complete = True
    for header in sorted(by_header):
        names: dict[str, list[Decl]] = {}
        try:
            for name in sorted(by_header[header]):
                decls: list[Decl] = []
                for url in sorted(by_header[header][name]):
                    page = fetch.page(url)
                    if page is None:
                        report.append(f"! {name}\t<{header}>\t{url}: page not found")
                        continue
                    floor = _later(header_since.get(header, "C++98"),
                                   name_since.get((header, name), "C++98"))
                    got, notes = select(up.declarations(page), header, name, floor, newest)
                    for n in notes:
                        report.append(f"! {name}\t<{header}>\t{n}")
                    for d in got:
                        if d.key() not in {x.key() for x in decls}:
                            decls.append(d)
                if len(decls) > MAX_DECLS:
                    report.append(f"! {name}\t<{header}>\t{len(decls)} declarations, kept the first {MAX_DECLS}")
                    decls = decls[:MAX_DECLS]
                names[name] = decls
        except up.BudgetExceeded as e:
            print(f"stopped in <{header}>: {e}; run again to continue", file=log)
            complete = False
            break
        result[header] = names
    return result, report, complete


def diff_lines(header: str, old: dict[str, list[Decl]], new: dict[str, list[Decl]]) -> list[str]:
    out = []
    for name in sorted(set(old) | set(new)):
        a = [d.key() for d in old.get(name, [])]
        b = [d.key() for d in new.get(name, [])]
        if a == b:
            continue
        if not a:
            out.append(f"+ {name}\t<{header}>\t{len(b)} declarations")
        elif not b:
            out.append(f"- {name}\t<{header}>\t{len(a)} declarations")
        else:
            out.append(f"~ {name}\t<{header}>\t{len(a)} -> {len(b)} declarations")
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--budget", type=int, default=up.DEFAULT_BUDGET)
    ap.add_argument("--offline", action="store_true", help="use only the cache")
    ap.add_argument("--header", action="append", help="only these headers")
    ap.add_argument("--check", action="store_true", help="print the diff, write nothing")
    a = ap.parse_args()
    fetch = up.Fetcher(budget=a.budget, offline=a.offline)
    result, report, complete = sync(fetch, set(a.header) if a.header else None)
    changes: list[str] = []
    total = with_decls = 0
    for header, names in result.items():
        old = read_existing(header)
        changes += diff_lines(header, old, {k: v for k, v in names.items() if v})
        total += len(names)
        with_decls += sum(1 for v in names.values() if v)
        if not a.check:
            text = render(header, names)
            path = SYNOPSIS / f"{header}.toml"
            if any(names.values()):
                path.write_text(text, encoding="utf-8", newline="\n")
            elif path.exists():
                path.unlink()
    print(f"{with_decls} of {total} names have declarations"
          f"{'' if complete else ' (incomplete run)'}; {len(changes)} changed")
    for line in changes + report:
        print(line)
    print(f"{fetch.requests} requests", file=sys.stderr)
    return 0 if complete else 3


if __name__ == "__main__":
    sys.exit(main())
