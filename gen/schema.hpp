// cxxman-gen: the in-memory form of data/, its budgets (PLAN §5), and the
// parse / lint / emit entry points.
#pragma once

#include "model/model.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxxman::gen {

// PLAN §5. Cut content; never raise these.
namespace budget {
inline constexpr std::size_t summary = 72;
inline constexpr std::size_t gotcha = 72;
inline constexpr std::size_t verdict = 72;
inline constexpr std::size_t title = 60;  // recipe and compare titles
inline constexpr std::size_t signature = 60;
inline constexpr std::size_t signature_note = 50;
inline constexpr std::size_t complexity = 60;
inline constexpr std::size_t example_comment = 24;
inline constexpr std::size_t variant_title = 40;
inline constexpr std::size_t code_width = 64;
inline constexpr std::size_t example_lines = 6;
inline constexpr std::size_t variant_lines = 8;
inline constexpr std::size_t row_label = 20;
inline constexpr std::size_t row_value = 48;
inline constexpr std::size_t badges = 3;
inline constexpr std::size_t tags = 12;
inline constexpr std::size_t see_also = 6;
inline constexpr std::size_t signatures = 5;
inline constexpr std::size_t member_groups = 6;
inline constexpr std::size_t examples = 4;
inline constexpr std::size_t gotchas = 4;
inline constexpr std::size_t variants = 3;
inline constexpr std::size_t subjects_min = 2, subjects_max = 4;
inline constexpr std::size_t rows_min = 3, rows_max = 8;
inline constexpr std::size_t verdicts = 3;
// The page layer (PLAN §5.8) and synopsis data (§5.9).
inline constexpr std::size_t page_line = 72;  // description, returns, throws, ...
inline constexpr std::size_t description_lines = 6;
inline constexpr std::size_t invalidates_lines = 2;
inline constexpr std::size_t page_items = 4;  // returns, throws, requires
inline constexpr std::size_t notes = 6;
inline constexpr std::size_t params = 8;
inline constexpr std::size_t param_name = 20;
inline constexpr std::size_t param_text = 60;
inline constexpr std::size_t history = 6;
inline constexpr std::size_t history_text = 60;
inline constexpr std::size_t program_lines = 20;
inline constexpr std::size_t program_width = 72;
inline constexpr std::size_t output_lines = 10;
inline constexpr std::size_t decls = 16;
inline constexpr std::size_t decl_lines = 6;
inline constexpr std::size_t decl_width = 76;
inline constexpr std::size_t synopsis_bytes = 4u << 20;  // all declaration text
}  // namespace budget

// A missing required page field is an error (PLAN §5.8). It was a warning
// until the seed pages existed (M6.5 step 9).
inline constexpr bool pages_required = true;

// Snippets compile at least at this standard (PLAN §5.5).
inline constexpr Std snippet_floor = Std::Cpp17;

struct Loc {
  std::string file;  // display path, e.g. data/entries/algorithm/sort.toml
  int line = 0;
};

struct Diag {
  Loc loc;
  bool error = true;
  std::string message;
};

class Diags {
 public:
  void error(const Loc& at, std::string message);
  void warn(const Loc& at, std::string message);
  int errors() const noexcept { return errors_; }
  const std::vector<Diag>& all() const noexcept { return list_; }

 private:
  std::vector<Diag> list_;
  int errors_ = 0;
};

// A string from TOML with the line its content starts on.
struct Text {
  std::string value;
  Loc loc;
  bool block = false;  // a multi-line string: line i of value is on loc.line + i
};

struct Signature {
  std::string text, note;
  Std since = Std::Unknown;
  Loc loc;
};

struct Snippet {
  std::string title, comment;
  Text code;
  Std std = Std::Unknown;
  Loc loc;
};

struct Gotcha {
  Level level = Level::Warn;
  std::string text;
  Loc loc;
};

struct Group {
  std::string title;
  std::vector<std::string> names;
  Std since = Std::Unknown;
  Loc loc;
};

