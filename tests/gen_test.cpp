// cxxman-gen: parsing, linting and snippet generation on in-memory data.
#include "schema.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using namespace cxxman;
using namespace cxxman::gen;

namespace {

constexpr std::string_view index_tsv =
    "name\theader\tkind\tsince\turl\n"
    "frob\tutility\tfunction\t\tutility/frob\n"
    "twiddle\tutility\tfunction\tC++17\tutility/twiddle\n"
    "vector\tvector\tclass\t\tcontainer/vector\n"
    "vector::erase\tvector\tfunction\t\tcontainer/vector/erase\n";

// Lines:            1
const std::string card = R"toml(id      = "frob"
name    = "std::frob"
kind    = "function"
header  = "utility"
since   = "C++11"
summary = "Frob a value."
url     = "utility/frob"
tags    = ["frob"]

[[signature]]
text = "frob(x)"

[[example]]
code = "frob(1);"

[[gotcha]]
level = "warn"
text  = "frob is a test fixture"

[test]
global = "void frob(int) {}"
)toml";

struct Result {
  Data data;
  Diags diags;

  bool has(std::string_view text, int line = 0, bool error = true) const {
    return std::ranges::any_of(diags.all(), [&](const Diag& d) {
      return d.error == error && d.message.find(text) != std::string::npos &&
             (line == 0 || d.loc.line == line);
    });
  }
};

Result run(const std::vector<std::string>& cards, std::string_view today = "2026-11-26",
           std::string_view synopsis = {}) {
  Result r;
  parse_index(index_tsv, "data/index/names.tsv", r.data, r.diags);
  for (std::size_t i = 0; i < cards.size(); ++i)
    parse_entry(cards[i], "card" + std::to_string(i) + ".toml", r.data, r.diags);
  if (!synopsis.empty())
    parse_synopsis(synopsis, "data/synopsis/utility.toml", "utility", r.data, r.diags);
  sort_tables(r.data);
  if (r.diags.errors() == 0) lint(r.data, today, r.diags);
  return r;
}

std::string replace(std::string s, std::string_view from, std::string_view to) {
  auto pos = s.find(from);
  REQUIRE(pos != std::string::npos);
  return s.replace(pos, from.size(), to);
}

// The page layer for a callable card: a second signature, [page] and [program].
const std::string page_tables = R"toml([page]
description = "Frobs x."
returns     = ["nothing"]
throws      = ["none"]

[[page.param]]
name = "x"
text = "the value to frob"

[program]
code   = """
void frob(int) {}
int main() { frob(1); }"""
output = "done\n"

)toml";

// Just the required page fields, appended after [test] so earlier TOML lines
// keep their numbers.
const std::string page_only =
    "\n[page]\ndescription = \"Frobs x.\"\nreturns = [\"nothing\"]\nthrows = [\"none\"]\n";

std::string paged(std::string c) {
  c = replace(c, "text = \"frob(x)\"\n", "text = \"frob(x)\"\n\n[[signature]]\ntext = \"frob(x, y)\"\n");
  return replace(c, "[test]\n", page_tables + "[test]\n");
}

}  // namespace

TEST_CASE("a valid card lints without errors or warnings except 'not verified'") {
  auto r = run({paged(card)});
  CHECK(r.diags.errors() == 0);
  REQUIRE(r.data.entries.size() == 1);
  CHECK(r.data.entries[0].since == Std::Cpp11);
  CHECK(r.has("not verified", 0, false));
  CHECK(r.diags.all().size() == 1);
}

TEST_CASE("an unknown field is an error at its line") {
  auto r = run({"colour = \"red\"\n" + card});
  CHECK(r.has("unknown field 'colour' in card", 1));
}

TEST_CASE("an unknown field in a nested table is an error") {
  auto r = run({replace(card, "text = \"frob(x)\"", "text = \"frob(x)\"\nnotes = \"x\"")});
  CHECK(r.has("unknown field 'notes' in [[signature]]", 12));
}

TEST_CASE("missing and mistyped fields") {
  CHECK(run({replace(card, "url     = \"utility/frob\"\n", "")}).has("missing required field 'url'"));
  CHECK(run({replace(card, "[test]\n", "[nottest]\n")}).has("missing required field 'test'"));
  CHECK(run({replace(card, "tags    = [\"frob\"]", "tags = \"frob\"")}).has("must be an array of strings"));
  CHECK(run({replace(card, "\"C++11\"", "\"C++12\"")}).has("unknown standard 'C++12'"));
  CHECK(run({replace(card, "\"C++11\"", "\"C++29\"")}).has("C++29 is reserved"));
  CHECK(run({replace(card, "\"function\"", "\"widget\"")}).has("unknown kind 'widget'"));
}

TEST_CASE("budgets") {
  const std::string long_summary(72, 'x');
  CHECK(run({replace(card, "Frob a value.", long_summary + ".")}).has("summary is 73 characters; the budget is 72"));
  CHECK(run({replace(card, "Frob a value.", "Frob a value")}).has("summary must end with '.'"));
  CHECK(run({replace(card, "code = \"frob(1);\"", "code = \"" + std::string(65, 'x') + "\"")})
            .has("example code line is 65 characters; the budget is 64", 14));
  CHECK(run({replace(card, "code = \"frob(1);\"", "code = \"1\\n2\\n3\\n4\\n5\\n6\\n7\"")})
            .has("example code has 7 lines; the budget is 6"));
  // Display width counts code points, not bytes.
  CHECK_FALSE(run({replace(card, "Frob a value.", std::string(35, 'x') + "\xE2\x89\xA4" + std::string(35, 'x') + ".")})
                  .has("summary is"));
}

