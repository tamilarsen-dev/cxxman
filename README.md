# cxxman

**C++ standard-library reference cards in your terminal.** `cxxman` shows
compact, curated explanations, declarations, examples, and common pitfalls
for C++ library names. Use the interactive finder or search by task when you
do not know the exact name.

The current C++ implementation is being developed as **v0.9.0-dev**. It is a
C++20 rewrite of the earlier Python application.

## Features

- Look up reference cards such as `sort`, `vector`, and `vector::erase`.
- Browse names with the interactive finder or search by intent, for example
  `remove duplicates`.
- Find task recipes, compare related choices, and browse names by header.
- Read curated examples and notes offline. The reference data is compiled
  into the executable; the app does not scrape cppreference at runtime.
- Open the corresponding cppreference page when you need the full reference.
- Render C++ code with syntax highlighting and adapt output to terminal
  width, color support, and paging options.

The C++ catalog is growing. It currently includes cards for algorithms,
`std::vector`, and `std::optional`, along with a recipe, a comparison, and a
header index. See `data/` for the source content.

## Quick start

```sh
cxxman                 # open the interactive finder in a terminal
cxxman sort            # show a reference card
cxxman -s remove duplicates
cxxman -r split string
cxxman -c map unordered_map
cxxman -H algorithm
```

Run `cxxman --help` for all available options. Some planned commands, including
application self-update, are not available in this development version yet.

## Build from source

Requirements: a C++20 compiler and CMake 3.25 or newer. The first configure
may need network access to fetch the pinned build-time dependency; the
resulting `cxxman` executable has no third-party runtime dependency.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

The executable is written under `build/dev/` (on Visual Studio generators,
under `build/dev/Debug/`). To build and compile the examples embedded in the
reference content, configure with `-DCXXMAN_CHECK_SNIPPETS=ON`.

GitHub Actions currently builds and tests the C++ code on Linux, Windows,
and macOS. **C++ release binaries are not available yet.** The current
development version is `0.9.0-dev`.

## Project history

The earlier **Python implementation (v0.1.x–v0.3.1)** downloaded and parsed
cppreference pages when requested, then stored them locally for offline
reading and search. Its source is preserved on the `legacy-python` branch;
the published Python releases are separate from the current C++ development
version.

The current rewrite changes the approach:

- Replaced the Python scraper and local page cache with a C++20 terminal
  application and structured, curated reference cards.
- Compiles reference data into the executable, so card lookup and search work
  offline without downloading documentation first.
- Added a CMake-based build and CI checks that lint the content and can compile
  its code examples.
- Keeps the terminal workflow—search, discovery, examples, and links to the
  full cppreference pages—while the new implementation is developed.

## Licenses

The application code is licensed under the [MIT License](LICENSE). Reference
content in `data/` is licensed separately under [CC BY 4.0](data/LICENSE).
