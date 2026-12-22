"""Record that cards were re-verified against cppreference (PLAN §6.2).

Run it only after every claim on the card went through PLAN §6.7. It
refuses a card whose evidence (data/evidence/, PLAN §5.10) is missing for
any claim field, or has a quote no longer in its source. Otherwise, for
each card id it fetches the page's current revision, writes the card's
row in data/index/upstream.lock (url, revision, today, who) and sets the
card's `verified` to today.

    python tools/upstream/accept.py <id> [<id> ...] [--by agent|owner]
"""

from __future__ import annotations

import argparse
import datetime
import re
import sys

import evidence
import upstream as up
from check_drift import cards


def set_verified(path, day: str) -> None:
    text = path.read_text(encoding="utf-8")
    line = f"verified   = {day}"  # a TOML date, no quotes
    if re.search(r"(?m)^verified\s*=", text):
        text = re.sub(r'(?m)^verified\s*=.*$', line, text, count=1)
    else:
        # right after `url`, where the field table (PLAN §5.1) puts it
        text, n = re.subn(r"(?m)^(url\s*=.*)$", lambda m: m.group(1) + "\n" + line, text, count=1)
        if n != 1:
            raise SystemExit(f"{path}: no url line to put verified after")
    path.write_text(text, encoding="utf-8", newline="\n")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("ids", nargs="+")
    ap.add_argument("--by", default="agent", choices=["agent", "owner"])
    a = ap.parse_args()
    by_id = {c.id: c for c in cards()}
    unknown = [i for i in a.ids if i not in by_id]
    if unknown:
        raise SystemExit("not a card id: " + ", ".join(unknown))
    # One fetcher that revalidates every page: the quotes are checked against
    # the pages of now, the same ones whose revision is locked below.
    fetch = up.Fetcher(fresh_hours=0)
    sources = evidence.Sources(fetch)
    refused = []
    for t in evidence.by_id(a.ids):
        if not t.evidence:
            refused.append(f"{t.id}: no evidence file {t.evidence_path.relative_to(up.ROOT).as_posix()}")
            continue
        refused += [f"{t.id}: missing evidence for {m}" for m in evidence.missing(t)]
        refused += [f"{t.id}: stale {s}" for s in evidence.stale(t, sources)]
    if refused:
        print("\n".join(refused), file=sys.stderr)
        raise SystemExit(f"refused: {len(refused)} problem(s); nothing was accepted")
    today = datetime.date.today().isoformat()
    lock = {r.url: r for r in up.read_lock()}
    for i in a.ids:
        card = by_id[i]
        page = fetch.page(card.url)
        if page is None:
            raise SystemExit(f"{i}: {card.url} not found upstream")
        rev = up.rev_or_hash(page)
        lock[card.url] = up.LockRow(card.url, rev, today, a.by)
        set_verified(up.ROOT / card.path, today)
        print(f"accepted {i}\t{card.url}\t{rev}")
    up.write_lock(list(lock.values()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
