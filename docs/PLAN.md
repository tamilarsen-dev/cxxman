# cxxman v1 — product and implementation plan

Status: approved direction, 2026-11-26 (rev 2). This replaces the Python
scraper (v0.3.x), which is kept on branch `legacy-python` (`027a863`).

## Contents

1. Product
2. Feature map
3. CLI reference
4. UI/UX design
5. Content model
6. Following C++ and cppreference
7. Architecture
8. Algorithms
9. Updating the app
10. Testing
11. CI, release, installers
12. Milestones and coverage tiers
13. Later
14. Decisions log

---

## 1. Product

**cxxman: `man` for C++, done better.** Like `man`, it is offline, in
the terminal and part of the development workflow, and every standard
name resolves (header, declarations, standard). Unlike `man`, it has two
depths from one source: a **card** by default (one screen, examples
first, the pitfalls that actually bite) and a **page** one flag away
(`--page`: SYNOPSIS, DESCRIPTION, PARAMETERS, RETURN VALUE, EXCEPTIONS,
PRECONDITIONS, COMPLEXITY, NOTES, a program compiled *and run* in CI,
HISTORY, SEE ALSO), plus any single section on its own (`-S returns`).
It finds things by intent, which `apropos` cannot, and every example is
compiled on three compilers, which no man page is. cppreference stays
one `--web` away for the full standardese.

Until 2026-12-04 this section said "`tldr`, not `man`"; §14 (rows dated
2026-12-04) records the change. Nothing built in M1–M6 changes meaning:
the card is still the default.

```
$ cxxman sort        # the card for std::sort, under 10 ms
$ cxxman sort --page # the man-style page (§4.11)
$ cxxman sort -S returns,throws
$ cxxman malloc      # no card yet: header, declarations, standard, offline
$ cxxman             # interactive fuzzy finder with live preview
$ cxxman -s "remove duplicates"
$ cxxman -r split string
$ cxxman -c map unordered_map
```

### 1.1 What it is not

- Not a cppreference mirror. No scraping at runtime, no stored
  cppreference prose. cppreference is a source we verify against and
  link to (§6).
- Not the standard. A card covers the 90% case and a page the 99% case,
  both in our own words; wording-level detail (every constraint, every
  LWG issue) stays one `--web` away.
- No network use except the explicit `update` commands (§9).

### 1.2 Principles (in priority order)

1. **Correct.** Every code snippet compiles in CI on GCC, Clang and
   MSVC at the standard it claims. Every claim has a source, and a test
   on three standard libraries where one is possible; where cppreference,
   a test and the standard disagree, the standard decides (§5.10, §6.7).
   Claims are re-checked when upstream changes. No source, no claim.
2. **Fast.** A card appears in under 10 ms. No data parsing at runtime.
   The only file read is the optional config.
3. **Short.** A card fits one screen (about 24 lines at 80 columns); a
   page about three (≤ 70 lines at 80 columns, not counting SYNOPSIS
   lines past 12). Budgets are enforced by the linter.
4. **Beautiful and calm.** Consistent layouts, semantic color, graceful
   degradation from truecolor to no color, and nothing that blinks or
   nags (§4).
5. **Useful when wrong.** "Did you mean" on typos; header, declarations,
   standard and link for known names without a card.
6. **Complete in breadth.** Every standard header and every name in it
   resolves from day one (§5.6); card depth grows by tier (§12.2).

---

## 2. Feature map

| Feature | Command | Why a dev wants it |
|---|---|---|
| Card | `cxxman <name>` | Header, call shapes, examples, gotchas in one screen |
| Interactive finder | `cxxman` (tty, no args) | Browse/fuzzy-find with live preview, no exact name needed |
| Task search | `cxxman -s <words>` | "remove duplicates" → `unique`; find by intent |
| Recipes | `cxxman -r <words>` | Common tasks across entities: split, trim, read file, join |
| Compare | `cxxman -c <a> <b>` / `-c <topic>` | "Which one do I use?": map vs unordered_map, unique_ptr vs shared_ptr |
| Header index | `cxxman -H <header>` | What's in `<algorithm>`, grouped |
| What's new | `cxxman --new 23` | Everything added in C++23, by header |
| Can I use it? | shown on the card; `--support` | Minimum GCC/Clang/MSVC version and the feature-test macro |
| Std filter | `--std 17` / config | Marks or hides anything newer than your project's standard |
| Examples only | `-e` | All examples, untruncated |
| Signatures only | `--sig` | Quick shape check |
| One-liner | `-b` | `std::sort <algorithm> — Sort a range…` |
| Include line | `--include` | Prints `#include <algorithm>`, handy for editor snippets |
| Copy | `--copy [N]` | Example N (default 1) to the clipboard |
| Open docs | `--web` / `--url` | Full reference in the browser |
| JSON | `--json` | Editor/LSP integrations |
| Coverage | `--coverage` | What's carded vs indexed per header |
| Update | `cxxman update` | Verified self-update from GitHub Releases |
| Changelog | `--changelog` | What changed in this version (cards added/updated) |
| Config | `--config`, `--config init` | Theme, default std, width, hyperlinks… |
| Completions | `--completions <shell>` | bash, zsh, fish, PowerShell, with live name completion |
| Page | `cxxman <name> --page` (or `view = page`) | The `man` view: every section, still compact (§4.11) |
| One section | `-S returns,throws` | One question answered without scrolling: what it returns, what it throws |
| man habits | `-k`, `-f`, `-w` | `apropos` / `whatis` / `man -w` muscle memory works |
| Editor `K` | `keywordprg=cxxman` | Vim/Neovim `K` on a symbol opens its card (`docs/EDITORS.md`) |

---

## 3. CLI reference

### 3.1 Synopsis

```
cxxman [options] <name>                 card
cxxman [options]                        interactive finder (stdout is a tty) / usage (otherwise)
cxxman -s, --search <words...>          task search over cards, recipes, compares, index
cxxman -r, --recipe <words...>          recipe by id or best search match
cxxman -c, --compare <a> <b> [<c>]      comparison by subjects, or -c <topic-id>
cxxman -H, --header <header> [--sort O] header index
cxxman --new <std>                      what's new in a standard (11..26)
cxxman --list [--kind K] [--header H] [--since S] [--sort O]
                                        O: name, -name, since (oldest first), -since
cxxman --coverage [--missing <header>]
cxxman update [--check] [--pre] [--quiet]
cxxman check-updates | self-update      v0.3 aliases of `update --check` / `update`
cxxman --changelog | --version | --help
cxxman --config [init|path]
cxxman --completions bash|zsh|fish|powershell
cxxman [options] <name> --page          man-style page (§4.11)
cxxman [options] <name> -S <sections>   only these page sections (§3.6)
cxxman -k <words> | -f <name> | -w <name>   man aliases of -s, -b, --url (§3.6)
```

### 3.2 Card modifiers

`-e/--examples`, `--sig`, `-b/--brief`, `--include`, `--support`,
`--copy [N]`, `--web`, `--url`, `--json`, `--page`, `-S/--section
<list>`, `--card`, `-f` (= `-b`), `-w` (= `--url`). See §3.6.

### 3.3 Global options

| Option | Default | Notes |
|---|---|---|
| `--color auto\|always\|never` | auto | Honors `NO_COLOR`, `CLICOLOR_FORCE` |
| `--theme dark\|light\|mono` | dark | §4.2 |
| `--std 11..26` | none | Marks newer items; with `--strict`, hides them |
| `--width N` | terminal width, max 100, min 60 | |
| `--ascii` | auto | No Unicode box/symbols |
| `--no-hyperlinks` | links on where supported | OSC 8 (§4.7) |
| `--pager auto\|always\|never` | auto | Built-in pager for long output (§4.8) |
| `--view card\|page` | card | What `cxxman <name>` shows; config key `view` (§3.6) |

Precedence: CLI flag > `CXXMAN_OPTS` env (same syntax as flags) >
config file > built-in default. `CXXMAN_STD` is a shortcut for `--std`.

### 3.4 Name resolution

1. Normalize: strip a leading `std::`, trim, accept `.` as `::`
   (`vector.push_back`).
2. Exact match on card `id`, then on aliases (case-sensitive, then
   case-insensitive).
3. A bare member name shared by several classes (`size`, `find`)
   lists the candidates and exits 2. A free-function card with that name
   wins, with an "also:" line listing the member candidates.
4. A known index name without a card prints its header, `since` (if
   known), its declarations from the synopsis data (§5.9) when there are
   any, and the cppreference URL, and exits 0. `--web` works, and
   `--page` shows the title, SYNOPSIS and the "No page yet" line (§4.11).
5. Otherwise print up to 5 fuzzy suggestions and exit 1.

Recipes and compares are never resolved by bare name; they need `-r` or
`-c`. This keeps `cxxman <name>` predictable.

### 3.5 Exit codes

0 ok · 1 not found / no results · 2 ambiguous or usage · 3 internal ·
4 update failed. A broken pipe exits 0 silently.

### 3.6 Pages, sections and man aliases

- `--page` renders the page (§4.11) of a card or an index name. It is one
  more output choice of §3.2, so it is a usage error with `-e`, `--sig`,
  `-b`, `--include`, `--url` and `--copy`. It works with `--std` /
  `--strict`; `--support` is accepted and changes nothing (a page always
  has SUPPORT when there is data); `--json` ignores it (JSON always
  carries the page fields).
- `-S, --section <list>`: comma-separated page sections, printed in page
  order. With one section, the title block is one line (`std::sort —
  returns`) followed by the body. Names: `synopsis description params
  returns throws requires invalidates complexity examples program gotchas
  notes support history see`. An unknown name is a usage error with a
  did-you-mean (exit 2); a section the item does not have prints
  `cxxman: std::sort has no <section> yet` to stderr (exit 1). Recipes
  and compares have no sections (usage error).
- `view = card|page` (config, `CXXMAN_OPTS`, `--view`) picks what
  `cxxman <name>` shows; `--card` forces the card for one call.
- man aliases, for muscle memory: `-k` = `-s` (apropos); `-f` = `-b`
  (whatis; for an index-only name: `name <header>` and its first
  declaration); `-w` = `--url`. No numeric sections: `cxxman 3 sort` is a
  usage error that suggests `cxxman sort` (C++ names need no man
  sections; `--kind` filters lists).
- Finder: Ctrl-G switches the preview between card and page (like Ctrl-E
  for examples); Enter and Ctrl-O use what the preview shows.

---

## 4. UI/UX design

### 4.1 Design language

- **One idea per line.** No paragraphs on cards. Prose lines are
  ≤ 72 characters by schema, so wrapping is rare.
- **Hierarchy by weight and color, not by boxes.** Cards use
  whitespace and alignment. Boxes appear only in the interactive finder
  and in compare tables, where they carry structure.
- **Semantic color.** Color encodes meaning (header, signature, UB) the
  same way everywhere. Nothing depends on color alone: gotchas also have
  a symbol, and `mono` stays fully readable.
- **Stable layout.** Same section order on every card; empty sections
  disappear without leaving gaps.
- **Quiet by default.** No banners, tips, update nags, or spinners
  (except a one-line progress indicator during `update`).

### 4.2 Color roles and themes

The renderer uses named roles, and themes map roles to colors:

| Role | Used for | dark (truecolor) | light | 16-color fallback |
|---|---|---|---|---|
| `title` | entity name | bold default fg | bold default fg | bold |
| `heading` | page section names (§4.11) | bold default fg | bold default fg | bold (plain caps in `mono`/ASCII) |
| `header` | `<algorithm>` | `#56b6c2` | `#0e7490` | cyan |
| `badge` | `C++20`, `constexpr C++20` | `#7f848e` | `#6b7280` | bright black |
| `sig` | signature text | `#98c379` | `#15803d` | green |
| `note` | signature notes, comments | `#7f848e` italic | `#6b7280` italic | bright black |
| `kw` / `str` / `num` / `type` | highlighting | `#c678dd` / `#98c379` / `#d19a66` / `#56b6c2` | darker variants | magenta / green / yellow / cyan |
| `ub` | `✗` gotchas | `#e06c75` | `#b91c1c` | red |
| `warn` | `!` gotchas | `#e5c07b` | `#a16207` | yellow |
| `perf` | `~` gotchas | `#61afef` | `#1d4ed8` | blue |
| `link` | names with a card | bold + underline (hyperlink) | same | bold |
| `newer` | items newer than `--std` | badge colour + `⚑` | same | bright black + `!` |
| `accent` | finder selection, prompt | `#61afef` bg / fg | `#dbeafe` bg | reverse video |

- Color depth is detected from `COLORTERM` (`truecolor`/`24bit`), then
  `TERM` (`*256color*`) or `WT_SESSION`/`TERM_PROGRAM` (truecolor), and
  falls back to 16 colors. Truecolor values map to the nearest 256-color
  index automatically.
- `mono` theme: bold/dim/underline only.
- Themes are compiled in. Custom themes are a later feature (§13).

### 4.3 Function / algorithm / member card

```
std::sort  <algorithm>                    C++98 · constexpr C++20 · parallel C++17
Sort a range in ascending order. Not stable.

  sort(first, last)
  sort(first, last, comp)                 comp(a, b) -> bool: true if a goes before b
  ranges::sort(r, comp = {}, proj = {})   C++20 · returns iterator to end of r

  std::sort(v.begin(), v.end());                     // ascending
  std::sort(v.begin(), v.end(), std::greater<>{});   // descending
  std::ranges::sort(people, {}, &Person::age);       // by member  C++20

  ! needs random-access iterators: for std::list use l.sort()
  ✗ comp must be a strict weak ordering: use <, never <=
  ! equal elements may change order: use stable_sort to keep it

O(n log n) comparisons
see: stable_sort partial_sort nth_element is_sorted          cxxman sort --web
```

Rules:
- **Title line:** name (`title`), header (`header`), and badges
  right-aligned (`badge`). If they don't fit, the badges wrap to line 2,
  right-aligned.
- **Signatures:** `sig`; notes in `note`, aligned in a second column if
  every note fits; otherwise each note goes on its own indented line.
- **Examples:** highlighted; `// comment` aligned per card; an example
  `std` badge follows its comment.
- **Gotchas:** `✗` ub, `!` warn, `~` perf (ASCII: `x`, `!`, `~`).
- **Support line** (when present and `--std` is C++20+ or `--support`
  is given): `gcc 13 · clang 17 · msvc 19.29 · __cpp_lib_format` in
  `badge`.
- **Footer:** `see:` names with cards are `link`. The `--web` hint is
  right-aligned.
- **`--std 17`:** signatures, examples, members and badges newer than
  C++17 get `⚑ C++20` in `newer`. With `--strict`, they are hidden and
  a dim line reads `3 items need C++20+ (hidden by --std 17 --strict)`.

### 4.4 Class card

```
std::vector<T>  <vector>                                          C++98
Dynamic array with contiguous storage. The default container.

  vector<T>
  pmr::vector<T>              C++17 · uses a polymorphic allocator

  Access       at  operator[]  front  back  data
  Capacity     empty  size  reserve  capacity  shrink_to_fit
  Modifiers    push_back  emplace_back  pop_back  insert  emplace
               erase  clear  resize  swap
  Non-members  std::erase  std::erase_if                        C++20

  std::vector<int> v{1, 2, 3};          // init list
  v.push_back(4);                       // append
  v.emplace_back(5);
  v.reserve(1000);                      // avoid reallocations
  for (int x : v) { /* ... */ }         // iterate

  ! growth may reallocate: all iterators, pointers and references die
  ✗ v[i] is unchecked; v.at(i) throws std::out_of_range
  ! vector<bool> is packed bits, not a container of bool
  ~ reserve(n) changes capacity only; resize(n) creates n elements

see: array deque span list              cxxman vector::<member> · --web
```

Members with their own card render as `link`.

### 4.5 Other layouts

**Header index** (`-H algorithm`):
```
<algorithm>  Generic algorithms over ranges: search, sort, modify, partition.

  Search     find  find_if  count  count_if  search  binary_search
             lower_bound  upper_bound  any_of  all_of  none_of
  Sort       sort  stable_sort  partial_sort  nth_element  is_sorted
  Modify     copy  copy_if  transform  fill  replace  remove  remove_if
             unique  reverse  rotate  shuffle
  Min / max  min  max  minmax  min_element  max_element  clamp
  Other      adjacent_find  ...  (index names not in any group)

38 of 105 names have cards                          cxxman -H algorithm --web
```

**Search** (`-s remove duplicates`): one result per line, with a kind
marker. The summary is truncated with `…`. At most 10 results.
```
  unique                  <algorithm>  Remove consecutive duplicates. Does not shrink…
  vector::erase           <vector>     Remove elements at a position or in a range.
# split-string            recipe       Break "a,b,c" into parts. Pick by standard…
≠ set-vs-unordered_set    compare      set vs unordered_set
```

**Recipe** (`-r split string`):
```
Split a string by a delimiter                                       recipe
Break "a,b,c" into parts. Pick by standard and ownership needs.

  Owning parts, any standard                                         C++98
    std::istringstream in(s);
    std::vector<std::string> parts;
    for (std::string part; std::getline(in, part, ','); )
        parts.push_back(part);

  Non-owning views, no allocation                                    C++20
    for (auto part : std::views::split(sv, ',')) { ... }

  ! getline drops a trailing empty field: "a,b," gives 2 parts, not 3
  ! views::split on a string literal also splits off its '\0': use string_view
  ✗ views keep pointing into the source: don't let the string die first

uses: getline istringstream views::split string_view
```

