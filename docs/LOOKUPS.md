# Lookup log — what a C++ developer actually looks up

The measure of "is cxxman as useful as `man`?" (PLAN §12.3). The owner
writes here; agents read it, never invent entries, and only add the
`→` result when they check an entry.

## How to log (owner)

Every time you leave the editor to look something up about C++
(cppreference, Stack Overflow, a search engine, an AI chat), add one line
under **Log**, newest last:

```
- 2026-12-05 · vector::reserve · does it invalidate iterators? · invalidates
```

Four fields, separated by ` · `:

1. date (`YYYY-MM-DD`);
2. the name as you would type it into cxxman (`vector::reserve`, `clamp`,
   `printf`), or a few words when it is not one name (`format specifier`,
   `rule of five`);
3. the question, in your own words, any language;
4. the page section that should answer it: one of `synopsis description
   params returns throws requires invalidates complexity examples program
   gotchas notes support history see`, or `topic` / `language` (M10.5),
   `recipe`, `compare`, `search` (you did not know the name).

Do not filter: a lookup cxxman could never answer is the most useful line.

To catch the lookups cxxman itself could not answer, set `log_misses =
"<full path>"` in the config (see `docs/GUIDE.md` §8): it appends a line
with `?` for the question each time. Fill in the question and copy the
lines you want here.

## How to check (agent)

For each line without a result, run the matching command on the current
build (`cxxman <name> -S <section>`, `-s <words>`, `-r`, `-c`) and append
one result:

- `→ ok <commit>` the answer is there and correct;
- `→ partial <commit>: <what is missing>`;
- `→ miss <commit>`.

Re-check `partial` and `miss` lines after each content batch. The score is
`ok / all lines` over the last 100 lines (or all lines while fewer).

## Log

