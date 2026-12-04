"""List cards whose cppreference page changed after they were verified
(PLAN §6.2, §6.3).

For every card it compares the page's current revision (or content hash)
with the card's row in data/index/upstream.lock:

- `stale`     the page changed after the card was accepted: re-verify it
              (CLAUDE.md "To re-verify a stale item") and run accept.py;
- `unlocked`  the card was never accepted, so nothing says what it was
              checked against;
- `gone`      the page no longer exists upstream.

Compares and recipes have no URL of their own (their subjects and `uses`
are cards or index names), so only cards are checked. Read-only.

    python tools/upstream/check_drift.py [--budget N] [--offline]

Exit code: 0, also when items are stale (report.py turns them into the
issue); 3 when the run stopped at the request budget.
"""

from __future__ import annotations

import argparse
import sys
from dataclasses import dataclass

import upstream as up


@dataclass
class Card:
    id: str
    url: str
    verified: str
    path: str


def cards() -> list[Card]:
    out = []
    for p in up.toml_files("entries"):
        d = up.load_toml(p)
        out.append(Card(d["id"], d["url"], str(d.get("verified", "")), p.relative_to(up.ROOT).as_posix()))
    return sorted(out, key=lambda c: c.id)


def check(fetch: up.Fetcher) -> tuple[list[str], bool]:
    lock = {r.url: r for r in up.read_lock()}
    lines: list[str] = []
    complete = True
    for c in cards():
        row = lock.get(c.url)
        try:
            page = fetch.page(c.url)
        except up.BudgetExceeded as e:
            lines.append(f"! stopped at {c.id}: {e}")
            complete = False
            break
        if page is None:
            lines.append(f"gone\t{c.id}\t{c.url}\t(page not found upstream)")
            continue
        now = up.rev_or_hash(page)
        if row is None:
            lines.append(f"unlocked\t{c.id}\t{c.url}\tnow {now}; never accepted")
        elif row.rev_or_hash != now:
            lines.append(f"stale\t{c.id}\t{c.url}\tlocked {row.rev_or_hash} ({row.checked}), now {now}")
    return lines, complete


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--budget", type=int, default=up.DEFAULT_BUDGET)
    ap.add_argument("--offline", action="store_true", help="use only the cache")
    a = ap.parse_args()
    # every page is revalidated (a 304 costs little): drift is about now
    fetch = up.Fetcher(budget=a.budget, offline=a.offline, fresh_hours=0)
    lines, complete = check(fetch)
    for line in lines:
        print(line)
    if not lines:
        print("no drift: every card matches its locked revision")
    print(f"{fetch.requests} requests", file=sys.stderr)
    return 0 if complete else 3


if __name__ == "__main__":
    sys.exit(main())