TEST_CASE("code with a tab or trailing space") {
  auto r = run({replace(card, "code = \"frob(1);\"", "code = \"\"\"\nfrob(1);\n\tfrob(2); \"\"\"")});
  CHECK(r.has("contains a tab", 16));
  CHECK(r.has("trailing whitespace", 16));
}

TEST_CASE("cross references") {
  CHECK(run({card + page_only}).diags.errors() == 0);
  auto see = replace(card, "tags    = [\"frob\"]", "tags = [\"frob\"]\nsee_also = [\"twiddle\", \"std::frob\", \"nope\"]");
  auto r = run({see});
  CHECK(r.has("see_also names 'nope'"));
  CHECK_FALSE(r.has("'twiddle'"));
  CHECK_FALSE(r.has("'std::frob'"));
  CHECK(run({replace(card, "header  = \"utility\"", "header  = \"nosuch\"")}).has("header <nosuch> is not in index"));
}

TEST_CASE("ids and aliases are unique across cards") {
  auto other = replace(replace(card, "id      = \"frob\"", "id = \"twiddle\"\naliases = [\"std::frob\"]"),
                       "std::frob\"\nkind", "std::twiddle\"\nkind");
  CHECK(run({card, other}).has("'std::frob' is already the id or an alias of card 'frob'"));
}

TEST_CASE("member cards need a class parent") {
  auto member = replace(replace(card, "\"function\"", "\"member\""), "id      = \"frob\"", "id = \"frob::size\"");
  CHECK(run({member}).has("a member card needs 'parent'"));
  CHECK(run({replace(member, "url ", "parent = \"frob\"\nurl ")}).has("parent 'frob' is not a class card"));
  CHECK(run({replace(card, "url ", "parent = \"x\"\nurl ")}).has("'parent' is only for kind = \"member\""));
}

TEST_CASE("verified dates, support data and skips") {
  auto dated = paged(replace(card, "tags ", "verified = 2026-11-27\ntags "));
  CHECK(run({dated}, "2026-11-26").has("is in the future"));
  // The date itself is fine; only the missing evidence is reported.
  auto today = run({dated}, "2026-11-27");
  CHECK(today.diags.all().size() == 1);
  CHECK(today.has("verified, but there is no evidence file"));
  CHECK(run({replace(card, "tags ", "verified = \"2026-11-01\"\ntags ")}).has("must be a date"));

  auto support = card + "\n[support]\ngcc = \"13\"\nmsvc = \"19.x\"\nftm = \"cpp_lib_frob\"\nftm_value = \"2019L\"\n";
  // [support] after [test] is a sibling table, which is what we want here.
  auto r = run({support});
  CHECK_FALSE(r.has("gcc"));
  CHECK(r.has("msvc '19.x' is not a version"));
  CHECK(r.has("is not a feature-test macro"));
  CHECK(r.has("must look like 201907L"));

  auto skip = card + "skip = [{ compiler = \"icc\" }]\n";
  auto s = run({skip});
  CHECK(s.has("skip compiler must be gcc, clang, apple_clang, libcxx or msvc"));
  CHECK(s.has("skip needs a reason"));
  auto apple = card + "skip = [{ compiler = \"apple_clang\", reason = \"r\" }]\n";
  CHECK_FALSE(run({apple}).has("skip compiler"));
  auto libcxx = card + "skip = [{ compiler = \"libcxx\", reason = \"r\" }]\n";
  CHECK_FALSE(run({libcxx}).has("skip compiler"));
}

TEST_CASE("snippets: #line points at the TOML, standard is the highest that applies") {
  auto multi = replace(card, "code = \"frob(1);\"", "code = \"\"\"\nfrob(1);\nfrob(2);\"\"\"\nstd = \"C++20\"");
  multi += "prelude = \"\"\"\nint a = 0;\nint b = 1;\"\"\"\n";
  auto r = run({multi + page_only});
  REQUIRE(r.diags.errors() == 0);
  auto snippets = make_snippets(r.data);
  REQUIRE(snippets.size() == 1);
  const auto& s = snippets[0];
  CHECK(s.name == "entry-frob-0");
  CHECK(s.std == Std::Cpp20);
  CHECK(s.source.find("#line 24 \"card0.toml\"\nvoid frob(int) {}\n") != std::string::npos);
  CHECK(s.source.find("#line 26 \"card0.toml\"\nint a = 0;\nint b = 1;\n") != std::string::npos);
  CHECK(s.source.find("#line 15 \"card0.toml\"\nfrob(1);\nfrob(2);\n") != std::string::npos);
  CHECK(emit_manifest(snippets) == "# Generated by cxxman-gen. Do not edit.\ncxxman_snippet(entry-frob-0 20 \"\")\n");
}

