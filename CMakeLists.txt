cmake_minimum_required(VERSION 3.10)

project(libjsonc VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(
	$<$<COMPILE_LANG_AND_ID:C,MSVC>:/w14365>
	$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/w14365>
	$<$<AND:$<COMPILE_LANG_AND_ID:C,Clang>,$<BOOL:${MSVC}>>:/clang:-Wsign-conversion>
	$<$<AND:$<COMPILE_LANG_AND_ID:CXX,Clang>,$<BOOL:${MSVC}>>:/clang:-Wsign-conversion>
	$<$<AND:$<COMPILE_LANG_AND_ID:C,Clang>,$<NOT:$<BOOL:${MSVC}>>>:-Wsign-conversion>
	$<$<AND:$<COMPILE_LANG_AND_ID:CXX,Clang>,$<NOT:$<BOOL:${MSVC}>>>:-Wsign-conversion>
	$<$<COMPILE_LANG_AND_ID:C,AppleClang,GNU>:-Wsign-conversion>
	$<$<COMPILE_LANG_AND_ID:CXX,AppleClang,GNU>:-Wsign-conversion>
)

option(JSONC_BUILD_C_API "Build the compiled C API library" OFF)
option(JSONC_BUILD_SHARED_LIBRARY "Build the C API as a shared library" OFF)
option(JSONC_ENABLE_TEST "Build the test executable" OFF)
option(JSONC_NO_EXCEPTION "Enable JSONC_NO_EXCEPTION macro" OFF)
option(JSONC_USE_EXPECTED "Enable JSONC_USE_EXPECTED macro" OFF)
option(JSONC_USE_TSL_ORDERED_MAP "Use tsl::ordered_map for ordered JSON objects" OFF)
option(JSONC_BUILD_JSON_COMPARISON_BENCHMARK "Build optional nlohmann/json comparison benchmarks" OFF)
set(JSONC_MAX_PARSE_DEPTH "" CACHE STRING "Initial maximum parsed container nesting depth (default 128)")

if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "" AND NOT JSONC_MAX_PARSE_DEPTH MATCHES "^[1-9][0-9]*$")
	message(FATAL_ERROR "JSONC_MAX_PARSE_DEPTH must be a positive integer")
endif()

