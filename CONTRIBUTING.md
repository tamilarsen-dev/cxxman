# Contributing to cxxman

This page is for anyone who wants to build cxxman, change its code or
write its content. For using cxxman, read [docs/GUIDE.md](docs/GUIDE.md).

The full specification is [docs/PLAN.md](docs/PLAN.md); this page is the
short version of it, with links to the sections that hold the details.

## Goals and direction

**cxxman is `man` for C++, done better** (PLAN §1):

- like `man`: offline, in the terminal, every standard name resolves;
- better than `man`: two depths from one file (a one-screen card and a
  man-style page), search by task, recipes and compares, and every
  example compiled (and every page program run) in CI on GCC, Clang and
  MSVC.

What it is not: a cppreference mirror (no scraping at runtime, no stored
cppreference prose), and not the standard (wording-level detail stays one
`--web` away). It uses the network only for `update`.

The principles, in order (PLAN §1.2): **correct** (if unsure, leave it
out), **fast** (a card in under 10 ms, no data parsing at runtime),
**short** (budgets enforced by the linter), **calm** (semantic color, no
noise), **useful when wrong** (suggestions; declarations for names
without a card), **complete in breadth** (every name resolves; card depth
grows by tier).

### Where it is going

> cxxman is archived: work stopped on 22 December 2026, and the plan
> below is kept only as a record of where it stood.

Work goes milestone by milestone (PLAN §12.1). Done: the data pipeline,
rendering, search, output modes, the finder, recipes and compares, the
page layer, self-update and releases, upstream tracking, browsing
(card ↔ page in the pager, finder scopes and sorting, the miss log),
the Tier A content (about 150 cards with full pages) and the v1.0.0
release (M0–M10). M11 is under way and paused at 247 cards, until M10.6
is done. Next:

| Milestone | What |
|---|---|
| M10.6 | evidence: a source for every claim on every card, and a test on three standard libraries where one is possible |
| M11 | the principal names of every header (and a lookup score of at least 80 %) |
| M10.5 | topic and language pages (format specifiers, iterator invalidation, lambdas, …); earlier if the lookup log asks for them |
| M12 | everything else |

Versions 0.x were GitHub pre-releases; from 1.0.0 a release is
"Latest", and v0.3.1's updater moves to it (PLAN §14).

The order of content is driven by real lookups: `docs/LOOKUPS.md` logs
what a C++ developer actually looks up, and cards that log asks for come
first (PLAN §12.3).

## Design in brief

- **Content is data, compiled in.** Cards, pages, recipes, compares and
  header files are TOML in `data/`; the name index is
  `data/index/names.tsv`; declarations are `data/synopsis/`. At build time
  `cxxman-gen` lints all of it and emits `data.cpp` with `constexpr`
  tables, a sorted lookup table and a search index. The app never parses
  data at runtime; the only file it reads is the optional config
  (PLAN §5, §7.3).
- **One binary, standard library only.** The runtime uses the C++20
  standard library and OS facilities. Platform code lives only in
  `src/term/`, `src/sys/`, `src/net/` and `src/update/`, inside `.cpp`
  files (PLAN §7.1).
- **Rendering** goes through semantic roles (title, code, badge, …) mapped
  to themes and color depth, a layout engine that measures display width
  and wraps, and a C++ highlighter (PLAN §4, §8).
- **The finder and pager** share a terminal layer with a frame diff, and
  restore the terminal on every exit path (PLAN §4.6, §4.8).
- **Search**: a fuzzy scorer for names and a task search with a
  tokenized index over cards, recipes, compares and index names (PLAN §8).
- **Updating** uses GitHub Releases without the API, verifies SHA-256
  before touching anything, and has fixed asset names that v0.3.1 clients
  depend on (PLAN §9, §11.3).
- **Upstream tracking** is maintainer-side: Python scripts in
  `tools/upstream/` sync the index and declarations from cppreference and
  report pages that changed after a card was verified (PLAN §6).

## Repository layout

| Path | What |
|---|---|
| `src/` | the app: `app/` options and config, `model/` lookup, `search/`, `render/`, `term/`, `tui/` finder and pager, `sys/`, `net/`, `update/` |
| `gen/` | `cxxman-gen`: parser, linter, code emitter |
| `data/` | the content (CC BY 4.0); `data/evidence/` holds the sources and proofs of its claims and is never shipped |
| `tests/` | doctest unit tests, goldens in `tests/golden/`, lint fixtures in `tests/fixtures/` |
| `cmake/` | snippet and program checks |
| `tools/upstream/` | maintainer scripts (Python, standard library only, never shipped) |
| `installer/`, `scripts/` | the Windows setup (Inno Setup) and `install.sh`/`uninstall.sh` |
| `docs/` | PLAN (spec), STYLE (content rules), GUIDE, JSON, EDITORS, LOOKUPS |
| `.github/workflows/` | `ci.yml`, `release.yml`, `upstream.yml` |

## Build and test

Requirements: a C++20 compiler (CI uses GCC 13, Clang 18 with libstdc++
and with libc++, MSVC 2022 and the Apple Clang of macOS 15) and CMake 3.25+. The first configure fetches
toml++ and doctest.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