TEST_CASE("snippets: one-line strings with \\n map every line to the same TOML line") {
  auto r = run({replace(card, "code = \"frob(1);\"", "code = \"frob(1);\\nfrob(2);\"")});
  auto s = make_snippets(r.data).at(0).source;
  CHECK(s.find("#line 14 \"card0.toml\"\nfrob(1);\n#line 14 \"card0.toml\"\nfrob(2);\n") != std::string::npos);
}

TEST_CASE("snippets: chain includes earlier examples and their standard") {
  auto two = replace(card, "[[gotcha]]",
                     "std = \"C++23\"\n\n[[example]]\ncode = \"frob(2);\"\n\n[[gotcha]]");
  two = replace(two, "[test]\n", "[test]\nchain = true\n");
  auto r = run({two + page_only});
  REQUIRE(r.diags.errors() == 0);
  auto s = make_snippets(r.data);
  REQUIRE(s.size() == 2);
  CHECK(s[1].std == Std::Cpp23);
  CHECK(s[1].source.find("frob(1);") != std::string::npos);
  CHECK(s[1].source.find("frob(2);") != std::string::npos);
  CHECK(s[0].source.find("frob(2);") == std::string::npos);
}

TEST_CASE("index rows") {
  Data data;
  Diags d;
  parse_index("name\theader\tkind\tsince\turl\nx\ty\tgadget\t\tz\nonly\tthree\tcols\n", "n.tsv", data, d);
  CHECK(d.errors() == 2);
  Diags d2;
  parse_index("wrong header\n", "n.tsv", data, d2);
  CHECK(d2.errors() == 1);
}

TEST_CASE("normalize_key and changelog_section") {
  CHECK(normalize_key("  std::ranges::sort ") == "ranges::sort");
  CHECK(normalize_key("vector::erase") == "vector::erase");

  constexpr std::string_view md =
      "# Changelog\n\n## 1.1.0\n\n### App\n\n- new\n\n## 1.0.0 (2026-12-01)\n\n- old\n";
  CHECK(changelog_section(md, "1.1.0") == "### App\n\n- new");
  CHECK(changelog_section(md, "1.0.0") == "- old");
  CHECK_FALSE(changelog_section(md, "1.0").has_value());
  CHECK_FALSE(changelog_section(md, "2.0.0").has_value());
}

TEST_CASE("data.cpp marks index names covered by a card") {
  auto r = run({replace(card, "tags ", "aliases = [\"twiddle\"]\ntags ") + page_only});
  REQUIRE(r.diags.errors() == 0);
  auto cpp = emit_data_cpp(r.data, "notes");
  CHECK(cpp.find("{\"frob\"sv, \"utility\"sv, \"utility/frob\"sv, Kind::Function, Std::Unknown, 0}") != std::string::npos);
  CHECK(cpp.find("{\"twiddle\"sv, \"utility\"sv, \"utility/twiddle\"sv, Kind::Function, Std::Cpp17, 0}") != std::string::npos);
  CHECK(cpp.find("changelog_text = \"notes\"sv") != std::string::npos);
}

TEST_CASE("page: budgets, types and unknown fields") {
  const auto p = paged(card);
  CHECK(run({replace(p, "description = \"Frobs x.\"", "description = \"1\\n2\\n3\\n4\\n5\\n6\\n7\"")})
            .has("page description has 7 lines; the budget is 6"));
  CHECK(run({replace(p, "description = \"Frobs x.\"", "description = \"" + std::string(73, 'x') + "\"")})
            .has("page description line is 73 characters; the budget is 72"));
  CHECK(run({replace(p, "[\"nothing\"]", "[\"a\", \"b\", \"c\", \"d\", \"e\"]")})
            .has("needs 0-4 page returns, found 5"));
  CHECK(run({replace(p, "[\"none\"]", "[\"\"]")}).has("page throws item must not be empty"));
  CHECK(run({replace(p, "name = \"x\"", "name = \"" + std::string(21, 'x') + "\"")})
            .has("param name is 21 characters; the budget is 20"));
  CHECK(run({replace(p, "throws      =", "warnings = [\"x\"]\nthrows =")}).has("unknown field 'warnings' in [page]"));
  CHECK(run({replace(p, "[program]\n", "[[page.history]]\nstd = \"C++12\"\ntext = \"x\"\n\n[program]\n")})
            .has("unknown standard 'C++12'"));
  CHECK(run({replace(p, "text = \"the value to frob\"", "")}).has("missing required field 'text' in [[page.param]]"));
}

TEST_CASE("page: required fields") {
  const bool warn = !pages_required;
  auto bare = run({card});
  CHECK(bare.diags.errors() == (pages_required ? 3 : 0));
  CHECK(bare.has("[page] needs 'description'", 0, !warn));
  CHECK(bare.has("[page] needs 'returns'", 0, !warn));
  CHECK(bare.has("[page] needs 'throws'", 0, !warn));
  CHECK(bare.has("a callable card without [[page.param]]", 0, false));
  CHECK(bare.has("no [program]", 0, false));
  CHECK(bare.has("SYNOPSIS will be thin", 0, false));

  // A class needs a description only; a modifying container member needs invalidates.
  auto cls = replace(replace(replace(card, "id      = \"frob\"", "id = \"vector\""), "\"function\"", "\"class\""),
                     "header  = \"utility\"", "header = \"vector\"");
  auto member = replace(replace(replace(paged(card), "id      = \"frob\"", "id = \"vector::erase\"\nparent = \"vector\""),
                                "\"function\"", "\"member\""),
                        "header  = \"utility\"", "header = \"vector\"");
  auto r = run({cls, member});
  CHECK(std::ranges::count_if(r.diags.all(), [](const Diag& d) {
          return d.loc.file == "card0.toml" && d.message.starts_with("[page] needs");
        }) == 1);
  CHECK(r.has("[page] needs 'invalidates': this member changes the container", 0, !warn));
  CHECK_FALSE(run({cls, replace(member, "throws      =", "invalidates = \"all at or after the erased ones\"\nthrows =")})
                  .has("needs 'invalidates'", 0, !warn));
}

