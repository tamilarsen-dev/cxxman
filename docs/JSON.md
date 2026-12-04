# cxxman `--json` output

`--json` prints one JSON document on stdout for editor plugins and scripts
(PLAN §13: a Neovim `K` handler, a VS Code hover). This file is the
contract. Schema version: **1**.

## Rules

- Works with `cxxman <name>`, `-s <words>`, `-r <words>`, `-c <names>` and
  `-H <header>`. With any other
  action, or with another card modifier (`-e`, `--sig`, `-b`, `--include`,
  `--url`, `--copy`, `--web`), it is a usage error. `--page` and `-S` are
  ignored: a card always carries its page fields.
- Output is UTF-8 and never colored. Whitespace and key order are not part
  of the contract.
- Every document has `"schema": 1` and a `"type"`.
- Every key listed for a type is always present. A value that is not known
  is `null`; a list with nothing in it is `[]`.
- Standards are spelled `"C++98"` … `"C++26"`. Kinds are the `kind`
  spellings of PLAN §7.4 (`"function"`, `"class"`, …); an index name whose kind is
  not known has `"kind": null`.
- `--std` and `--strict` do not change the output: every item keeps its
  `since`, so a client can filter.
- Every result, a miss included, is a JSON document on stdout with the
  same exit code as without `--json`. Only usage errors (exit 2: a bad
  option, a missing value) stay plain text on stderr, with stdout empty.
- Text that cannot be UTF-8 (a mistyped name with stray bytes) has each bad
  byte replaced by U+FFFD.
- Compatibility: new keys and new `type` values may be added without a new
  schema version, so clients must ignore what they do not know. Removing
  or renaming a key, or changing what a value means, bumps `schema`.

## `cxxman <name> --json`

The `type` follows name resolution (PLAN §3.4). The exit code is the same
as without `--json`.

### `card` (exit 0)

```json
{
  "schema": 1,
  "type": "card",
  "id": "sort",
  "name": "std::sort",
  "kind": "algorithm",
  "header": "algorithm",
  "parent": null,
  "since": "C++98",
  "badges": ["constexpr C++20", "parallel C++17"],
  "summary": "Sort a range in ascending order. Not stable.",
  "aliases": ["ranges::sort", "std::ranges::sort"],
  "signatures": [
    {"text": "sort(first, last)", "note": null, "since": null},
    {"text": "ranges::sort(r, comp = {}, proj = {})",
     "note": "returns iterator to end of r", "since": "C++20"}
  ],
  "members": [],
  "examples": [
    {"code": "std::sort(v.begin(), v.end());", "comment": "ascending", "since": null}
  ],
  "gotchas": [
    {"level": "ub", "text": "comp must be a strict weak ordering: use <, never <="}
  ],
  "complexity": "O(n log n) comparisons",
  "support": null,
  "see_also": ["stable_sort", "partial_sort", "nth_element", "is_sorted"],
  "url": "https://en.cppreference.com/cpp/algorithm/sort",
  "also": [],
  "synopsis": [
    {"text": "template<class RandomIt>\nvoid sort(RandomIt first, RandomIt last);",
     "since": "C++98", "removed": null, "attrs": ["constexpr C++20"]}
  ],
  "page": {
    "description": "Reorders [first, last) into ascending order ...",
    "params": [{"name": "first, last", "text": "the range; random-access iterators"}],
    "returns": ["(1-4) nothing"],
    "throws": ["(1-2) whatever comp, a swap or a move throws"],
    "requires": ["comp is a strict weak ordering (never <=)"],
    "invalidates": null,
    "notes": [],
    "history": [{"since": "C++20", "text": "constexpr; ranges::sort"}],
    "program": {"code": "#include <algorithm>\n...", "output": "1 2 3\n", "since": null}
  }
}
```

(The `synopsis` and `page` values above are illustrative.)

- `parent`: the class id of a member card (`"vector"`), else `null`.
- `members`: for a class, `[{"title": "Access", "names": ["at", …], "since": null}]`.
- `examples[].code` may hold several lines, separated by `\n`.
- `gotchas[].level`: `"ub"`, `"warn"` or `"perf"`.
- `support`: `null`, or `{"gcc", "clang", "apple_clang", "msvc", "ftm",
  "ftm_value"}`, each a string or `null`.
- `also`: members of classes with the same name (`"string::size"`).
- `synopsis`: the declarations of the card's id, then of its aliases
  (PLAN §5.9), in SYNOPSIS order, so item *n* is the page's `(n)`. `[]`
  when there are none; the page then numbers `signatures` instead. `text`
  may hold several lines; `removed` is the standard that removed it, or
  `null`; `attrs` are badges of this declaration (`"constexpr C++20"`).