if(MSVC AND(JSONC_BUILD_C_API OR JSONC_ENABLE_TEST OR JSONC_BUILD_JSON_COMPARISON_BENCHMARK))
	# Individual targets select their exception handling mode below.
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_INIT "${CMAKE_CXX_FLAGS_INIT}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL}")
	string(REPLACE "/W3" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

if(JSONC_BUILD_SHARED_LIBRARY)
	set(jsonc_target_type SHARED)
else()
	set(jsonc_target_type STATIC)
endif()

add_library(libjsonc INTERFACE)
add_library(libjsonc::libjsonc ALIAS libjsonc)

set(JSONC_PUBLIC_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(JSONC_USE_TSL_ORDERED_MAP)
	include(FetchContent)

	FetchContent_Declare(
		tsl_ordered_map
		GIT_REPOSITORY https://github.com/Tessil/ordered-map.git
		GIT_TAG v1.2.0
		GIT_SHALLOW TRUE
	)
	FetchContent_MakeAvailable(tsl_ordered_map)

	target_include_directories(ordered_map SYSTEM INTERFACE
		"$<BUILD_INTERFACE:${tsl_ordered_map_SOURCE_DIR}/include>"
	)
	target_link_libraries(libjsonc INTERFACE tsl::ordered_map)
	target_compile_definitions(libjsonc INTERFACE JSONC_USE_TSL_ORDERED_MAP)
endif()

if(NOT JSONC_BUILD_C_API)
	# Keep C++ header layout while stripping C API headers from consumers.
	set(JSONC_PUBLIC_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/jsonc-public-include")
	file(REMOVE_RECURSE "${JSONC_PUBLIC_INCLUDE_DIR}")
	file(MAKE_DIRECTORY "${JSONC_PUBLIC_INCLUDE_DIR}/sculk")
	file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/include/sculk/jsonc" DESTINATION "${JSONC_PUBLIC_INCLUDE_DIR}/sculk")
endif()

target_include_directories(
	libjsonc
	INTERFACE
	"${JSONC_PUBLIC_INCLUDE_DIR}"
)

target_compile_definitions(
	libjsonc
	INTERFACE
	$<$<BOOL:${JSONC_NO_EXCEPTION}>:JSONC_NO_EXCEPTION>
	$<$<BOOL:${JSONC_USE_EXPECTED}>:JSONC_USE_EXPECTED>
)

target_compile_features(libjsonc INTERFACE cxx_std_23)

if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "")
	target_compile_definitions(libjsonc INTERFACE JSONC_MAX_PARSE_DEPTH=${JSONC_MAX_PARSE_DEPTH})
endif()

file(GLOB_RECURSE JSONC_SOURCES CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

include(CheckIPOSupported)

function(libjsonc_normalized_arch out_var)
	string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" jsonc_arch)

	if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
		if(CMAKE_VS_PLATFORM_NAME)
			string(TOLOWER "${CMAKE_VS_PLATFORM_NAME}" jsonc_arch)
		elseif(CMAKE_GENERATOR_PLATFORM)
			string(TOLOWER "${CMAKE_GENERATOR_PLATFORM}" jsonc_arch)
		elseif(CMAKE_CXX_COMPILER_ARCHITECTURE_ID)
			string(TOLOWER "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" jsonc_arch)
		elseif(NOT jsonc_arch AND CMAKE_SIZEOF_VOID_P EQUAL 8)
			set(jsonc_arch "x64")
		endif()
	endif()

	if(jsonc_arch STREQUAL "x64" OR jsonc_arch STREQUAL "amd64")
		set(jsonc_arch "x86_64")
	elseif(jsonc_arch STREQUAL "arm64" OR jsonc_arch STREQUAL "aarch64")
		set(jsonc_arch "arm64")
	endif()

	set(${out_var} "${jsonc_arch}" PARENT_SCOPE)
endfunction()

libjsonc_normalized_arch(JSONC_ARCH)

set(JSONC_PLATFORM "${CMAKE_SYSTEM_NAME}")
string(TOLOWER "${JSONC_PLATFORM}" JSONC_PLATFORM)
set(JSONC_SHARED_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/libjsonc-package")
set(JSONC_ARTIFACTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/artifacts")

if(JSONC_BUILD_C_API)
	add_library(libjsonc_capi ${jsonc_target_type} ${JSONC_SOURCES})
	add_library(libjsonc::capi ALIAS libjsonc_capi)
	set_target_properties(libjsonc_capi PROPERTIES OUTPUT_NAME "jsonc" PREFIX "lib")

	if(WIN32)
		set_target_properties(libjsonc_capi PROPERTIES IMPORT_PREFIX "lib")
	endif()

	target_link_libraries(libjsonc_capi PUBLIC libjsonc::libjsonc)
	target_include_directories(libjsonc_capi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_compile_features(libjsonc_capi PUBLIC cxx_std_23)

	if(MSVC AND JSONC_ENABLE_TEST AND NOT JSONC_BUILD_SHARED_LIBRARY)
		# Debug iterator proxies interfere with allocation-failure injection in the static C API test build.
		target_compile_definitions(libjsonc_capi PRIVATE _ITERATOR_DEBUG_LEVEL=0)
	endif()

	if(NOT WIN32)
		set_target_properties(libjsonc_capi PROPERTIES POSITION_INDEPENDENT_CODE ON)
	endif()

	if(JSONC_BUILD_SHARED_LIBRARY)
		target_compile_definitions(libjsonc_capi
			PRIVATE
			JSONC_BUILDING_LIBRARY
			INTERFACE
			JSONC_DLL
		)
	endif()

	if(MSVC)
		target_compile_definitions(libjsonc_capi PRIVATE NOMINMAX UNICODE)
		string(REPLACE "/Ob2" "" CMAKE_CXX_FLAGS_RELEASE ${CMAKE_CXX_FLAGS_RELEASE})
		string(REPLACE "/GR" "" CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})
		target_compile_options(libjsonc_capi PRIVATE
			/utf-8
			/W4
			/GR-
			/EHsc
			$<$<CONFIG:Release>:/O2>
			$<$<CONFIG:Release>:/Ob3>
		)

		if(CMAKE_CXX_CLANG_TIDY)
			set_property(TARGET libjsonc_capi APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
		endif()
	else()
		target_compile_options(libjsonc_capi PRIVATE
			-Wall
			-Wextra
			-Wconversion
			-pedantic
			-fexceptions
			-fPIC
			-fno-rtti
			$<$<CONFIG:Release>:-O3>
		)
	endif()

	if(JSONC_BUILD_SHARED_LIBRARY)
		check_ipo_supported(RESULT jsonc_ipo_supported OUTPUT jsonc_ipo_output)

		if(jsonc_ipo_supported)
			set_property(TARGET libjsonc_capi PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
		endif()

		if(APPLE)
			set_target_properties(libjsonc_capi PROPERTIES BUILD_WITH_INSTALL_NAME_DIR ON INSTALL_NAME_DIR "@rpath")
		elseif(UNIX)
			target_compile_options(libjsonc_capi PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden)
			target_link_options(libjsonc_capi PRIVATE
				-static-libstdc++
				-static-libgcc
				-Wl,--no-undefined
				-Wl,--exclude-libs,ALL
			)
			target_link_libraries(libjsonc_capi PRIVATE pthread)
		endif()

		if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
			set(jsonc_package_command
				${CMAKE_COMMAND}
				"-DJSONC_LIBRARY=$<TARGET_FILE:libjsonc_capi>"
				"-DJSONC_READELF=${CMAKE_READELF}"
				"-DJSONC_PACKAGE_DIR=${JSONC_SHARED_OUTPUT_DIR}"
				"-DJSONC_ARTIFACTS_DIR=${JSONC_ARTIFACTS_DIR}"
				"-DJSONC_ARCH=${JSONC_ARCH}"
				-P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/package-linux.cmake"
			)
		else()
			set(jsonc_package_command
				${CMAKE_COMMAND} -E chdir "${JSONC_SHARED_OUTPUT_DIR}"
				${CMAKE_COMMAND} -E tar cfv "${JSONC_ARTIFACTS_DIR}/libjsonc-${JSONC_PLATFORM}-${JSONC_ARCH}.zip" --format=zip include lib bin
			)
		endif()

		add_custom_command(TARGET libjsonc_capi POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E make_directory "${JSONC_ARTIFACTS_DIR}"
			COMMAND ${CMAKE_COMMAND} -E make_directory "${JSONC_SHARED_OUTPUT_DIR}/include/sculk/cjsonc" "${JSONC_SHARED_OUTPUT_DIR}/lib" "${JSONC_SHARED_OUTPUT_DIR}/bin"
			COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/include/sculk/cjsonc" "${JSONC_SHARED_OUTPUT_DIR}/include/sculk/cjsonc"
			COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_LINKER_FILE:libjsonc_capi>" "${JSONC_SHARED_OUTPUT_DIR}/lib/"
			COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:libjsonc_capi>" "${JSONC_SHARED_OUTPUT_DIR}/bin/"
			COMMAND ${jsonc_package_command}
			VERBATIM
			COMMENT "Copying and packaging shared library artifacts"
		)
	endif()
endif()

if(JSONC_ENABLE_TEST)
	enable_testing()
	file(GLOB_RECURSE JSONC_TEST_SOURCES CONFIGURE_DEPENDS
		"${CMAKE_CURRENT_SOURCE_DIR}/tests/example/*.cpp"
	)

	add_executable(libjsonc_example ${JSONC_TEST_SOURCES})
	target_include_directories(libjsonc_example PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}/tests/example"
	)
	target_link_libraries(libjsonc_example PRIVATE libjsonc::libjsonc)
	target_compile_definitions(libjsonc_example PRIVATE JSONC_USE_EXPECTED)

	foreach(jsonc_mode IN ITEMS exceptions no_exceptions auto_no_exceptions explicit_no_exceptions expected expected_exceptions expected_no_detail)
		add_executable(libjsonc_error_modes_${jsonc_mode} tests/error_modes.cpp)
		target_include_directories(libjsonc_error_modes_${jsonc_mode} PRIVATE "${JSONC_PUBLIC_INCLUDE_DIR}")
		target_compile_features(libjsonc_error_modes_${jsonc_mode} PRIVATE cxx_std_23)

		if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_MAX_PARSE_DEPTH=${JSONC_MAX_PARSE_DEPTH})
		endif()

		if(JSONC_USE_TSL_ORDERED_MAP)
			target_link_libraries(libjsonc_error_modes_${jsonc_mode} PRIVATE tsl::ordered_map)
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_USE_TSL_ORDERED_MAP)
		endif()

		if(jsonc_mode STREQUAL "no_exceptions" OR jsonc_mode STREQUAL "explicit_no_exceptions")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_NO_EXCEPTION)
		elseif(jsonc_mode STREQUAL "auto_no_exceptions")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_TEST_AUTO_NO_EXCEPTIONS)
		elseif(jsonc_mode STREQUAL "exceptions")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_TEST_DEFAULT_EXCEPTIONS)
		elseif(jsonc_mode STREQUAL "expected" OR jsonc_mode STREQUAL "expected_exceptions" OR jsonc_mode STREQUAL "expected_no_detail")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_USE_EXPECTED)

			if(jsonc_mode STREQUAL "expected_no_detail")
				target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_EXPECTED_NO_DETAIL_INFO)
			endif()
		endif()

		if(NOT jsonc_mode STREQUAL "exceptions" AND NOT jsonc_mode STREQUAL "explicit_no_exceptions" AND NOT jsonc_mode STREQUAL "expected_exceptions")
			if(MSVC)
				target_compile_options(libjsonc_error_modes_${jsonc_mode} PRIVATE /EHs-c-)
				target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE _HAS_EXCEPTIONS=0)
			else()
				target_compile_options(libjsonc_error_modes_${jsonc_mode} PRIVATE -fno-exceptions)
			endif()
		elseif(MSVC)
			target_compile_options(libjsonc_error_modes_${jsonc_mode} PRIVATE /EHsc)

			# MSVC debug iterator proxies allocate in noexcept vector constructors and interfere with allocation-failure injection.
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE _ITERATOR_DEBUG_LEVEL=0)

			if(CMAKE_CXX_CLANG_TIDY)
				set_property(TARGET libjsonc_error_modes_${jsonc_mode} APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
			endif()
		endif()

		add_test(NAME libjsonc_error_modes_${jsonc_mode} COMMAND libjsonc_error_modes_${jsonc_mode})
	endforeach()

	add_executable(libjsonc_ordered_map_lifetime tests/ordered_map_lifetime.cpp)
	target_include_directories(libjsonc_ordered_map_lifetime PRIVATE "${JSONC_PUBLIC_INCLUDE_DIR}")
	target_compile_features(libjsonc_ordered_map_lifetime PRIVATE cxx_std_23)

	if(JSONC_USE_TSL_ORDERED_MAP)
		target_link_libraries(libjsonc_ordered_map_lifetime PRIVATE tsl::ordered_map)
		target_compile_definitions(libjsonc_ordered_map_lifetime PRIVATE JSONC_USE_TSL_ORDERED_MAP)
	endif()

	add_test(NAME libjsonc_ordered_map_lifetime COMMAND libjsonc_ordered_map_lifetime)

	foreach(jsonc_tool IN ITEMS backend_equivalence backend_benchmark backend_memory_benchmark)
		if(jsonc_tool STREQUAL "backend_equivalence")
			set(jsonc_tool_directory tests)
		else()
			set(jsonc_tool_directory benchmarks)
		endif()

		add_executable(libjsonc_${jsonc_tool} ${jsonc_tool_directory}/${jsonc_tool}.cpp)
		target_link_libraries(libjsonc_${jsonc_tool} PRIVATE libjsonc::libjsonc)

		if(MSVC)
			target_compile_options(libjsonc_${jsonc_tool} PRIVATE /utf-8 /W4 /EHsc)

			if(CMAKE_CXX_CLANG_TIDY)
				set_property(TARGET libjsonc_${jsonc_tool} APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
			endif()

		else()
			target_compile_options(libjsonc_${jsonc_tool} PRIVATE -Wall -Wextra -Wconversion -pedantic)
		endif()
	endforeach()

	foreach(jsonc_value_type IN ITEMS ordered_json json ordered_jsonc jsonc)
		foreach(jsonc_abort_case IN ITEMS key type range utf8 object_utf8 array_utf8)
			add_test(NAME libjsonc_abort_${jsonc_value_type}_${jsonc_abort_case}
				COMMAND ${CMAKE_COMMAND}
				-DTEST_EXECUTABLE=$<TARGET_FILE:libjsonc_error_modes_no_exceptions>
				-DTEST_CASE=${jsonc_value_type}-${jsonc_abort_case}
				-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/error_abort.cmake")
		endforeach()
	endforeach()

	add_test(NAME libjsonc_abort_auto_no_exceptions
		COMMAND ${CMAKE_COMMAND}
		-DTEST_EXECUTABLE=$<TARGET_FILE:libjsonc_error_modes_auto_no_exceptions>
		-DTEST_CASE=json-key
		-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/error_abort.cmake")

	add_test(NAME libjsonc_abort_invalid_comment
		COMMAND ${CMAKE_COMMAND}
		-DTEST_EXECUTABLE=$<TARGET_FILE:libjsonc_error_modes_no_exceptions>
		-DTEST_CASE=jsonc-comment
		-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/error_abort.cmake")

	if(JSONC_BUILD_C_API)
		enable_language(C)
		find_package(Threads REQUIRED)

		foreach(jsonc_c_test IN ITEMS c_api c_api_buffer_error)
			if(jsonc_c_test STREQUAL "c_api")
				set(jsonc_c_test_source tests/c_api.c)
			else()
				set(jsonc_c_test_source tests/c_api_buffer_error_test.c)
			endif()

			add_executable(libjsonc_${jsonc_c_test}_test ${jsonc_c_test_source})
			target_link_libraries(libjsonc_${jsonc_c_test}_test PRIVATE libjsonc::capi)
			set_target_properties(libjsonc_${jsonc_c_test}_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON)
			add_test(NAME libjsonc_${jsonc_c_test}_test COMMAND libjsonc_${jsonc_c_test}_test)
		endforeach()

		add_executable(libjsonc_c_api_cache_test tests/c_api_cache.cpp)
		target_link_libraries(libjsonc_c_api_cache_test PRIVATE libjsonc::capi Threads::Threads)

		if(MSVC)
			if(NOT JSONC_BUILD_SHARED_LIBRARY)
				target_compile_definitions(libjsonc_c_api_cache_test PRIVATE _ITERATOR_DEBUG_LEVEL=0)
			endif()

			target_compile_options(libjsonc_c_api_cache_test PRIVATE /EHsc)

			if(CMAKE_CXX_CLANG_TIDY)
				set_property(TARGET libjsonc_c_api_cache_test APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
			endif()
		endif()

		add_test(NAME libjsonc_c_api_cache_test COMMAND libjsonc_c_api_cache_test)

		if(NOT JSONC_BUILD_SHARED_LIBRARY)
			add_executable(libjsonc_c_api_exception_test tests/c_api_exception.cpp)
			target_link_libraries(libjsonc_c_api_exception_test PRIVATE libjsonc::capi Threads::Threads)

			if(MSVC)
				target_compile_definitions(libjsonc_c_api_exception_test PRIVATE _ITERATOR_DEBUG_LEVEL=0)
				target_compile_options(libjsonc_c_api_exception_test PRIVATE /EHsc)

				if(CMAKE_CXX_CLANG_TIDY)
					set_property(TARGET libjsonc_c_api_exception_test APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
				endif()
			endif()

			add_test(NAME libjsonc_c_api_exception_test COMMAND libjsonc_c_api_exception_test)
		endif()

		if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND JSONC_BUILD_SHARED_LIBRARY)
			add_test(NAME libjsonc_c_api_linux_package
				COMMAND ${CMAKE_COMMAND}
				"-DJSONC_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
				"-DJSONC_TEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/linux-package-test"
				-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/linux_package.cmake")
		endif()
	endif()

	if(MSVC)
		target_compile_definitions(libjsonc_example PRIVATE NOMINMAX UNICODE)
		target_compile_options(libjsonc_example PRIVATE /utf-8 /W4 /EHsc)
		target_compile_options(libjsonc_ordered_map_lifetime PRIVATE /EHsc)

		if(CMAKE_CXX_CLANG_TIDY)
			set_property(TARGET libjsonc_ordered_map_lifetime APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
		endif()
	else()
		target_compile_options(libjsonc_example PRIVATE -Wall -Wextra)
	endif()

	add_custom_command(TARGET libjsonc_example POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/bin"
		COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:libjsonc_example>" "${CMAKE_CURRENT_SOURCE_DIR}/bin/"
		VERBATIM
		COMMENT "Copying test executable to bin"
	)
endif()

if(JSONC_BUILD_JSON_COMPARISON_BENCHMARK)
	include(FetchContent)

	if(POLICY CMP0135)
		cmake_policy(SET CMP0135 NEW)
	endif()

	FetchContent_Declare(nlohmann_json
		URL https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.11.3
		URL_HASH SHA256=0d8ef5af7f9794e3263480193c491549b2ba6cc74bb018906202ada498a79406
	)
	set(JSON_BuildTests OFF CACHE INTERNAL "")
	FetchContent_MakeAvailable(nlohmann_json)
	target_include_directories(nlohmann_json SYSTEM INTERFACE
		"$<BUILD_INTERFACE:${nlohmann_json_SOURCE_DIR}/include>"
	)

	foreach(jsonc_kind IN ITEMS timing memory)
		add_executable(libjsonc_json_comparison_${jsonc_kind} benchmarks/json_comparison_benchmark.cpp)
		target_link_libraries(libjsonc_json_comparison_${jsonc_kind} PRIVATE libjsonc::libjsonc nlohmann_json::nlohmann_json)

		if(jsonc_kind STREQUAL "memory")
			target_compile_definitions(libjsonc_json_comparison_${jsonc_kind} PRIVATE JSONC_COMPARISON_MEMORY)
		endif()

		if(MSVC)
			target_compile_options(libjsonc_json_comparison_${jsonc_kind} PRIVATE /utf-8 /W4 /EHsc /bigobj)

			if(CMAKE_CXX_CLANG_TIDY)
				set_property(TARGET libjsonc_json_comparison_${jsonc_kind} APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
			endif()
		else()
			target_compile_options(libjsonc_json_comparison_${jsonc_kind} PRIVATE -Wall -Wextra -Wconversion -pedantic)
		endif()
	endforeach()

	enable_testing()
	add_test(NAME libjsonc_json_comparison
		COMMAND ${CMAKE_COMMAND}
		"-DTIMING_EXECUTABLE=$<TARGET_FILE:libjsonc_json_comparison_timing>"
		"-DMEMORY_EXECUTABLE=$<TARGET_FILE:libjsonc_json_comparison_memory>"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/compare_json_benchmarks.cmake")
endif()