struct Support {
  std::string gcc, clang, msvc, apple_clang, ftm, ftm_value;
  Loc loc;
};

struct Skip {
  std::string compiler, reason;
  Loc loc;
};

struct Test {
  std::vector<std::string> includes;
  Text global, prelude;
  bool chain = false;
  std::vector<Skip> skip;
  Loc loc;
};

struct Param {
  std::string name, text;
  Loc loc;
};

struct HistoryRow {
  Std std = Std::Unknown;
  std::string text;
  Loc loc;
};

struct Page {
  Text description, invalidates;
  std::vector<std::string> returns, throws, preconditions, notes;  // TOML: requires
  std::vector<Param> params;
  std::vector<HistoryRow> history;
  bool present = false;  // the card has a [page] table
  Loc loc;
};

struct Program {
  Text code, output;
  Std std = Std::Unknown;
  bool present = false;
  Loc loc;
};

struct Entry {
  std::string id, name, header, summary, complexity, url, parent, verified;
  Kind kind = Kind::Unknown;
  Std since = Std::Unknown;
  Support support;
  std::vector<std::string> badges, aliases, tags, see_also;
  std::vector<Signature> signatures;
  std::vector<Group> members;
  std::vector<Snippet> examples;
  std::vector<Gotcha> gotchas;
  Test test;
  Page page;
  Program program;
  Loc loc;
};

struct Recipe {
  std::string id, title, summary;
  std::vector<std::string> tags, uses;
  std::vector<Snippet> variants;
  std::vector<Gotcha> gotchas;
  Test test;
  Loc loc;
};

struct Row {
  std::string label;
  std::vector<std::string> values;
  Loc loc;
};

struct Compare {
  std::string id, title;
  std::vector<std::string> subjects, tags;
  std::vector<Row> rows;
  std::vector<std::string> verdicts;
  Loc loc;
};

struct Header {
  std::string header, summary;
  std::vector<Group> groups;
  Loc loc;
};

struct IndexName {
  std::string name, header, url;
  Kind kind = Kind::Unknown;
  Std since = Std::Unknown;
  Loc loc;
};

struct Decl {
  Text text;
  Std since = Std::Unknown, removed = Std::Unknown;
  std::vector<std::string> attrs;
  Loc loc;
};

// One [[name]] of data/synopsis/<header>.toml.
struct Synopsis {
  std::string header, name;
  std::vector<Decl> decls;
  Loc loc;
};

// One [[claim]] of an evidence file (PLAN §5.10): where a claim on a card
// comes from and how it was tested.
struct Claim {
  std::string field, text, conflict, no_proof, checked, by;
  std::vector<std::string> sources, quotes;
  Text proof, rejects;
  std::vector<Skip> skip;
  Std std = Std::Unknown;  // the proof's standard, when newer than the card's
  bool observed = false;
  Loc loc;
};

// data/evidence/<dir>/<file>.toml, the twin of data/entries/<dir>/<file>.toml
// (or of data/recipes/, data/compare/ under evidence/recipes/, evidence/compare/).
// Never emitted into data.cpp.
struct Evidence {
  std::string id;
  std::vector<Claim> claims;
  Loc loc;  // loc.file is the evidence file
};

// One [[parked]] of data/evidence/parked.toml (PLAN §5.10): a claim that
// left its card until a source is found. Readers never see it.
struct Parked {
  std::string id, field, level, text, missing, date;
  std::vector<std::string> tried;
  long long misses = 0;
  Loc loc;
};

struct Data {
  // Prefix that turns a Loc::file into a path the compiler can open; used for
  // #line in snippets. Empty when the data came from strings (tests).
  std::filesystem::path root;
  std::vector<Entry> entries;
  std::vector<Recipe> recipes;
  std::vector<Compare> compares;
  std::vector<Header> headers;
  std::vector<IndexName> index;
  std::vector<Synopsis> synopses;  // sorted by (header, name)
  std::vector<Evidence> evidence;  // sorted by file
  std::vector<Parked> parked;
};

