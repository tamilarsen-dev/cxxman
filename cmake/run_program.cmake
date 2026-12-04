# Runs one [program] (PLAN 5.8) and compares its stdout with the expected
# output. Run with cmake -P; EXE, EXPECTED and TOML are required. Windows
# turns "\n" into "\r\n" on stdout in text mode; CR LF is compared as LF.
foreach(var EXE EXPECTED TOML)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "run_program.cmake: ${var} is required")
  endif()
endforeach()

execute_process(COMMAND ${EXE} OUTPUT_VARIABLE actual RESULT_VARIABLE rc TIMEOUT 10)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "${TOML}: [program] exited with ${rc}, not 0")
endif()
string(REPLACE "\r\n" "\n" actual "${actual}")
file(READ ${EXPECTED} expected)
if(NOT actual STREQUAL expected)
  message(FATAL_ERROR "${TOML}: [program] output differs\n"
                      "--- expected (output)\n${expected}\n--- actual\n${actual}")
endif()