**Compare** (`-c map unordered_map`): a box table that fits the width.
Columns wrap inside their cells. Below 70 columns it degrades to a
stacked list (`Order: map — sorted by key; unordered_map — unspecified`).
```
map vs unordered_map
┌────────────────────┬───────────────────────────┬─────────────────────────────┐
│                    │ map                       │ unordered_map               │
├────────────────────┼───────────────────────────┼─────────────────────────────┤
│ Order              │ sorted by key             │ unspecified                 │
│ Lookup / insert    │ O(log n)                  │ O(1) average, O(n) worst    │
│ Key requires       │ operator< (or comparator) │ std::hash<Key> and ==       │
│ Insert invalidates │ nothing                   │ iterators on rehash         │
│                    │                           │ (references survive)        │
│ Range queries      │ lower_bound, upper_bound… │ none                        │
└────────────────────┴───────────────────────────┴─────────────────────────────┘
→ Default to unordered_map for key lookups in hot paths.
→ Use map for ordered iteration, range queries, or keys without a hash.
```

**What's new** (`--new 23`): grouped by header. Cards are `link`;
index-only names are plain. A count line comes first: `C++23: 41 names
across 17 headers (12 with cards)`.

**Not found:**
```
cxxman: no entry for 'emplce_back'
  did you mean  vector::emplace_back  deque::emplace_back  list::emplace_back
```

**Errors** always start with `cxxman: `, use one line, and end with a
hint when one exists: `cxxman: unknown option '--sgi' (did you mean --sig?)`.

### 4.6 Interactive finder

Started by `cxxman` with no arguments when stdin and stdout are ttys.
It uses the alternate screen buffer and restores the terminal on every
exit path (including Ctrl-C and crashes, via a RAII guard plus signal and
console handlers).

```
 cxxman ❯ sort▏                                                     6 / 2,611
 [All]  Names  Headers  Recipes  Compares                    sort: relevance
╭─────────────────────────────┬──────────────────────────────────────────────╮
│▌sort           <algorithm>  │ std::sort  <algorithm>        C++98 · cexpr20 │
│ stable_sort    <algorithm>  │ Sort a range in ascending order. Not stable.  │
│ partial_sort   <algorithm>  │                                               │
│ ranges::sort   <algorithm>  │   sort(first, last)                           │
│ is_sorted      <algorithm>  │   sort(first, last, comp)                     │
│#sort-by-key    recipe       │   ...                                         │
╰─────────────────────────────┴──────────────────────────────────────────────╯
 ↑↓ move  ⏎ open  ^T scope  ^R sort  ^G page  esc quit  ^E examples  ^Y copy
```

- Input is matched with the fuzzy scorer over card ids, aliases, index
  names, recipes and compares. If the query has a space, task search is
  used instead. Prefixes: `<` browses headers (`<alg`), `#` shows recipes
  only, `=` shows compares only.
- A scope bar under the prompt: `All  Names  Headers  Recipes  Compares`,
  the current one in brackets (and color). Ctrl-T moves to the next
  scope; a prefix in the query picks the scope, and Ctrl-T drops it. In
  Headers, Enter lists the header's names (a card stands for its
  aliases there); Backspace on an empty query goes back to the headers
  with the query as it was. Ctrl-O on a header still prints its index.
- Ctrl-R cycles the order: relevance, A–Z, Z–A, newest first (by
  `since`; unknown last). Without a choice it is relevance with a query
  and A–Z without one; cycling back to that order drops the choice. The
  order is shown at the right of the scope bar.
- Every keystroke re-renders within one frame (≤ 16 ms for ≈ 3k
  items). Only changed lines are redrawn (diff against the previous
  frame buffer), so there is no flicker.
- Layout: side-by-side preview at width ≥ 100; preview below the list at
  60–99; no preview under 60 (Tab toggles it).
- Enter opens the full card in the built-in pager (§4.8); `q` returns
  to the finder with the query kept. `Ctrl-O` prints the card to normal
  stdout and exits (for copying from the scrollback).
- Keys: ↑/↓ or Ctrl-P/N move · PgUp/PgDn · Home/End · Ctrl-U clears ·
  Ctrl-T scope · Ctrl-R order · Ctrl-E examples view · Ctrl-G page view ·
  Ctrl-Y copies example 1 · Ctrl-W opens the web page · Ctrl-S cycles
  `--std` (none/11/14/17/20/23/26) · Esc or Ctrl-C quits.
- Resize events are handled (`SIGWINCH`; `WINDOW_BUFFER_SIZE_EVENT` on
  Windows).
- Windows input uses `ReadConsoleInputW` (handles arrows and UTF-16
  surrogates); POSIX uses `termios` raw mode and an escape-sequence
  decoder with a 25 ms timeout for a lone Esc.
- Mouse support is not in v1 (§13).
- Config `interactive = false` makes bare `cxxman` print usage instead.

### 4.7 Hyperlinks

