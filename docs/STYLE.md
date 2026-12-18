# Writing cxxman cards

This is the contract for every card, whoever writes it. The five files in
`data/entries/` are the reference; when in doubt, match them. Schema and
hard limits: `docs/PLAN.md` §5. The linter enforces the limits; this
file covers what the linter can't check.

## 1. The reader

A working C++ developer in the middle of a task. They know what a
template and an iterator are. They forgot the argument order, the header,
whether it invalidates iterators, or which of three similar functions
they want. Every line must help with one of those questions within
seconds. The full story is on cppreference, one `--web` away.

## 2. Summary

- One line, ≤ 72 characters, ending with a period.
- Say what it does and the one thing that distinguishes it from its
  neighbors: "Sort a range in ascending order. Not stable." and "Remove
  consecutive duplicates. Does not shrink the container."
- For a function, start with a verb in imperative form ("Sort",
  "Remove", "Find"). For a type, use a noun phrase ("Dynamic array with
  contiguous storage.").
- No "This function…", no "Used to…", no marketing ("powerful",
  "efficient").

## 3. Signatures

Call shapes, not declarations. Notation rules:

- Write the return type as `-> type` only when it matters to the caller
  (`unique(...) -> iterator`). Omit it for `void` and obvious cases.
- Show defaults: `ranges::sort(r, comp = {}, proj = {})`.
- Classes: `vector<T>`, `map<Key, T>`. Drop allocator, comparator and
  hash parameters unless users commonly set them.
- Collapse overload families: ExecutionPolicy overloads become the badge
  `parallel C++17`; `const`/non-`const` pairs become one line.

Also:

- Parameter names are the conventional ones: `first, last`, `r`
  (range), `pos`, `pred`, `comp`, `proj`, `value`, `n`, `key`, `f`.
- Show what the caller passes and gets back, not how it is constrained.
  Concepts and `requires` clauses go only into a note, and only when they
  explain a common compile error ("needs random-access iterators").
- 1–5 lines. Overload families collapse into one line plus a note or a
  badge.

## 4. Examples

- Lead with the most common use. The second example covers the next most
  common variation; the third shows the modern (ranges / C++20+) form or
  the fix for the top gotcha.
- Use idiomatic modern C++: `auto` where obvious, braced init,
  range-for, and lambdas. Always qualify with `std::`; never write
  `using namespace std`.
- Use short conventional names: `v` (vector), `s` (string), `m` (map),
  `it`, `n`, `x`. Supporting setup goes in `test.prelude`/`test.global`,
  which is not shown on the card, so the visible code stays one to three
  lines.
- The comment says the *intent* ("descending", "drop all dups"), not a
  restatement of the code.
- Every example must compile under the CI flags. No example may rely on
  undefined behavior, even if it would compile.
- Write code that teaches the right habit. Show the erase–remove idiom,
  not a manual loop with an index bug.

## 5. Gotchas

Gotchas are the most valuable lines on a card, and the easiest to get
wrong.

- Only include what actually bites people: crashes, UB, silent wrong
  results, surprising complexity, iterator invalidation, and "this
  isn't what you think" (`vector<bool>`, `optional<bool>`, `map::operator[]`
  inserting).
- `ub` means undefined behavior or a guaranteed crash. `warn` means
  well-defined but surprising. `perf` means a cost people don't expect.
- Each gotcha states the problem *and* the fix or alternative where one
  exists: "...: use stable_sort to keep it".