TEST_CASE("page: history must agree with constexpr badges") {
  auto badged = replace(paged(card), "tags ", "badges = [\"constexpr C++20\"]\ntags ");
  auto row = [](std::string_view std, std::string_view text) {
    return "[[page.history]]\nstd = \"" + std::string(std) + "\"\ntext = \"" + std::string(text) +
           "\"\n\n[program]\n";
  };
  CHECK_FALSE(run({badged}).has("[[page.history]]"));  // no history: nothing to contradict
  CHECK(run({replace(badged, "[program]\n", row("C++17", "constexpr"))})
            .has("badge 'constexpr C++20' needs a C++20 [[page.history]] row"));
  CHECK(run({replace(badged, "[program]\n", row("C++20", "constexpr"))}).diags.errors() == 0);
  CHECK(run({replace(paged(card), "[program]\n", row("C++20", "made constexpr"))})
            .has("but the card has no badge 'constexpr C++20'"));
}

TEST_CASE("page: overload numbers must be ones SYNOPSIS shows") {
  auto described = [](std::string c, std::string_view text) {
    return replace(std::move(c), "description = \"Frobs x.\"", "description = \"" + std::string(text) + "\"");
  };
  // Two signatures: (1), (2), (1-2) are fine; (3) and (2, 3) are not.
  CHECK(run({described(paged(card), "(1) frobs x, (2) x and y, (1-2) both.")}).diags.errors() == 0);
  CHECK(run({described(paged(card), "(3) frobs.")}).has("overload number (3) but SYNOPSIS shows 2 items"));
  CHECK(run({described(paged(card), "Frobs (2, 3).")}).has("overload number (2, 3)"));
  // A call and a standard in parentheses are not overload numbers.
  CHECK(run({described(paged(card), "Like frob(3) (C++26) (see below).")}).diags.errors() == 0);
  // One signature: SYNOPSIS has no numbers at all.
  CHECK(run({replace(card + page_only, "Frobs x.", "(1) frobs x.")})
            .has("overload number (1) but SYNOPSIS shows one unnumbered item"));
  // Declarations, when there are any, set the count, not the signatures.
  constexpr std::string_view two = "[[name]]\nname = \"frob\"\n\n[[name.decl]]\ntext = \"void frob(int);\"\n"
                                   "since = \"C++11\"\n\n[[name.decl]]\ntext = \"void frob(long);\"\nsince = \"C++11\"\n";
  CHECK(run({replace(card + page_only, "Frobs x.", "(2) frobs a long.")}, "2026-11-26", two).diags.errors() == 0);
}

TEST_CASE("program: main, output budget") {
  const auto p = paged(card);
  CHECK(run({replace(p, "int main() { frob(1); }", "void g() {}")}).has("program code needs 'int main('"));
  CHECK(run({replace(p, "output = \"done\\n\"", "output = \"1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\\n10\\n11\\n\"")})
            .has("program output has 11 lines; the budget is 10"));
  CHECK_FALSE(run({replace(p, "output = \"done\\n\"", "output = \"1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\\n10\\n\"")})
                  .has("program output has"));
  CHECK(run({replace(p, "output = \"done\\n\"", "output = \"\"")}).has("program output must not be empty"));
  CHECK(run({replace(p, "output = \"done\\n\"\n", "")}).has("missing required field 'output' in [program]"));
}

TEST_CASE("synopsis: names, budgets, and declarations in data.cpp") {
  constexpr std::string_view syn = R"toml([[name]]
name = "frob"

[[name.decl]]
text  = """
template<class T>
void frob(T x);"""
since = "C++11"
attrs = ["constexpr C++20"]
)toml";
  // A card with one signature but declarations has no "thin SYNOPSIS" warning.
  auto r = run({card + page_only}, "2026-11-26", syn);
  REQUIRE(r.diags.errors() == 0);
  CHECK_FALSE(r.has("SYNOPSIS will be thin", 0, false));
  REQUIRE(r.data.synopses.size() == 1);
  CHECK(r.data.synopses[0].header == "utility");
  CHECK(r.data.synopses[0].decls.at(0).text.value == "template<class T>\nvoid frob(T x);");
  CHECK(synopsis_bytes(r.data) == 33);
  auto cpp = emit_data_cpp(r.data, "");
  CHECK(cpp.find("{.text = \"template<class T>\\nvoid frob(T x);\"sv, .since = Std::Cpp11, "
                 ".removed = Std::Unknown, .attrs = t") != std::string::npos);
  CHECK(cpp.find("Std::Unknown, 0, t") != std::string::npos);  // frob's index row points at them

  CHECK(run({card}, "2026-11-26", replace(std::string(syn), "\"frob\"", "\"vector\""))
            .has("'vector' is not an index name of <utility>"));
  CHECK(run({card}, "2026-11-26", std::string(syn) + std::string(syn)).has("a second [[name]] for 'frob' in <utility>"));
  CHECK(run({card}, "2026-11-26", replace(std::string(syn), "void frob(T x);", std::string(77, 'x')))
            .has("declaration line is 77 characters; the budget is 76"));
  CHECK(run({card}, "2026-11-26", replace(std::string(syn), "attrs", "removed = \"C++11\"\nattrs"))
            .has("declaration is removed in C++11, not after its since C++11"));
  CHECK(run({card}, "2026-11-26", "[[name]]\nname = \"frob\"\n").has("needs 1-16 [[name.decl]] tables, found 0"));
  CHECK(run({card}, "2026-11-26", replace(std::string(syn), "attrs", "atrs")).has("unknown field 'atrs' in [[name.decl]]"));
}