The renderer emits OSC 8 hyperlinks (`ESC]8;;URL ESC\text ESC]8;; ESC\`)
for `--web` hints, header names (→ the cppreference header page), and
names with cards (→ their cppreference page). This happens only when
stdout is a tty, color is on, and the terminal is known to support it:
`WT_SESSION`, `TERM_PROGRAM` in {iTerm.app, WezTerm, vscode, ghostty},
`VTE_VERSION ≥ 5000`, or `TERM=xterm-kitty`. Config `hyperlinks =
always|never` overrides.

### 4.8 Built-in pager

`-e`, `--new`, `--list`, `-H` for large headers, and finder "open"
can exceed one screen. When stdout is a tty and the output is taller
than the terminal, a minimal built-in pager is used: space/PgDn,
b/PgUp, j/k, g/G, `/` search with n/N, `p` card ↔ page (for a name),
and q. It reuses the finder's terminal layer. `p` keeps the place: the
last section that starts on or above the top line, else the nearest
section before it in page order that the other view has (card parts
stand for SYNOPSIS, EXAMPLES, GOTCHAS, COMPLEXITY and SEE ALSO); `p`
again without scrolling returns to where the first view was left. On
quit (q, Esc, Ctrl-C) after a direct command, the last screen is printed
to the normal buffer (`pager_keep`, §7.5). `--pager never` or a non-tty stdout prints directly. The
built-in pager is used instead of `$PAGER` for consistent behavior on
Windows.

### 4.9 Clipboard (`--copy`, Ctrl-Y)

The clipboard backend is chosen in this order:
- Windows: `OpenClipboard` + `CF_UNICODETEXT`.
- macOS: spawn `pbcopy`.
- Linux: `wl-copy`, then `xclip -selection clipboard`, then `xsel -b`.
- Fallback: OSC 52 (works over SSH in most modern terminals).

It prints `copied example 1 (3 lines)` to stderr.

### 4.10 Accessibility and robustness

- `--ascii` is chosen automatically when the console can't do UTF-8.
- No information is carried by color alone.
- Output is correct at 60 columns; golden tests run at 60, 80 and 100.
- Piped output never contains escape codes unless `--color always`.

### 4.11 Page (`--page`)

The man-style view of the same entry. Section headings are bold caps
(role `heading`; plain caps in `mono` and ASCII), bodies are indented 2,
and only the sections the item has are shown, always in this order:
SYNOPSIS, DESCRIPTION, PARAMETERS, RETURN VALUE, EXCEPTIONS,
PRECONDITIONS, INVALIDATION, COMPLEXITY, EXAMPLES (the card's, untruncated),
EXAMPLE PROGRAM, GOTCHAS, NOTES, SUPPORT, HISTORY, SEE ALSO. The title
block is the card's (title line + summary). Width rules are the card's
(60–100); taller than the terminal means the built-in pager. `--std`
marks or hides overloads, examples and history rows as on cards.
Overloads are numbered (1), (2) … in SYNOPSIS order, and the other
sections refer to them by number.

Illustrative mock at 80 columns (EXAMPLES, GOTCHAS, NOTES and SUPPORT
left out; every fact is verified when the seed is written in M6.5):

```
std::sort  <algorithm>                  C++98 · constexpr C++20 · parallel C++17
Sort a range in ascending order. Not stable.

SYNOPSIS
  #include <algorithm>
  (1) template<class RandomIt>
      void sort(RandomIt first, RandomIt last);
  (2) template<class RandomIt, class Compare>
      void sort(RandomIt first, RandomIt last, Compare comp);
  (3) template<class ExecutionPolicy, class RandomIt>                     C++17
      void sort(ExecutionPolicy&& policy, RandomIt first, RandomIt last);
  (4) …
  (5) ranges::sort(r, comp = {}, proj = {})                               C++20

DESCRIPTION
  Reorders [first, last) into ascending order by operator< (1) or comp
  (2). Elements that compare equal may end up in any order.

PARAMETERS
  first, last  the range; random-access iterators
  comp         comp(a, b) -> bool: true if a goes before b
  policy       execution policy, e.g. std::execution::par

RETURN VALUE
  (1-4) nothing  ·  (5) an iterator equal to the end of r

EXCEPTIONS
  (1-2) whatever comp, a swap or a move throws
  (3-4) std::bad_alloc when memory runs out; other throws call terminate

PRECONDITIONS                                              broken = undefined
  comp is a strict weak ordering (never <=)

COMPLEXITY
  O(n log n) comparisons

EXAMPLE PROGRAM                                        runs in CI · 3 compilers
  int main() {
      std::vector v{3, 1, 2};
      std::sort(v.begin(), v.end());
      for (int x : v) std::cout << x << ' ';
  }
  output:  1 2 3

HISTORY
  C++11  worst case O(n log n), not only on average
  C++17  execution-policy overloads
  C++20  constexpr; ranges::sort

SEE ALSO
  stable_sort partial_sort nth_element is_sorted               cxxman sort --web
```

An index-only name gets the title line (`std::malloc  <cstdlib>`),
SYNOPSIS from §5.9, and `No page yet. Full reference: <url>`.

---

## 5. Content model

All content is TOML in `data/`, compiled into the binary by
`cxxman-gen` (§7.3). The seed files are the format reference:

```
data/entries/algorithm/sort.toml          card (function)
data/entries/algorithm/unique.toml        card (function)
data/entries/vector/vector.toml           card (class)
data/entries/vector/vector-erase.toml     card (member)
data/entries/optional/optional.toml       card (class)
data/recipes/split-string.toml            recipe
data/compare/map-vs-unordered_map.toml    comparison
data/headers/algorithm.toml               header groups
data/synopsis/<header>.toml               declarations per index name (§5.9)
data/index/names.tsv                      every std name (§5.6)
data/index/upstream.lock                  verification state (§6.3)
data/evidence/algorithm/sort.toml         sources and proofs per claim (§5.10)
```

### 5.1 Entry (card) fields

| Field | Req | Type | Rule |
|---|---|---|---|
| `id` | ✓ | string | Lookup key without `std::`. Members: `parent::name`. Unique across ids + aliases. |
| `name` | ✓ | string | Display name with `std::`. |
| `kind` | ✓ | enum | `function` `algorithm` `class` `member` `alias` `trait` `concept` `constant` `macro` `object` `enum` |
| `header` | ✓ | string | Without brackets; must be a header in the index. |
| `since` | ✓ | Std | `C++98` `C++11` `C++14` `C++17` `C++20` `C++23` `C++26` (`C++29` reserved) |
| `summary` | ✓ | string | ≤ 72 chars, ends with `.` |
| `url` | ✓ | string | Path after the base `https://en.cppreference.com/cpp/` (one constant in code). |
| `parent` | members | string | `id` of the class card. Required iff `kind = member`. |
| `badges` | | string[] | ≤ 3, e.g. `constexpr C++20`, `parallel C++17`, `deprecated C++17`, `removed C++20`. |
| `aliases` | | string[] | Extra lookup keys (`ranges::sort`, `find_if`). |
| `tags` | | string[] | ≤ 12 search phrases. |
| `complexity` | | string | ≤ 60 chars. |
| `see_also` | | string[] | ≤ 6, ids or index names. |
| `verified` | | date | Date the card's evidence was last accepted (§5.10, §6.7); set only by `accept.py`. Absent = unverified. |
| `[support]` | | table | `gcc`, `clang`, `msvc`, `apple_clang`: min version strings; `ftm`: feature-test macro (`__cpp_lib_format`); `ftm_value`: e.g. `201907L`. Only from cppreference compiler-support data. |
| `[[signature]]` | ✓ | table[] | 1–5: `text` ≤ 60, `note` ≤ 50, `since`. |
| `[[member_group]]` | classes | table[] | ≤ 6: `title`, `members` (names), `since`. |
| `[[example]]` | ✓ | table[] | 1–4: `code` ≤ 6 lines × 64 chars, `comment` ≤ 24, `std`. |
| `[[gotcha]]` | | table[] | ≤ 4: `level` `ub`/`warn`/`perf`, `text` ≤ 72. |
| `[test]` | ✓ | table | `includes`, `global`, `prelude`, `chain`, `skip` (§5.5). |
| `[page]`, `[[page.param]]`, `[[page.history]]`, `[program]` | by kind | tables | The page layer, §5.8. |

### 5.2 Recipe fields

| Field | Req | Rule |
|---|---|---|
| `id` | ✓ | kebab-case task name, unique among recipes |
| `title` | ✓ | ≤ 60 chars, imperative ("Split a string by a delimiter") |
| `summary` | ✓ | ≤ 72 chars |
| `tags` | ✓ | ≤ 12 |
| `uses` | | ids or index names used by the variants; render as links |
| `[[variant]]` | ✓ | 1–3: `title` ≤ 40, `since` (Std), `code` ≤ 8 lines × 64 chars |
| `[[gotcha]]` | | ≤ 4, same as cards |
| `[test]` | ✓ | same as cards; each variant is a test (§5.5) |

### 5.3 Compare fields

| Field | Req | Rule |
|---|---|---|
| `id` | ✓ | `a-vs-b` or a topic (`smart-pointers`) |
| `title` | ✓ | ≤ 60 |
| `subjects` | ✓ | 2–4 ids or index names; `-c a b` matches any order |
| `tags` | | ≤ 12 |
| `[[row]]` | ✓ | 3–8: `label` ≤ 20, `values` (one per subject, each ≤ 48) |
| `[[verdict]]` | ✓ | 1–3: `text` ≤ 72 |

Compare tables contain facts that are checked like card facts (§6).

### 5.4 Header file fields

`header`, `summary` (≤ 72), and `[[group]]` with `title` and `names`
(ids or index names). Every name must resolve.

### 5.5 Snippet tests

Every card example and every recipe variant is compiled in CI as its
own translation unit:

```
#include <each test.includes>
<test.global>
int main() {
<test.prelude>
<earlier snippets of the same file, only if test.chain = true>
<this snippet>
}
```

- Standard: the highest of C++17 (floor), the card `since`, and the
  snippet's `std`/`since`.
- Flags: GCC/Clang `-Wall -Wextra -Werror -Wno-unused-variable
  -Wno-unused-but-set-variable`; MSVC `/W4 /WX /wd4189 /permissive-`.
- `skip = [{ compiler = "msvc", reason = "..." }]` is for real toolchain
  gaps only. Compilers: `gcc`, `clang` (every Clang, AppleClang too),
  `apple_clang` (only AppleClang with its libc++), `libcxx` (only Clang
  with `-stdlib=libc++` outside Apple), `msvc`. C++26 features without compiler support use the reason
  `no compiler support as of <date>`. CI prints every skip in its
  summary so skips get revisited.
- Snippets must not rely on undefined behavior. They are compiled, not
  run; what runs is `[program]` (§5.8) and the proofs of a card's
  claims (§5.10).

The CMake pipeline (`cmake/check_snippets.cmake`, M1) replaced the Python
prototype that first validated the seeds.

### 5.6 Name index

`data/index/names.tsv` has the columns `name	header	kind	since	url`, one row
per standard-library name. It is generated once in M1 from
`legacy-python:src/cxxman/data/catalog.json` (2,496 names, 111 headers,
including C++26 headers such as `<hive>`, `<inplace_vector>`, `<simd>`,
`<meta>`, `<contracts>`), copying only `topic` (+ aliases), `header`,
`entity_kind` and `source_path`.

- **Never copy `purpose`.** It is cppreference prose.
- `since` stays empty until known. `tools/upstream` fills it (§6.2).
- Fix by hand or drop the one legacy entry without a header.
- After M1 the index is maintained by `tools/upstream/sync_index.py`
  (§6.2) plus hand edits.

### 5.7 Linter (`cxxman-gen --check`)

Errors: missing/unknown fields, any budget exceeded, duplicate ids,
alias collisions, missing `parent`, unresolved `see_also`/`uses`/group
names/compare subjects, a header not in the index, tabs or trailing
whitespace in code, a summary without a final `.`, `skip` without a
reason, `verified` in the future, `[support]` values that don't look like
versions, and the evidence rules of §5.10.

Warnings (printed, not fatal): a card without gotchas, a class without
`member_group`, empty `tags`, missing `verified`.

### 5.8 Page fields

The page layer lives in the entry's own TOML file, so one file holds the
card and the page. Write them in our own words (STYLE.md §12).

| Field | Type | Budget | Rule |
|---|---|---|---|
| `[page].description` | string | ≤ 6 lines × 72 | What it does in full. Refers to overloads as (1), (2) in SYNOPSIS order. |
| `[page].returns` | string[] | 1–4, each ≤ 72 | Per overload group: `(1-2) nothing`, `(3) iterator to …`. |
| `[page].throws` | string[] | 1–4, each ≤ 72 | What can throw and what happens. Write `none (noexcept)` or `none` explicitly. |
| `[page].requires` | string[] | ≤ 4, each ≤ 72 | Preconditions whose violation is UB, and constraints that make a call ill-formed. |
| `[page].invalidates` | string | ≤ 2 lines × 72 | Modifying container members: which iterators, references and pointers stay valid. |
| `[page].notes` | string[] | ≤ 6, each ≤ 72 | Thread safety, allocation, implementation-defined behavior, ABI. |
| `[[page.param]]` | table[] | ≤ 8: `name` ≤ 20, `text` ≤ 60 | Function and template parameters; `name` may join several (`first, last`). |
| `[[page.history]]` | table[] | ≤ 6: `std`, `text` ≤ 60 | Changes by standard: new overloads, constexpr, deprecation, behavior-changing defect fixes. Must agree with the card's badges. |
| `[program]` | table | `code` ≤ 20 lines × 72, `output` ≤ 10 lines, `std` | A whole program with `main`, compiled **and run** in CI on three compilers; stdout must equal `output` byte for byte (LF). Same `[test]` rules otherwise. |

Linter errors (from M6.5 on, so every later card is a full page):
- kinds `function`, `algorithm` and `member` need `description`,
  `returns` and `throws`;
- members of a container that insert, erase or reallocate need
  `invalidates`;
- `class` needs `description`;
- the page rendered at 80 columns must be ≤ 70 lines, not counting
  SYNOPSIS lines past 12;
- `[[page.history]]` must not contradict a badge (`constexpr C++20` on
  the card means a C++20 row mentioning constexpr, and the reverse).

Warnings: a callable without `[[page.param]]`; a card without
`[program]` (an error for Tier A from M9 on); a card with neither
`data/synopsis/` declarations nor more than one `[[signature]]`.

### 5.9 Synopsis data

`data/synopsis/<header>.toml`, one file per header: the declarations
`man`'s SYNOPSIS gives, for **every** index name, card or not. Generated
by `tools/upstream/sync_synopsis.py` (M8), reviewed through `git diff`,
fixed by hand when needed; M6.5 writes the seeds' entries by hand.

```toml
[[name]]
name = "sort"

[[name.decl]]
text  = """
template<class RandomIt>
void sort(RandomIt first, RandomIt last);"""
since = "C++98"
attrs = ["constexpr C++20"]
```

- `name` must be an index name of that header. 1–16 `decl` per name,
  each ≤ 6 lines × 76, optional `removed` (Std); `--std` marks/hides
  them like signatures.
- Canonical formatting: `template<…>` on its own line, one space after
  commas, `/* see below */` and exposition-only names as the standard
  writes them. Overloads keep upstream order so (1), (2) match `--web`.
- The page's SYNOPSIS uses these when present, else the card's
  `[[signature]]`. Cards keep their call-shape signatures: call shapes
  for the card, declarations for the page.
- What is stored: declarations (code, interface facts) re-formatted to
  our style, never surrounding prose. `data/LICENSE` gets a line naming
  cppreference.com as the source of the declarations (§14).
- Size: about 3,000 names × ~3 declarations, ~1 MB of strings in
  `data.cpp`. The generator prints the size; CI fails above 4 MB.
- Coverage: `--coverage` gains a "decl" column (names with declarations
  / total) per header.

### 5.10 Evidence

`data/evidence/<dir>/<file>.toml` mirrors `data/entries/<dir>/<file>.toml`
and says, for every claim on that card, where it comes from and how it
was tested. It never ships: `cxxman-gen` lints it and builds the proofs,
and emits nothing from it into `data.cpp`. How a claim is verified, and
which source wins, is §6.7.

```toml
id = "search_n"

[[claim]]
field    = "gotcha[0]"
text     = "count <= 0 matches at once: it returns first, not last"
source   = ["std:alg.search/7"]
quote    = ["sha256:<64 hex digits>"]
conflict = "cppreference (algorithm/search_n#Return_value) says last"
proof    = """
PROVE(std::search_n(v.begin(), v.end(), 0, 9) == v.begin());"""
checked  = 2026-12-18
by       = "agent"
```

| Field | Req | Rule |
|---|---|---|
| `field` | ✓ | The card field: `summary`, `complexity`, `signature[0].note`, `gotcha[1]`, `page.description`, `page.invalidates`, `page.returns[0]`, `page.throws[0]`, `page.requires[0]`, `page.notes[0]`, `page.param[2]`, `page.history[0]`; a recipe's `summary` and `gotcha[0]`; a compare's `row[0].values[1]` |
| `text` | ✓ | The claim, copied from the card. A field that states several facts has several rows; together they cover the whole field (only spaces and punctuation may be left over). |
| `source` | ✓ unless `observed` | 1–3 of `std:<label>/<paragraph>` (the standard draft; `<paragraph>` is `7` or `3.1`, `code` for a line of a declaration or synopsis in that section, `tab:<table>-row-<n>` for a table row, or `footnote-<n>`, which is not normative and so is never the first source), `cppref:<path>#<Section>` (`<path>` as in a card's `url`) or `doc:<url>` (an `https://` page of the official manual of libstdc++, libc++ or the MSVC STL, on gcc.gnu.org, libcxx.llvm.org or learn.microsoft.com, which `evidence.py` enforces; only for a claim that names that library). The first one carries the claim. |
| `quote` | ✓ with `source` | One per source: SHA-256 of the source sentence (1–3 in a row), whitespace collapsed. **The hash, never the sentence**: no upstream prose is stored. |
| `conflict` | | When a source or a test disagrees with the claim: who, and what it says. |
| `proof` | see below | Statements that show the claim. `PROVE(cond)` fails the run; it is not `assert` (which opens a dialog under MSVC and vanishes under `NDEBUG`). The card's `[test]` `includes`, `global` and `prelude` apply. A compare row has no `[test]`, so no `proof` or `rejects`. |
| `rejects` | | One statement (one line) that must **not** compile after `proof`. `proof` alone must compile, so a typo cannot pass as a rejection. It counts as a proof for the rule below. |
| `std` | | The proof's standard, when it needs a newer one than the card's `since` (never below the snippet floor). |
| `no_proof` | | Why the claim cannot be tested: `ub`, `complexity`, `invalidates`, `threads`, `noexcept`, `unspecified`, `external`. |
| `skip` | | As in `[test]` (§5.5). |
| `observed` | | `true`: no source settles it. Needs a `proof`, and the card must say it is what implementations do ("in practice", or the library's name). |
| `checked`, `by` | ✓ | The date, and `agent` or `owner`. `owner` only after the owner read the claim next to its source and said it follows; an agent never sets it on its own. |

Linter errors:
- an evidence file with no card at the mirrored path, or another `id`;
  a `field` the card does not have; two rows with the same field and
  text;
- a card with `verified` that has a claim field without evidence, or an
  evidence row whose `text` is no longer on the card (editing a claim
  voids its evidence: that is the point). `text` is compared with
  whitespace collapsed;
- a `gotcha`, `page.returns` or `page.throws` row with neither `proof`
  nor `no_proof`;
- a `ub` gotcha with a `proof` (running undefined behavior shows
  nothing), or any claim with `no_proof` and `observed` together, or with
  a `proof` and `no_proof`;
- an `observed` claim without a `proof`, or whose `text` names neither
  "in practice" nor a library; a `doc:` source on a claim that names no
  library;
- a source without its quote, more than 3 sources, an unknown
  `no_proof` reason, `by` other than `agent` or `owner`;
- an unknown field, a malformed source or hash, a future date.

**Parked claims.** A claim that may be true but has no source yet leaves
the card and waits in `data/evidence/parked.toml` (§6.7). Readers never
see it.

```toml
[[parked]]
id      = "views::filter"
field   = "gotcha"
level   = "warn"
text    = "…"
tried   = ["cppref:ranges/filter_view", "std:range.filter"]
missing = "a sentence that says it for C++20 too"
date    = 2026-12-20
misses  = 0
```

All fields are required (`level` only for gotchas, and only there).
`field` is the field's name without an index (`gotcha`, `page.notes`,
`row.values`); `tried` lists sources in the `source` form, a paragraph
or section optional. Linter errors: an `id` that is no card, recipe or
compare; a parked `text` that is still in one of its fields; an empty
`tried` or `missing`; a future `date`; and `misses` of 2 or more (it
should have been deleted).

`cxxman-gen --check` prints one line of progress: cards with full
evidence, gotchas with evidence, `ub` claims the owner has read, and
parked claims.

No evidence is needed for `id`, `name`, `kind`, `url`, `aliases`,
`tags`, `see_also`, the choice of examples and compare verdicts: they
are curation, not facts. `header`, `since` and `badges` are checked by
`check_facts.py` (§6.2) instead. Recipe gotchas and compare rows follow
the same rules, in `data/evidence/recipes/` and
`data/evidence/compare/`.

---

## 6. Following C++ and cppreference

cxxman's content is ours, but its facts must track two moving targets:
**new standards** (new names, headers, deprecations) and **cppreference
corrections** (fixed complexity, added constexpr, compiler-support
data). Tracking is maintainer-side and automated, and it never runs on
user machines. Users get the results through `cxxman update`.

### 6.1 Maintainer tools

`tools/upstream/` contains Python 3.12+ scripts that use the **standard
library only** (`urllib`, `html.parser`, `json`, `hashlib`). These are
the only Python files in the repo, and they never ship in releases.
Shared rules:
- They make polite requests: ≥ 1 s apart, `User-Agent:
  cxxman-upstream/<ver> (+https://github.com/tamilarsen-dev/cxxman)`, a
  conditional GET (ETag/Last-Modified) through an on-disk cache in
  `.upstream-cache/` (gitignored), and at most ~600 requests per run.
- They store **no cppreference prose** in the repo, only names, URLs,
  headers, standard versions, compiler-version numbers, feature-test
  macros, content hashes, and declarations re-formatted to our style
  (§5.9).
- **Probe first (start of M8):** check what the site serves: MediaWiki
  `api.php` revision IDs, `action=raw`, or HTML only. Record the method in
  §14. Revision IDs are preferred; otherwise use a SHA-256 of the
  normalized main-content text (strip navigation, whitespace and
  revision footers).

- The standard draft (eel.is/c++draft) and the library manuals are read
  by `evidence.py` under the same rules: cached, rate-limited, hashes
  only. What a sentence is, per source, is in `evidence.py` and §14. It is a moving draft, so
  a paragraph can move; the `quote` hash shows it.

### 6.2 Scripts

| Script | Does | Output |
|---|---|---|
| `sync_index.py` | Reads the header pages / symbol index and diffs names, headers, kinds and `since` against `names.tsv` | Rewrites `names.tsv` in place (`git diff` is the review) and prints added/removed/changed names |
| `check_drift.py` | For every card/compare URL, compares the upstream revision/hash with `upstream.lock` | A list of **stale** items: the upstream page changed after `verified` |
| `sync_support.py` | Reads the compiler-support pages and the library feature-test macro table | Proposes `[support]` values per card; with `--apply`, writes only missing values; changed values are reported, never auto-applied |
| `check_facts.py` | Compares each card's header, `since`, `constexpr`, `parallel`, `deprecated` and `removed` badges with the marks in the page's declaration box | A list of differences; exits non-zero when there are any |
| `evidence.py show <id>` / `check [<id>...]` | `show` prints each claim next to its source sentence, for the judge and the owner, and the hash to store; `check` finds every `quote` again in the cached source page | Claims whose sentence is gone or changed (stale), and claims without evidence |
| `evidence.py review [--count 10]` | Picks `ub` claims the owner has not read, at random, and prints each next to its source sentences | The owner's reading list for one session (§6.7) |
| `evidence.py parked` | Lists `parked.toml` with what was tried and what is missing; `report.py` lists those whose page changed | Parked claims to look at again |
| `accept.py <id...>` | After a card's claims went through §6.7 | Refuses a card with missing or stale evidence; otherwise updates `upstream.lock` with the current revision and sets the card's `verified` date |
| `report.py` | Runs all of the above read-only | A markdown report (stdout) |
| `sync_synopsis.py` | Reads each name's declaration box | Rewrites `data/synopsis/<header>.toml` in our format (`git diff` is the review); prints added, changed and removed overloads. `report.py` includes its read-only diff |

### 6.3 `upstream.lock`

A TSV with the columns `url	rev_or_hash	checked	verified_by`. One row per
URL used by a card or compare. It is committed and changes only through
`accept.py`.

### 6.4 Weekly workflow

Once a week (Monday), on a desk machine:
`python tools/upstream/report.py --issue` writes the report and creates or
updates the single open issue titled **"Upstream changes"** (with `gh`).
`.github/workflows/upstream.yml` does the same but runs only by hand
(`workflow_dispatch`): cppreference refuses GitHub's runners (§14). Neither
commits or pushes; a human or agent acts on the issue.

Agent procedure for a stale card (also in CLAUDE.md):
1. Fetch the upstream page.
2. `evidence.py check <id>`: re-verify the claims it lists (§6.7), and look
   for new facts on the page that make another claim wrong, or that
   support a parked one.
3. Fix the TOML in our own words, and its evidence.
4. Run the snippet tests.
5. Run `accept.py <id>`.
6. Commit with "Re-verify <id> against upstream".

### 6.5 When a new standard ships (checklist)

1. Add the enum value in `gen/schema.hpp` and `src/model/model.hpp`
   (`Std::Cpp29`), and extend the linter's allowed `since` values and the
   `--std`/`--new` arguments. Do this via one constant list, not
   scattered literals.
2. Run `sync_index.py` to pick up new headers and names.
3. Add header files for new headers. Add cards by tier (§12.2) and
   `skip` reasons where compilers lag.
4. Re-run `sync_support.py` as compilers catch up; remove skips when CI
   compilers support a feature (the linter lists skips older than 180
   days as warnings).
5. Release a minor version. `--changelog` and `--new <std>` show users
   what arrived.

### 6.6 Changelog for users

`CHANGELOG.md` has one section per version, with these subsections: *New
cards*, *Updated cards*, *New recipes/compares*, *App*. The generator
embeds the current version's section, and `--changelog` prints it. After
a successful `update`, cxxman prints the new version's section headline
counts (`v1.3.0: 24 new cards, 9 updated`).

### 6.7 How a claim is verified

The goal is that nothing on a card misleads. "It is on cppreference" and
"it passed on my compiler" are both too weak alone: cppreference has
mistakes, and a test shows what one library does, not what is promised.

**Order.** For every claim:
1. Find the sentence that says it: cppreference first (the page is
   cached), the standard draft when the page is silent, vague or
   contradicted. What an agent remembers is never a source. A `ub`
   gotcha goes to two provers who work apart; a finding of either one
   counts.
2. Write a `proof` unless the claim cannot be tested, and run it on the
   three standard libraries.
3. Check every quote with `evidence.py check`: the sentence must be on
   the cached page, word for word. An agent's "I checked the quotes" is
   not a check.
4. Give the claim and the cited sentences, nothing else, to a judge: a
   fresh agent that did not write them and sees neither the card nor the
   reasoning. Its prompt carries the "When they disagree" table below,
   so a sentence of the standard outweighs cppreference. It answers
   `supported`, `contradicted` or `not stated`. `contradicted` means the
   claim is wrong: fix or delete it. `not stated` means it is unproven,
   not wrong: rescue it (below).
5. Record the evidence (§5.10), then `accept.py`.

**Rescuing a claim no source states.** Gotchas are the most valuable
lines on a card, so a claim is not thrown away because the first page
did not say it. Try in this order and stop at the first that works; the
result goes through steps 2–5 like any other claim:
1. *Look wider*: other sections of the page, related pages, the standard,
   then the official manuals of the three libraries.
2. *Combine two sentences*, when the claim follows from both at a glance.
   Cite both.
3. *Narrow the wording* to what the source supports. `views::transform`:
   "you cannot assign through the view" is false (f may return a
   reference), and so is "if f returns by value you cannot assign": for
   a class type the assignment compiles and writes to a temporary. "If
   f returns by value, `*it` is a temporary, not a reference into r" is
   true.
4. *Mark it `observed`*, when the proof gives the same result on all
   three libraries. Never for undefined behavior.
5. *Park it* (§5.10): off the card, into `parked.toml`, with what was
   tried and what is missing.

**Parked claims wait for evidence, not for a vote.** Look at one again
when
- the weekly report says its page changed;
- a line in `docs/LOOKUPS.md` asks about it: then it comes first;
- a release is being prepared: the owner reads the list and picks what
  deserves another search; every claim still without evidence gets
  `misses + 1`, and at 2 it is deleted (git keeps it).

Nobody, the owner included, puts a claim on a card because they are sure
of it. Many parked claims that turn out to be true mean the method is too
strict: say so to the owner.

**When they disagree**, the standard decides:

| Situation | The card says |
|---|---|
| cppreference, the standard and every test agree | the claim |
| a test disagrees with cppreference, the standard backs the test | what the test shows; `conflict` names cppreference |
| a test disagrees with cppreference, the standard backs cppreference | what cppreference says; it is a library bug or extension |
| the libraries disagree with each other | "implementation-defined" or "unspecified"; never one library's answer |
| the standard does not settle it | a narrower claim it does settle, or `observed`; else the claim is parked |
| undefined behavior, complexity, invalidation, thread safety, `noexcept` | what the source says; a passing test counts for nothing (a library may add `noexcept`, reject UB at compile time, or seem to work) |

Two cases from our own cards show why neither source wins by default:
- `search_n` with `count` 0: cppreference says `last`; the standard's
  wording and GCC give `first`. The test was right.
- `sample` from a single-pass source to an output that is not
  random-access: GCC rejects it at compile time, but the standard lists
  it under *Preconditions* and cppreference calls it undefined. The test
  misled.

**Three libraries, not three compilers.** `std::` behavior comes from the
library: libstdc++, libc++ and the MSVC STL. GCC and Clang on Linux both
use libstdc++ by default, so together they are one vote. A claim whose
proof ran on fewer than two libraries is treated as untested and rests
on its source.

**Measuring the judge.** Every batch carries planted false claims, about
one in ten, changed in one fact and marked only in the batch's key. If
the judge passes one, the whole batch is judged again.

**What this does not give.** A right quote can still be read wrongly, by
the writer and the judge alike. Evidence makes each claim traceable and
refutable; it does not make it certain.

**The owner's part** is to decide and to sample, not to verify every
claim:

| When | What |
|---|---|
| after the pilot (§12.1 M10.6) | reads the numbers and says go on or change the method |
| while gotchas are being proven | one session at a time, ten `ub` claims from `evidence.py review` |
| before a release | reads the parked list and picks what to search again |
| any day | logs lookups in `docs/LOOKUPS.md` |

For each of the ten claims the one question is: does it follow from the
sentence next to it? Yes → `by = "owner"`. No, or not clear → the agent
fixes or explains it; a doubt counts as a finding, since a reader would
stumble there too. `ub` claims come first because they hurt most when
wrong and no test can check them, and because the writer and the judge
are both AI and can be wrong in the same way. The agent offers a session
and shows the ten in the chat, in the owner's language; it never marks a
claim read on his behalf.

---

## 7. Architecture

### 7.1 Language and toolchain

- C++20, CMake ≥ 3.25, `CMakePresets.json`.
- Compilers: GCC ≥ 13, Clang ≥ 17, MSVC 19.38+ (VS 2022 17.8+),
  AppleClang ≥ 15.
- Targets: Windows x64/x86, Linux x64, macOS x64/arm64.
- **The runtime has no third-party dependencies.** At build time,
  [toml++](https://github.com/marzer/tomlplusplus) is used for the
  generator and [doctest](https://github.com/doctest/doctest) for tests,
  both pinned and fetched with `FetchContent`. The update and clipboard
  features use only OS facilities: WinHTTP, `tar.exe` and the clipboard
  API on Windows; `curl`, `tar` and `pbcopy`/`wl-copy`/`xclip` on
  POSIX.
- `std::format` is allowed; `std::print` is not (it would raise the floor
  to C++23).
- Platform-specific code lives only in `src/term/`, `src/sys/`,
  `src/net/` and `src/update/`, inside `.cpp` files behind small
  interfaces.

### 7.2 Repository layout

```
CMakeLists.txt  CMakePresets.json  CLAUDE.md  README.md  CHANGELOG.md
LICENSE                         MIT (code)
data/LICENSE                    CC BY 4.0 (content)
data/entries/ recipes/ compare/ headers/ index/ synopsis/ evidence/
gen/                            cxxman-gen: TOML -> data.cpp, lint, snippet TUs
  main.cpp schema.hpp parse.cpp lint.cpp emit.cpp
src/
  main.cpp                      dispatch
  app/options.{hpp,cpp}         CLI + CXXMAN_OPTS + config merge
  app/config.{hpp,cpp}          tiny key = value config reader/writer
  model/model.hpp               POD structs used by the generated data
  model/lookup.{hpp,cpp}        normalize, resolve, ambiguity, fallback
  search/fuzzy.{hpp,cpp}        fuzzy scorer
  search/search.{hpp,cpp}       task search
  render/style.{hpp,cpp}        roles, themes, color depth, OSC 8
  render/layout.{hpp,cpp}       text measuring (display width), wrapping, alignment
  render/card.cpp recipe.cpp compare.cpp header.cpp lists.cpp json.cpp
  render/highlight.{hpp,cpp}    C++ lexer for coloring
  term/terminal.{hpp,cpp}       tty detection, size, VT, UTF-8, writing
  term/keys.{hpp,cpp}           keys and the escape-sequence decoder (platform-free)
  term/tty.{hpp,cpp}            full-screen Tty interface: raw mode, alt screen, resize, restore
  term/screen.{hpp,cpp}         frame buffer with line diffing
  tui/finder.{hpp,cpp}          interactive finder
  tui/pager.{hpp,cpp}           built-in pager
  sys/clipboard.{hpp,cpp}       clipboard backends + OSC 52
  sys/browser.{hpp,cpp}         ShellExecuteW / open / xdg-open
  sys/paths.{hpp,cpp}           config dir, exe path, temp dir
  sys/process.{hpp,cpp}         spawn without a shell (CreateProcessW / posix_spawnp)
  net/http.{hpp,cpp}            WinHTTP / curl: head-redirect, download to memory
  update/sha256.{hpp,cpp}  semver.{hpp,cpp}  update.{hpp,cpp}  extract.{hpp,cpp}
tests/                          doctest units; tests/golden/*.txt
tools/upstream/                 maintainer-only Python (stdlib), §6
installer/cxxman.iss            Inno Setup (ported from legacy)
scripts/install.sh  scripts/uninstall.sh
docs/PLAN.md  STYLE.md  GUIDE.md  JSON.md  EDITORS.md  LOOKUPS.md
.github/workflows/ci.yml  release.yml  upstream.yml
```

### 7.3 Build pipeline

1. Build `cxxman-gen`.
2. Run `cxxman-gen --check --emit <build>/generated --snippets <build>/snippets data/`:
   - lint (§5.7); errors fail the build;
   - emit `data.cpp` with `constexpr` tables of the model structs. Strings
     are `std::string_view` literals split per field (avoiding MSVC
     C2026). Entries are sorted by id. The file also holds one sorted key
     table (ids, aliases, index names, recipe ids, compare ids → target),
     pre-normalized keys, a pre-tokenized search index (token → postings),
     and the embedded changelog section;
   - emit one `.cpp` per snippet with `#line` directives pointing at the
     TOML file and line, plus `snippets/manifest.cmake`.
3. `add_custom_command` depends on all TOML/TSV files
   (`CONFIGURE_DEPENDS` glob).
4. `cxxman` links `data.cpp`.
5. `CXXMAN_CHECK_SNIPPETS=ON` (CI, and locally when editing `data/`)
   builds every snippet as an object library at its standard.

### 7.4 Model (sketch)

```cpp
enum class Kind : uint8_t { Function, Algorithm, Class, Member, Alias, Trait,
                            Concept, Constant, Macro, Object, Enum };
enum class Std  : uint8_t { Cpp98, Cpp11, Cpp14, Cpp17, Cpp20, Cpp23, Cpp26, Cpp29, Unknown };
enum class Level: uint8_t { Ub, Warn, Perf };

struct Signature   { std::string_view text, note; Std since; };
struct Snippet     { std::string_view title, code, comment; Std std; };
struct Gotcha      { Level level; std::string_view text; };
struct Group       { std::string_view title; std::span<const std::string_view> names; Std since; };
struct Support     { std::string_view gcc, clang, msvc, apple_clang, ftm, ftm_value; };

struct Entry {
  std::string_view id, name, header, summary, complexity, url, parent, verified;
  Kind kind; Std since; Support support;
  std::span<const std::string_view> badges, aliases, tags, see_also;
  std::span<const Signature> signatures;
  std::span<const Group> members;
  std::span<const Snippet> examples;
  std::span<const Gotcha> gotchas;
};
struct Recipe  { std::string_view id, title, summary;
                 std::span<const std::string_view> tags, uses;
                 std::span<const Snippet> variants; std::span<const Gotcha> gotchas; };
struct Row     { std::string_view label; std::span<const std::string_view> values; };
struct Compare { std::string_view id, title; std::span<const std::string_view> subjects, tags, verdicts;
                 std::span<const Row> rows; };
struct IndexName { std::string_view name, header, url; Kind kind; Std since; int32_t entry; };
struct Header  { std::string_view header, summary; std::span<const Group> groups; };

// page layer (§5.8, §5.9)
struct Decl    { std::string_view text; Std since, removed; std::span<const std::string_view> attrs; };
struct Param   { std::string_view name, text; };
struct Change  { Std std; std::string_view text; };
struct Program { std::string_view code, output; Std std; };
struct Page    { std::string_view description, invalidates;
                 std::span<const std::string_view> returns, throws, requires_, notes;
                 std::span<const Param> params; std::span<const Change> history;
                 const Program* program; };   // nullptr: none
// Entry gains `Page page;` and IndexName gains `std::span<const Decl> synopsis;`
// (a card reaches its declarations through its index name).
```

There is no allocation at startup. Renderers append to one
`std::string` and write it once (to the pager when paging).

### 7.5 Config file

The config lives at `%APPDATA%\cxxman\config.toml` (Windows) or
`$XDG_CONFIG_HOME/cxxman/config.toml` (default `~/.config/...`, including
on macOS). It uses a flat `key = value` subset (string, int, bool, `#`
comments) and is read by a ~100-line hand-written parser. Unknown keys
produce a one-line warning to stderr; bad values fall back to defaults with
a warning. A missing file is silent.

Keys: `theme`, `color`, `std`, `strict`, `width`, `ascii`, `hyperlinks`,
`pager`, `pager_keep` (`screen` or `none`), `interactive`, `view`,
`log_misses` (a path; off when unset). The miss log is appended to and
never read, so the config stays the only file cxxman reads. `--config` prints the path and the effective
values with their source (default/config/env/flag). `--config init` writes
a commented default file, and refuses to overwrite an existing one.

---

## 8. Algorithms

### 8.1 Normalization

Use the rules in §3.4. All keys are pre-normalized by the generator.

### 8.2 Fuzzy scorer (finder and did-you-mean)

The score is the best of:
- a case-insensitive exact prefix: 1000 − length difference;
- Damerau–Levenshtein distance d ≤ max(1, len/3): 500 − 100·d;
- a subsequence match: 200 + 15 per match at a word start (after `_`,
  `::`, `<`, or a lower-to-upper case change) + 5 per consecutive run −
  1 per gap character.

Ties prefer cards > recipes/compares > index names, then shorter keys,
then alphabetical order. Deduplicate by target. The finder budget is
≤ 2 ms for ≈ 3k keys; use precomputed lowercase keys and an early exit
on the length bound.

### 8.3 Task search

Tokenize the query into lowercase words and drop stop words. Per
document (card, recipe, compare), sum over the query tokens:
- 30 for an exact id/alias token;
- 25 if the whole query equals a tag phrase;
- 15 for a tag word;
- 8 for a summary/title word;
- 5 for a prefix (≥ 3 chars).

Multiply by 1.5 if every token matched. Index names score 10 per name
token. Use the pre-built postings table from the generator.

Golden acceptance cases:
- `remove duplicates` → `unique` first;
- `dynamic array` → `vector` first;
- `erase element` → `vector::erase` in the top 3;
- `maybe value` → `optional` first;
- `split string` → recipe `split-string` first;
- `hash map` → compare `map-vs-unordered_map` in the top 3.

### 8.4 Highlighter

A single-pass lexer recognizes comments, string/char/raw-string literals,
numbers (including `'` separators and suffixes), a fixed C++23 keyword
list, `std::`-qualified names as `type`, and preprocessor lines. Unknown
input passes through. No regex. It never fails.

### 8.5 Display width

Measure the display width of UTF-8 text (box drawing and symbols = 1;
East Asian wide = 2, via a small compiled table). All alignment uses
display width, never byte length.

---

## 9. Updating the app

Content lives in the binary, so new cards arrive with a new version:
one artifact to verify. Separate data packs were rejected for v1.

- `cxxman update --check` reports either `cxxman 1.2.0 is available
  (you have 1.1.0)` or `up to date`. It exits 0, or 4 on failure.
- `cxxman update` downloads the platform asset and its `.sha256`, and
  verifies the checksum before touching anything. Then:
  - **Windows (installed):** run the setup from `%TEMP%` with
    `/CURRENTUSER /CLOSEAPPLICATIONS /NORESTARTAPPLICATIONS` (as v0.3
    did), adding `/SILENT` when `--quiet` is given, then exit. A Windows
    install counts as "installed" if `unins000.exe` sits next to the exe.
  - **Windows (portable):** download the `.zip`, extract it with
    `tar.exe`, rename the running exe to `cxxman.old.exe`, put the new
    one in place, and delete any leftover `.old.exe` silently on the next
    start.
  - **Linux/macOS:** extract `cxxman` with `tar` into a private temp
    dir, move it next to the target, copy the mode bits, and `rename()`
    it over the target. On `EACCES`, explain the problem and suggest
    `install.sh`.
- **Discovery** does not use the GitHub API (no JSON, no rate limit). It
  requests `https://github.com/tamilarsen-dev/cxxman/releases/latest`
  without following redirects and parses the tag from `Location`. Assets
  are at `.../releases/download/<tag>/<asset>`. Only `github.com/tamilarsen-dev/cxxman/`
  and GitHub's asset hosts (`objects.githubusercontent.com`,
  `release-assets.githubusercontent.com`) are followed.
- SemVer comparison; pre-releases only with `--pre`.
- SHA-256 is an in-house implementation tested with the NIST vectors.
- Progress shows as one line on stderr (`downloading 1.4 MB… 62%`), and
  only on a tty.
- There are no automatic or background checks, ever.
- On the first run of v1 over a v0.3 install, if the old SQLite page
  cache exists, print a one-time note with its path so the user can
  delete it. Never delete it automatically; record that the note was
  shown in the config dir.

---

## 10. Testing

- **Unit (doctest):** normalization, resolution, the fuzzy scorer, search
  ranking, options/env/config precedence, the config parser, wrapping and
  display width, badge overflow, JSON escaping, `--std` marking, SHA-256
  (NIST), SemVer, `Location` parsing, the URL allowlist, key decoding
  (escape sequences → keys), and the screen diff.
- **Golden:** at widths 60/80/100 with `--color never`, render: every seed
  card, the recipe, the compare (table and stacked), `-H algorithm`, the
  search acceptance queries, a miss, an ambiguity, `--new 17`, and
  `--std 17` on `sort`. Also run once with `--color always --theme dark`
  to lock the escape output for one card. Set
  `CXXMAN_UPDATE_GOLDEN=1` to rewrite, and review the diffs.
- **Page (M6.5):** goldens of `--page` for every seed card and one
  index-only name at 60/80/100; `-S` with one, several, a missing and an
  unknown section; `-k`, `-f`, `-w`; `view = page`; the finder's Ctrl-G
  frame; the new linter errors as fixtures. Every `[program]` is built
  and run by ctest on all three compilers, stdout compared with `output`.
- **Finder:** drive the TUI through a fake terminal backend (an
  interface in `term/`) with scripted keys, and snapshot the frame
  buffer.
- **Snippets:** all three compilers (§5.5).
- **Proofs (M10.6):** every claim's `proof` is built and run, and every
  `rejects` must fail to compile, on libstdc++, libc++ and the MSVC STL
  (§5.10). The snippet build makes one executable per card, standard and
  skip list, with one function per proof; a failed `PROVE` prints its
  evidence file and line. A `rejects` is one file compiled while the
  snippet project is configured (warnings allowed; the result is cached
  by the file's content). CI cannot reach cppreference, so `evidence.py
  check` runs locally.
- **Smoke (CI, real binary):** `--version`, a card, `| head -1`, a miss
  (exit 1), `--json` parses (CI checks it with `python -m json.tool`), and
  `update --check` against the real GitHub (allowed to fail softly on
  network errors).
- **Performance:** the median of 100 runs of `cxxman sort --color never`
  must be ≤ 20 ms in CI (target 10 ms locally). A finder benchmark
  (scoring all keys) must be ≤ 2 ms.
- **Sanitizers:** GCC ASan+UBSan for the unit, golden and finder tests.

---

## 11. CI, release, installers

### 11.1 CI (`ci.yml`, every push/PR)

The matrix: ubuntu-24.04 (GCC 13, Clang 18 with libstdc++, and
`linux-clang-libcxx`: Clang 18 with `-stdlib=libc++`, passed to the
snippet build too), windows-2022 (MSVC x64, plus an x86 build-only
job), macos-15 (AppleClang). Steps: configure,
build (the lint runs as part of it), build the snippets, ctest, smoke.

### 11.2 Release (`release.yml`, tag `v*`)

The workflow fails if the tag ≠ the CMake project version. It builds the
five platforms, signs nothing (as in v0.3), smoke-tests every binary,
builds the Windows installers with Inno Setup, installs and uninstalls
them silently on the runner, and publishes the assets.

### 11.3 Asset contract (must match v0.3.1 exactly)

v0.3.1's updater looks for these names, each with `<name>.sha256` (the
first token is the lowercase hex digest). Changing them strands existing
users.

| Platform key | Assets |
|---|---|
| `windows-x64` | `cxxman-windows-x64-setup.exe`, `cxxman-windows-x64.zip` |
| `windows-x86` | `cxxman-windows-x86-setup.exe`, `cxxman-windows-x86.zip` |
| `linux-x64` | `cxxman-linux-x64.tar.gz` |
| `macos-x64` | `cxxman-macos-x64.tar.gz` |
| `macos-arm64` | `cxxman-macos-arm64.tar.gz` |

- A `.tar.gz` has a regular file `cxxman` **at the archive root**, plus
  `install.sh`, `uninstall.sh`, README.md, LICENSE and
  `data-LICENSE`.
- A `.zip` has `cxxman.exe` at the root.
- The release also ships a combined `SHA256SUMS`.
- Linux: built on ubuntu-22.04 with `-static-libstdc++ -static-libgcc`.
- macOS: unsigned; the README documents the Gatekeeper workaround.

### 11.4 Installers

- **Windows:** Inno Setup, ported from `legacy-python:installer/cxxman.iss`.
  Keep `AppId={{D31D5F93-18BE-4E38-98C1-6D8F9D9425B3}`,
  `DefaultDirName={localappdata}\Programs\cxxman`,
  `PrivilegesRequired=lowest`, and the per-user PATH code, so v1 upgrades
  a v0.3.1 install in place. Use `[InstallDelete]` for the old
  PyInstaller leftovers; check the legacy `.iss` and build layout for
  what v0.3 installed.
- **Linux/macOS:** `install.sh` puts `cxxman` in `~/.local/bin` (or
  `$PREFIX/bin`), warns if that directory is not on PATH, and is
  idempotent. It also prints how to install shell completions.
  `uninstall.sh` reverses it.
- **Upgrade test before v1.0.0:** install the real v0.3.1, run its
  `self-update`, and confirm v1 runs, on Windows and Linux. Record the
  result in the release notes.

---

## 12. Milestones and coverage tiers

### 12.1 Milestones

Do one milestone at a time, in order. Each has tests, and "Done when" is
the definition of done. Mark finished ones with `✅ <date>`.

**M0 — Fresh start.** ✅ 2026-11-27. The cleanup was already done on 2026-11-26:
branch `legacy-python` = `027a863`, the old files were removed, and this
plan was moved to the root (all staged, not committed). Remaining:
commit the cleanup as "Start C++ rewrite; legacy Python code kept on
branch legacy-python"; add `.gitignore` (build/, out/, .vs/, .vscode/,
.idea/, .upstream-cache/, `__pycache__/`); add a CMake skeleton printing
`cxxman 0.9.0-dev`; and add `ci.yml` (build only).
*Done when:* CI is green on all jobs.

**M1 — Data pipeline.** ✅ 2026-11-27. Model structs; `cxxman-gen` (parse all four
file types, the full linter, `data.cpp`, snippet TUs with `#line`);
`names.tsv` from the legacy catalog; `upstream.lock` (empty, header
only); `data/LICENSE`; `CHANGELOG.md`.
*Done when:* all seeds lint clean and all 19 snippets compile on three
compilers; a broken snippet fails with `file.toml:line`; and an unknown
field fails the lint.

**M2 — Core rendering.** ✅ 2026-11-27. Lookup (§3.4), the fuzzy did-you-mean, the
style system (roles, themes, color depth, `--ascii`), the layout engine
(display width, alignment, wrapping), the card and class layouts, the
highlighter, the terminal basics (tty, size, VT, UTF-8, broken pipe),
options + `CXXMAN_OPTS` + config.
*Done when:* the card goldens pass at 60/80/100; the fallback, miss and
ambiguity cases work (use fixtures for ambiguity until content exists);
and startup is ≤ 10 ms locally.

**M3 — Discovery.** ✅ 2026-11-27. `-s` search with the postings index, `-H`,
`--list` filters, `--new`, `--coverage`.
*Done when:* all six search acceptance cases (§8.3) pass as goldens.

**M4 — Output modes and polish.** ✅ 2026-12-03. `-e`, `--sig`, `-b`, `--include`,
`--support`, `--url`, `--web`, `--copy`, `--json` (+ `docs/JSON.md`),
`--std`/`--strict`, OSC 8 hyperlinks, the built-in pager,
`--completions` for four shells (with dynamic name completion via a
hidden `--complete <prefix>`), `--help` (≤ 40 lines, grouped), and
`--changelog`.
*Done when:* every mode has a golden or unit test, and the clipboard and
browser have been manually checked on Windows and one POSIX system
(noted in the commit).

**M5 — Interactive finder.** ✅ 2026-12-04. The finder per §4.6 on top of the terminal
layer, the screen diff, and the fake-terminal tests.
*Done when:* the scripted-key tests pass; resize, Ctrl-C and crash
paths restore the terminal (manual check in Windows Terminal, conhost
and one POSIX terminal); and the scoring benchmark is ≤ 2 ms.

**M6 — Recipes and compares.** ✅ 2026-12-04. Render both, plus their search and
finder integration. Content: 10 recipes (split string, trim, join,
to lower/upper, read whole file, read lines, string ↔ number, iterate
map with structured bindings, remove if, sort by key) and 6 compares
(map vs unordered_map, set vs unordered_set, vector vs deque vs list,
unique_ptr vs shared_ptr vs raw pointer, string vs string_view, sort vs
stable_sort vs partial_sort).
*Done when:* everything compiles and passes in CI, and the compare
goldens pass in both table and stacked form.

**M6.5 — Page layer (man depth).** ✅ 2026-12-04. Make every card as deep as a man
page without making the card longer (§1, §3.6, §4.11, §5.8, §5.9). Steps,
one commit each:
1. Model and `cxxman-gen`: `[page]`, `[[page.param]]`,
   `[[page.history]]`, `[program]`, `data/synopsis/`, with the §5.8
   linter rules and budgets.
2. STYLE.md §12 "Pages": the voice and rules for each section, with the
   seed pages as reference.
3. The page renderer (§4.11), `--page`, `--view` / `view`, `--card`.
4. `-S/--section` (and its completion values).
5. `-k`, `-f`, `-w`, and the `cxxman 3 sort` hint.
6. JSON: `page` and `synopsis` keys on cards and index names (additive,
   `schema` stays 1); update `docs/JSON.md`.
7. Finder: Ctrl-G (Ctrl-P/N already move, §4.6).
8. `[program]` build-and-run in the snippet pipeline, on three compilers.
9. Content: full pages and `[program]` for the five seed cards, and
   hand-written `data/synopsis/` entries for their names; every fact
   verified per CLAUDE.md (`unverified:` in the commit otherwise).
10. `docs/EDITORS.md`: Vim/Neovim `keywordprg` (`K`), Emacs, a VS Code
    task; `--completions` scripts gain the new options.

*Done when:* every page golden passes at 60/80/100; every seed
`[program]` runs and matches its output on GCC, Clang and MSVC in CI; the
linter rejects a callable card without `returns`/`throws`; a page
renders in ≤ 10 ms like a card; and the owner has read `cxxman sort
--page` and `cxxman vector::erase --page` and judged each at least as
useful as `man 3 malloc` is for C.

**M7 — Update, installers, release pipeline.** ✅ 2026-12-04. SHA-256, HTTP, discovery,
SemVer, `update` and its aliases, all apply paths (§9), the Inno Setup
port, `install.sh`/`uninstall.sh`, and `release.yml` per §11.3.
*Done when:* tag `v0.9.0` publishes every asset with its sidecar; a faked
older version self-updates on Windows (installed + portable) and Linux;
and a corrupted checksum gives exit 4 with nothing changed.

**M8 — Upstream tracking.** ✅ 2026-12-05. Probe cppreference (§6.1), then the six
scripts (§6.2, including `sync_synopsis.py`), `upstream.yml`, a first
`sync_index.py` run that fills `since` in `names.tsv`, and a first
`sync_synopsis.py` run that fills `data/synopsis/` for every header.
*Done when:* `report.py` produces a correct report on the seeds; a
manually edited lock row shows up as stale; the workflow opens the
issue on a test run; and at least 95 % of index names have declarations
(`--coverage` decl column), so `cxxman malloc` and `cxxman std::erase`
show their SYNOPSIS offline.

**M8.5 — Browse and view.** ✅ 2026-12-10. The owner's UX requests after using v0.9:
1. *Card ↔ page in the pager.* `p` in the pager switches between the
   card and the page of the same name, keeping the reading position at
   the nearest section. The card stays the default view (one screen,
   the fast answer); `view = "page"` in the config (§7.5) already makes
   the page the default for whoever prefers it. The pager's footer
   shows `p page` / `p card`.
2. *Keep what was read.* The pager stays on the alternate screen (clean
   scrolling and search, like `man`), but on `q` from a direct command
   (`cxxman vector --page`) it prints the screen that was last shown to
   the normal buffer, so it stays in the scrollback. Not when returning
   to the finder. Config `pager_keep = "screen"` (default) or `"none"`.
3. *Scopes in the finder.* A scope bar under the prompt: `All · Names ·
   Headers · Recipes · Compares`; Ctrl-T cycles it (the `<`, `#`, `=`
   prefixes stay as shortcuts). In Headers, Enter opens the header's
   names as a list (Backspace on an empty query goes back); All stays
   the mixed list it is today.
4. *Sorting.* Ctrl-R cycles the list order: relevance (default with a
   query), A–Z (default without one), Z–A, by standard (`since`, newest
   first). The current order is shown in the status line. CLI:
   `--list` and `-H` take `--sort name|-name|since|-since`.
5. *Miss log.* Config `log_misses = "<path>"` (off by default): every
   lookup that ends in a miss or a did-you-mean appends one line to that
   file in the `docs/LOOKUPS.md` format (date · name · `?` · `search`),
   for the owner to edit and copy into the log. Append only; the file
   is never read, so the config stays the only runtime file read.
*Done when:* scripted-key tests cover `p`, Ctrl-T, Ctrl-R and the header
drill-down; a golden covers `--list --sort`; quitting `cxxman vector
--page` with `q` leaves the last screen in the scrollback in WT, conhost
and one POSIX terminal; a unit test covers the miss-log line; GUIDE.md
and `--help` describe all of it.

**M9 — Tier A content (≈ 150 cards, each a full card + page with
`[program]`).** ✅ 2026-12-11. See §12.2. Every card ends with
`verified` set and is accepted into `upstream.lock`; `sync_support.py`
fills `[support]` for C++17+ entities.
*Done when:* everything passes and the owner has spot-checked at least
1 in 5 cards with STYLE.md §6. The lookup score moved to M11 (§14).

**M10 — v1.0.0.** ✅ 2026-12-11. README (screenshots of the card, finder and compare;
install; usage; why not cppreference/cppman; contributing), CONTRIBUTING.md
(written early, 2026-12-05, with `docs/GUIDE.md`: M10 brings them up to date),
the v0.3.1 upgrade test, and the `v1.0.0` tag.
*Done when:* the README shows the screenshots, `v1.0.0` is released as
"Latest", and the v0.3.1 upgrade test passes against it. The lookup
score moved to M11 (§14).

**M10.6 — Evidence (before the rest of M11).** Every claim on a card gets
a source and, where it can be tested, a proof (§5.10, §6.7). M11 is
paused until this is done: each card added now only adds claims nobody
can check.

Why: all 247 cards say `verified`, but `accept.py` only stamps the date
and the revision. The last audit checked complexity, `since`, badges and
history from knowledge, not page by page. Most of what the audits of
2026-12-11 and 2026-12-17 corrected was in gotchas and descriptions;
`since` already agrees with cppreference on the 145 function, algorithm
and member cards compared so far.

1. *Repairs.* These do not depend on the method.
   - `sync_synopsis.py` shows the newest form of an overload with the
     `since` of its first form and drops the marks of the older row: 75
     declarations (43 names, e.g. `search_n`, `find`, `lower_bound`) read
     as `constexpr` since C++98. Keep the older row's marks; when
     `constexpr` first appears in a later row, the mark is that row's
     standard. Regenerate and read the `git diff`.
   - Add `check_facts.py` (§6.2) and fix what it finds. Known: `unique`
     lacks `parallel C++17`; `formatted_size` and `make_format_args` lack
     `constexpr C++26`. Class, trait and constant cards have not been
     compared yet.
   - `sample`: the single-pass gotcha is `ub`, not `warn` (§6.7).
   - Remove `verified` from all 247 cards. Keep the `upstream.lock` rows:
     `check_drift.py` needs the revision as its baseline. Do not run
     `accept.py` again before step 3.
2. *Pilot, by hand, no tooling.* Ten cards that had a known false claim,
   taken from before the fix into a scratch directory outside the repo:
   `search_n`, `string::erase`, `views::istream`, `ranges::range` at
   `3f01319`; `views::keys`, `views::transform`, `deque`,
   `string::starts_with`, `equal`, `cout` at `a6bf2b2`. One agent runs
   §6.7 steps 1–2 on every gotcha, returns, throws, invalidates,
   complexity and notes line; another is the judge. Neither may read the
   git history, CHANGELOG.md, this milestone or `context/`: the answers
   are there. Then run the same steps on the same cards as they are now,
   to see how many right claims get rejected.
   Rescue (§6.7) is part of the method: a right claim counts as rejected
   only if it ends up deleted or parked.
   Report: false claims caught (of 10), right claims deleted and parked,
   time per card, and every case where the key itself looks wrong.
   **Stop here and show the owner.** Go on only with the owner's yes;
   the bar is at least 9 of 10 caught and at most 1 in 10 right claims
   rejected. Below it, change the method and repeat.
   *Done 2026-12-18:* 10 of 10 caught, 21 of 21 planted claims stopped,
   no right claim deleted or parked. The owner said go on (2026-12-22),
   with the method changes in the §14 row of that date.
3. *Gate.* One commit each:
   - `cxxman-gen` parses and lints `data/evidence/` (§5.10), with
     fixtures for every error;
   - proofs are built and run in the snippet pipeline: one executable per
     card and standard, one function per proof, so CI stays inside its
     time limit; `rejects` as must-fail compiles;
   - a CI job `linux-clang-libcxx` (Clang with `-stdlib=libc++`, the flag
     passed to the snippet build too), and a `skip` key `libcxx` for
     Clang with libc++ outside Apple;
   - `data/evidence/parked.toml` with its linter rules (§5.10);
   - `evidence.py` (§6.2; probe eel.is first, as §6.1 did for
     cppreference, and record how it is read in §14), its report section,
     and `accept.py` refusing a card whose evidence is missing or stale.
   *Done 2026-12-22.* The `linux-clang-libcxx` job's first run failed
   on what libc++ 18 lacks or rejects; those snippets carry `libcxx`
   skips with the cause. Then: 0 of 263 cards, recipes and compares have complete
   evidence; 2886 claim fields have none.
4. *Gotchas.* All 568 on cards (127 `ub`, 363 `warn`, 78 `perf`) and the
   30 in recipes, header by header, one commit per header. Delete what is
   contradicted, rescue or park what is only unproven (§6.7). After every
   two or three headers, offer the owner a session of ten `ub` claims.
   Each header's report to the owner gives the tokens it took, split
   into provers, judges and rescue, next to its claim count.
5. *Release 1.1.0*, once every gotcha has evidence or is parked, the
   owner has read at least 30 `ub` claims (three sessions) and the parked
   list, and CI is green. It ships the cards added since 1.0.0: their
   riskiest lines are proven, and readers do not wait for step 6. The
   owner tags and pushes.
6. *Everything else*, in this order: returns, throws, requires,
   invalidates, complexity, history, notes, params, signature notes,
   description, summary, compare rows. A card gets `verified` back
   through `accept.py` once its evidence is complete; when all have it,
   a missing `verified` turns from a linter warning into an error.

*Done when:* every card has complete evidence and a `verified` date set
by the new `accept.py`; changing one word of a claim fails the lint;
`evidence.py check` passes on the cache; the proofs pass in CI on
libstdc++, libc++ and the MSVC STL; `check_facts.py` reports nothing; and
1.1.0 is released as in step 5.

**M11 — Tier B: every header (≈ 600 cards, plus recipes/compares as
gaps show up).** Paused at 247 cards for M10.6. A new card lands with its
evidence complete. Work header by header in the §12.2 order, one header
per commit, with minor releases as batches land. Cards that touch a
future M10.5 page (`<format>`, `printf`, `<iterator>`) keep that
material short instead of putting a specifier or invalidation table in
notes or gotchas; M10.5 adds the `see_also` links.
*Done when:* every header in the index has a header file and its Tier B
cards, and the lookup score (§12.3) is ≥ 80 % over a log of at least 100
lines.

**M10.5 — Topic and language pages (after M11).** `kind = topic` for
what is looked up like a name but is not one: `printf` format
specifiers, the `std::format` spec mini-language, iterator categories,
iterator invalidation per container, exception-safety guarantees, the
rule of zero/three/five, value categories. `kind = language` for
lambdas, structured bindings, `constexpr`, range-for, … (moved from
§13). Same card + page layers, plus a two-column `[[row]]` table; cards
link to them with `see_also`; `-s` and the finder find them. It comes
after M11 unless the lookup log shows topic or language misses first
(§12.3), which move it ahead.
*Done when:* 10 topics and 10 language pages pass like cards, and
`cxxman -s "format specifier"` finds the printf/format topics.

**M12 — Tier C: full coverage.** The remaining names, with shared cards
via aliases. This is ongoing, driven by `--coverage` and the weekly
upstream report.

### 12.2 Coverage tiers

The goal is **every name in every standard header**, delivered in order
of usefulness so every release is good, not half-done.

- **Tier A (≈ 150):** the containers (`vector` `array` `string`
  `string_view` `map` `unordered_map` `set` `unordered_set` `deque` `list`
  `span` `pair` `tuple`) and their key members; the top ~30 algorithms;
  `optional` `variant` `any` `expected`; `unique_ptr` `shared_ptr`
  `make_unique` `make_shared`; `move` `forward` `swap`; `function`;
  `chrono` basics; `filesystem` basics; `format` `print`; `thread`
  `jthread` `mutex` `lock_guard` `scoped_lock` `atomic`; `accumulate`
  `reduce` `iota`; `to_string` `stoi` `from_chars`; the common ranges
  views; `<random>` basics; and the `iostream`/`fstream`/`sstream` basics.
- **Tier B (≈ 600):** the principal entities of **every** header. Header
  order: containers → `<algorithm>` `<numeric>` `<ranges>` → strings and
  text (`<string>` `<string_view>` `<charconv>` `<format>` `<print>`) →
  `<memory>` → `<utility>` `<tuple>` `<functional>` → `<chrono>` →
  `<filesystem>` → I/O → concurrency (`<thread>` `<mutex>` `<atomic>`
  `<condition_variable>` `<future>` `<latch>` `<barrier>` `<semaphore>`
  `<stop_token>`) → `<type_traits>` `<concepts>` → `<iterator>` →
  `<random>` → `<regex>` → errors (`<exception>` `<stdexcept>`
  `<system_error>`) → `<limits>` `<bit>` `<numbers>` → C compatibility
  (`<cmath>` `<cstring>` `<cstdlib>` `<cstdio>` …) → C++23/26 (`<expected>`
  `<mdspan>` `<flat_map>` `<flat_set>` `<generator>` `<stacktrace>`
  `<hive>` `<inplace_vector>` `<simd>` `<meta>` `<contracts>`
  `<debugging>` `<text_encoding>` …).
- **Tier C (the rest, ≈ 1,700 names):** obscure members, macros,
  specializations. Many share one card through `aliases` (all `is_*`
  primary type traits on one card; the `FLT_*` macros on one card), so
  there are far fewer files than names.
- An index name is **covered** when it is a card id or alias.
  `--coverage` shows covered/total per header, with the most uncovered
  first.

### 12.3 Lookup log: measuring "useful like `man`"

Usefulness is measured, not assumed. `docs/LOOKUPS.md` is the owner's
log of real lookups made while writing C++ (one line each: date, name,
question, the section that should answer it) and the agents' check
results (`→ ok`, `→ partial`, `→ miss`, with the commit).

- **Score:** `ok / lines` over the last 100 lines. Target ≥ 80 % for
  M11; report it in every content milestone's
  "Mark … done" commit.
- **Priority:** within a tier, write first the cards, sections, topics,
  recipes and compares that log lines ask for; a name that appears in
  the log jumps ahead of the §12.2 header order (Tier B/C names
  included). A section that is often asked for but not required by
  §5.8 is a reason to propose making it required (a §14 row).
- **Parked claims** (§6.7): a log line that a parked claim would answer
  moves that claim to the front of the search for evidence.
- **Agents:** read `docs/LOOKUPS.md` before planning content work; never
  add, edit or delete the owner's lines; only append results. When asked
  "what next?" during content milestones, rank by log misses first.
- Until M6.5 lands, sections cannot be checked with `-S`; check by
  reading the card and mark `partial: needs page` where the answer
  needs a page section.

---

## 13. Later (not v1)

- Running every card snippet (not only `[program]`, §5.8) against an
  expected output.
- `CXXMAN_PATH`, the `mandb` of cxxman: user, team and third-party (fmt,
  Boost, your own project) TOML directories compiled by
  `cxxman-gen --user` into one binary cache file mapped at startup, so
  card parsing stays out of the runtime. Needs a CLAUDE.md change (a
  second runtime file read): owner's call.
- Custom themes in the config file.
- Mouse support and bookmarks/history ("recent" first) in the finder.
  History needs a second runtime file read (CLAUDE.md change): owner's call.
- Editor integrations on `--json`: a Neovim plugin (`K` on a symbol) and
  a VS Code hover extension.
- Scoop, winget and Homebrew manifests (alongside §11.4, not instead).
- `std = auto`: take `-std=` / `/std:` from the nearest
  `compile_commands.json` so `--std` follows the project. Needs a
  CLAUDE.md change (a second runtime file read): owner's call.
- An Indonesian content translation (`data/i18n/id/`) once English
  content is stable.

## 14. Decisions log

| Date | Decision | Why |
|---|---|---|
| 2026-11-26 | Rewrite in C++20; drop the Python scraper | Startup speed, single binary, owned content |
| 2026-11-26 | Curated TOML content, not cppreference text | Brevity needs our own wording; cppreference is CC BY-SA |
| 2026-11-26 | Snippets compiled in CI on 3 compilers | Main guard against wrong content |
| 2026-11-26 | Name index from the legacy catalog | All 2,496 names resolve from day one |
| 2026-11-26 | Self-update + installers kept; v0.3.1 asset names unchanged | Existing users upgrade via their own `self-update` |
| 2026-11-26 | Network only in `update`; OS tools (WinHTTP/curl/tar) | No runtime dependencies; privacy |
| 2026-11-26 | Data embedded; no separate data packs | One artifact to verify |
| 2026-11-26 | Coverage goal: every name, in tiers A/B/C | Each release is good, not half-done |
| 2026-11-26 | Same repo; old code on `legacy-python` | Keeps stars, history and the update channel |
| 2026-11-26 | Upstream tracking with maintainer-only stdlib Python + weekly issue | HTML scraping is a poor fit for C++; never ships; no prose stored |
| 2026-11-26 | Interactive finder, recipes, compares, support data in v1 | The features that save developers the most time |
| 2026-11-26 | Built-in pager instead of `$PAGER` | Same behavior on Windows |
| 2026-11-26 | Config: flat key = value subset, hand-parsed | The only runtime parsing; tiny and fast |
| 2026-11-26 | `dev` preset: platform default generator, Debug, `CMAKE_COMPILE_WARNING_AS_ERROR`; shown version = `project(VERSION)` + `CXXMAN_VERSION_SUFFIX` | Works on every CI runner without a vcvars step; warnings never pile up; the release check compares the tag with `project(VERSION)` alone |
| 2026-11-26 | M0 CI also runs `ctest` (except the x86 build-only job) | One version smoke test costs nothing and keeps `ctest --preset dev` meaningful |
| 2026-11-26 | `names.tsv` import rules: a row per topic and alias; a missing header is taken from another entry with the same `source_path` (203 entries), else the entry is dropped (21); `<>`, `()` and `(std::X)` overload markers are stripped; exposition-only names (`boolean-testable`) are dropped; one row per (name, header, url); legacy kind `unknown` becomes empty; first line holds the column names | The legacy catalog had 224 entries without a header, not one (§5.6), and display-only name forms |
| 2026-11-26 | Hand rows in `names.tsv`: `vector::clear`, `vector::pop_back`, `getline`, `istringstream` | The seeds' `see_also`/`uses` name them and the legacy catalog lacks them |
| 2026-11-26 | `Kind::Unknown` for index names without a kind; never valid on a card | 460+ legacy names have no kind |
| 2026-11-26 | Enum spellings live once, in `src/model/model.hpp`; `gen/schema.hpp` includes it | One list per enum (§6.5) |
| 2026-11-26 | Snippets compile in a nested CMake project (`cmake/snippets`), configured and built at build time by `cmake/check_snippets.cmake`, one object library per standard | The snippet list only exists after `cxxman-gen` runs |
| 2026-11-26 | The linter resolves `see_also`, `uses`, compare subjects and header-file groups, not class `member_group` names | Member groups list member names (`at`, `operator[]`) that are not lookup keys |
| 2026-11-26 | M1's `data.cpp` holds the tables, the key table and the changelog; the search postings come with M3 | The postings layout depends on M3's scoring |
| 2026-11-26 | `cxxman-gen` always lints; `--check` also prints the warnings | Keeps §7.3's command line and makes warnings visible in the build |
| 2026-11-27 | macOS CI runs on `macos-15` (arm64, Xcode 16.4, AppleClang 17) instead of `macos-14` (§11.1); `actions/checkout@v7` | GitHub retired all macOS 14 images on 2026-11-02; checkout v4 runs on the deprecated Node 20. AppleClang 15–16 (§7.1) is no longer tested in CI; the x64 release build (M7) needs `macos-15-intel` |
| 2026-11-26 | Recipe `split-string`: second gotcha shortened to "views::split over a string literal keeps its '\0': use string_view" | It was 74 characters; the budget is 72 |
| 2026-11-27 | Resolution (§3.4): an exact name, card or index, wins and lists same-named members of classes on an `also:` line; a bare name that only classes have is ambiguous (exit 2) with two or more classes and opens directly with one; `X::name` counts as a member only when `X` is a class, so `ranges::sort` is not one | Rule 3 only covered a free-function *card*; index names like `std::erase` need the same treatment |
| 2026-11-27 | Did you mean: the scorer also tries the part after the last `::`; suggestions score ≥ 150 and within 100 of the best; a card shows its shortest key | `emplce_back` must find `vector::emplace_back`; without the window, loose subsequence matches crowd out the one-typo hit |
| 2026-11-27 | Index-only names: header and URL; a name in several headers lists up to 8 (two columns when they fit, else stacked); URLs are never wrapped, so they may pass the width | A wrapped URL is no longer clickable |
| 2026-11-27 | Card layout details: notes that do not all fit go on their own line indented 6; example comments align after the first code line when all fit, else go above the code; code wider than the card wraps at a space with 4 more spaces; badges that do not fit go to line 2, right-aligned; ASCII symbols are `x` `!` `~` `\|` `...` | §4.3 states the aligned case only; a 72-character line at width 60 must still be correct |
| 2026-11-27 | "No entry" and ambiguity messages go to stderr, without color | Errors start with `cxxman:` (§4.5); stdout stays clean for pipes |
| 2026-11-27 | Options of later milestones are recognized and fail with "not available yet"; M2's `--help` is a short version that M4 replaces | Typos still get a "did you mean"; `--help` ≤ 40 lines is M4 work |
| 2026-11-27 | `--width` is clamped to 60–100; when stdout is not a terminal, `COLUMNS` and then 80 are used | The layouts are designed for that range |
| 2026-11-27 | The config file also accepts bare words for strings (`theme = light`); on POSIX, no locale variable set counts as UTF-8 | Friendlier than strict TOML; modern terminals are UTF-8 |
| 2026-11-27 | Model structs give every member a `{}` default | Designated initializers in tests and code stay free of `-Wmissing-field-initializers` |
| 2026-11-27 | Goldens are `tests/golden/<case>[.<width>].txt` holding the command, exit code, stdout and stderr, with ESC shown as `\e`; `.gitattributes` keeps them LF | One file shows everything a case does; readable diffs |
| 2026-11-27 | Startup measured on Windows (Release): `cxxman sort` lives 8.6 ms (median of 100), of which 8.2 ms is the cost of any process (`--version`) | §1.2 asks for under 10 ms; process creation dominates on Windows |
| 2026-11-27 | Task search (§8.3): one tokenizer (`src/search/tokenize.hpp`) for the generator and the query: lowercase ASCII words split at anything but letters and digits, minus a short stop-word list that includes `std`. Per document, each query word counts its best match once (id/alias/compare subject 30, tag word 15, summary/title word 8, prefix of ≥ 3 letters 5); a query equal to a whole tag adds 25 once; index names score 10 per exact name word (no prefixes); the ×1.5 applies to all. Stored scores are doubled so the factor stays an integer | §8.3 says "sum over the query tokens" without saying whether one word can score in several fields; counting the best match keeps a word that sits in id, tags and summary from outweighing two matched words |
| 2026-11-27 | Search postings: a sorted `Term` table (word or whole tag → target, field, index). Index names that a card covers get no postings; one index name in several headers is one result, shown with its first header and "in N headers"; index names show "no card yet" | Results stay one line per thing a user can open; no duplicates for `erase` in 7 headers |
| 2026-11-27 | Discovery lists work on the *known names*: every (name, header) of the index plus cards missing from it (`vector::erase`); a card lends its kind and `since` when the index has none and the header matches. `-H` shows the header file's groups and puts every other name under "Other" ("Names" when there is no header file). `--list --since S` means S or later; `--new S` means exactly S, and with no names it exits 1 ("no names known for C++23 yet") until M8 fills `since`. `--coverage` sorts by uncovered count; `--missing <header>` also works without `--coverage` | The index lacks most `since` values and some carded names; these keep every listing consistent with the cards |
| 2026-11-27 | `--header H` shows header H alone and filters `--list` with it; `--kind` and `--since` only filter `--list`; two discovery actions together are a usage error. All discovery layouts live in `render/lists.cpp` (no separate `header.cpp`). Name columns size to the widest name up to a cap (search 24, `--list` 32); a longer name pushes the rest of its own line | One flag for both meanings of "header" in §3.1; one long name must not widen every line |
| 2026-11-27 | Card modifiers: `-e`, `--sig`, `-b`, `--include` and `--url` (later `--copy`, `--web`, `--json`) pick one output, so two of them are a usage error; `--support` adds the support line to the full card (between the complexity line and `see:`), and says "no support data yet" when the card has none. Modifiers need a card name. On an index-only name, `--include` and `--url` work when the name is in one header (several headers: exit 2, pointing at `cxxman <name>`); the others exit 1 with "has no card yet" | §3.2 lists the modifiers without saying how they combine; §4.3 shows `--support` as a line on the card |
| 2026-11-27 | `-e` prints the title line and every example with code never wrapped (comments go above when they do not fit); `--sig` prints the title line and the signatures; `-b` is `name <header> — summary`, cut to the width with `…` | Unwrapped code can be copied as is |
| 2026-11-27 | `--std` marking: a badge's standard is the `C++NN` at its end (`constexpr C++20`); the card's own `since` badge is marked but never hidden; `⚑` is `!` in ASCII; the `--strict` line goes after the gotchas and names the oldest standard that was hidden | §4.3 says badges are marked without saying how a badge's standard is known; hiding the whole card would hide the name the user asked for |
| 2026-11-27 | `-H` leaves out `ranges::X` when `X` is a name of the same header, and adds one dim line `+ N ranges:: versions of the names above (cxxman --list --header H)`; the footer count still covers every name | `<algorithm>`'s "Other" drops from ~65 to ~27 lines at 80 columns; the card of `X` covers `ranges::X` through its aliases, and nothing disappears without a note |
| 2026-11-27 | `--help` lists every v1 command, including those of later milestones, which say "not available yet" until they land; `--changelog` prints `cxxman <version>`, a blank line and the embedded section as written | The help text is written once; the section's heading is stripped by the generator |
| 2026-11-27 | `--json` (schema 1, `docs/JSON.md`): every key always present (`null` / `[]`); `--std` and `--strict` are ignored because every item carries `since`; every result, misses and an unknown `-H` header included, is one document on stdout with the usual exit code, and only usage errors stay text on stderr; works with a name, `-s` and `-H` only (not yet `--list`, `--new`, `--coverage`); pretty-printed, whitespace not part of the contract; bad UTF-8 bytes become U+FFFD | An editor plugin parses one document and reads the exit code, never two formats; `--std` is a display choice a client can apply itself |
| 2026-11-27 | OSC 8 links: a span carries an optional URL and `paint()` wraps it only when color is on. Linked: card titles, names with a card (members, `see:`, search, `-H`, `--list`, `--new`) to their page, header names to `header/<name>` (the legacy catalog's header pages), and the `--web` hints. `hyperlinks = always` links wherever color is on, pipes included; `never` and `--no-hyperlinks` turn links off; `auto` needs a terminal on stdout that §4.7 lists. Recipes and compares get no link | They have no cppreference page; a link in plain text would only add escape codes a pipe did not ask for |
| 2026-11-27 | `--web` and `--copy`: `app::run` only records the request in `Output` (`open_url`, `clipboard`) and `main()` carries it out, so goldens show `--- open <url>` / `--- clipboard`. `--web` opens only `https://en.cppreference.com/` URLs made of letters, digits and `/_.-%#~`; it also works with `-H` (the header page). On Linux, after `xdg-open`, WSL (`WSL_DISTRO_NAME` set) also tries `wslview`, then `explorer.exe`, whose exit code is ignored. `--copy [N]` copies example N's code (data order, `--std` ignored), with CRLF on Windows; without a clipboard tool it falls back to OSC 52 only when stdout is a terminal, else exits 1. A browser that cannot be opened prints the URL and exits 1. `sys::run` (posix_spawnp) is POSIX-only until M7 needs CreateProcessW | A stock WSL Ubuntu has none of `xdg-open`, `wslview`, `wl-copy`, `xclip`, `xsel`; the `-H` footer already advertises `cxxman -H algorithm --web` |
| 2026-11-28 | Built-in pager: any text output may be paged, not only the §4.8 examples; `auto` pages when the output has at least as many lines as the terminal has rows, `always` whenever stdout is a terminal; never `--json`, `--copy` or a pipe. `app::run` only sets `Output::page` and `main()` pages. It uses the alternate screen (the text is gone after `q`; `--pager never` keeps it in the scrollback) with line wrap off, so lines wider than the window are cut. Keys beyond §4.8: arrows, Enter, Home/End, `d`/`u` half a page, Esc and Ctrl-C quit; a status line shows the position and a short key help. Search ignores ASCII case and colors; a line with a hit is drawn without colors and the hits in reverse video. Keys are read from `CONIN$` / `/dev/tty`, so redirected stdin still works. Windows maps `ReadConsoleInputW` virtual-key codes (no VT input mode); POSIX uses `term::decode`. Restore paths: the RAII `term::Tty`, fatal signals (restore, then the default action) on POSIX, and the console control handler, the unhandled-exception filter and `SIGABRT` on Windows | `less` without `-X` behaves the same; a colored hit would need the escape codes re-split; `term::Tty` is the interface M5's finder and its fake terminal reuse |
| 2026-11-28 | Completion: `--completions bash\|zsh\|fish\|powershell` prints a script that completes the few-word values itself (`--color`, `--pager`, `--theme`, `--std`, `--new`, `--since`, `--completions`), nothing after free-text options (`--width`, `-H`, `--kind`, ...; PowerShell then falls back to file names), and asks the hidden `--complete <prefix>` for the rest. `--complete` lists the options (short ones too, sorted) when the prefix starts with `-`, else every card and index name starting with the prefix, ASCII case ignored, one per line, with a typed `std::` kept; the prefix may be empty. It is never in `--help`, never a "did you mean" hint, and never paged. bash completes the whole word before the cursor and drops the part up to the last `:`, because `:` breaks words in bash | Names come from the compiled key table, so completion never lags the cards; static scripts stay short and need no update when content grows |
| 2026-11-28 | Finder candidates (`tui::FinderModel`): one line per card, recipe, compare and index name without a card (once, however many headers); an index name a card covers is found through the card. Each item scores its best key (id, alias, name; a typed `std::` is dropped). Ties: cards, then recipes and compares, then names, then the shorter and the alphabetically first. Headers appear only after `<` (a closing `>` is ignored). An empty query lists every item, cards first; a query with a space inside uses task search, up to 100 hits. The 2 ms benchmark (§10) is asserted only in optimized builds, since CI runs Debug: MSVC Release measures 0.3–0.7 ms per query over 3,234 keys | §4.6 names the sources, not how they collapse into lines; a Debug build is 5–10× slower and would make the check meaningless |
| 2026-11-28 | Finder layout: side by side in a box at 100+ columns, the list `width − 65` wide (30–44) so the preview keeps the 60 columns cards are made for; at 60–99 the preview goes below the list (two fifths of the rows for the list) without a box, at full width; under 60, or under 8 rows, the list alone. Tab flips that choice. Rows: `▌` (`>` in ASCII) marks the selection, `#` a recipe, `=` a compare; then the name and `<header>`, `recipe`, `compare` or, for headers, the name count. The prompt line shows `C++NN ·` while Ctrl-S has set a standard, then matches / all. The help line drops whole items that do not fit; Ctrl-O is not listed. Preview lines wider than the cell are cut. Recipes and compares preview their title (and summary) until M6 renders them. Ctrl-E switches the preview to the examples; Ctrl-S cycles none, 11 … 26 | §4.6's mock is at 100 columns; these keep the list readable and every card layout within the widths it is tested at |
| 2026-11-28 | Finder session: `cxxman` without a name opens the finder when stdin and stdout are terminals and `interactive` is on; display options alone (`cxxman --theme light`) still open it. If the terminal cannot be opened, it exits 2 with a message. Enter pages the selection as `cxxman <name>` shows it (its examples after Ctrl-E) at the terminal width (60–100); `q` returns with the query kept. Ctrl-O prints the same text after the terminal is restored. Ctrl-Y copies example 1 of a card, falling back to OSC 52 (the finder always has a terminal); Ctrl-W opens the page of a card, name or header. Their results show once in place of the key help. `app::run` only records `Output::finder`; `tui::session` takes the clipboard and browser as callbacks | Keeps `app::run` and the finder testable without a terminal; options are not names, so they need not turn the finder off |
| 2026-12-03 | `-r <words>`: the recipe whose id the words spell (`split string`, `Split-String`), else the best recipe in a task search over the words; a miss exits 1 and lists the recipe ids. `--copy [N]` copies variant N (`copied variant 2 (4 lines)`); other card modifiers are a usage error on `-r` ("does not apply to a recipe"). Layout: title with `recipe` on the right, variant titles bold with their standard right-aligned, code 4 columns in; `--std` marks newer variants, `--strict` hides them with the usual hidden line; `uses:` names are links only when they have a card | Smallest rules that make §4.5's mock and `-r split string` work; a variant is the recipe's example, so `--copy` means the same thing |
| 2026-12-03 | `-c` finds a compare by: its id spelled by the words (`-c map-vs-unordered_map`, `-c smart pointers`); the compare whose subjects are exactly the names given, in any order (`std::` and case ignored); the smallest compare that has all of them; the best compare in a task search. A miss exits 1 and lists the compare ids; card modifiers are a usage error on `-c`. Table: label column as wide as the longest label, value columns at their natural width when they fit, else the widest shrink to one shared cap (left-over columns go to them from the left); no lines between rows. Stacked below 70 columns, and also when a column could not hold its longest word. Verdicts start with `→` (`->` in ASCII) | §4.5 shows one table; these rules keep every cell readable at 70-100 and never cut a word |
| 2026-12-03 | The finder previews, pages (Enter) and prints (Ctrl-O) recipes and compares as `-r` and `-c` show them, at the preview's width (so a compare is often the stacked list in the side preview). Ctrl-Y on a recipe copies variant 1 (`copied variant 1 (4 lines)`); a compare has nothing to copy and no web page. Replaces the 2026-11-28 "title until M6" rule | Same text everywhere a recipe or compare shows; a variant is a recipe's example |
| 2026-12-04 | Product direction: "`man` for C++, done better" replaces "`tldr`, not `man`". Two depths from one file: the card (default, unchanged) and the page (`--page`, man sections), plus `-S` for single sections | The owner wants man's depth (return value, errors, preconditions, notes) offline and in the workflow; the card stays the fast path, so nothing built in M1–M6 changes meaning |
| 2026-12-04 | Page prose is ours, hand-written for carded names only; breadth comes from imported declarations (§5.9), not from a cppreference text pack | A CC BY-SA prose pack would clash with `data/` being CC BY 4.0, repeat v0.3's scraper, and contradict the owner's "not cppreference in the terminal"; declarations are what man's SYNOPSIS gives |
| 2026-12-04 | Declarations are stored re-formatted to our style, credited to cppreference.com in `data/LICENSE`, in their own directory | They are interface facts (code), not prose. Not legal advice: kept separate so they can be regenerated from another source (the standard draft) if the owner decides otherwise |
| 2026-12-04 | `returns` and `throws` required on callables, `invalidates` on modifying container members, `description` on classes | They answer man's RETURN VALUE and ERRORS, the questions a card could not; required makes "every card is a full page" true by construction |
| 2026-12-04 | `[program]`: whole programs that CI compiles and runs on three compilers and checks against `output` | Beats man: the shown output is proven |
| 2026-12-04 | man aliases `-k`, `-f`, `-w`; no numeric sections | Muscle memory for free; C++ names need no sections to disambiguate |
| 2026-12-04 | New milestone M6.5 between M6 and M7; M8 also imports declarations; new M10.5 for topic and language pages; `std = auto` and `CXXMAN_PATH` stay in §13 because they need a second runtime file read (CLAUDE.md hard rule) | The schema must change before ~150 Tier A cards are written; declarations make the 99.8 % of names without a card useful offline |
| 2026-12-04 | `docs/LOOKUPS.md`: the owner logs real lookups; the score (≥ 80 % over 100 lines) is a "Done when" for M9 and drives content priority (§12.3) | "Useful like `man`" must be measured against what a C++ developer actually looks up, not against the plan's guess of it |
| 2026-12-04 | The finder's card/page toggle is Ctrl-G, not Ctrl-P | Ctrl-P/N already move the selection (§4.6, fzf/Emacs habit) |
| 2026-12-04 | Recipe `uses` lists only names that resolve today; `stoi`, `to_string`, `ifstream`, `ostringstream` and `tie` are left out because the legacy `names.tsv` lacks them | `uses` must resolve (linter); the index gap is fixed by `sync_index.py` in M8, then the names can be added back |
| 2026-12-04 | The smart-pointer compare (`-c smart-pointers`) is unique_ptr vs shared_ptr vs weak_ptr; the raw pointer from §12.1 M6 is a verdict ("observe with a raw pointer or reference; never own through one") | `subjects` must resolve to cards or index names, and a raw pointer is neither; weak_ptr is the standard non-owning choice next to shared_ptr |
| 2026-12-04 | M6.5 step 1: until the seed pages exist (step 9), a missing required page field (`description`, `returns`, `throws`, `invalidates`) is a linter warning; step 9 flips `gen::pages_required` to make it an error | The five seed cards have no `[page]` yet, and the build lints `data/`; failing the build before step 9 would block steps 2–8 |
| 2026-12-04 | The "page ≤ 70 lines at 80 columns" rule is a unit test over every card (added with the page renderer, step 3), not a `cxxman-gen` check | `cxxman-gen` does not link the renderer; the test renders the real page, so it cannot drift from it |
| 2026-12-04 | "Modifying container member" (needs `invalidates`) = a member card whose parent's header is a sequence or associative container and whose name is in a fixed list (`insert`, `erase`, `push_back`, `reserve`, `clear`, `swap`, …) | No schema field says "modifies"; a list in `gen/lint.cpp` is explicit and easy to extend |
| 2026-12-04 | The history/badge agreement rule covers `constexpr` badges only, and only on cards that have `[[page.history]]` | §5.8 names only constexpr; a missing history contradicts nothing. `parallel C++17` reads as "execution-policy overloads" in prose, so a word match would be wrong |
| 2026-12-04 | `[page].description` and `invalidates` are written as lines of ≤ 72 (the linter's budget), and the renderer joins them into one paragraph and re-wraps it to the width (changed in step 9) | Authored line breaks made ragged text at 60 columns; the budget still counts written lines |
| 2026-12-04 | Synopsis `name` matches index rows of its header after removing a leading `std::`; every row with that (header, name) gets the declarations. TOML `requires` is `Page::preconditions` in C++ (`requires` is a keyword) | Index names have no `std::`; duplicate rows (different URLs) share one table |
| 2026-12-04 | `--page` on an index-only name: title, SYNOPSIS and "No page yet. Full reference: <url>" (§4.11); §3.4 said SEE ALSO. Role `heading` added to §4.2: bold like `title`, no color | Owner: the newer text wins; both came in the same commit, so the detailed §4.11 design was kept (index names have no see-also data). Owner chose bold-only headings |
| 2026-12-04 | M6.5 step 3: `--page` is one more output choice, so `--page --web` is a usage error like `--page -e`; `--card` is additive (`--card -e` is fine) and clashes only with `--page` | §3.6 calls `--page` an output choice of §3.2; one rule for all of them |
| 2026-12-04 | Page SYNOPSIS: the declarations of the card's id, then of its aliases (same header); else the card's signatures without their notes. Items are numbered only when there are two or more, and keep their numbers when `--strict` hides some. A declaration's right side shows its standard when newer than the entry, attrs the card's badges do not already show, and `removed C++NN` | Numbers must match DESCRIPTION's (1), (2) whatever `--std` does; notes belong to PARAMETERS/RETURN VALUE on the page |
| 2026-12-04 | `--page` on a name in several headers prints the index-only card (it lists the headers); EXAMPLE PROGRAM's heading shows the program's standard before "runs in CI" | No single SYNOPSIS to show; the standard is the one fact a reader needs before pasting the program |
| 2026-12-04 | M6.5 step 4: `-S` prints the asked-for sections the item has and one "has no <section> yet" line per missing one; exit 1 when any is missing. `--page` next to `-S` changes nothing, `--json` ignores `-S` like `--page`, `--card` with `-S` is a usage error, and `-S` on a name in several headers exits 2 like `--include`. With `--std --strict`, the "hidden" line counts only the shown sections (and the title's badges when there are several) | §3.6 gives the message and exit code per missing section but not the mixed case; printing what exists and still failing keeps scripts honest |
| 2026-12-04 | M6.5 step 5: `-b` and `-f` both work on index-only names (one `std::name <header> — first declaration` line per header, the declaration joined onto one line and cut to the width); the man-section hint fires for a single digit 1–9 followed by a name (`cxxman 3` alone is still a lookup); the aliases sit on the `-s`, `-b` and `--url` lines of `--help` | `-f` is `-b`, so they must not differ; `--help` is at its 40-line budget |
| 2026-12-04 | M6.5 step 7: Ctrl-G and Ctrl-E switch each other off (one preview mode at a time); `view = page` opens the finder with the page; `^G page` is the last item of the key-help line, so at 80 columns the line stays §4.6's mock and shows from about 90 columns | Keeps `esc quit` visible on the common 80-column terminal |
| 2026-12-04 | M6.5 step 8: each `[program]` is its own executable in the nested snippet build and runs as a post-build step (`cmake/run_program.cmake`), so a wrong output fails the build like a compile error, naming the TOML file. Exit code must be 0, 10 s timeout; CR LF from Windows text-mode stdout is compared as LF; `[test].skip` applies to the program too | One pipeline for snippets and programs, on every CI job that compiles snippets; "byte for byte" would otherwise fail every MSVC run on line ends alone |
| 2026-12-04 | M6.5 step 9 seeds: SYNOPSIS leaves out the C++26 execution-policy overloads of `ranges::sort`/`ranges::unique` (their HISTORY rows went too, to fit the page) and `vector::erase`'s pre-C++11 `iterator` overloads, so (1), (2) match cppreference's numbering; M8's importer decides for all names | Those declarations are 6+ lines each; the 70-line page budget (§1.2 "Short", kept as written per the owner) left no room. Programs stay short (≈ 10 lines): 20 is a maximum, not a target |
| 2026-12-04 | Index row `vector::erase` (kind member) added by hand to `names.tsv`, like the M1 rows; the `vector` card gains the `constexpr C++20` badge (all members are constexpr since C++20) and a complexity line | A synopsis name must be an index name; the page's C++20 history row must agree with a badge |
| 2026-12-05 | M7: `--pre` reads the tags from `github.com/<repo>/releases.atom` (the highest SemVer wins), because `/releases/latest` skips pre-releases; still no API and no JSON | §9 names only `/releases/latest`, which cannot answer `--pre` |
| 2026-12-05 | M7: `--quiet` hides the progress line and the "up to date" message (an available update and errors still print) and adds `/SILENT` to the Windows setup; "up to date" prints as `up to date (cxxman 0.9.0)`; downloads follow at most 5 redirects, each on the allowlist; the progress line shows only for bodies of 64 KiB or more | Smallest reading of §9; the version tells the user what was checked |
| 2026-12-05 | M7: `net::get` never follows redirects (WinHTTP redirect policy never; curl without `-L`); `update/` follows them itself after checking the allowlist, so the allowlist is unit-tested without a network | One place decides which hosts are trusted |
| 2026-12-05 | M7 step 4: `run()` only finds and verifies the release; putting it in place is an `Output::install` request that `main()` carries out (like `--web`/`--copy`), so tests never touch real files. Windows unpacks with `%SystemRoot%\System32\tar.exe` (a GNU tar from Git earlier in PATH cannot read .zip); paths go to child processes as UTF-8 | Keeps `app::run` testable; the System32 tar is on every Windows 10+ machine |
| 2026-12-05 | M7: the v0.3 cache note's marker is `v0.3-cache-note` in the config directory; the check is two `stat`s per start (marker, cache), and the portable `cxxman.old.exe` cleanup one more | §9 asks for both; a stat is not a file read, so the CLAUDE.md "only the config is read" rule holds |
| 2026-12-05 | M7: CMake cache variable `CXXMAN_VERSION_OVERRIDE` makes a build report another version, only to try `update` by hand (M7 "Done when": a faked older version self-updates) | No hidden runtime switch in the shipped binary |
| 2026-12-05 | M7 step 6 (`release.yml`): the version check builds the binary and requires `--version` to print exactly `cxxman <tag without v>` (this also catches a leftover `-dev` suffix, which would make every released binary see its own release as an update); Release builds do not use warnings-as-errors (CI's Debug builds do); publishing uses the `gh` CLI, not a third-party action, and fails unless all ten assets and their `.sha256` exist; the setup is installed and uninstalled silently, checking PATH and `unins000.exe`; Windows builds run on windows-2025 like v0.3's | A release must never ship a self-outdating binary; fewer moving parts in the job that holds `contents: write` |
| 2026-12-04 | M6.5 "Done when": the owner delegated the `sort --page` / `vector::erase --page` judgment to the agent. Verdict: both answer what sends people to the browser (overloads, stability, comparator rule, return per case, invalidation, complexity, exceptions) and add a CI-run program and gotchas, so at least as useful as `man 3 malloc`. Fixed before marking: `vector::erase` complexity counts the destructor calls; `sort` documents `policy` and `r` (description tightened to stay within 70 lines) | The owner asked for it; the judgment and its fixes are on record |
| 2026-12-04 | M7: `release.yml` publishes every 0.x version as a GitHub pre-release, not only versions with a `-` suffix; the first stable ("Latest") release is v1.0.0 (M10). Testing an update against 0.x needs `update --pre` | v0.3.1's updater reads `/releases/latest`; a 0.9.0 marked Latest would move every v0.3.1 user from full cppreference coverage to five cards |
| 2026-12-04 | M7 "Done when": v0.9.0 (pre-release) published all 14 assets of §11.3 with sidecars and SHA256SUMS. A build reporting 0.8.0 updated to v0.9.0 with `update --pre` on Windows installed (setup ran, uninstall entry 0.9.0) and portable, each ending with the exe of the release zip byte for byte; Linux was done against v0.3.1. The corrupted checksum is proven by the `app::run` test (exit 4, no install request, "nothing was changed"), not against GitHub: `update` only accepts this repo's URLs, so a by-hand test would mean publishing a tampered asset | Publishing a broken release to test the refusal would put it in front of users |
| 2026-12-05 | M8 probe: cppreference runs MediaWiki 1.43 at the site root; pages are `/cpp/<path>` (the app's base), `/index.php?action=raw` serves wikitext and answers `If-Modified-Since` with 304, `/api.php` answers one-title queries and `list=recentchanges` but refuses multi-title queries and `prop=revisions` (HTTP 403). Method: the rendered page. Its `wgCurRevisionId` is the revision locked in `upstream.lock` (a SHA-256 of the main text when absent); the index and the declarations are read from the same HTML | One request per page gives the revision, the header tables and the declaration box; the wikitext hides most of them behind templates |
| 2026-12-05 | `tools/upstream` fetching: bodies cached gzip-compressed in `.upstream-cache/`; a page fetched less than 20 h ago is reused without a request, so a run stopped by the 600-request budget resumes where it stopped. `report.py` also trusts a cached page that `recentchanges` shows untouched since it was fetched, and `upstream.yml` keeps the cache between runs (`actions/cache`), so a weekly run costs about one request per edited page | All index pages are ~2,200 requests, over the budget; edits to templates alone are not seen this way, but drift compares revisions anyway |
| 2026-12-05 | `sync_index.py`: header pages list namespace-scope names, so index rows are matched per (header, URL) and take the listed spelling (legacy `basic_string::stoi`, `shared_ptr::make_shared`, `path` become `stoi`, `make_shared`, `filesystem::path`); `std::ranges::views` names are written `views::`; the "Range access" rows container headers repeat from `<iterator>` are skipped; typedef rows (`ifstream`) take the page of the class they name; names newer than `latest_std` are skipped and reported. `since` = the name's mark on the header page, else the oldest declaration on its own page (from the cache), else the header's standard. An empty `kind` is filled from the row's mark (`function template` in `<algorithm>`/`<numeric>` = algorithm, a class in `<type_traits>` = trait); a kind we have is kept. `--prune` removes only legacy misspellings (same page, same last name, no `std` namespace qualifier); other rows no header page lists (members, enumerators, `chrono::April`, literal names like `h`) stay and are reported | The legacy names came from page titles and URL parents; upstream's own listing is the authority for namespace-scope names, but it does not list members |
| 2026-12-05 | `sync_synopsis.py`: the declarations of the name's header that mention the name (all of the header's rows when none does); one declaration per upstream number, its newest form, with the `since` of its first form (`vector::erase(const_iterator)` is (1) since C++98), so (1), (2) match `--web` and `--std` hides nothing that existed; attributes kept: `constexpr C++NN`, `deprecated C++NN`; layout by structure (`template<…>` line, `  requires` line, then the declaration; wrap after the shallowest comma that fits, aligned after its bracket); a declaration over 6 × 76 after that is left out and reported, never squeezed. It rewrites every file, the hand-written seeds included | The budget stays as planned (CLAUDE.md: never raise limits); a consistent importer beats hand-kept exceptions that the next run would undo |
| 2026-12-05 | `check_drift.py` checks cards only: compares and recipes have no URL (their subjects and `uses` are cards or index names). `accept.py` takes `--by agent|owner` for the lock's `verified_by` and writes `verified` as a TOML date after `url`. The five seed cards were accepted on 2026-12-04: their pages had no edit since 2026-12-03 (recentchanges), so the M6.5 verification holds for the locked revisions | The lock records who checked what; accepting the seeds gives drift a baseline |
| 2026-12-05 | `sync_support.py` reads the library table of `cpp/compiler_support/<card's since>` and takes the row whose feature link is the card's page: the first version without "(partial)" for GCC libstdc++, Clang libc++, MSVC STL and Apple Clang, and the macro in the row's FTM note (else the feature-test table's row for that page and standard). Filling `[support]` is M9's | One page per standard; the row link is the only reliable key between a card and a support row |
| 2026-12-05 | `--coverage` prints one more column, `decl` (names with declarations per header), and the total line gains "N have declarations (P%)" | §5.9 asks for the column; a count is enough because its total is the cards column's |
| 2026-12-05 | The weekly report runs on a desk machine (`report.py --issue`), not on a schedule in CI; `upstream.yml` stays, by hand only. Fetch and API errors stop a check like the request budget does and are named in the report | Test runs 47467848469 and 47468403452: cppreference answered every request from the GitHub runner with HTTP 403 (pages and `api.php`), while the same requests work from a desk machine; a scheduled run would post an empty "403" issue every week |
| 2026-12-05 | M8 "Done when": `report.py --offline` on the seeds: no stale card, index and declarations in sync, a `[support]` proposal for `optional`; a hand-edited lock row (`algorithm/unique`) showed as stale; run 47468403452 opened issue #1; 2,599 of 2,687 names (96.7 %) have declarations, so `malloc`, `filesystem::path`, `make_shared` show SYNOPSIS offline. CI run 47467549406 green on five jobs | The milestone's checks, on record |
| 2026-12-05 | `docs/GUIDE.md` (every feature, for users) and `CONTRIBUTING.md` (goals and direction, design in brief, developer workflow) written before M10, at the owner's request; README links both | The app's features are complete after M8; only content grows in M9, so the guides stay true. M10 updates them with the screenshots |
| 2026-12-05 | New milestone M8.5 (browse and view) before M9, from the owner's requests: card ↔ page switch in the pager, the last screen kept in the scrollback on quit, finder scopes and sorting, `--sort` for `--list`/`-H` | The owner asked for them after using v0.9; M9 waits on the lookup log anyway, so features first keeps both moving |
| 2026-12-05 | The card stays the default view; the page is one key (`p`) or one config line (`view = "page"`) away | The card answers the common lookup in one screen without a pager; making the page the default would page almost every lookup. Both views stay first-class |
| 2026-12-05 | On quit, the pager prints the last shown screen to the normal buffer (`pager_keep = "screen"`), not the whole text and not nothing | Nothing loses what was read (the owner's complaint); the whole text floods the scrollback for `-e`, `--list` and big `-H`; leaving the alternate screen out breaks clean scrolling and search |
| 2026-12-05 | `log_misses` (from §13) moves into M8.5 as a config key, not a hidden flag; finder history and editor plugins stay in §13 | The lookup log is M9's bottleneck and misses are its most useful lines; a config key logs every miss without remembering a flag. History needs a second runtime file read (owner's call); editor plugins sit on the existing `--json` and add more after v1 |
| 2026-12-10 | `p` keeps the place by section: card parts are marked with the page section they stand for, and the pager goes to the same section or the nearest one before it in page order | Line numbers mean nothing across two layouts; sections are what both views share. A card has no DESCRIPTION, so reading it on the page lands on SYNOPSIS, its nearest part |
| 2026-12-10 | Every quit key (q, Esc, Ctrl-C) keeps the last screen, not only `q`; the pager's status line says `space b scroll` (was `space b page`) | One rule for leaving is easier to remember; "page" next to `p page` would mean two things |
| 2026-12-10 | Finder scope bar: the current scope in brackets as well as color; Ctrl-T drops a typed prefix (`<`, `#`, `=`) and moves on from the scope it gave | §4.10: no information by color alone. A prefix left in the query would override the new scope and Ctrl-T would seem to do nothing |
| 2026-12-10 | Enter on a header lists its names (drill-down) instead of paging its index; Ctrl-O still prints the index. In the drill-down a card stands for its aliases (`sort` covers `ranges::sort`) | The owner asked for browsing a header's names; the index stays one key away. One line per card matches the rest of the finder |
| 2026-12-10 | A–Z ignores ASCII case and is plain byte order otherwise (`_1` comes before `abort`); with a query, A–Z/Z–A/newest sort every fuzzy match, weak ones too | The smallest rule that is predictable; filtering weak matches is the relevance order's job |
| 2026-12-10 | `--sort since` is oldest first and `-since` newest first (like `name`/`-name`); the finder's standard order is newest first; names with no known standard go last in both; `--sort` with `--json` is a usage error | One sign rule on the CLI; the finder offers the order people browse by (what is new). JSON keeps one stable order for programs |
| 2026-12-10 | The miss log also takes `-s` without results, `-r`/`-c` without a match (section `recipe`/`compare`) and each missing `-S` section (that section); not the finder, ambiguous names or names without a card. The path is used as written (no `~`); a write failure is one warning | Each is a lookup cxxman could not answer, which §12.3 values most; a finder query is typing, not a lookup. No path rewriting keeps the one rule simple |
| 2026-12-10 | `sync_synopsis.py`: a declaration's `since` is never older than the name's own `since` in names.tsv (nor the header's standard) | A page can leave a mark out (`copy`'s box shows `copy_if` unmarked, so it came out as C++98 while the algorithm list says C++11); no overload can be older than its name |
| 2026-12-11 | `sync_index.py`: a name's `since` is never older than its header's standard, whether it comes from a mark on the header page or from the name's own page | `<stdatomic.h>` (C++23) marks `atomic_int` and the rest C++11, the year they came to `<atomic>`; 76 rows said C++11 |
| 2026-12-11 | The lookup score (≥ 80 % over 100 lines) is a "Done when" of M10, not M9; M9 closes on its content, CI and the owner's spot-check | 100 real lookups take weeks to log, and the score asks whether the tool is "useful like `man`": a question for v1.0.0, not for one content batch. The owner's call |
| 2026-12-11 | v1.0.0 is released before the lookup log exists; the score (≥ 80 % over 100 lines) becomes a "Done when" of M11, and M10 closes on the release and the v0.3.1 upgrade test | The owner's call: the release comes first, the log is kept from 1.0.0 on |
| 2026-12-11 | M9 and M10 are marked done without the owner's 1-in-5 spot-check and without the v0.3.1 upgrade test | The owner's call: 150 cards pass CI on all five jobs with their programs, and v1.0.0 is released as Latest with assets matching §11.3 |
| 2026-12-17 | M10.5 moves after M11 (the name stays); it moves ahead again if the lookup log shows topic or language misses. Its design is settled for later: topic/language are `Entry` kinds with a two-column `[[row]]` table, not a separate content type and not prose only | The owner's call: M11 (cards for every header) is the core of cxxman, and the log has no lines yet to show topics are needed; the M10.5 change only adds kinds and a field, so no M11 card has to be rewritten |
| 2026-12-17 | `[test].skip` accepts `apple_clang`, which skips only AppleClang; `clang` still skips every Clang | C++23 views and algorithms (zip family, chunk, slide, stride, enumerate, fold) are in libstdc++ 13 but missing from the libc++ that AppleClang ships; a `clang` skip would also drop the Linux clang job that can compile them |
| 2026-12-17 | New milestone M10.6 (evidence per claim) before the rest of M11, which pauses at 247 cards | The owner wants facts only, nothing misleading. `verified` was a date stamped by the agent that wrote the card; two audits still found false gotchas on such cards, so more cards means more unchecked claims |
| 2026-12-17 | The standard decides between cppreference and a test; neither wins by default | Both fail on our own cards: cppreference is wrong on `search_n` with `count` 0, and GCC's compile error hid that `sample` from a stream is undefined behavior (§6.7) |
| 2026-12-17 | Evidence lives in `data/evidence/`, next to the cards but not in them, and never ships; the claim is stored as text, the source sentence only as a hash | Cards stay readable and the binary small. The claim is ours; the sentence is CC BY-SA, which `data/` (CC BY 4.0) cannot hold. A hash still shows when the sentence changes |
| 2026-12-17 | Proofs target three standard libraries; CI gains a Clang job with libc++ | The Linux Clang job uses libstdc++, the same library as GCC, so it adds no second opinion on `std::` behavior |
| 2026-12-17 | A pilot on ten cards with known false claims comes before any tooling, and its result goes to the owner | The method is unproven; ten cards show whether it catches what the audits caught, before 247 cards depend on it |
| 2026-12-17 | An unproven claim is rescued or parked, not deleted; only a contradicted one is deleted. Parked claims are reviewed at each release and deleted after the second one without evidence | "Not stated" is not "false": deleting both alike would strip useful gotchas and leave cards correct but bland. Without triggers and an end, a waiting list is a graveyard |
| 2026-12-17 | The owner reads ten random `ub` claims per session (30 before 1.1.0) instead of the 1-in-5 card spot-check | The M9 spot-check asked for 30 whole cards and got none; ten claims next to their source take minutes. It is the only check that is not AI |
| 2026-12-17 | 1.1.0 is released after the gotchas are proven (M10.6 step 5), not after the whole milestone | Gotchas are where most false claims were found; the 97 new cards would otherwise wait for evidence on every remaining field |
| 2026-12-18 | `sync_synopsis.py` keeps the oldest `constexpr` and `deprecated` mark over every form of an overload number; `constexpr` in a form's text without a mark dates from that form's standard (from the start when the form has no `since`) | A replacing row (`since C++26`) drops the older row's `constexpr since C++20`, and some pages mark nothing but spell `constexpr` in the newer form (`forward`, `make_unique`, `<cmath>` in C++23); both read as constexpr since C++98 |
| 2026-12-18 | `check_facts.py` compares `constexpr` only for functions, algorithms, members and classes. A class's badge comes from its page's "all member functions are constexpr" row or a `__cpp_lib_constexpr_*` row naming it, else every function on its member pages; adaptors (`views::`), objects, aliases, concepts, constants, enums and macros are not compared, and variables in a box (`constexpr bool enable_view<…>`) never count | A class's box declares only `class X;`; every <ranges> adaptor and object is constexpr from its first standard, so a badge there repeats `since`; a constexpr variable says nothing about calls |
| 2026-12-22 | After the pilot: the judge's prompt carries the "When they disagree" table, quotes are checked by `evidence.py check` only, and a `ub` gotcha goes to two provers (other claims to one). Each header's report gives its token use | The owner's call on the pilot (10/10 caught, 0 right claims lost). Round 1's judge, without the table, called the true `search_n` fix contradicted; one rescue round said "every quote checked" after 3 tool calls; two provers disagreed on `views::istream`. A second prover doubles the cost, so it goes where no test can help: `ub`. Tokens per header show what the method costs before 568 gotchas depend on it |
| 2026-12-22 | Evidence fields: `std:` cites a paragraph by its eel.is number (`7`, `3.1`) or `code` for a declaration line; a compare row's field is `row[i].values[j]`; a claim may carry `std` for its proof; `rejects` alone counts as a proof | eel.is numbers paragraphs and items but not code blocks; a card's `since` is too old for a proof of a later overload (`string` is C++98, `starts_with` C++20); a must-fail compile shows a claim as well as a run does |
| 2026-12-22 | The libc++ job is Clang 18 with `CXXFLAGS=-stdlib=libc++` and Ubuntu's `libc++-18-dev`; the snippet build knows it by that flag in `CMAKE_CXX_FLAGS`, which the main build now passes on | The same Clang as `linux-clang`, so the job differs only in the library; a flag check needs no test compile, and passing the flags on keeps a local libc++ build honest too |
| 2026-12-22 | How `evidence.py` reads sources (probe of eel.is, 2026-12-22): eel.is serves static HTML per label (nginx, ETag and Last-Modified, 304 on a conditional GET; robots.txt blocks only ia_archiver) and marks every sentence (`id='7.sentence-1'`); a quote is 1–3 consecutive such sentences of the cited paragraph, an item without sentences is one, and `code` takes each line of the section's declarations and code blocks. On cppreference a section runs from the heading with that id to the next heading (`top` before the first); its blocks are split after `.`, `!` or `?` followed by a space and a capital, digit or bracket, and the hidden TeX of formulas is dropped. The draft's revision is the Eelis/draft commit in its source links | Sentence ids are the draft's own units, so a hash needs no splitting rules there; cppreference has no such marks, and a fixed rule makes `hash`, `show` and `check` agree. `hash` prints the fewest whole sentences around a text, so a writer never has to guess the boundaries |
| 2026-12-22 | `std:` sources may cite a table row (`tab:inputiterator-row-6`) or a footnote (`footnote-175`), the ids eel.is gives them; many library rules live in requirement tables. A footnote is not normative, so it may support a claim but never be its first source. Found in step 4 (`<map>`): `++it` after `erase(it)` is undefined only through a footnote and the `++r` row. |
