# Changelog

One section per version, newest first, with the subsections New cards,
Updated cards, New recipes/compares and App. `cxxman --changelog` prints
the section of the running version.

## 1.1.0 (not released yet)

### New cards

- `<algorithm>`: equal_range, find_end, find_first_of, includes, search,
  search_n; make_heap (+ push_heap, pop_heap, sort_heap), is_heap
  (+ is_heap_until), next_permutation (+ prev_permutation),
  is_permutation, lexicographical_compare,
  lexicographical_compare_three_way; copy_n, copy_backward,
  move_backward, remove_copy (+ remove_copy_if), replace_copy
  (+ replace_copy_if), reverse_copy, rotate_copy, unique_copy;
  stable_partition, partition_copy, partition_point, is_partitioned,
  partial_sort_copy, minmax_element, inplace_merge, swap_ranges,
  iter_swap; sample, shift_left (+ shift_right), for_each_n,
  ranges::contains (+ contains_subrange), ranges::find_last (+ _if,
  _if_not), ranges::fold_left (+ the other folds) (each with its
  `ranges::` form where there is one)
- `<array>`: to_array
- `<charconv>`: chars_format, from_chars_result (+ to_chars_result)
- `<format>`: formatter, formatted_size, make_format_args
  (+ format_args, make_wformat_args), format_error, format_string
  (+ basic_format_string, wformat_string)
- `<forward_list>`: forward_list
- `<map>`: multimap
- `<numeric>`: inclusive_scan (+ transform_inclusive_scan),
  exclusive_scan (+ transform_exclusive_scan), adjacent_difference,
  midpoint
- `<ranges>`: views::zip (+ zip_transform), views::adjacent (+ pairwise,
  adjacent_transform, pairwise_transform), views::enumerate,
  views::chunk, views::slide, views::chunk_by, views::stride,
  views::join_with, views::cartesian_product, views::as_const,
  views::as_rvalue, views::repeat, views::elements, views::common,
  views::all (+ all_t, ref_view, owning_view), views::single,
  views::empty, views::istream, views::counted; ranges::subrange,
  ranges::view_interface, ranges::dangling; ranges::range (+ the other
  range concepts), ranges::begin (+ end, size, ssize, empty, data, ...),
  ranges::range_value_t (+ the other range type aliases)
- `<set>`: multiset
- `<span>`: as_bytes (+ as_writable_bytes), dynamic_extent
- `<string>`: string::append (+ operator+=), string::insert,
  string::erase, string::compare, string::rfind, string::find_first_of
  (+ find_last_of, find_first_not_of, find_last_not_of),
  string::contains, string::resize (+ resize_and_overwrite),
  string::reserve (+ shrink_to_fit, capacity), string::at
  (+ operator[]), string::npos, operator""s
- `<string_view>`: string_view::remove_prefix (+ remove_suffix),
  string_view::substr, operator""sv
- `<unordered_map>`: unordered_multimap
- `<unordered_set>`: unordered_multiset
- `<vector>`: vector::clear, vector::pop_back, vector<bool>

### Updated cards

- `<ranges>`: the views:: cards also answer to their class names
  (`ranges::take_view`, `ranges::split_view`, ...)
- `<string>`: to_string also answers to to_wstring
- Badges: unique gains `parallel C++17`; atomic, formatted_size and
  make_format_args gain `constexpr C++26`; ranges::to gains `constexpr`
- sample: reading from a single-pass source into an output that is not
  random-access is undefined behavior again (`ub`), not a warning
- Facts fixed: views::transform (a by-value f gives a temporary; a
  class-type assignment still compiles), deque (pop_front leaves end()
  valid unless it removed the last element), views::istream (no longer
  says eof() tells a bad token from the end), search_n complexity (at
  most last - first comparisons), string::starts_with throws (the
  const char* forms are not noexcept)
- SYNOPSIS: about 130 declarations no longer read as `constexpr` since
  their first standard (search_n, find, forward, make_unique, the
  `<cmath>` and `<complex>` functions, ...); they show the standard that
  made them constexpr
- Cards no longer carry a `verified` date: every claim is being checked
  again against a source (M10.6)