TEST_CASE("programs: own file with #line, expected output, manifest line") {
  auto r = run({replace(paged(card), "output = \"done\\n\"", "output = \"done\\n\"\nstd = \"C++20\"")});
  REQUIRE(r.diags.errors() == 0);
  auto snippets = make_snippets(r.data);
  const auto p = std::ranges::find(snippets, "program-frob", &SnippetFile::name);
  REQUIRE(p != snippets.end());
  CHECK(p->kind == SnippetFile::Kind::program);
  CHECK(p->std == Std::Cpp20);
  CHECK(p->output == "done\n");
  // The code's first line is the line after `code = """`, like snippet blocks.
  const auto code_line = std::to_string(r.data.entries[0].program.code.loc.line);
  CHECK(p->source.find("#line " + code_line + " \"card0.toml\"\nvoid frob(int) {}\nint main() { frob(1); }\n") !=
        std::string::npos);
  CHECK(p->source.find("int main() {\n") == std::string::npos);  // not wrapped like snippets
  CHECK(emit_manifest(snippets).find("cxxman_program(program-frob 20 \"\" \"card0.toml\")\n") != std::string::npos);

  // No std: the snippet floor.
  auto plain = make_snippets(run({paged(card)}).data);
  CHECK(std::ranges::find(plain, "program-frob", &SnippetFile::name)->std == Std::Cpp17);
}

// --- evidence (PLAN 5.10) --------------------------------------------------

namespace {

const std::string hash_a = "sha256:" + std::string(64, 'a');

// Lines: 1 id, 3 [[claim]], 4 field, ...
const std::string evidence = R"toml(id = "frob"

[[claim]]
field   = "gotcha[0]"
text    = "frob is a test fixture"
source  = ["std:utility.frob/2"]
quote   = ["HASH"]
proof   = "PROVE(true);"
checked = 2026-11-20
by      = "agent"
)toml";

Result run_evidence(const std::string& ev, std::string c = paged(card),
                    std::string_view today = "2026-11-26",
                    std::string ev_file = "data/evidence/utility/frob.toml") {
  Result r;
  parse_index(index_tsv, "data/index/names.tsv", r.data, r.diags);
  parse_entry(c, "data/entries/utility/frob.toml", r.data, r.diags);
  std::string text = ev;
  for (auto pos = text.find("HASH"); pos != std::string::npos; pos = text.find("HASH"))
    text.replace(pos, 4, hash_a);
  parse_evidence(text, ev_file, r.data, r.diags);
  sort_tables(r.data);
  if (r.diags.errors() == 0) lint(r.data, today, r.diags);
  return r;
}

std::string ub_card() { return replace(paged(card), "level = \"warn\"", "level = \"ub\""); }

}  // namespace

TEST_CASE("evidence: a valid file lints and does not reach data.cpp") {
  auto r = run_evidence(evidence);
  CHECK(r.diags.errors() == 0);
  REQUIRE(r.data.evidence.size() == 1);
  CHECK(r.data.evidence[0].claims[0].checked == "2026-11-20");
  CHECK(emit_data_cpp(r.data, "").find("sha256") == std::string::npos);
}

TEST_CASE("evidence: the file must mirror a card and carry its id") {
  CHECK(run_evidence(evidence, paged(card), "2026-11-26", "data/evidence/utility/nope.toml")
            .has("no card, recipe or compare for this evidence file"));
  CHECK(run_evidence(replace(evidence, "id = \"frob\"", "id = \"twiddle\"")).has("id 'twiddle' is not 'frob'", 1));
}

TEST_CASE("evidence: a row must name a field and a text still on the card") {
  CHECK(run_evidence(replace(evidence, "gotcha[0]", "gotcha[3]")).has("field 'gotcha[3]' is not on 'frob'", 3));
  CHECK(run_evidence(replace(evidence, "gotcha[0]", "colour")).has("field 'colour' is not on 'frob'"));
  // Editing one word of the claim voids its evidence.
  auto edited = replace(paged(card), "frob is a test fixture", "frob is a test helper");
  CHECK(run_evidence(evidence, edited).has("text is no longer in gotcha[0] of 'frob'", 3));
  // A part of the field is fine; spacing does not matter.
  CHECK(run_evidence(replace(evidence, "\"frob is a test fixture\"", "\"a  test fixture\"")).diags.errors() == 0);
  CHECK(run_evidence(evidence + evidence.substr(evidence.find("[[claim]]")))
            .has("a second row for the same field and text"));
}