- Configure with `-DCXXMAN_CHECK_SNIPPETS=ON` whenever you touch `data/`:
  every example is compiled at its standard and every `[program]` is run
  and its output compared. The snippets build with one job per logical
  core; set `CMAKE_BUILD_PARALLEL_LEVEL` to use fewer. A failing build
  names every broken snippet, not only the first. The proofs in
  `data/evidence/` are built and run in the same step, and each
  `rejects` must fail to compile.
- **Goldens** (`tests/golden/*.txt`) are the exact output of commands at
  60/80/100 columns. When output changes on purpose, rewrite them with
  `CXXMAN_UPDATE_GOLDEN=1 ctest --preset dev -R unit` and **read every
  diff** before you commit.
- CI (`ci.yml`) builds on Linux (GCC, Clang with libstdc++, Clang with
  libc++), macOS (Apple Clang) and Windows (MSVC x64, x86) with warnings
  as errors (the `dev` preset), and runs the tests and the snippet checks
  on all but the x86 build. To try libc++ yourself, configure a fresh
  build with `CXXFLAGS=-stdlib=libc++` and Clang; the flag reaches the
  snippet build, where the `libcxx` skip key applies.

## Writing content

Read [docs/STYLE.md](docs/STYLE.md) first: voice, budgets and the rules
for each field and page section. In short:

- Write in your own words; never copy cppreference sentences.
- Every fact needs a sentence that says it, on cppreference or in the
  standard draft; the standard decides when they, or a test, disagree
  (PLAN §6.7). No source: it stays off the card; from M10.6 on, such a
  claim is narrowed, or parked until there is evidence.
- A card's evidence lives at the same path under `data/evidence/`
  (PLAN §5.10). `cxxman-gen` lints it: a row whose text is no longer on
  the card is an error, so a changed claim needs its evidence again.
- Every example must compile on all three compilers; fix it, never weaken
  warnings.
- Budgets are limits: cut text, never raise them.
- Check `docs/LOOKUPS.md` for what readers ask for first.

Check a card's header, `since` and badges against its page's declaration
box (cached pages only; `--online` fetches missing ones):

```sh
python tools/upstream/check_facts.py [<card id> ...]
```

Evidence for a claim (PLAN §5.10, §6.7) is written with
`tools/upstream/evidence.py`:

```sh
python tools/upstream/evidence.py hash std:alg.search/8 "At most last - first"
python tools/upstream/evidence.py show <card id>     # each claim next to its sentences
python tools/upstream/evidence.py check [<card id>]  # stale quotes, missing evidence
python tools/upstream/evidence.py review             # ten ub claims for the owner
python tools/upstream/evidence.py parked
```

`hash` prints the whole sentences around the text and the hash to store
in `quote`; the sentence itself is never stored. A quote counts only when
`evidence.py check` finds it, not when someone says they checked it.

After every claim on a card went through PLAN §6.7, record it:

```sh
python tools/upstream/accept.py <card id>
```

It refuses a card whose evidence is missing for any claim field or has
a stale quote. Otherwise it writes the page's revision to
`data/index/upstream.lock` and sets the card's `verified` date.

## Following upstream

Once a week, on your own machine (cppreference refuses GitHub's runners):

```sh
python tools/upstream/report.py --issue
```

It updates the "Upstream changes" issue with stale cards, card facts that
differ from the page, index changes, declaration changes and
compiler-support proposals. To act on it:

- stale card: re-check every fact against the current page, fix the TOML,
  run the snippet tests, `accept.py <id>`, commit "Re-verify <id> against
  upstream";
- card facts: fix the card's header, `since` or badges (and its
  `[[page.history]]` row for a `constexpr` badge);
- index or declarations: run `sync_index.py --prune` or
  `sync_synopsis.py` and review the `git diff`.

Pages are cached in `.upstream-cache/`, so a weekly run makes only a few
requests. Details and the rules each script follows: PLAN §6 and the
2026-12-05 rows of PLAN §14.

## Releasing

Before the steps below, from M10.6 on: review `data/evidence/parked.toml`
(PLAN §6.7). 1.1.0 waits for M10.6 step 5.

1. Move `CXXMAN_VERSION_SUFFIX` in `CMakeLists.txt` from `-dev` to `""`
   and give the version's `CHANGELOG.md` section its date.
2. Commit "Release X.Y.Z", tag `vX.Y.Z`, push the commit and the tag.
3. `release.yml` builds the five platforms, checks that the binary prints
   exactly the tag's version, and publishes the assets with their
   `.sha256` files (0.x as pre-releases).
4. Start the next version: bump `project(VERSION)`, set the suffix back
   to `-dev`, add a new CHANGELOG section.

Never rename the release assets or change the archive layout
(PLAN §11.3): installed v0.3.1 clients look for them.

## Commits and changes

- Small commits with imperative messages; the build and all tests pass
  before each one.
- A decision the plan does not cover: make the smallest reasonable
  choice and add a row to PLAN §14.
- No new dependencies, no telemetry, no network outside `update`.
