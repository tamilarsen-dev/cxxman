# cxxman — agent rules

cxxman is a fast, curated C++ standard-library reference CLI in C++20:
cards, an interactive finder, recipes, compares, and verified
self-update. The spec is `docs/PLAN.md`; the content rules are in
`docs/STYLE.md`. Read both before your first change. This file wins
over them on conflict. If PLAN and STYLE conflict, ask the owner.

## Workflow

- Work on exactly one milestone from PLAN §12.1 at a time, in order. It
  is done only when its "Done when" criteria pass. Mark it with
  `✅ <date>` in PLAN.
- Start each session with `git status` and PLAN §12.1 to find the first
  unfinished milestone.
- Build: `cmake --preset dev && cmake --build --preset dev`.
  Test: `ctest --preset dev`. Run both before every commit. Configure with
  `-DCXXMAN_CHECK_SNIPPETS=ON` whenever you touch `data/`.
- Make small commits with imperative messages.
- **Never add `Co-Authored-By`, "Generated with", or any Claude/AI
  attribution to commits, tags, or PR text.**
- **Never push.** The owner pushes to GitHub.
- Before any content work (writing or choosing cards, pages, topics,
  recipes, compares), read `docs/LOOKUPS.md` and follow PLAN §12.3: log
  misses come first. Never add or change the owner's log lines; only
  append check results.
- When a decision isn't covered by the plan, make the smallest
  reasonable choice, add a row to PLAN §14, and mention it in the commit.

## Keep the docs true

Docs describe the current state, never the past. In the same commit as
the change, update what it makes wrong:

| When this changes | Update |
|---|---|
| a user-visible option, key, config key, output or exit code | `docs/GUIDE.md`, `--help` if needed, `docs/JSON.md` for `--json` |
| what is shipped or released (cards, recipes, compares, counts, versions) | `README.md` "Status", `CHANGELOG.md` (current `-dev` section) |
| a milestone finishes or the direction changes | PLAN §12.1 (✅), `CONTRIBUTING.md` "Where it is going", README "Status" |
| build, test, layout, release or upstream workflow | `CONTRIBUTING.md`, README "Build from source" |
| a design or plan decision | PLAN (the section + a §14 row) |
| editor integration | `docs/EDITORS.md` |

- Before "Mark Mx done" and before a release, read README, GUIDE,
  CONTRIBUTING and CHANGELOG against the current build and fix what is
  stale; delete files and folders nothing uses.
- Comments say what the code does now: no "until M5", no history.
- At the end of a session, update the local handoff
  (`context/session/handoff.md`, newest entry first; never committed).

## Hard rules

- No runtime parsing of card data; it is compiled in. The only runtime
  file read is the optional config (PLAN §7.5).
- Network only in `update` commands (PLAN §9). No telemetry and no
  background checks.
- No dependencies beyond toml++ (generator) and doctest (tests). The
  runtime uses only the C++ standard library and OS facilities.
- Platform code lives only in `src/term/`, `src/sys/`, `src/net/` and
  `src/update/`, inside `.cpp` files.
- The release asset names and archive layout in PLAN §11.3 are a
  contract with installed v0.3.1 clients. Never change them.
- Python is allowed **only** in `tools/upstream/`, stdlib only, and it is
  never shipped.
- Golden diffs must be intentional. Read every diff before regenerating.
- The terminal must be restored on every exit path of the finder and
  pager.

## Content rules (summary of STYLE.md)

- Every snippet compiles in CI on GCC, Clang and MSVC. Fix failing
  snippets; never weaken warnings. `skip` is only for real toolchain
  gaps, with a reason.
- Write in your own words. Never copy cppreference sentences or store
  their prose anywhere in the repo.
- Every claim comes from a sentence you can point at, on cppreference or
  in the standard draft. What you remember is never a source. When
  cppreference, a test and the standard disagree, the standard decides
  (PLAN §6.7).
- If you cannot verify a fact (a gotcha, complexity, `since`, badge,
  exceptions, `[support]`), it does not go on the card. Contradicted:
  fix or delete it. Only unproven: rescue it, else park it in
  `data/evidence/parked.toml` (PLAN §6.7). For a fact without evidence
  rows yet, write `unverified: <what>` in the commit message.
- `verified` and `accept.py` only for cards whose claims were checked one
  by one with evidence (PLAN §5.10). Never stamp a batch, and never set
  `by = "owner"` unless the owner read that claim and said yes.
- While gotchas are being proven, offer the owner sessions of ten `ub`
  claims, each next to its source (PLAN §6.7 "The owner's part").
- Respect the budgets. Cut content; never raise limits.
- To re-verify a stale item from the "Upstream changes" issue: fetch the
  upstream page → re-check every fact (PLAN §6.7) → fix the TOML → run the
  snippet tests → `python tools/upstream/accept.py <id>` → commit
  "Re-verify <id> against upstream".

## Legacy

Branch `legacy-python` holds the old v0.3.1. Read it only for M1
(`catalog.json` → `names.tsv`) and M7 (installer `.iss`, updater
contract). Never copy its parser or stored cppreference text.
