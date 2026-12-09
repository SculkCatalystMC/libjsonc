if(CMAKE_HOST_WIN32)
	set(executable_suffix ".exe")
else()
	set(executable_suffix "")
endif()

foreach(backend IN ITEMS BUILTIN TSL)
	set(executable "${${backend}_DIR}/libjsonc_backend_equivalence${executable_suffix}")

	if(NOT EXISTS "${executable}")
		set(executable "${${backend}_DIR}/Release/libjsonc_backend_equivalence${executable_suffix}")
	endif()

	execute_process(
		COMMAND "${executable}"
		RESULT_VARIABLE status
		OUTPUT_VARIABLE ${backend}_output
		ERROR_VARIABLE error_output
	)

	if(NOT status STREQUAL "0")
		message(FATAL_ERROR "${backend} behavior test failed (${status}): ${error_output}")
	endif()
endforeach()

if(NOT BUILTIN_output STREQUAL TSL_output)
	message(FATAL_ERROR "Backend behavior differs for the deterministic operation trace")
endif()

message(STATUS "Backend operation traces match")
