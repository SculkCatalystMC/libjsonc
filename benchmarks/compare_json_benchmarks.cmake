foreach(kind IN ITEMS TIMING MEMORY)
	if(NOT EXISTS "${${kind}_EXECUTABLE}")
		message(FATAL_ERROR "${kind}_EXECUTABLE does not exist: ${${kind}_EXECUTABLE}")
	endif()

	execute_process(COMMAND "${${kind}_EXECUTABLE}"
		RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT status STREQUAL "0")
		message(FATAL_ERROR "${kind} benchmark failed (${status}): ${error}")
	endif()

	if(NOT output MATCHES "checksum [0-9]+")
		message(FATAL_ERROR "${kind} benchmark did not report a checksum")
	endif()

	string(TOLOWER "${kind}" prefix)

	if(kind STREQUAL "TIMING")
		set(operations construct_each construct_bulk parse serialize copy insert erase lookup_hit lookup_miss update iterate)
	else()
		set(operations construct_each construct_bulk parse serialize)
	endif()

	foreach(library IN ITEMS libjsonc_ordered nlohmann_ordered libjsonc_sorted libjsonc_node nlohmann_sorted)
		foreach(count IN ITEMS 16 512 2048)
			foreach(key_bytes IN ITEMS 8 128)
				foreach(operation IN LISTS operations)
					set(metric "${prefix} ${library} ${count} ${key_bytes} ${operation}")

					if(kind STREQUAL "TIMING")
						string(REGEX MATCH "(^|\n)${metric} ([0-9]+)(\n|$)" matched "${output}")

						if(NOT matched OR CMAKE_MATCH_2 EQUAL 0)
							message(FATAL_ERROR "Missing or zero result: ${metric}")
						endif()
					else()
						string(REGEX MATCH "(^|\n)${metric} ([0-9]+) ([0-9]+)(\n|$)" matched "${output}")

						if(NOT matched OR CMAKE_MATCH_3 LESS CMAKE_MATCH_2)
							message(FATAL_ERROR "Invalid memory result: ${metric}")
						endif()
					endif()
				endforeach()
			endforeach()
		endforeach()

		foreach(operation IN ITEMS nested_parse_compact nested_parse_indented nested_copy nested_serialize)
			set(metric "${prefix} ${library} 32 0 ${operation}")

			if(kind STREQUAL "TIMING")
				string(REGEX MATCH "(^|\n)${metric} ([0-9]+)(\n|$)" matched "${output}")

				if(NOT matched OR CMAKE_MATCH_2 EQUAL 0)
					message(FATAL_ERROR "Missing or zero result: ${metric}")
				endif()
			else()
				string(REGEX MATCH "(^|\n)${metric} ([0-9]+) ([0-9]+)(\n|$)" matched "${output}")

				if(NOT matched OR CMAKE_MATCH_3 LESS CMAKE_MATCH_2)
					message(FATAL_ERROR "Invalid memory result: ${metric}")
				endif()
			endif()
		endforeach()
	endforeach()

	message("${output}")
endforeach()
