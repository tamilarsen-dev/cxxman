FetchContent_Declare(doctest
  URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
  URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
  SYSTEM)
FetchContent_MakeAvailable(doctest)

add_executable(cxxman-tests
  main.cpp
  data_test.cpp
  finder_model_test.cpp
  finder_test.cpp
  gen_test.cpp
  golden_test.cpp
  json_test.cpp
  keys_test.cpp
  lookup_test.cpp
  options_test.cpp
  pager_test.cpp
  search_test.cpp
  render_test.cpp
  screen_test.cpp
  update_test.cpp)
target_link_libraries(cxxman-tests PRIVATE cxxman-gen-lib cxxman-core doctest::doctest)
target_compile_definitions(cxxman-tests PRIVATE
  DOCTEST_CONFIG_USE_STD_HEADERS
  CXXMAN_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
cxxman_warnings(cxxman-tests)
add_test(NAME unit COMMAND cxxman-tests)

add_test(NAME version COMMAND cxxman --version)
# No v0.3 cache, so the one-time note (PLAN 9) cannot come first.
set_tests_properties(version PROPERTIES
  PASS_REGULAR_EXPRESSION "^cxxman ${CXXMAN_VERSION}\n$"
  ENVIRONMENT "CXXMAN_DB_PATH=${CMAKE_CURRENT_BINARY_DIR}/no-v0.3-cache")

# PLAN 12.1 M1: an unknown field fails the lint, naming file and line.
add_test(NAME lint-unknown-field
  COMMAND cxxman-gen ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/unknown-field/data)
set_tests_properties(lint-unknown-field PROPERTIES
  PASS_REGULAR_EXPRESSION "data/entries/frob\\.toml:1: error: unknown field 'colour'")

# PLAN 12.1 M10.6: changing one word of a claim fails the lint.
add_test(NAME lint-evidence-stale
  COMMAND cxxman-gen ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/evidence-stale/data)
set_tests_properties(lint-evidence-stale PROPERTIES
  PASS_REGULAR_EXPRESSION "data/evidence/frob\\.toml:3: error: text is no longer in gotcha\\[0\\]")

# PLAN 12.1 M1: a broken snippet fails with file.toml:line (GCC/Clang use
# file:line:col, MSVC file(line,col)). Needs a nested build, so only with snippets.
if(CXXMAN_CHECK_SNIPPETS)
  add_test(NAME snippet-error-names-toml-line
    COMMAND ${CMAKE_COMMAND} ${CXXMAN_SNIPPET_TOOLCHAIN}
            -DCXXMAN_GEN=$<TARGET_FILE:cxxman-gen>
            -DCXXMAN_DATA=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/broken-snippet/data
            -DCXXMAN_SNIPPET_DIR=${CMAKE_CURRENT_BINARY_DIR}/broken-snippet/snippets
            -DCXXMAN_SNIPPET_BUILD=${CMAKE_CURRENT_BINARY_DIR}/broken-snippet/build
            -DCXXMAN_CONFIG=$<CONFIG>
            -P ${PROJECT_SOURCE_DIR}/cmake/check_snippets.cmake)
  set_tests_properties(snippet-error-names-toml-line PROPERTIES
    PASS_REGULAR_EXPRESSION "frob\\.toml(:15:|\\(15[,)])")

  # PLAN 5.8: a [program] is built and run; its stdout must equal `output`.
  foreach(kind ok wrong)
    add_test(NAME program-output-${kind}
      COMMAND ${CMAKE_COMMAND} ${CXXMAN_SNIPPET_TOOLCHAIN}
              -DCXXMAN_GEN=$<TARGET_FILE:cxxman-gen>
              -DCXXMAN_DATA=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/program-${kind}/data
              -DCXXMAN_SNIPPET_DIR=${CMAKE_CURRENT_BINARY_DIR}/program-${kind}/snippets
              -DCXXMAN_SNIPPET_BUILD=${CMAKE_CURRENT_BINARY_DIR}/program-${kind}/build
              -DCXXMAN_CONFIG=$<CONFIG>
              -P ${PROJECT_SOURCE_DIR}/cmake/check_snippets.cmake)
  endforeach()
  set_tests_properties(program-output-wrong PROPERTIES
    PASS_REGULAR_EXPRESSION "frob\\.toml: \\[program\\] output differs")

  # PLAN 5.10: proofs are built and run; a rejects must not compile.
  foreach(kind ok wrong rejects)
    add_test(NAME proof-${kind}
      COMMAND ${CMAKE_COMMAND} ${CXXMAN_SNIPPET_TOOLCHAIN}
              -DCXXMAN_GEN=$<TARGET_FILE:cxxman-gen>
              -DCXXMAN_DATA=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/proof-${kind}/data
              -DCXXMAN_SNIPPET_DIR=${CMAKE_CURRENT_BINARY_DIR}/proof-${kind}/snippets
              -DCXXMAN_SNIPPET_BUILD=${CMAKE_CURRENT_BINARY_DIR}/proof-${kind}/build
              -DCXXMAN_CONFIG=$<CONFIG>
              -P ${PROJECT_SOURCE_DIR}/cmake/check_snippets.cmake)
  endforeach()
  set_tests_properties(proof-wrong PROPERTIES
    PASS_REGULAR_EXPRESSION "evidence/frob\\.toml:10: PROVE\\(two == 3\\) failed")
  set_tests_properties(proof-rejects PROPERTIES
    PASS_REGULAR_EXPRESSION "evidence/frob\\.toml:19: rejects compiles")
endif()
