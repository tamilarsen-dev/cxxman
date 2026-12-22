# Configures and builds cmake/snippets with the main build's toolchain.
# Run with cmake -P. With CXXMAN_GEN and CXXMAN_DATA set, it first runs
# cxxman-gen on that data (used by the tests).
foreach(var CXXMAN_SOURCE_DIR CXXMAN_GENERATOR CXXMAN_SNIPPET_DIR CXXMAN_SNIPPET_BUILD)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "check_snippets.cmake: ${var} is required")
  endif()
endforeach()

if(CXXMAN_GEN)
  execute_process(COMMAND ${CXXMAN_GEN} --snippets ${CXXMAN_SNIPPET_DIR} ${CXXMAN_DATA}
                  RESULT_VARIABLE rc)
  if(rc)
    message(FATAL_ERROR "cxxman-gen failed")
  endif()
endif()

set(configure
  -S ${CXXMAN_SOURCE_DIR}/cmake/snippets
  -B ${CXXMAN_SNIPPET_BUILD}
  -G ${CXXMAN_GENERATOR}
  -DCXXMAN_SNIPPET_DIR=${CXXMAN_SNIPPET_DIR})
if(CXXMAN_PLATFORM)
  list(APPEND configure -A ${CXXMAN_PLATFORM})
endif()
if(CXXMAN_TOOLSET)
  list(APPEND configure -T ${CXXMAN_TOOLSET})
endif()
if(NOT CXXMAN_GENERATOR MATCHES "^Visual Studio")
  list(APPEND configure -DCMAKE_CXX_COMPILER=${CXXMAN_CXX})
endif()
if(CXXMAN_BUILD_TYPE)
  list(APPEND configure -DCMAKE_BUILD_TYPE=${CXXMAN_BUILD_TYPE})
endif()
# The main build's flags, e.g. -stdlib=libc++ (the libcxx skip key).
if(CXXMAN_CXX_FLAGS)
  list(APPEND configure "-DCMAKE_CXX_FLAGS=${CXXMAN_CXX_FLAGS}")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} ${configure} RESULT_VARIABLE rc)
if(rc)
  message(FATAL_ERROR "configuring the snippet project failed")
endif()

# A bare --parallel is "make -j" with no limit under Makefile generators: one
# compiler per snippet at once, which runs a small CI runner out of memory.
# Use one job per logical core unless CMAKE_BUILD_PARALLEL_LEVEL says otherwise.
set(build --build ${CXXMAN_SNIPPET_BUILD})
if(NOT DEFINED ENV{CMAKE_BUILD_PARALLEL_LEVEL})
  cmake_host_system_information(RESULT cores QUERY NUMBER_OF_LOGICAL_CORES)
  list(APPEND build --parallel ${cores})
endif()
if(CXXMAN_CONFIG)
  list(APPEND build --config ${CXXMAN_CONFIG})
endif()
# Keep going after a failure, so one run reports every broken snippet.
if(CXXMAN_GENERATOR MATCHES "Makefiles")
  list(APPEND build -- -k)
elseif(CXXMAN_GENERATOR MATCHES "^Ninja")
  list(APPEND build -- -k 0)
endif()
execute_process(COMMAND ${CMAKE_COMMAND} ${build} RESULT_VARIABLE rc)
if(rc)
  message(FATAL_ERROR "a snippet does not compile or a program fails; the errors above name the TOML files")
endif()