TEST_CASE("evidence: unknown and missing fields") {
  CHECK(run_evidence(replace(evidence, "by      =", "who     =")).has("unknown field 'who' in [[claim]]", 10));
  CHECK(run_evidence(replace(evidence, "checked = 2026-11-20\n", "")).has("missing required field 'checked'"));
  CHECK(run_evidence(replace(evidence, "checked = 2026-11-20", "checked = \"2026-11-20\""))
            .has("must be a date like 2026-11-26"));
  CHECK(run_evidence(replace(evidence, "text    = \"frob is a test fixture\"\n", ""))
            .has("missing required field 'text' in [[claim]]"));
}

TEST_CASE("evidence: sources and quotes") {
  CHECK(run_evidence(replace(evidence, "source  = [\"std:utility.frob/2\"]\nquote   = [\"HASH\"]\n", ""))
            .has("a claim needs a source, unless it is observed"));
  for (auto bad : {"std:utility.frob", "std:utility.frob/", "std:utility.frob/2.", "std:/2",
                   "cppref:utility/frob", "cppref:https://x/y#Notes", "doc:http://x", "wiki:x"})
    CHECK(run_evidence(replace(evidence, "std:utility.frob/2", bad)).has("malformed source"));
  for (auto bad : {"std:utility.frob/footnote-", "std:utility.frob/footnote-1a", "std:utility.frob/tab:x",
                   "std:utility.frob/tab:-row-1", "std:utility.frob/tab:x-row-", "std:utility.frob/tab:x y-row-1"})
    CHECK(run_evidence(replace(evidence, "std:utility.frob/2", bad)).has("malformed source"));
  for (auto good : {"std:utility.frob/2.1", "std:utility.frob/code", "cppref:utility/frob#Return_value",
                    "std:input.iterators/tab:inputiterator-row-6", "std:container.reqmts/tab:container.req-row-3"})
    CHECK(run_evidence(replace(evidence, "std:utility.frob/2", good)).diags.errors() == 0);
  // A footnote is not normative: it may support a claim, never carry it.
  CHECK(run_evidence(replace(evidence, "std:utility.frob/2", "std:iterator.requirements.general/footnote-175"))
            .has("a footnote cannot be the first source"));
  CHECK(run_evidence(replace(replace(evidence, "[\"std:utility.frob/2\"]",
                                     "[\"std:utility.frob/2\", \"std:iterator.requirements.general/footnote-175\"]"),
                             "[\"HASH\"]", "[\"HASH\", \"HASH\"]"))
            .diags.errors() == 0);
  CHECK(run_evidence(replace(evidence, "[\"HASH\"]", "[\"HASH\", \"HASH\"]")).has("needs one quote per source"));
  CHECK(run_evidence(replace(evidence, "\"HASH\"", "\"sha256:abc\"")).has("malformed quote 'sha256:abc'"));
  CHECK(run_evidence(replace(evidence, "\"HASH\"", "\"md5:" + std::string(64, 'a') + "\"")).has("malformed quote"));
  const std::string four = "[\"std:a/1\", \"std:a/2\", \"std:a/3\", \"std:a/4\"]";
  CHECK(run_evidence(replace(evidence, "[\"std:utility.frob/2\"]", four)).has("at most 3 sources, found 4"));
  // doc: only for a claim that names the library.
  CHECK(run_evidence(replace(evidence, "std:utility.frob/2", "doc:https://gcc.gnu.org/x"))
            .has("a doc: source is only for a claim that names its library"));
}

TEST_CASE("evidence: proofs, no_proof and observed") {
  auto no_proof = replace(evidence, "proof   = \"PROVE(true);\"", "no_proof = \"ub\"");
  CHECK(run_evidence(no_proof).diags.errors() == 0);
  CHECK(run_evidence(replace(evidence, "proof   = \"PROVE(true);\"\n", "")).has("gotcha[0] needs a proof or no_proof"));
  CHECK(run_evidence(replace(no_proof, "\"ub\"", "\"hard\"")).has("no_proof must be ub, complexity"));
  CHECK(run_evidence(replace(evidence, "proof   =", "no_proof = \"ub\"\nproof   ="))
            .has("a claim with a proof cannot have no_proof"));
  // A ub gotcha cannot be shown by running it.
  CHECK(run_evidence(evidence, ub_card()).has("a ub gotcha cannot have a proof"));
  CHECK(run_evidence(no_proof, ub_card()).diags.errors() == 0);
  // observed: a proof, no no_proof, and the card says it is what libraries do.
  auto observed = replace(evidence, "by      =", "observed = true\nby      =");
  CHECK(run_evidence(observed).has("an observed claim must say it is what implementations do"));
  auto practice = replace(paged(card), "frob is a test fixture", "in practice frob is a test fixture");
  auto observed_practice = replace(observed, "\"frob is a test fixture\"", "\"in practice frob is a test fixture\"");
  CHECK(run_evidence(observed_practice, practice).diags.errors() == 0);
  CHECK(run_evidence(replace(observed_practice, "proof   = \"PROVE(true);\"", "no_proof = \"ub\""), practice)
            .has("observed and no_proof do not go together"));
  CHECK(run_evidence(replace(observed_practice, "proof   = \"PROVE(true);\"\n", ""), practice)
            .has("an observed claim needs a proof"));
  // rejects alone is a proof; it is one statement.
  CHECK(run_evidence(replace(evidence, "proof   = \"PROVE(true);\"", "rejects = \"frob();\"")).diags.errors() == 0);
  CHECK(run_evidence(replace(evidence, "proof   = \"PROVE(true);\"", "rejects = \"frob();\\nfrob();\""))
            .has("rejects is one statement"));
  CHECK(run_evidence(replace(evidence, "by      =", "std = \"C++14\"\nby      =")).has("std below the snippet floor"));
}

