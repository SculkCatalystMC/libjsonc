if(NOT JSONC_READELF OR NOT EXISTS "${JSONC_READELF}")
	message(FATAL_ERROR "A target-compatible readelf is required to package the Linux shared library")
endif()

execute_process(
	COMMAND "${JSONC_READELF}" --wide --dynamic "${JSONC_LIBRARY}"
	RESULT_VARIABLE result OUTPUT_VARIABLE dynamic ERROR_VARIABLE error
)

if(NOT result STREQUAL "0")
	message(FATAL_ERROR "Cannot inspect Linux shared library dependencies: ${error}")
endif()

string(REGEX MATCHALL "\\(NEEDED\\)[^\n]*\\[[^]]+\\]" needed_entries "${dynamic}")

foreach(entry IN LISTS needed_entries)
	string(REGEX REPLACE ".*\\[([^]]+)\\].*" "\\1" dependency "${entry}")

	if(NOT dependency MATCHES "^(lib(c|m|pthread|dl|rt|util|resolv)\\.so\\.6|lib(pthread|dl|rt|util|resolv)\\.so\\.[012]|ld-linux(-[^/]*)?\\.so\\.[0-9]+)$")
		message(FATAL_ERROR "Unexpected Linux shared library dependency: ${dependency}")
	endif()
endforeach()

execute_process(
	COMMAND "${JSONC_READELF}" --wide --dyn-syms "${JSONC_LIBRARY}"
	RESULT_VARIABLE result OUTPUT_VARIABLE symbols ERROR_VARIABLE error
)

if(NOT result STREQUAL "0")
	message(FATAL_ERROR "Cannot inspect Linux shared library symbols: ${error}")
endif()

if(symbols MATCHES "UND[ \t]+[^ \t\n]+@GLIBC_PRIVATE")
	message(FATAL_ERROR "Linux shared library requires a private glibc symbol")
endif()

string(REGEX MATCHALL "UND[ \t]+[^ \t\n]+@GLIBC_[0-9]+(\\.[0-9]+)+" glibc_symbols "${symbols}")
set(glibc_version "")

foreach(symbol IN LISTS glibc_symbols)
	string(REGEX REPLACE ".*@GLIBC_" "" version "${symbol}")

	if(NOT glibc_version OR version VERSION_GREATER glibc_version)
		set(glibc_version "${version}")
	endif()
endforeach()

if(NOT glibc_version)
	message(FATAL_ERROR "No versioned glibc imports found in Linux shared library")
endif()

set(package "${JSONC_ARTIFACTS_DIR}/libjsonc-linux-${JSONC_ARCH}-glibc-${glibc_version}.zip")
execute_process(
	COMMAND "${CMAKE_COMMAND}" -E tar cfv "${package}" --format=zip include lib bin
	WORKING_DIRECTORY "${JSONC_PACKAGE_DIR}"
	RESULT_VARIABLE result
)

if(NOT result STREQUAL "0")
	message(FATAL_ERROR "Cannot create Linux package: ${package}")
endif()

message(STATUS "Packaged ${package} (highest required glibc symbol version: ${glibc_version})")