// parse.cpp: one function per file type. `file` is the display path.
void parse_entry(std::string_view toml, const std::string& file, Data& out, Diags& d);
void parse_recipe(std::string_view toml, const std::string& file, Data& out, Diags& d);
void parse_compare(std::string_view toml, const std::string& file, Data& out, Diags& d);
void parse_header(std::string_view toml, const std::string& file, Data& out, Diags& d);
void parse_index(std::string_view tsv, const std::string& file, Data& out, Diags& d);
// `header` is the file stem: data/synopsis/algorithm.toml holds <algorithm>.
void parse_synopsis(std::string_view toml, const std::string& file, std::string_view header,
                    Data& out, Diags& d);
// `file` must be the display path below data/evidence/: it names the card.
void parse_evidence(std::string_view toml, const std::string& file, Data& out, Diags& d);
void parse_parked(std::string_view toml, const std::string& file, Data& out, Diags& d);
// Reads every file below data_dir (PLAN §5) and sorts the tables by id.
Data load(const std::filesystem::path& data_dir, Diags& d);
void sort_tables(Data& data);

// lint.cpp. `today` is YYYY-MM-DD.
void lint(const Data& data, std::string_view today, Diags& d);

// One claim field of a card, recipe or compare (PLAN §5.10 `field`).
struct ClaimField {
  std::string field;  // "summary", "gotcha[1]", "page.returns[0]", ...
  std::string value;
  std::optional<Level> level;  // gotchas only
  bool needs_proof = false;    // gotcha, page.returns, page.throws: proof or no_proof
  Loc loc;
};

// The evidence state of one card, recipe or compare.
struct EvidenceTarget {
  std::string id;
  std::string evidence_file;  // where its evidence lives, e.g. data/evidence/algorithm/sort.toml
  std::vector<ClaimField> fields;
  const Evidence* evidence = nullptr;
  bool verified = false;
  Loc loc;
};
std::vector<EvidenceTarget> evidence_targets(const Data& data);
// data/entries/x/y.toml -> data/evidence/x/y.toml; data/recipes/r.toml ->
// data/evidence/recipes/r.toml; data/compare/c.toml -> data/evidence/compare/c.toml.
// Empty for any other path.
std::string evidence_path(std::string_view file);

// The `--check` progress line (PLAN §5.10).
struct EvidenceProgress {
  std::size_t cards = 0, cards_done = 0;
  std::size_t gotchas = 0, gotchas_done = 0;
  std::size_t ub = 0, ub_read = 0;
  std::size_t parked = 0;
};
EvidenceProgress evidence_progress(const Data& data);

// emit.cpp
std::string normalize_key(std::string_view name);  // trim, drop a leading std::
std::string emit_data_cpp(const Data& data, std::string_view changelog);
std::size_t synopsis_bytes(const Data& data);  // all declaration text

struct SnippetFile {
  enum class Kind {
    snippet,  // compiled only
    program,  // a [program] (PLAN §5.8): built and run; its stdout must equal `output`
    proof,    // a card's proofs (PLAN §5.10): built and run; it must exit 0
    rejects,  // one `rejects`: it must fail to compile
  };
  std::string name;  // file stem, unique
  Std std = Std::Cpp17;
  std::vector<std::string> skip;  // compilers: gcc, clang, msvc
  std::string source;
  Kind kind = Kind::snippet;
  // `toml` names the file (and for rejects the line) in failure messages.
  std::string output, toml;
};
std::vector<SnippetFile> make_snippets(const Data& data);
std::string emit_manifest(const std::vector<SnippetFile>& snippets);

// The body of the "## <version>" section of CHANGELOG.md, or nullopt.
std::optional<std::string> changelog_section(std::string_view markdown,
                                             std::string_view version);

std::size_t display_length(std::string_view utf8);  // code points

}  // namespace cxxman::gen
