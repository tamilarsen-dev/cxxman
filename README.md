# cxxman

**`man` for the C++ standard library, in your terminal.** `cxxman` shows a
short card for a name (what it does, how to call it, examples, pitfalls)
and, when you need more, a man-style page with the declarations, return
value, exceptions, preconditions and a small program that is built and run
in CI.

Everything works offline: the reference data is compiled into the
executable. cppreference is only opened when you ask for it (`--web`).

![The card of vector::erase](docs/img/card.png)

## Status

**Archived.** cxxman was an experiment in building a tool with an AI
coding agent, and work on it has stopped; the last work was on
22 December 2026. The releases stay up, but nothing new is coming.

**v1.0.0** (11 December 2026) is the last release, and the first stable
one of the C++ rewrite; it replaces the Python v0.3.1. Work went on in
this branch (1.1.0-dev) until 22 December without another release, so
what is listed below is more than v1.0.0 ships.

What is in this branch:

- 247 full cards, each with a man-style page and a program run in CI:
  the main containers (`vector`, `map`, `string`, …) and their key
  members (`vector::push_back`, `map::find`, …), the common algorithms
  (`sort`, `find`, `transform`, …) and ranges views, the vocabulary
  types (`optional`, `variant`, `expected`, …), smart pointers, text
  formatting and parsing (`format`, `from_chars`, …), `chrono`,
  `filesystem`, threads and locks, `<random>`, stream I/O, the
  container adapters and the common math functions.
  `cxxman --coverage` counts them per header;
- 10 recipes (split a string, trim, read a file, …) and 6 compares
  (`map` vs `unordered_map`, smart pointers, …);
- an index of about 3,300 standard-library names, about 2,600 of them
  with their declarations, so `cxxman malloc` or
  `cxxman filesystem::path` shows the SYNOPSIS even without a card.

No more cards are coming; `docs/PLAN.md` §12 shows where the plan stopped.

## Install

Download the archive or the Windows setup for your platform from the
[releases page](https://github.com/tamilarsen-dev/cxxman/releases):
the Windows setup, a portable Windows
zip, or a Linux/macOS archive with `install.sh`. An installed cxxman
updates itself with `cxxman update` (`cxxman update --pre` for
pre-releases). Step by step, including the macOS first-run note:
[docs/GUIDE.md §2](docs/GUIDE.md#2-install).

## Usage

```sh
cxxman                      # interactive finder
cxxman sort                 # the card
cxxman sort --page          # the man-style page
cxxman vector::erase -S invalidates   # one section of the page
cxxman -s remove duplicates # search by task
cxxman -r split string      # a recipe
cxxman -c map unordered_map # a compare
cxxman -H algorithm         # the names of a header
cxxman sort --web           # open cppreference
```

`cxxman` alone opens the finder: type part of a name, see the card on the
right, Enter opens it.

![The finder, searching for sort](docs/img/finder.png)

A compare puts two names that are easy to mix up side by side:

![The compare of map and unordered_map](docs/img/compare.png)

**[docs/GUIDE.md](docs/GUIDE.md) explains every feature**: the finder and
its keys, pages and sections, search, recipes and compares, `--std`,
display options, the config file, shell completion, exit codes.
`cxxman --help` is the short version. [docs/EDITORS.md](docs/EDITORS.md)
shows how to call it from Vim, Emacs and VS Code; [docs/JSON.md](docs/JSON.md)
describes `--json`.

## Why not cppreference or cppman?

- **cppreference** is the complete reference, and cxxman does not try to
  replace it: `--web` opens the page there. cxxman is for the quick
  question while you code: a short card in the terminal, offline, with
  the examples and pitfalls first. It covers far fewer names in full.
- **cppman** shows cplusplus.com or cppreference.com pages as man pages,
  downloading and caching them; it is a Python tool for Linux and macOS.
  cxxman is one executable for Windows, Linux and macOS with its content
  built in, written for a terminal instead of converted from a web page,
  and it adds search by task, recipes and compares.

## Build from source

Requirements: a C++20 compiler and CMake 3.25 or newer. The first configure
fetches the pinned build-time dependencies (toml++, doctest); the
executable itself uses only the standard library and the OS.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

The executable is in `build/dev/` (`build/dev/Debug/` with Visual Studio).
Configure with `-DCXXMAN_CHECK_SNIPPETS=ON` to also compile every example
and run every page program.

Want to change the code or write cards? [CONTRIBUTING.md](CONTRIBUTING.md)
has the goals and direction of the project, the design in brief, and the
developer workflow.

## How the content is made

Cards, pages, recipes and compares are written by hand in `data/`
(`docs/STYLE.md` has the rules) and checked by a linter at build time. The
name index and the declarations are imported from cppreference by the
maintainer tools in `tools/upstream/`, which also report when a page that
a card is based on has changed (`docs/PLAN.md` §6).

## History

The Python versions (v0.1–v0.3.1) downloaded and parsed cppreference pages
on demand. They live on the `legacy-python` branch. The C++ rewrite keeps
the terminal workflow but ships its own curated content instead of a
scraper.

## Licenses

The application code is licensed under the [MIT License](LICENSE). The
content in `data/` is licensed under [CC BY 4.0](data/LICENSE); the
declarations in `data/synopsis/` come from cppreference.com.
