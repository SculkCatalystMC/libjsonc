cmake_minimum_required(VERSION 3.20)
project(libjsonc_package_consumer LANGUAGES CXX)

if(JSONC_TEST_SOURCE_CONSUMER)
	add_subdirectory("${JSONC_TEST_SOURCE_DIR}" libjsonc)

	if(JSONC_BUILD_ALL_VARIANTS OR TARGET libjsonc::tsl OR TARGET libjsonc::capi_static)
		message(FATAL_ERROR "The default subproject build must only enable the built-in C++ backend")
	endif()
elseif(JSONC_TEST_DEFAULT_FIND OR JSONC_TEST_CONFLICT OR JSONC_TEST_CAPI_COMPONENT)
	find_package(libjsonc 2 CONFIG REQUIRED)
else()
	find_package(libjsonc 2 CONFIG REQUIRED COMPONENTS ${JSONC_TEST_COMPONENT})
endif()

add_executable(package_consumer main.cpp)
target_link_libraries(package_consumer PRIVATE libjsonc::${JSONC_TEST_COMPONENT})

if(JSONC_TEST_ERROR_MODE STREQUAL "no_exception")
	target_compile_definitions(package_consumer PRIVATE JSONC_NO_EXCEPTION)
elseif(JSONC_TEST_ERROR_MODE STREQUAL "expected")
	target_compile_definitions(package_consumer PRIVATE JSONC_USE_EXPECTED)
elseif(JSONC_TEST_ERROR_MODE STREQUAL "expected_code")
	target_compile_definitions(package_consumer PRIVATE JSONC_USE_EXPECTED JSONC_EXPECTED_NO_DETAIL_INFO)
endif()

if(JSONC_TEST_COMPONENT STREQUAL "tsl")
	target_compile_definitions(package_consumer PRIVATE JSONC_TEST_TSL)
endif()

if(JSONC_TEST_CAPI_COMPONENT)
	target_link_libraries(package_consumer PRIVATE libjsonc::${JSONC_TEST_CAPI_COMPONENT})
	target_compile_definitions(package_consumer PRIVATE JSONC_TEST_C_API)

	if(MSVC AND JSONC_TEST_CAPI_COMPONENT MATCHES "^capi_static")
		target_compile_definitions(package_consumer PRIVATE _ITERATOR_DEBUG_LEVEL=0)
	endif()
endif()

if(JSONC_TEST_CONFLICT STREQUAL "backend")
	target_link_libraries(package_consumer PRIVATE libjsonc::tsl)
elseif(JSONC_TEST_CONFLICT STREQUAL "linkage")
	target_link_libraries(package_consumer PRIVATE libjsonc::capi_static libjsonc::capi_shared)
elseif(JSONC_TEST_CONFLICT STREQUAL "capi_backend")
	target_link_libraries(package_consumer PRIVATE libjsonc::capi_static_tsl)
endif()

enable_testing()
add_test(NAME package_consumer COMMAND package_consumer)
