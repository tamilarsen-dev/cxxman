"""Propose `[support]` for cards from cppreference's compiler-support data
(PLAN §5.1, §6.2).

For each card of an entity that arrived in C++17 or later, it reads the
library table of cpp/compiler_support/<since> and takes the row whose
feature link is the card's page: the first fully supporting version of
GCC libstdc++, Clang libc++, MSVC STL and Apple Clang, and the row's
feature-test macro (else the macro the feature-test table gives for that
page and standard).

Prints the proposal. With `--apply` it writes only values a card does not
have yet; a value that differs from the card's is reported, never applied.

    python tools/upstream/sync_support.py [--apply] [--budget N] [--offline]
"""

from __future__ import annotations

import argparse
import re
import sys

import upstream as up
from check_drift import cards

COLUMNS = {"GCC libstdc++": "gcc", "Clang libc++": "clang", "MSVC STL": "msvc", "Apple Clang": "apple_clang"}
KEYS = ["gcc", "clang", "msvc", "apple_clang", "ftm", "ftm_value"]
FTM_RE = re.compile(r"(__cpp_lib_\w+)\s*=\s*(\d{6}L)")


def _version(cell: up.Node) -> str | None:
    """First fully supporting version in a support cell, or None."""
    lines: list[list[str]] = [[]]
    for c in cell.children:
        if isinstance(c, up.Node) and c.tag == "br":
            lines.append([])
        else:
            lines[-1].append(c if isinstance(c, str) else c.text())
    for parts in lines:
        text = " ".join("".join(parts).split())
        if "partial" in text.lower():
            continue
        m = re.match(r"(\d+(?:\.\d+)*)", text)
        if m:
            return m.group(1)
    return None


def parse_support_page(page_html: str) -> dict[str, dict[str, str]]:
    """{feature page path: support values} from a library features table."""
    out: dict[str, dict[str, str]] = {}
    root = up.content(page_html)
    in_library = False
    for node in root.iter():
        if node.tag in ("h2", "h3", "h4"):
            in_library = "library feature" in node.text().lower()
            continue
        if node.tag != "table" or not in_library:
            continue
        table = node
        rows = table.kids("tbody")[0].kids("tr") if table.kids("tbody") else table.kids("tr")
        if not rows:
            continue
        head = [" ".join(c.text().split()).rstrip("*") for c in rows[0].kids()]
        if not any(h in COLUMNS for h in head):
            continue
        cols = {i: COLUMNS[h] for i, h in enumerate(head) if h in COLUMNS}
        for row in rows[1:]:
            tds = row.kids("td")
            if len(tds) <= max(cols):
                continue
            link = tds[0].find("a")
            path = up.path_of_href(link.attrs.get("href", "")) if link else None
            if not path or path in out:
                continue
            values: dict[str, str] = {}
            for i, key in cols.items():
                v = _version(tds[i])
                if v:
                    values[key] = v
            for span in tds[0].iter("span"):
                m = FTM_RE.search(span.attrs.get("title", "").replace("\n", " "))
                if m:
                    values["ftm"], values["ftm_value"] = m.group(1), m.group(2)
                    break
            out[path] = values
    return out


def parse_ftm_table(page_html: str) -> dict[tuple[str, str], tuple[str, str]]:
    """{(page path, std): (macro, value)} from cpp/feature_test."""
    out: dict[tuple[str, str], tuple[str, str]] = {}
    root = up.content(page_html)
    macro = ""
    for row in root.iter("tr"):
        tds = row.kids("td")
        if not tds:
            continue
        code = tds[0].find("code")
        if code is not None and code.text().startswith("__cpp_lib_"):
            macro = code.text().strip()
            tds = tds[1:]
        if not macro or len(tds) < 3:
            continue
        value = " ".join(tds[1].text().split())
        std = up.std_of(tds[2].text())
        if not re.fullmatch(r"\d{6}L", value) or not std:
            continue
        for a in tds[0].iter("a"):
            path = up.path_of_href(a.attrs.get("href", ""))
            if path and (path, std) not in out:
                out[(path, std)] = (macro, value)
    return out


def propose(fetch: up.Fetcher) -> list[tuple[object, dict[str, str], dict[str, str]]]:
    """[(card, proposed, current)] for cards since C++17."""
    pages: dict[str, dict[str, dict[str, str]]] = {}
    ftm = parse_ftm_table(fetch.page("feature_test") or "")
    out = []
    for c in cards():
        d = up.load_toml(up.ROOT / c.path)
        since = d.get("since", "")
        if not since or up.std_key(since) < up.std_key("C++17"):
            continue
        n = since[3:]
        if n not in pages:
            pages[n] = parse_support_page(fetch.page(f"compiler_support/{n}") or "")
        proposed = dict(pages[n].get(c.url, {}))
        if "ftm" not in proposed and (c.url, since) in ftm:
            proposed["ftm"], proposed["ftm_value"] = ftm[(c.url, since)]
        current = {k: str(v) for k, v in d.get("support", {}).items()}
        out.append((c, proposed, current))
    return out


def apply(path, missing: dict[str, str]) -> None:
    text = path.read_text(encoding="utf-8")
    lines = [f'{k:<11} = "{v}"' for k, v in missing.items()]
    if re.search(r"(?m)^\[support\]\s*$", text):
        text = re.sub(r"(?m)^\[support\]\s*$", lambda m: "[support]\n" + "\n".join(lines), text, count=1)
    else:
        m = re.search(r"(?m)^\[", text)  # the first table: top-level keys end here
        block = "[support]\n" + "\n".join(lines) + "\n\n"
        text = text[: m.start()] + block + text[m.start():] if m else text.rstrip("\n") + "\n\n" + block
    path.write_text(text, encoding="utf-8", newline="\n")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--apply", action="store_true", help="write values cards do not have yet")
    ap.add_argument("--budget", type=int, default=up.DEFAULT_BUDGET)
    ap.add_argument("--offline", action="store_true", help="use only the cache")
    a = ap.parse_args()
    fetch = up.Fetcher(budget=a.budget, offline=a.offline)
    for card, proposed, current in propose(fetch):
        if not proposed:
            print(f"? {card.id}\tno row for {card.url} in the compiler-support data")
            continue
        missing = {k: proposed[k] for k in KEYS if k in proposed and k not in current}
        differs = {k: (current[k], proposed[k]) for k in KEYS
                   if k in proposed and k in current and current[k] != proposed[k]}
        shown = " ".join(f"{k}={proposed[k]}" for k in KEYS if k in proposed)
        print(f"{card.id}\t{shown}")
        for k, (old, new) in differs.items():
            print(f"~ {card.id}\t{k}: card {old}, upstream {new} (not applied)")
        if missing:
            print(f"+ {card.id}\t" + " ".join(f"{k}={v}" for k, v in missing.items())
                  + ("" if a.apply else " (use --apply)"))
            if a.apply:
                apply(up.ROOT / card.path, missing)
    print(f"{fetch.requests} requests", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
