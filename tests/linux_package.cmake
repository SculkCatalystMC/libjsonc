file(MAKE_DIRECTORY "${JSONC_TEST_DIR}/include" "${JSONC_TEST_DIR}/lib" "${JSONC_TEST_DIR}/bin" "${JSONC_TEST_DIR}/artifacts")
file(WRITE "${JSONC_TEST_DIR}/include/header.h" "header")
file(WRITE "${JSONC_TEST_DIR}/lib/libjsonc.so" "library")
file(WRITE "${JSONC_TEST_DIR}/bin/libjsonc.so" "library")
set(ENV{JSONC_TEST_DYNAMIC} "${JSONC_TEST_DIR}/dynamic")
set(ENV{JSONC_TEST_SYMBOLS} "${JSONC_TEST_DIR}/symbols")
file(WRITE "${JSONC_TEST_DIR}/readelf"
	"#!/bin/sh\ncase \"$2\" in\n--dynamic) cat \"$JSONC_TEST_DYNAMIC\" ;;\n--dyn-syms) cat \"$JSONC_TEST_SYMBOLS\" ;;\n*) exit 1 ;;\nesac\n")
execute_process(COMMAND chmod +x "${JSONC_TEST_DIR}/readelf" RESULT_VARIABLE result)

if(NOT result STREQUAL "0")
	message(FATAL_ERROR "Cannot make readelf fixture executable")
endif()

set(package_command
	"${CMAKE_COMMAND}" "-DJSONC_LIBRARY=unused" "-DJSONC_READELF=${JSONC_TEST_DIR}/readelf"
	"-DJSONC_PACKAGE_DIR=${JSONC_TEST_DIR}" "-DJSONC_ARTIFACTS_DIR=${JSONC_TEST_DIR}/artifacts"
	"-DJSONC_ARCH=x86_64" -P "${JSONC_SOURCE_DIR}/cmake/package-linux.cmake")
file(WRITE "${JSONC_TEST_DIR}/dynamic" " (NEEDED) Shared library: [libc.so.6]\n")
file(WRITE "${JSONC_TEST_DIR}/symbols" " UND first@GLIBC_2.9\n UND second@GLIBC_2.10\n")
file(REMOVE "${JSONC_TEST_DIR}/artifacts/libjsonc-linux-x86_64-glibc-2.10.zip")
execute_process(COMMAND ${package_command} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(NOT result STREQUAL "0" OR NOT EXISTS "${JSONC_TEST_DIR}/artifacts/libjsonc-linux-x86_64-glibc-2.10.zip")
	message(FATAL_ERROR "Package version test failed: ${output}${error}")
endif()

file(APPEND "${JSONC_TEST_DIR}/dynamic" " (NEEDED) Shared library: [libstdc++.so.6]\n")
execute_process(COMMAND ${package_command} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(result STREQUAL "0" OR NOT error MATCHES "Unexpected Linux shared library dependency")
	message(FATAL_ERROR "Unexpected dependency was not rejected: ${output}${error}")
endif()

file(WRITE "${JSONC_TEST_DIR}/dynamic" " (NEEDED) Shared library: [libc.so.6]\n")
file(WRITE "${JSONC_TEST_DIR}/symbols" " UND private@GLIBC_PRIVATE\n")
execute_process(COMMAND ${package_command} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(result STREQUAL "0" OR NOT error MATCHES "private glibc symbol")
	message(FATAL_ERROR "Private glibc symbol was not rejected: ${output}${error}")
endif()

file(WRITE "${JSONC_TEST_DIR}/symbols" " UND unversioned\n")
execute_process(COMMAND ${package_command} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(result STREQUAL "0" OR NOT error MATCHES "No versioned glibc imports")
	message(FATAL_ERROR "Missing glibc version was not rejected: ${output}${error}")
endif()
