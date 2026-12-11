if(CMAKE_HOST_WIN32)
	set(executable_suffix ".exe")
else()
	set(executable_suffix "")
endif()

foreach(backend IN ITEMS BUILTIN TSL)
	set(executable "${${backend}_DIR}/libjsonc_backend_benchmark${executable_suffix}")

	if(NOT EXISTS "${executable}")
		set(executable "${${backend}_DIR}/Release/libjsonc_backend_benchmark${executable_suffix}")
	endif()

	execute_process(
		COMMAND "${executable}"
		RESULT_VARIABLE status
		OUTPUT_VARIABLE ${backend}_output
		ERROR_VARIABLE error_output
	)

	if(NOT status STREQUAL "0")
		message(FATAL_ERROR "${backend} benchmark failed (${status}): ${error_output}")
	endif()

	string(REGEX MATCH "checksum ([0-9]+)" matched "${${backend}_output}")

	if(NOT matched)
		message(FATAL_ERROR "${backend} benchmark did not report a checksum")
	endif()

	set(${backend}_checksum "${CMAKE_MATCH_1}")
endforeach()

foreach(ordering IN ITEMS sorted node ordered)
	foreach(key_length IN ITEMS 8 128)
		foreach(key_count IN ITEMS 512 2048)
			foreach(capacity IN ITEMS copy reserved)
				foreach(operation IN ITEMS insert erase)
					foreach(position IN ITEMS front middle back)
						set(metric "position_${ordering}_${key_length}_${key_count}_${capacity}_${operation}_${position}")

						foreach(backend IN ITEMS BUILTIN TSL)
							string(REGEX MATCH "(^|\n)${metric} ([0-9]+)(\n|$)" matched "${${backend}_output}")

							if(NOT matched OR CMAKE_MATCH_2 STREQUAL "0")
								message(FATAL_ERROR "${backend} benchmark did not report a nonzero ${metric} result")
							endif()

							set(${backend}_time "${CMAKE_MATCH_2}")
						endforeach()

						message(STATUS "${metric}: built-in ${BUILTIN_time} / 1000 ns; TSL ${TSL_time} / 1000 ns")
					endforeach()
				endforeach()
			endforeach()
		endforeach()
	endforeach()
endforeach()

foreach(backend IN ITEMS BUILTIN TSL)
	set(executable "${${backend}_DIR}/libjsonc_backend_memory_benchmark${executable_suffix}")

	if(NOT EXISTS "${executable}")
		set(executable "${${backend}_DIR}/Release/libjsonc_backend_memory_benchmark${executable_suffix}")
	endif()

	execute_process(
		COMMAND "${executable}"
		RESULT_VARIABLE status
		OUTPUT_VARIABLE ${backend}_memory_output
		ERROR_VARIABLE error_output
	)

	if(NOT status STREQUAL "0")
		message(FATAL_ERROR "${backend} memory benchmark failed (${status}): ${error_output}")
	endif()
endforeach()

message(STATUS "Requested bytes per object (retained heap / peak heap during construction; object header separate)")

foreach(key_length IN ITEMS 8 128)
	foreach(key_count IN ITEMS 16 512 2048)
		set(metric "${key_length}_${key_count}")

		foreach(backend IN ITEMS BUILTIN TSL)
			string(REGEX MATCH "(^|\n)${metric} ([0-9]+) ([0-9]+) ([0-9]+)(\n|$)" matched "${${backend}_memory_output}")

			if(NOT matched)
				message(FATAL_ERROR "${backend} memory benchmark did not report ${metric}")
			endif()

			set(${backend}_retained "${CMAKE_MATCH_2}")
			set(${backend}_peak "${CMAKE_MATCH_3}")
			set(${backend}_header "${CMAKE_MATCH_4}")

			if(${backend}_retained EQUAL 0 OR ${backend}_peak LESS ${backend}_retained OR ${backend}_header EQUAL 0)
				message(FATAL_ERROR "${backend} reported invalid memory measurements for ${metric}")
			endif()
		endforeach()

		message(STATUS "${metric}: built-in ${BUILTIN_retained} / ${BUILTIN_peak}, header ${BUILTIN_header}; TSL ${TSL_retained} / ${TSL_peak}, header ${TSL_header}")
	endforeach()
endforeach()

if(NOT BUILTIN_checksum STREQUAL TSL_checksum)
	message(FATAL_ERROR "Benchmark workloads produced different checksums")
endif()

message(STATUS "Median nanoseconds per operation (TSL relative to built-in)")

foreach(key_length IN ITEMS 8 128)
	foreach(key_count IN ITEMS 16 512 2048)
		foreach(operation IN ITEMS insert lookup lookup_miss update erase_front erase_random iterate serialize parse)
			set(metric "${key_length}_${key_count}_${operation}")

			foreach(backend IN ITEMS BUILTIN TSL)
				string(REGEX MATCH "(^|\n)${metric} ([0-9]+)(\n|$)" matched "${${backend}_output}")

				if(NOT matched OR CMAKE_MATCH_2 STREQUAL "0")
					message(FATAL_ERROR "${backend} benchmark did not report a nonzero ${metric} result")
				endif()

				set(${backend}_time "${CMAKE_MATCH_2}")
			endforeach()

			math(EXPR ratio "${TSL_time} * 10000 / ${BUILTIN_time}")
			math(EXPR ratio_whole "${ratio} / 100")
			math(EXPR ratio_fraction "${ratio} % 100")

			if(ratio_fraction LESS 10)
				set(ratio_fraction "0${ratio_fraction}")
			endif()

			foreach(backend IN ITEMS BUILTIN TSL)
				math(EXPR whole "${${backend}_time} / 1000")
				math(EXPR fraction "${${backend}_time} % 1000")

				if(fraction LESS 10)
					set(fraction "00${fraction}")
				elseif(fraction LESS 100)
					set(fraction "0${fraction}")
				endif()

				set(${backend}_formatted "${whole}.${fraction}")
			endforeach()

			message(STATUS "${metric}: built-in ${BUILTIN_formatted} ns; TSL ${TSL_formatted} ns (${ratio_whole}.${ratio_fraction}%)")
		endforeach()
	endforeach()
endforeach()
