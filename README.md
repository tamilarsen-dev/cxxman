# cxxman

**`man` for the C++ standard library, in your terminal.** `cxxman` shows a
short card for a name (what it does, how to call it, examples, pitfalls)
and, when you need more, a man-style page with the declarations, return
value, exceptions, preconditions and a small program that is built and run
in CI.

Everything works offline: the reference data is compiled into the
executable. cppreference is only opened when you ask for it (`--web`).

## Status

The C++ rewrite is in progress. **v0.9.0** is published as a pre-release;
the stable release is still the older Python v0.3.1 until v1.0.0.

What is there today:

- full cards and pages for `sort`, `unique`, `optional`, `vector` and
  `vector::erase`;
- 10 recipes (split a string, trim, read a file, …) and 6 compares
  (`map` vs `unordered_map`, smart pointers, …);
- an index of about 3,300 standard-library names, about 2,600 of them
  with their declarations, so `cxxman malloc` or
  `cxxman filesystem::path` shows the SYNOPSIS even without a card.

More cards come milestone by milestone (`docs/PLAN.md` §12).

## Install

Download the archive or the Windows setup for your platform from the
[releases page](https://github.com/tamilarsen-dev/cxxman/releases)
(v0.9.0 is under "Pre-release"). An installed cxxman updates itself with
`cxxman update` (`cxxman update --pre` for pre-releases).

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

`cxxman --help` lists every option. `docs/EDITORS.md` shows how to call it
from Vim, Emacs and VS Code; `docs/JSON.md` describes `--json`.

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
