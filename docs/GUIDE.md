# cxxman user guide

Everything cxxman can do, with a command to try for each. `cxxman --help`
is the short version of this page.

## 1. What it is

cxxman is a reference for the C++ standard library that works like `man`:
offline, in the terminal, one command away while you write code. It has
two depths:

- the **card** (default): one screen with the call shapes, examples first,
  the pitfalls that matter, complexity and links;
- the **page** (`--page`): a man-style page with SYNOPSIS, DESCRIPTION,
  PARAMETERS, RETURN VALUE, EXCEPTIONS, PRECONDITIONS, COMPLEXITY, NOTES,
  a whole program (built and run in CI on GCC, Clang and MSVC, with its
  real output), HISTORY and SEE ALSO.

Every name in every standard header resolves. A name without a card
(`cxxman malloc`) still shows its header, standard, declarations and the
cppreference link. Cards and pages are written by hand in plain words;
cppreference is one `--web` away for the full standard wording.

cxxman uses the network only when you run `update`. It never checks for
updates by itself and sends nothing anywhere.

## 2. Install

### From a release

Releases are on the
[releases page](https://github.com/tamilarsen-dev/cxxman/releases).
Versions 0.x are pre-releases (look under "Pre-release"); the first
stable C++ version will be 1.0.0.

| Platform | Download | Install |
|---|---|---|
| Windows | `cxxman-windows-x64-setup.exe` (or `-x86-`) | Run it. It installs for your user and adds cxxman to `PATH`. Uninstall from Windows Settings. |
| Windows, portable | `cxxman-windows-x64.zip` | Unzip `cxxman.exe` into a folder on your `PATH`. |
| Linux | `cxxman-linux-x64.tar.gz` | `tar xzf cxxman-linux-x64.tar.gz && ./install.sh` |
| macOS | `cxxman-macos-arm64.tar.gz` (Apple silicon) or `-x64` (Intel) | Same as Linux, see below. |

`install.sh` puts the binary in `~/.local/bin` (set `PREFIX` to change
it, e.g. `PREFIX=/usr/local ./install.sh`) and keeps `uninstall.sh` in
`~/.local/share/cxxman`. Running it again updates in place.

The macOS binary is not signed. If macOS refuses to run it, remove the
download mark once: `xattr -d com.apple.quarantine ~/.local/bin/cxxman`.

Every asset has a `.sha256` file next to it, and `SHA256SUMS` lists them
all, if you want to check a download by hand.

### Update

```sh
cxxman update --check   # is there a newer version?
cxxman update           # download, verify the SHA-256, install
cxxman update --pre     # include pre-releases (needed for 0.x)
```

The update checks the checksum before it changes anything. The Windows
setup version updates through its installer; the portable and the
Linux/macOS versions replace the binary in place. `--quiet` prints only
what matters.

### Build it yourself

See [CONTRIBUTING.md](../CONTRIBUTING.md#build-and-test).

## 3. Look up a name

```sh
cxxman sort
cxxman std::vector::erase     # std:: is optional
cxxman vector.erase           # a dot works like ::
cxxman ranges::sort           # aliases lead to the same card
```

- A misspelled name gives up to five suggestions (`did you mean`).
- A member name shared by many classes (`cxxman size`) lists the
  candidates.
- A name in several headers (`cxxman swap`) lists the headers with their
  links.
- A name without a card shows its header, standard, declarations and
  link.

### Change what a card shows

| Option | Shows |
|---|---|
| `-e`, `--examples` | every example, code not wrapped |
| `--sig` | the call shapes only |
| `-b`, `-f`, `--brief` | one line: name, header, summary |
| `--include` | the `#include` line, ready to paste |
| `--support` | first compiler versions and the feature-test macro (when known) |
| `--url` / `-w` | print the cppreference link |
| `--web` | open the cppreference page in your browser |
| `--copy [N]` | copy example N (default 1) to the clipboard |
| `--json` | the whole card as JSON ([docs/JSON.md](JSON.md)) |

### Pages and sections

```sh
cxxman sort --page                    # the full page
cxxman vector::erase -S invalidates   # one section
cxxman sort -S returns,throws         # several sections, in page order
```

Section names: `synopsis description params returns throws requires
invalidates complexity examples program gotchas notes support history
see`. A section the name does not have yet prints a short note and exits
with 1.

To get the page by default, set `view = page` in the config (or
`--view page`); `--card` then shows the card for one call.

When a card or a page opens in the pager, `p` switches to the other one
and keeps your place at the same section (EXAMPLES on the page goes to
the examples on the card, and back).

## 4. Find what you need

When you do not know the name:

```sh
cxxman -s remove duplicates    # search by task (also -k, like apropos)
cxxman -r split string         # a recipe: a task with short solutions
cxxman -c map unordered_map    # a compare: which one to use, and why
cxxman -c smart pointers       # a compare by its topic
cxxman -H algorithm            # every name a header has, grouped
cxxman --new 20                # names a standard added
cxxman --list --header vector  # a plain list; also --kind and --since
cxxman --list --since 20 --sort -since   # newest first
cxxman --coverage              # which headers have cards and declarations
```

`--sort` orders `--list` and `-H`: `name` (A–Z, ignoring case), `-name`
(Z–A), `since` (oldest standard first) or `-since` (newest first); names
whose standard is not known go last. On `-H` it orders the names inside
each group. Without `--sort`, lists are in index order (capitals first)
and `-H` groups keep their written order.

Today there are 10 recipes (split, trim, join, to lower/upper, read a
file, read lines, string ↔ number, iterate a map, remove if, sort by key)
and 6 compares (map vs unordered_map, set vs unordered_set, vector vs
deque vs list, smart pointers, string vs string_view, the sorts).

## 5. The interactive finder

Run `cxxman` with no arguments in a terminal. Type to filter; the
preview on the right (or below, in narrow terminals) shows the card.

- A query with a space searches by task (`remove dup`).
- The bar under the query shows the scope: `All  Names  Headers  Recipes
  Compares`. Ctrl-T moves to the next one. `<` (headers), `#` (recipes)
  and `=` (compares) at the start of the query are shortcuts.
- In Headers, Enter on a header lists its names; Backspace on an empty
  query goes back.
- Ctrl-R changes the order: relevance, A–Z, Z–A, newest standard first.
  Without a query the list starts A–Z; with one, best match first. Going
  round to that order again makes it follow the query again. The order
  shows at the right of the bar.

| Key | Does |
|---|---|
| ↑ ↓, Ctrl-P Ctrl-N, PgUp PgDn, Home End | move |
| Enter | open the card in the pager (`p` switches card and page, `q` comes back); on a header, list its names |
| Ctrl-O | print the card to the terminal and quit |
| Ctrl-T | next scope: all, names, headers, recipes, compares |
| Ctrl-R | next order: relevance, A–Z, Z–A, newest first |
| Backspace (empty query) | from a header's names back to the headers |
| Tab | show or hide the preview |
| Ctrl-E | preview all examples |
| Ctrl-G | preview the page instead of the card |
| Ctrl-Y | copy example 1 |
| Ctrl-W | open the web page |
| Ctrl-S | cycle the standard: none, 11, 14, 17, 20, 23, 26 |
| Ctrl-U | clear the query |
| Esc, Ctrl-C | quit |

The terminal is always restored, also after Ctrl-C or a crash. Set
`interactive = false` in the config if bare `cxxman` should only print
the usage.

## 6. Your C++ standard

```sh
cxxman --std 17 optional         # mark what is newer than C++17
cxxman --std 17 --strict sort    # hide it instead
```

`CXXMAN_STD=17` in your environment does the same for every call.

## 7. Output and display

| Option | Values |
|---|---|
| `--color` | `auto` (default), `always`, `never`; `NO_COLOR` and `CLICOLOR_FORCE` are honored |
| `--theme` | `dark` (default), `light`, `mono` |
| `--width N` | 60 to 100 columns (default: the terminal's, at most 100) |
| `--ascii` | no Unicode boxes or symbols |
| `--no-hyperlinks` | no clickable links (they are used where the terminal supports them) |
| `--pager` | `auto` (default), `always`, `never` |

Long output (all examples, big headers, lists) opens in the built-in
pager when it does not fit the screen: Space/PgDn, b/PgUp, j/k, g/G,
`/` to search with n/N, `p` to switch between card and page, and q to
leave. When you leave, the screen you were reading stays in the
terminal's scrollback, so you can still see it while you type; set
`pager_keep = "none"` to leave nothing (like `less`). From the finder,
`q` goes back to the finder and leaves nothing. When stdout is not a
terminal (a pipe, a file, an editor), cxxman prints plain text without
color or pager.

## 8. Settings

Options are taken in this order: command line, then `CXXMAN_OPTS`, then
the config file, then the defaults.

```sh
cxxman --config          # where the file is, and every value with its source
cxxman --config init     # write a commented default file (never overwrites)
cxxman --config path     # just the path
```

The file is `%APPDATA%\cxxman\config.toml` on Windows and
`~/.config/cxxman/config.toml` elsewhere (`$XDG_CONFIG_HOME` is honored).
One `key = value` per line, `#` for comments:

```toml
theme = "light"
std = 20
strict = false
width = 90
view = "card"        # or "page"
pager = "auto"
pager_keep = "screen" # or "none"
interactive = true
log_misses = "/home/me/notes/cxxman-misses.md"
```

Keys: `theme`, `color`, `std`, `strict`, `width`, `ascii`, `hyperlinks`,
`pager`, `pager_keep`, `interactive`, `view`, `log_misses`. An unknown
key or a bad value prints a one-line warning and is ignored.

`log_misses` (off by default) names a file where cxxman appends one line
each time a lookup finds nothing: a name it does not know (also when it
suggests another), `-s` without results, `-r` or `-c` without a match,
or a `-S` section a name does not have yet. The lines use the
[lookup log](LOOKUPS.md) format, with `?` where your question goes:

```
- 2026-12-10 · vector::reserv · ? · search
- 2026-12-10 · vector · ? · throws
```

Give a full path; `~` is not expanded. cxxman only appends to the file
and never reads it.

`CXXMAN_OPTS` holds options in command-line form, for example
`CXXMAN_OPTS="--theme light --std 20"`.

## 9. Shell and editor

```sh
cxxman --completions bash   # also zsh, fish, powershell
```

Add the printed script to your shell's startup file to complete options
and names. [docs/EDITORS.md](EDITORS.md) shows how to open cxxman for the
word under the cursor in Vim/Neovim (`K`), Emacs and VS Code, and
`--json` gives editors and scripts the full data.

## 10. Exit codes

| Code | Meaning |
|---|---|
| 0 | ok (a broken pipe also exits 0, silently) |
| 1 | not found, no results, or a section that does not exist yet |
| 2 | ambiguous name or wrong usage |
| 3 | internal error |
| 4 | update failed (nothing was changed) |

## 11. Coming from v0.3 (the Python version)

v0.3.1 downloaded cppreference pages and kept them in a local cache. The
C++ version ships its own content inside the binary, so it needs no
downloads and no cache. On the first run it tells you where the old cache
is so you can delete it; it never deletes it itself. The old commands
`cxxman check-updates` and `cxxman self-update` still work.

## 12. What's new and what's next

`cxxman --changelog` shows what changed in your version. The plan for
the next versions (more cards, then 1.0.0) is in
[CONTRIBUTING.md](../CONTRIBUTING.md#goals-and-direction).
