execute_process(
	COMMAND "${TEST_EXECUTABLE}" "--abort-${TEST_CASE}"
	RESULT_VARIABLE result
)

if(NOT result STREQUAL "86")
	message(FATAL_ERROR "Expected abort for ${TEST_CASE}, got '${result}'")
endif()