- Never write generic advice ("be careful with iterators", "check for
  errors"). If you cannot name the specific trap, leave it out.
- No gotcha is better than an invented one. One without a source leaves
  the card, however true it sounds: rescue it or park it (§13).
- Pick the level from the source, not from a test: a broken precondition
  is `ub` even if your compiler happens to reject or survive it.

## 6. Accuracy and sources

- Every fact comes from a sentence you can point at, on cppreference or
  in the standard draft (https://eel.is/c++draft/): header, `since`,
  badges, complexity, return types, exceptions, invalidation rules, and
  every gotcha.
- When cppreference, a test and the standard disagree, the standard
  decides. When libraries disagree with each other, say so; never state
  one library's behavior as the rule (PLAN §6.7).
- **Write in your own words.** Never paste or lightly edit cppreference
  sentences. Their text is CC BY-SA and incompatible with this project's
  data license. Facts aren't copyrightable; phrasing is.
- `since` is the standard that introduced the entity. Later changes go
  in `badges` (`constexpr C++20`), signature `since`, or member-group
  `since`.
- If you are not sure about a fact, leave it out and write
  `unverified: <what>` in the commit message so the owner can check it.
  A smaller card that is correct beats a fuller one that might not be.
- Agents: prior knowledge never counts as a source, for anything. If
  you cannot point at the sentence, the claim does not go on the card
  (§13). "Obviously true" is not an exception.

### Review checklist (owner, per card)

1. Is the header correct? Is `since` correct?
2. Does the summary distinguish it from its nearest neighbor?
3. Do the signatures cover what 90% of callers use, with nothing
   misleading?
4. Are the examples idiomatic, with the most common use first?
5. Is every gotcha real and specific, with a fix where one exists? Does
   its source say so (`evidence.py show <id>`, from M10.6)?
6. Is there no sentence copied from cppreference?
7. Do the tags match what a dev would actually type to find it?

## 7. Tags and aliases

- Tags are search words, in English: synonyms, the task ("remove
  duplicates", "split string", "read file"), and names from other
  languages people search for (`dedupe`, `nullable`, `hashmap`,
  `dictionary`).
- Aliases are exact alternative lookup keys: `ranges::` variants,
  `_if`/`_n` siblings that share the card, and member spellings
  (`vector::push_back` ↔ nothing else). An alias must not collide with
  another card's id or alias (the linter checks).
- Sharing cards: closely related names with one shared shape belong on
  one card with aliases (`find`, `find_if`, `find_if_not`; `all_of`,
  `any_of`, `none_of`; `stoi`, `stol`, `stoll`). Write separate cards
  when the behavior differs in ways that need their own gotchas.

## 8. Class cards and member cards

- A class card lists members in at most six groups, names only. Write
  a member card only when the member has its own gotchas, overloads or
  complexity worth knowing (`vector::erase`: yes; `vector::empty`: no).
- A member card's examples assume the class card's obvious setup in
  `test.prelude`.

## 9. Recipes

- A recipe answers "how do I <task>?" when the answer spans several
  entities or the obvious entity isn't obvious (split, trim, read a file).
  If one card's examples already answer the task, add tags to that card
  instead of writing a recipe.
- Variants are real alternatives, ordered by how often you'd pick them,
  each titled by *when* to pick it: "Owning parts, any standard",
  "Non-owning views, no allocation". At most three.
- Every variant compiles (PLAN §5.5). Keep each one ≤ 8 lines. Setup goes
  in `test.prelude`.
- Gotchas follow §5 and are about the task, not any one function.

## 10. Compares

- A compare answers "which one do I use?". Rows hold only the
  dimensions that drive that choice (order, complexity, requirements,
  invalidation, ownership, cost). Use 3–8 rows.
- Cells are terse facts, not sentences: `O(log n)`, `sorted by key`,
  `nothing`. The facts are verified like card facts (§6).
- Verdicts are actionable rules of thumb that start with a verb:
  "Default to…", "Use X when…". At most three. They are the one place
  where judgment is allowed; keep it mainstream and defensible, not a
  personal taste.

## 11. Support data and verification fields

- `[support]` values (minimum GCC/Clang/MSVC/AppleClang versions,
  feature-test macro and value) come only from cppreference's compiler-
  support and feature-test pages via `tools/upstream/sync_support.py`, or
  from checking them by hand on those pages. Never guess them. A partial
  `[support]` table is fine; a wrong one isn't.
- `verified` means every claim on the card has evidence (§13) that
  passed. Set it only via `tools/upstream/accept.py`, which also records
  the upstream revision. Never set it, or run `accept.py`, for a card
  whose claims you did not check one by one. Do not hand-edit the date.

## 12. Pages

The page (`--page`, PLAN §4.11) is the man-style depth of the same entry,
in the same TOML file (PLAN §5.8). The card answers "how do I call it?";
the page answers what a man page answers: exactly what it does, what it
returns, what can go wrong, and what it costs. Same reader (§1), same
accuracy rules (§6), same voice: short, plain, our own words. The seed
pages (`sort`, `unique`, `optional`, `vector`, `vector::erase`, written
in M6.5 step 9) are the reference once they exist; match them.

General rules:

- Don't repeat the card. EXAMPLES and GOTCHAS come from the card as they
  are; page fields add what the card has no room for.
- Refer to overloads by number, `(1)`, `(2)`, `(1-2)`, in the order the
  page's SYNOPSIS shows them: the `data/synopsis/` declarations when
  there are any, else the card's signatures. A single item has no
  number, so write no `(1)`. The linter rejects a number SYNOPSIS does
  not show.
- Facts, not standardese. Write "comp is a strict weak ordering", not
  the standard's wording. No "shall"; no "the behavior is undefined if"
  on every line: PRECONDITIONS already means "broken = undefined".
- Lines are shown as written (≤ 72 characters); each one stands alone.

Section by section:

- **`description`** (1–6 lines): what it does, more precisely than the
  summary: which range, which order, what happens to the elements that
  are not kept. Then how the overloads differ. No complexity and no
  history here; they have their own sections.
- **`[[page.param]]`**: one row per parameter, or per group (`first,
  last`). Say what it is and what it must be for the call to compile
  ("random-access iterators"). List a template parameter only when the
  caller chooses it (`policy`), never `RandomIt`.
- **`returns`**: one line per overload group: `(1-2) nothing`,
  `(3) iterator past the last kept element`. Write `nothing` for
  `void`. Name an iterator by what it points at.
- **`throws`**: what can throw, and the state of things afterwards.
  `none (noexcept)` when it is declared `noexcept`; `none` when it cannot
  throw but is not marked. Name the type when the library itself throws
  (`std::out_of_range if pos >= size()`). Claim a guarantee ("no effect
  if it throws") only when you verified it.
- **`requires`**: one condition per line, written as what must hold:
  "comp is a strict weak ordering (never <=)", "pos points into this
  vector and is not end()". Only conditions whose violation is undefined
  or makes the call ill-formed; skip what the compiler already rejects
  with a clear message.
- **`invalidates`** (1–2 lines): which iterators, references and
  pointers stop being valid, and which stay valid. Required on members
  that insert, erase or reallocate (the linter knows which).
- **`notes`**: true and useful, but not a trap: thread safety,
  allocation, implementation-defined behavior, ABI. If it bites people,
  it is a gotcha (§5), not a note.
- **`[[page.history]]`**: one row per standard that changed something a
  caller can see: new overloads, `constexpr`, `noexcept`, deprecation,
  removal, defect fixes that change behavior. Not the entity's own
  `since`. It must agree with the badges (the linter checks
  `constexpr`).
- **`[program]`**: a whole program the reader could paste and run:
  includes, `int main()`, and output that shows the effect (before and
  after, or the value that answers the question), not only a call. At
  most 20 lines of 72 characters. The output must be the same on every
  compiler and every run: no addresses, no `unordered_*` iteration order,
  no time, no random numbers without a fixed seed and a specified engine,
  no locale. CI compiles and runs it on GCC, Clang and MSVC and compares
  stdout byte for byte with `output`.

Declarations (`data/synopsis/`, PLAN §5.9) are code: interface facts, not
sentences. §6's "never paste or lightly edit" is about prose; a
declaration is stored in our canonical format (`template<…>` on its own
line, one space after commas, upstream order so `(1)`, `(2)` match
`--web`) and never with the prose around it.

### Review checklist (owner, per page)

1. Does RETURN VALUE answer "what do I get back?" for every overload?
2. Does EXCEPTIONS say what happens when something throws?
3. Is every PRECONDITIONS line a real undefined or ill-formed case?
4. Does the program show the effect, and is its output right?
5. Is the page at least as useful as `man 3 malloc` is for C?
6. Is there no sentence copied from cppreference?

## 13. Evidence

Each claim on a card has a row in `data/evidence/` (format: PLAN §5.10;
procedure and who wins a disagreement: PLAN §6.7). This starts with
M10.6. To write rows that hold up:

- **Split until each row is one fact.** "Throws out_of_range on a miss:
  check npos first" is one; "stable, O(n log n), allocates" is three.
- **Cite the sentence that says it**, not the page that is about it. If
  you need to combine two sentences, cite both. If you need a step of
  reasoning the reader would not make, the claim is yours: narrow it.
- **Match the strength.** "may" in the source is not "does" on the card;
  "implementation-defined" is not "unspecified"; an overload's rule is
  not the function's rule. Most false claims found so far were a true
  sentence with a condition missing.
- **Check the standard it applies to.** A sentence marked "until C++11"
  or "since C++23" supports a claim only for that range.
- **A proof must be able to fail.** Show the surprising value, not that
  the code runs: `PROVE(it == v.begin())`, not `PROVE(true)` after a
  call. Never run undefined behavior to show it is undefined.
- **Never drop the condition to save characters.** If the line no longer
  fits, move it to the page (`notes`, `throws`, …) or split it; a card
  may get longer by being right, within its budgets.
- **Contradicted and unproven are different.** A contradicted claim is
  fixed or deleted. An unproven one is rescued, in this order: look
  wider, combine two sentences, narrow the wording, mark it `observed`
  ("in practice", never for `ub`), park it (PLAN §6.7). Narrowing is
  usually the answer: most rescued gotchas only lacked their "if".
- **Parking needs a trail.** Write what you searched and what is missing,
  so the next search starts where yours ended.
- Judging a claim: read only the claim and the cited sentences. Answer
  `supported` only if they alone are enough; what you know about C++
  does not count.