- `<map>` gotchas have evidence (a source for each, a proof where it can
  be tested): try_emplace no longer says only the move is skipped (T is
  not built at all); the advice names when insert_or_assign, try_emplace
  (C++17) and contains (C++20) arrived; map's speed note says what is
  sourced (O(log n) find against unordered_map's average O(1)); three
  gotchas left the cards until a source says them (multimap has no
  operator[] or at(); range-for over const pair<K, V>& copies; a sorted
  vector is often faster than multimap)

### App

- `cxxman -H` lists the names of every container header (`<vector>`,
  `<map>`, `<span>`, `<queue>`, …) and of `<ranges>` in groups.

## 1.0.0 2026-12-11

The first stable release of the C++ rewrite. An installed v0.3.1 moves
to it with `cxxman self-update`.

### New cards

Each with its man-style page and a program built and run in CI.

- `<algorithm>`: find, count, all_of, for_each, copy, transform, remove,
  reverse, min_element, max, binary_search, lower_bound, stable_sort,
  partial_sort, nth_element, fill, replace, equal, clamp, shuffle,
  partition, rotate, generate, is_sorted, merge, set_intersection,
  minmax, mismatch, adjacent_find (each with its `_if`, `ranges::` and
  sibling names as aliases)
- `<any>`: any (+ any_cast, make_any)
- `<array>`: array
- `<atomic>`: atomic
- `<bitset>`: bitset
- `<cassert>`: assert
- `<cctype>`: toupper (+ tolower), isalpha (+ isdigit, isspace, isalnum,
  isupper, islower, ispunct, isxdigit)
- `<charconv>`: from_chars, to_chars
- `<cmath>`: sqrt, pow
- `<chrono>`: chrono::duration (+ seconds, milliseconds, …),
  chrono::duration_cast, chrono::steady_clock, chrono::system_clock,
  chrono::time_point
- `<condition_variable>`: condition_variable (+ condition_variable_any)
- `<cstdlib>`: abs (+ labs), exit (+ EXIT_SUCCESS, EXIT_FAILURE)
- `<cstdio>`: printf (+ fprintf, snprintf)
- `<cstring>`: memcpy (+ memmove), strlen
- `<deque>`: deque
- `<expected>`: expected
- `<filesystem>`: filesystem::path, filesystem::exists (+ is_directory,
  is_regular_file), filesystem::directory_iterator,
  filesystem::create_directories
- `<fstream>`: ifstream (+ fstream), ofstream
- `<format>`: format (+ format_to, format_to_n, vformat)
- `<functional>`: function, hash, invoke
- `<future>`: async, future (+ promise, shared_future)
- `<initializer_list>`: initializer_list
- `<iomanip>`: setw (+ setprecision, setfill)
- `<iostream>`: cout (+ cerr, clog), cin
- `<iterator>`: distance (+ advance), next (+ prev), back_inserter
  (+ inserter, front_inserter)
- `<limits>`: numeric_limits
- `<list>`: list
- `<map>`: map, map::operator[], map::find, map::insert, map::try_emplace,
  map::erase
- `<memory>`: unique_ptr, shared_ptr (+ weak_ptr), make_unique,
  make_shared
- `<mutex>`: mutex, lock_guard, scoped_lock, unique_lock
- `<numeric>`: accumulate, reduce (+ transform_reduce), iota,
  partial_sum, gcd (+ lcm), inner_product
- `<print>`: print (+ println)
- `<queue>`: queue, priority_queue
- `<random>`: mt19937 (+ mt19937_64), uniform_int_distribution,
  uniform_real_distribution, random_device, normal_distribution
- `<ranges>`: views::filter, views::transform, views::iota, views::take
  (+ take_while), views::drop (+ drop_while), views::reverse, views::split
  (+ lazy_split), views::keys (+ values), views::join, ranges::to
- `<set>`: set
- `<span>`: span
- `<sstream>`: stringstream (+ istringstream, ostringstream)
- `<stack>`: stack
- `<stdexcept>`: runtime_error (+ logic_error, invalid_argument,
  out_of_range)
- `<string>`: string, string::find, string::substr, string::replace,
  string::starts_with (+ ends_with), string::c_str (+ data), to_string,
  stoi (+ stol, stod, …), getline
- `<string_view>`: string_view
- `<thread>`: thread, jthread, this_thread::sleep_for (+ sleep_until)
- `<tuple>`: tuple
- `<unordered_map>`: unordered_map
- `<unordered_set>`: unordered_set
- `<utility>`: pair, move, forward, swap, exchange
- `<variant>`: variant (+ visit, holds_alternative, get_if)
- `<vector>`: erase_if, vector::push_back, vector::emplace_back,
  vector::reserve, vector::insert, vector::resize

### Updated cards

- `sort`: SYNOPSIS also lists the C++26 execution-policy overloads of
  `ranges::sort`.
- `vector::erase`: SYNOPSIS shows the overloads as available since C++98
  (their current form dates from C++11).
- Name index: the `<stdatomic.h>` names are C++23, the standard of that
  header (they were listed as C++11).

### App

- Declarations for about 2,600 standard-library names (97 % of the
  index), taken from cppreference and re-formatted: a name without a card
  still shows its SYNOPSIS offline (`cxxman malloc`,
  `cxxman filesystem::path`).
- The name index now has the standard each name arrived in, about 250
  more names (`ifstream`, `ostringstream`, the `std::views` adaptors, …),
  and the real names of names it had wrong (`make_shared`, not
  `shared_ptr::make_shared`; `filesystem::path`, not `path`).
- `--coverage` has a `decl` column: names with declarations per header.
- In the pager, `p` switches between the card and the page of a name and
  keeps your place at the same section; the status line shows `p page`
  or `p card`.
- The finder has scopes: a bar under the query (`All  Names  Headers
  Recipes  Compares`), Ctrl-T to move between them. In Headers, Enter
  lists the header's names and Backspace goes back.
- The finder can sort: Ctrl-R cycles relevance, A–Z, Z–A and newest
  standard first. An empty query now lists everything A–Z.
- `--list` and `-H` take `--sort name|-name|since|-since`.
- Config `log_misses = "<path>"`: every lookup that finds nothing (an
  unknown name, `-s` without results, `-r`/`-c` without a match, a
  missing `-S` section) appends a line in the lookup-log format to that
  file. Off by default.
- `--config` keeps two spaces between a long value and its source.
- Leaving the pager keeps the screen you were reading in the terminal's
  scrollback (`cxxman vector --page`, then `q`). Config `pager_keep =
  "none"` turns it off; from the finder, `q` returns to the finder as
  before.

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