TEST_CASE("evidence: dates, by and skip") {
  CHECK(run_evidence(evidence, paged(card), "2026-11-19").has("checked date 2026-11-20 is in the future"));
  CHECK(run_evidence(replace(evidence, "\"agent\"", "\"claude\"")).has("by must be agent or owner, not 'claude'"));
  auto skip = evidence + "\n[[claim.skip]]\ncompiler = \"icc\"\nreason = \"x\"\n";
  CHECK(run_evidence(skip).has("skip compiler must be"));
  CHECK(run_evidence(replace(skip, "\"icc\"", "\"msvc\"")).diags.errors() == 0);
}

TEST_CASE("evidence: a verified card needs every claim field covered") {
  auto verified = replace(paged(card), "tags    = [\"frob\"]", "tags    = [\"frob\"]\nverified = 2026-11-20");
  auto r = run_evidence(evidence, verified);
  CHECK(r.has("verified, but summary has no evidence for 'Frob a value.'"));
  CHECK(r.has("verified, but page.returns[0] has no evidence"));
  CHECK_FALSE(r.has("verified, but gotcha[0]"));

  Result none;
  parse_index(index_tsv, "data/index/names.tsv", none.data, none.diags);
  parse_entry(verified, "data/entries/utility/frob.toml", none.data, none.diags);
  lint(none.data, "2026-11-26", none.diags);
  CHECK(none.has("verified, but there is no evidence file data/evidence/utility/frob.toml"));
}

TEST_CASE("evidence: progress counts cards, gotchas and ub read by the owner") {
  auto p = evidence_progress(run_evidence(evidence).data);
  CHECK(p.cards == 1);
  CHECK(p.cards_done == 0);
  CHECK(p.gotchas == 1);
  CHECK(p.gotchas_done == 1);
  CHECK(p.ub == 0);
  auto no_proof = replace(evidence, "proof   = \"PROVE(true);\"", "no_proof = \"ub\"");
  auto agent = evidence_progress(run_evidence(no_proof, ub_card()).data);
  CHECK(agent.ub == 1);
  CHECK(agent.ub_read == 0);
  auto owner = evidence_progress(run_evidence(replace(no_proof, "\"agent\"", "\"owner\""), ub_card()).data);
  CHECK(owner.ub_read == 1);
}

TEST_CASE("evidence: proofs become one executable per standard and skip list") {
  auto two = evidence + R"toml(
[[claim]]
field   = "page.returns[0]"
text    = "nothing"
source  = ["std:utility.frob/3"]
quote   = ["HASH"]
proof   = "PROVE(1 + 1 == 2);"
std     = "C++20"
checked = 2026-11-20
by      = "agent"

[[claim]]
field   = "page.throws[0]"
text    = "none"
source  = ["std:utility.frob/4"]
quote   = ["HASH"]
rejects = "frob();"
checked = 2026-11-20
by      = "agent"
)toml";
  auto r = run_evidence(two);
  REQUIRE(r.diags.errors() == 0);
  auto snippets = make_snippets(r.data);
  auto find = [&](std::string_view name) { return std::ranges::find(snippets, name, &SnippetFile::name); };
  const auto p17 = find("proof-frob-17");
  REQUIRE(p17 != snippets.end());
  CHECK(p17->kind == SnippetFile::Kind::proof);
  CHECK(p17->source.find("#line 8 \"data/evidence/utility/frob.toml\"\nPROVE(true);\n") != std::string::npos);
  CHECK(p17->source.find("void frob(int) {}") != std::string::npos);  // the card's global
  CHECK(p17->source.find("PROVE(1 + 1") == std::string::npos);
  const auto p20 = find("proof-frob-20");
  REQUIRE(p20 != snippets.end());
  CHECK(p20->std == Std::Cpp20);
  const auto rej = find("rejects-frob");
  REQUIRE(rej != snippets.end());
  CHECK(rej->kind == SnippetFile::Kind::rejects);
  CHECK(rej->source.find("frob();\n}\nint main() { reject(); }") != std::string::npos);
  const auto manifest = emit_manifest(snippets);
  CHECK(manifest.find("cxxman_proof(proof-frob-17 17 \"\" \"data/evidence/utility/frob.toml\")\n") != std::string::npos);
  CHECK(manifest.find("cxxman_rejects(rejects-frob 17 \"\" \"data/evidence/utility/frob.toml:27\")\n") != std::string::npos);

  // A claim's skip joins the card's: another executable.
  auto skipped = make_snippets(run_evidence(evidence + "\n[[claim.skip]]\ncompiler = \"msvc\"\nreason = \"x\"\n").data);
  REQUIRE(std::ranges::find(skipped, "proof-frob-17", &SnippetFile::name) != skipped.end());
  CHECK(std::ranges::find(skipped, "proof-frob-17", &SnippetFile::name)->skip == std::vector<std::string>{"msvc"});
}

