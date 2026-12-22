# Compiles every snippet written by cxxman-gen (PLAN 5.5): one translation
# unit each, at its own standard, with the CI warning flags. Driven by
# cmake/check_snippets.cmake; not part of the main project.
cmake_minimum_required(VERSION 3.25)
project(cxxman_snippets LANGUAGES CXX)

if(NOT CXXMAN_SNIPPET_DIR)
  message(FATAL_ERROR "CXXMAN_SNIPPET_DIR is required")
endif()

# A skip of "clang" covers every Clang (Linux and AppleClang); a skip of
# "apple_clang" covers only AppleClang and its libc++; "libcxx" covers only
# Clang with -stdlib=libc++ outside Apple.
if(MSVC)
  set(compiler msvc)
  set(compiler_keys msvc)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
  set(compiler apple_clang)
  set(compiler_keys clang apple_clang)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_FLAGS MATCHES "-stdlib=libc\\+\\+")
  set(compiler libcxx)
  set(compiler_keys clang libcxx)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set(compiler clang)
  set(compiler_keys clang)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  set(compiler gcc)
  set(compiler_keys gcc)
else()
  message(FATAL_ERROR "snippets: unsupported compiler ${CMAKE_CXX_COMPILER_ID}")
endif()

# Called by the generated manifest.
function(cxxman_snippet name std skip)
  foreach(key IN LISTS compiler_keys)
    if(key IN_LIST skip)
      message(STATUS "snippet skipped on ${compiler}: ${name}")
      return()
    endif()
  endforeach()
  set_property(GLOBAL APPEND PROPERTY cxxman_snippets_${std} ${CXXMAN_SNIPPET_DIR}/${name}.cpp)
  set_property(GLOBAL APPEND PROPERTY cxxman_standards ${std})
endfunction()

if(MSVC)
  set(warnings /W4 /WX /wd4189 /permissive- /utf-8)
else()
  set(warnings -Wall -Wextra -Werror -Wno-unused-variable -Wno-unused-but-set-variable)
endif()

# A [program] (PLAN 5.8): an executable, run after it is built; the build
# fails when its stdout differs from the expected output.
function(cxxman_program name std skip toml)
  foreach(key IN LISTS compiler_keys)
    if(key IN_LIST skip)
      message(STATUS "program skipped on ${compiler}: ${name}")
      return()
    endif()
  endforeach()
  add_executable(${name} ${CXXMAN_SNIPPET_DIR}/${name}.cpp)
  set_target_properties(${name} PROPERTIES
    CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  target_compile_options(${name} PRIVATE ${warnings})
  add_custom_command(TARGET ${name} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:${name}>
            -DEXPECTED=${CXXMAN_SNIPPET_DIR}/${name}.out -DTOML=${toml}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/../run_program.cmake
    VERBATIM)
endfunction()

# A card's proofs (PLAN 5.10): an executable, run after it is built; the
# build fails when a PROVE fails.
function(cxxman_proof name std skip toml)
  foreach(key IN LISTS compiler_keys)
    if(key IN_LIST skip)
      message(STATUS "proof skipped on ${compiler}: ${name}")
      return()
    endif()
  endforeach()
  add_executable(${name} ${CXXMAN_SNIPPET_DIR}/${name}.cpp)
  set_target_properties(${name} PROPERTIES
    CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  target_compile_options(${name} PRIVATE ${warnings})
  add_custom_command(TARGET ${name} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:${name}> -DTOML=${toml}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/../run_proof.cmake
    VERBATIM)
endfunction()

# A `rejects` (PLAN 5.10) must not compile. Checked while this project is
# configured; the result is cached by the file's content, so an unchanged
# file is not compiled again. Warnings are not errors here: a rejection is a
# compile error.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
if(MSVC)
  set(rejects_flags /permissive- /utf-8)
endif()
function(cxxman_rejects name std skip where)
  foreach(key IN LISTS compiler_keys)
    if(key IN_LIST skip)
      message(STATUS "rejects skipped on ${compiler}: ${name}")
      return()
    endif()
  endforeach()
  set(src ${CXXMAN_SNIPPET_DIR}/${name}.cpp)
  file(SHA256 ${src} hash)
  set(var CXXMAN_REJECTS_COMPILES_${hash})
  if(NOT DEFINED ${var})
    try_compile(${var} SOURCES ${src}
      COMPILE_DEFINITIONS ${rejects_flags}
      CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  endif()
  if(${var})
    message(SEND_ERROR "${where}: rejects compiles on ${compiler}; it must not")
  endif()
endfunction()

include(${CXXMAN_SNIPPET_DIR}/manifest.cmake)

get_property(standards GLOBAL PROPERTY cxxman_standards)
list(REMOVE_DUPLICATES standards)
foreach(std IN LISTS standards)
  get_property(files GLOBAL PROPERTY cxxman_snippets_${std})
  list(LENGTH files count)
  message(STATUS "snippets: ${count} at C++${std} on ${compiler}")
  add_library(snippets_cxx${std} OBJECT ${files})
  set_target_properties(snippets_cxx${std} PROPERTIES
    CXX_STANDARD ${std} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  target_compile_options(snippets_cxx${std} PRIVATE ${warnings})
  if(MSVC)
    # The VS generator archives object libraries, and every snippet defines
    # main: silence "already defined; second definition ignored".
    set_target_properties(snippets_cxx${std} PROPERTIES STATIC_LIBRARY_OPTIONS /IGNORE:4006)
  endif()
endforeach()
