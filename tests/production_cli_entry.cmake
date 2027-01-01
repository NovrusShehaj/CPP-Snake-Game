if(NOT DEFINED SNAKE_EXECUTABLE)
  message(FATAL_ERROR "SNAKE_EXECUTABLE is required")
endif()

execute_process(
  COMMAND "${SNAKE_EXECUTABLE}" --help
  RESULT_VARIABLE help_status
  OUTPUT_VARIABLE help
  ERROR_VARIABLE help_error
  TIMEOUT 10
)
if(NOT "${help_status}" STREQUAL "0" OR NOT help_error STREQUAL "" OR
   NOT help MATCHES "--frames" OR help MATCHES "--test-win")
  message(FATAL_ERROR "Unexpected production help: ${help_status} ${help} ${help_error}")
endif()

execute_process(
  COMMAND "${SNAKE_EXECUTABLE}" --test-win
  RESULT_VARIABLE hook_status
  OUTPUT_VARIABLE hook_output
  ERROR_VARIABLE hook_error
  TIMEOUT 10
)
if(NOT "${hook_status}" STREQUAL "1" OR NOT hook_output STREQUAL "" OR
   NOT hook_error MATCHES "Unknown argument: --test-win" OR
   hook_error MATCHES "\\[--test-win\\]")
  message(FATAL_ERROR "Production entry point did not reject the removed --test-win option: ${hook_status} ${hook_output} ${hook_error}")
endif()