TEST_CASE("evidence: a compare row has no [test], so no proof") {
  const std::string compare = R"toml(id       = "frob-vs-twiddle"
title    = "frob vs twiddle"
subjects = ["frob", "twiddle"]

[[row]]
label  = "Speed"
values = ["fast", "slow"]

[[row]]
label  = "Size"
values = ["small", "large"]

[[row]]
label  = "Use"
values = ["often", "rarely"]

[[verdict]]
text = "Use frob."
)toml";
  const std::string row = R"toml(id = "frob-vs-twiddle"

[[claim]]
field   = "row[0].values[1]"
text    = "slow"
source  = ["std:utility.frob/2"]
quote   = ["sha256:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"]
PROOF
checked = 2026-11-20
by      = "agent"
)toml";
  auto lint_row = [&](std::string_view proof) {
    Result r;
    parse_index(index_tsv, "data/index/names.tsv", r.data, r.diags);
    parse_entry(paged(card), "data/entries/utility/frob.toml", r.data, r.diags);
    parse_compare(compare, "data/compare/frob-vs-twiddle.toml", r.data, r.diags);
    parse_evidence(replace(row, "PROOF", proof), "data/evidence/compare/frob-vs-twiddle.toml", r.data, r.diags);
    sort_tables(r.data);
    if (r.diags.errors() == 0) lint(r.data, "2026-11-26", r.diags);
    return r;
  };
  CHECK(lint_row("no_proof = \"complexity\"").diags.errors() == 0);
  CHECK(lint_row("proof = \"PROVE(true);\"").has("a compare row cannot have a proof or rejects"));
}

TEST_CASE("parked claims: all fields, off the card, deleted at two misses") {
  const std::string parked = R"toml([[parked]]
id      = "frob"
field   = "gotcha"
level   = "warn"
text    = "frob is slow on Tuesdays"
tried   = ["cppref:utility/frob", "std:utility.frob"]
missing = "a sentence about Tuesdays"
date    = 2026-11-20
misses  = 0
)toml";
  auto lint_parked = [&](const std::string& p, std::string_view today = "2026-11-26") {
    Result r;
    parse_index(index_tsv, "data/index/names.tsv", r.data, r.diags);
    parse_entry(paged(card), "data/entries/utility/frob.toml", r.data, r.diags);
    parse_parked(p, "data/evidence/parked.toml", r.data, r.diags);
    sort_tables(r.data);
    if (r.diags.errors() == 0) lint(r.data, today, r.diags);
    return r;
  };
  auto ok = lint_parked(parked);
  CHECK(ok.diags.errors() == 0);
  CHECK(evidence_progress(ok.data).parked == 1);

  CHECK(lint_parked(replace(parked, "\"frob is slow on Tuesdays\"", "\"a test fixture\""))
            .has("parked text is still on 'frob' (gotcha[0])"));
  CHECK(lint_parked(replace(parked, "\"frob\"", "\"nope\"")).has("'nope' is not a card, recipe or compare"));
  CHECK(lint_parked(replace(parked, "\"gotcha\"", "\"gotcha[0]\"")).has("parked field 'gotcha[0]' is not a field name"));
  CHECK(lint_parked(replace(parked, "level   = \"warn\"\n", "")).has("a parked gotcha needs its level"));
  CHECK(lint_parked(replace(parked, "\"warn\"", "\"bad\"")).has("unknown gotcha level 'bad'"));
  CHECK(lint_parked(replace(parked, "\"gotcha\"", "\"page.notes\"")).has("level is only for a parked gotcha"));
  CHECK(lint_parked(replace(parked, "[\"cppref:utility/frob\", \"std:utility.frob\"]", "[]"))
            .has("tried must name at least one source"));
  CHECK(lint_parked(replace(parked, "\"std:utility.frob\"", "\"memory\"")).has("tried source 'memory' must start with"));
  CHECK(lint_parked(replace(parked, "\"a sentence about Tuesdays\"", "\"\"")).has("missing must say what"));
  CHECK(lint_parked(replace(parked, "missing = \"a sentence about Tuesdays\"\n", "")).has("missing required field 'missing'"));
  CHECK(lint_parked(parked, "2026-11-19").has("date 2026-11-20 is in the future"));
  CHECK(lint_parked(replace(parked, "misses  = 0", "misses  = 1")).diags.errors() == 0);
  CHECK(lint_parked(replace(parked, "misses  = 0", "misses  = 2")).has("misses is 2: a claim parked through two releases"));
  CHECK(lint_parked(replace(parked, "misses  = 0", "misses  = \"0\"")).has("must be a whole number"));
  CHECK(lint_parked(replace(parked, "date    = 2026-11-20\n", "")).has("missing required field 'date'"));
}
