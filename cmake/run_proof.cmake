# Runs one card's proofs (PLAN 5.10). Run with cmake -P; EXE and TOML are
# required. A failed PROVE prints "<evidence file>:<line>: PROVE(...) failed"
# and the run exits 1.
foreach(var EXE TOML)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "run_proof.cmake: ${var} is required")
  endif()
endforeach()

execute_process(COMMAND ${EXE} OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc TIMEOUT 10)
if(NOT rc STREQUAL "0")
  # Indented lines are printed as they are; CMake wraps the others.
  string(REPLACE "\n" "\n  " lines "  ${out}${err}")
  message(FATAL_ERROR "${TOML}: a proof failed (exit ${rc})\n${lines}")
endif()