- `page`: the man-style sections (PLAN §4.11, §5.8). Always an object;
  every key is present. `description` and `invalidates` may hold several
  lines (lines as written), or are `null`. `requires` holds the
  preconditions (PRECONDITIONS on the page). `program` is `null` or a
  whole program with its exact stdout (`output`, LF line ends) and the
  standard it needs (`since`, `null` for the default).

### `index` (exit 0): a known name without a card

```json
{
  "schema": 1,
  "type": "index",
  "name": "istringstream",
  "places": [
    {"header": "sstream", "kind": "alias", "since": null,
     "url": "https://en.cppreference.com/cpp/io/basic_istringstream",
     "synopsis": []}
  ],
  "also": []
}
```

A name in several headers has one `places` item per header. Each item's
`synopsis` has the same shape as a card's: the declarations of the name
in that header, or `[]`.

### `ambiguous` (exit 2)

```json
{"schema": 1, "type": "ambiguous", "name": "size",
 "candidates": ["string::size", "vector::size"]}
```

### `missing` (exit 1)

```json
{"schema": 1, "type": "missing", "name": "srot", "suggestions": ["sort"]}
```

## `cxxman -s <words> --json`

```json
{
  "schema": 1,
  "type": "search",
  "query": "remove duplicates",
  "results": [
    {"target": "card", "name": "unique", "header": "algorithm",
     "summary": "Remove consecutive duplicates. Does not shrink the container.",
     "headers": 1},
    {"target": "index", "name": "remove", "header": "algorithm",
     "summary": null, "headers": 1}
  ]
}
```

- Results are in rank order, at most 10, like the text output.
- `target`: `"card"`, `"recipe"`, `"compare"` or `"index"`. The `name` is
  what to pass back: `cxxman <name>`, `cxxman -r <name>` or `cxxman -c <name>`.
- `header`: `null` for recipes and compares. For an index name in several
  headers, the first one; `headers` says how many.
- `summary`: the card or recipe summary, the compare title, or `null` for
  an index name.
- No results: exit 1 with `"results": []`.

## `cxxman -r <words> --json`

```json
{
  "schema": 1,
  "type": "recipe",
  "id": "split-string",
  "title": "Split a string by a delimiter",
  "summary": "Break \"a,b,c\" into parts. Pick by standard and ownership needs.",
  "tags": ["split", "tokenize", "delimiter"],
  "variants": [
    {"title": "Owning parts, any standard",
     "code": "std::istringstream in(s);\n...", "since": "C++98"}
  ],
  "gotchas": [
    {"level": "warn", "text": "getline drops a trailing empty field: ..."}
  ],
  "uses": ["getline", "istringstream", "views::split", "string_view"]
}
```

- The recipe is found as without `--json` (PLAN §14): its id spelled by the
  words, else the best recipe in a task search.
- `variants` in the recipe's order, each with its `since`; `--std` and
  `--strict` hide none of them.
- `uses`: card ids or index names, for `cxxman <name>`.
- No recipe: exit 1 with a `missing` document whose `name` is the words
  and whose `suggestions` hold every recipe id.

## `cxxman -c <names> --json`

```json
{
  "schema": 1,
  "type": "compare",
  "id": "map-vs-unordered_map",
  "title": "map vs unordered_map",
  "subjects": ["map", "unordered_map"],
  "tags": ["hash map", "dictionary"],
  "rows": [
    {"label": "Order", "values": ["sorted by key", "unspecified"]}
  ],
  "verdicts": ["Default to unordered_map for key lookups in hot paths."]
}
```

- `rows[].values` has one value per subject, in the order of `subjects`.
- No compare: exit 1 with a `missing` document whose `suggestions` hold
  every compare id.

## `cxxman -H <header> --json`

```json
{
  "schema": 1,
  "type": "header",
  "header": "algorithm",
  "summary": "Generic algorithms over ranges: search, sort, modify, partition.",
  "groups": [
    {"title": "Sort", "names": ["sort", "stable_sort", "partial_sort"], "since": null}
  ],
  "names": [
    {"name": "sort", "card": true, "kind": "algorithm", "since": "C++98"},
    {"name": "ranges::sort", "card": true, "kind": "algorithm", "since": "C++20"}
  ]
}
```

- `summary` and `groups` come from the header file; `null` and `[]` when
  there is none.
- `names` is every known name of the header once, sorted, including the
  `ranges::` names that the text output folds into one line.
- An unknown header: exit 1 with a `missing` document whose `name` is the
  header asked for and whose `suggestions` hold the closest known header,
  if any: `{"schema": 1, "type": "missing", "name": "algoritm",
  "suggestions": ["algorithm"]}`.
