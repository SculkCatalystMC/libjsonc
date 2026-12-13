if(NOT JSONC_TSL_INCLUDES)
	file(WRITE "${JSONC_PACKAGE_DIR}/THIRD_PARTY_NOTICES" "No third-party notices for this package.\n")
	return()
endif()

include("${JSONC_TSL_INCLUDES}")

foreach(include_dir IN LISTS jsonc_tsl_includes)
	if(EXISTS "${include_dir}/tsl/ordered_map.h")
		file(READ "${include_dir}/tsl/ordered_map.h" header LIMIT 8192)
		break()
	endif()
endforeach()

string(FIND "${header}" "*/" notice_end)

if(NOT header MATCHES "^/\\*\\*" OR NOT header MATCHES "MIT License"
	OR NOT header MATCHES "Permission is hereby granted"
	OR NOT header MATCHES "THE SOFTWARE IS PROVIDED" OR notice_end LESS 0)
	message(FATAL_ERROR "Cannot find the TSL ordered-map license notice in its header")
endif()

math(EXPR notice_length "${notice_end} + 2")
string(SUBSTRING "${header}" 0 ${notice_length} notice)
file(WRITE "${JSONC_PACKAGE_DIR}/THIRD_PARTY_NOTICES" "tsl-ordered-map\n\n${notice}\n")
