# Changelog

One section per version, newest first, with the subsections New cards,
Updated cards, New recipes/compares and App. `cxxman --changelog` prints
the section of the running version.

## 0.9.0 2026-12-04

A preview of v1, published as a pre-release: it has five cards so far.
v0.3.1 stays the stable release until 1.0.0, and its self-update does
not offer this one: download it from the release page.

### New cards

Each card also has a man-style page (`--page`, `-S`) with a program that
is built and run in CI on GCC, Clang and MSVC.

- `<algorithm>`: sort, unique
- `<optional>`: optional
- `<vector>`: vector, vector::erase

### New recipes/compares

- Recipes: loop over a map, join strings, read a whole file, read a file
  line by line, remove the elements that match a condition, sort objects
  by a field, split a string, convert between strings and numbers,
  convert to lower or upper case, trim whitespace
- Compares: map vs unordered_map, set vs unordered_set, unique_ptr vs
  shared_ptr vs weak_ptr, sort vs stable_sort vs partial_sort, string vs
  string_view, vector vs deque vs list

### App

- Rewritten in C++20. Cards are compiled into the binary: nothing is
  downloaded except by `update`, and there is no cache.
- Lookup with did-you-mean, search by task (`-s`), recipes (`-r`),
  compares (`-c`), headers (`-H`), `--new`, `--list` and `--coverage`.
- An interactive finder when run with no name.
- `--std` marks or hides what is newer than your standard.
- `--json` for editors and scripts; shell completions.
- `update` checks the SHA-256 of every download; `--pre` includes
  pre-releases. Release assets keep the v0.3.1 names.
