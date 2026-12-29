cmake_minimum_required(VERSION 3.20)

set(jsonc_version_header "${CMAKE_CURRENT_LIST_DIR}/include/sculk/jsonc/detail/config.hpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${jsonc_version_header}")

foreach(component IN ITEMS MAJOR MINOR PATCH)
	set(jsonc_version_pattern "^#[ \t]*define[ \t]+JSONC_VERSION_${component}[ \t]+(0|[1-9][0-9]*)[ \t]*$")
	file(STRINGS "${jsonc_version_header}" jsonc_version_line REGEX "${jsonc_version_pattern}")
	list(LENGTH jsonc_version_line jsonc_version_count)

	if(NOT jsonc_version_count EQUAL 1)
		message(FATAL_ERROR "Expected one numeric JSONC_VERSION_${component} definition in ${jsonc_version_header}")
	endif()

	string(REGEX REPLACE "${jsonc_version_pattern}" "\\1" JSONC_VERSION_${component} "${jsonc_version_line}")

	if(JSONC_VERSION_${component} GREATER 255)
		message(FATAL_ERROR "JSONC_VERSION_${component} must fit in the C API's uint8_t version component")
	endif()
endforeach()

project(libjsonc VERSION "${JSONC_VERSION_MAJOR}.${JSONC_VERSION_MINOR}.${JSONC_VERSION_PATCH}" LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(
	$<$<COMPILE_LANG_AND_ID:C,MSVC>:/w14365>
	$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/w14365>
	$<$<COMPILE_LANG_AND_ID:C,Clang,AppleClang,GNU>:-Wsign-conversion>
	$<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang,GNU>:-Wsign-conversion>
)

option(JSONC_BUILD_C_API "Build the compiled C API library" OFF)
option(JSONC_BUILD_SHARED_LIBRARY "Build the C API as a shared library" OFF)
option(JSONC_BUILD_MODULES "Build the C++ named module interface" OFF)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
	set(jsonc_all_variants_default ON)
else()
	set(jsonc_all_variants_default OFF)
endif()

option(JSONC_BUILD_ALL_VARIANTS "Build and install both C API linkage variants" ${jsonc_all_variants_default})
option(JSONC_ENABLE_TEST "Build the test executable" OFF)
option(JSONC_BUILD_FUZZER "Build the Clang libFuzzer target" OFF)
option(JSONC_NO_EXCEPTION "Enable JSONC_NO_EXCEPTION macro" OFF)
option(JSONC_USE_EXPECTED "Enable JSONC_USE_EXPECTED macro" OFF)
option(JSONC_BUILD_JSON_COMPARISON_BENCHMARK "Build optional nlohmann/json comparison benchmarks" OFF)
set(JSONC_MAX_PARSE_DEPTH "" CACHE STRING "Initial maximum parsed container nesting depth (default 128)")

if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "" AND NOT JSONC_MAX_PARSE_DEPTH MATCHES "^[1-9][0-9]*$")
	message(FATAL_ERROR "JSONC_MAX_PARSE_DEPTH must be a positive integer")
endif()

if(MSVC AND(JSONC_BUILD_ALL_VARIANTS OR JSONC_BUILD_C_API OR JSONC_ENABLE_TEST OR JSONC_BUILD_FUZZER OR JSONC_BUILD_JSON_COMPARISON_BENCHMARK))
	# Individual targets select their exception handling mode below.
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_INIT "${CMAKE_CXX_FLAGS_INIT}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL}")
	string(REPLACE "/W3" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

set(JSONC_PUBLIC_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(NOT JSONC_BUILD_ALL_VARIANTS AND NOT JSONC_BUILD_C_API)
	# Keep C++ header layout while stripping C API headers from consumers.
	set(JSONC_PUBLIC_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/jsonc-public-include")
	file(REMOVE_RECURSE "${JSONC_PUBLIC_INCLUDE_DIR}")
	file(MAKE_DIRECTORY "${JSONC_PUBLIC_INCLUDE_DIR}/sculk")
	file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/include/sculk/jsonc" DESTINATION "${JSONC_PUBLIC_INCLUDE_DIR}/sculk")
endif()

set(jsonc_cpp_components libjsonc)
add_library(libjsonc_libjsonc INTERFACE)
add_library(libjsonc::libjsonc ALIAS libjsonc_libjsonc)
set_target_properties(libjsonc_libjsonc PROPERTIES EXPORT_NAME libjsonc)
target_include_directories(libjsonc_libjsonc INTERFACE
	"$<BUILD_INTERFACE:${JSONC_PUBLIC_INCLUDE_DIR}>"
	"$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_compile_definitions(libjsonc_libjsonc INTERFACE
	$<$<BOOL:${JSONC_NO_EXCEPTION}>:JSONC_NO_EXCEPTION>
	$<$<BOOL:${JSONC_USE_EXPECTED}>:JSONC_USE_EXPECTED>)
target_compile_features(libjsonc_libjsonc INTERFACE cxx_std_23)

if(JSONC_BUILD_MODULES)
	if(CMAKE_VERSION VERSION_LESS 3.28)
		message(FATAL_ERROR "JSONC_BUILD_MODULES requires CMake 3.28 or newer")
	endif()

	if(NOT CMAKE_GENERATOR MATCHES "Ninja|Visual Studio")
		message(FATAL_ERROR "JSONC_BUILD_MODULES requires a Ninja or Visual Studio generator")
	endif()

	add_library(libjsonc_modules STATIC)
	add_library(libjsonc::modules ALIAS libjsonc_modules)
	set_target_properties(libjsonc_modules PROPERTIES EXPORT_NAME modules)
	target_sources(libjsonc_modules
		PUBLIC
		FILE_SET CXX_MODULES
		FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/libjsonc.cppm")
	target_link_libraries(libjsonc_modules PUBLIC libjsonc::libjsonc)
	target_compile_features(libjsonc_modules PUBLIC cxx_std_23)

	if(NOT JSONC_NO_EXCEPTION AND NOT JSONC_USE_EXPECTED)
		target_compile_options(libjsonc_modules PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:/EHsc>")
	endif()
endif()

if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "")
	target_compile_definitions(libjsonc_libjsonc INTERFACE JSONC_MAX_PARSE_DEPTH=${JSONC_MAX_PARSE_DEPTH})
endif()

file(GLOB_RECURSE JSONC_SOURCES CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/src/capi/*.cpp"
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
set(JSONC_ARTIFACTS_DIR "${CMAKE_CURRENT_BINARY_DIR}/artifacts")

function(libjsonc_add_capi linkage)
	set(component "capi_${linkage}")

	set(target "libjsonc_${component}")

	if(linkage STREQUAL "shared")
		set(type SHARED)
		set(output_name jsonc)
	else()
		set(type STATIC)
		set(output_name jsonc_static)
	endif()

	add_library(${target} ${type} ${JSONC_SOURCES})
	add_library(libjsonc::${component} ALIAS ${target})
	set_target_properties(${target} PROPERTIES
		OUTPUT_NAME "${output_name}" PREFIX "lib" EXPORT_NAME "${component}"
		INTERFACE_JSONC_CAPI_LINKAGE "${linkage}"
		COMPATIBLE_INTERFACE_STRING "JSONC_CAPI_LINKAGE")

	if(WIN32)
		set_target_properties(${target} PROPERTIES IMPORT_PREFIX "lib")
	else()
		set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
	endif()

	target_link_libraries(${target} PRIVATE "$<BUILD_INTERFACE:libjsonc::libjsonc>")
	target_include_directories(${target} PUBLIC
		"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
		"$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
	target_compile_features(${target} PRIVATE cxx_std_23)

	if(MSVC AND JSONC_ENABLE_TEST AND linkage STREQUAL "static")
		# Debug iterator proxies interfere with allocation-failure injection in static tests.
		target_compile_definitions(${target} PRIVATE _ITERATOR_DEBUG_LEVEL=0)
	endif()

	if(linkage STREQUAL "shared")
		target_compile_definitions(${target} PRIVATE JSONC_BUILDING_LIBRARY INTERFACE JSONC_DLL)

		if(jsonc_ipo_supported)
			set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
		endif()

		if(APPLE)
			set_target_properties(${target} PROPERTIES BUILD_WITH_INSTALL_NAME_DIR ON INSTALL_NAME_DIR "@rpath")
		elseif(UNIX)
			target_compile_options(${target} PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden)
			target_link_options(${target} PRIVATE
				-Wl,--no-undefined -Wl,--exclude-libs,ALL)
			target_link_libraries(${target} PRIVATE pthread)
		endif()
	endif()

	if(MSVC)
		target_compile_definitions(${target} PRIVATE NOMINMAX UNICODE)
		target_compile_options(${target} PRIVATE /utf-8 /W4 /GR- /EHsc
			$<$<CONFIG:Release>:/O2> $<$<CONFIG:Release>:/Ob3>)

		if(CMAKE_CXX_CLANG_TIDY)
			set_property(TARGET ${target} APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
		endif()
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wconversion -pedantic
			-fexceptions -fPIC -fno-rtti $<$<CONFIG:Release>:-O3>)
	endif()
endfunction()

set(jsonc_capi_components)

if(JSONC_BUILD_ALL_VARIANTS OR JSONC_BUILD_C_API)
	if(MSVC)
		string(REPLACE "/Ob2" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
		string(REPLACE "/GR" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	endif()

	if(JSONC_BUILD_ALL_VARIANTS OR JSONC_BUILD_SHARED_LIBRARY)
		check_ipo_supported(RESULT jsonc_ipo_supported OUTPUT jsonc_ipo_output)
	endif()

	if(JSONC_BUILD_ALL_VARIANTS)
		set(jsonc_capi_linkages static shared)
	else()
		if(JSONC_BUILD_SHARED_LIBRARY)
			set(jsonc_capi_linkages shared)
		else()
			set(jsonc_capi_linkages static)
		endif()
	endif()

	foreach(jsonc_linkage IN LISTS jsonc_capi_linkages)
		libjsonc_add_capi(${jsonc_linkage})
		list(APPEND jsonc_capi_components "capi_${jsonc_linkage}")
	endforeach()

	if(JSONC_BUILD_SHARED_LIBRARY)
		set(jsonc_selected_capi "libjsonc_capi_shared")
	else()
		set(jsonc_selected_capi "libjsonc_capi_static")
	endif()

	add_library(libjsonc::capi ALIAS ${jsonc_selected_capi})
endif()

if(JSONC_BUILD_ALL_VARIANTS OR(JSONC_BUILD_C_API AND JSONC_BUILD_SHARED_LIBRARY))
	if(JSONC_BUILD_ALL_VARIANTS)
		set(jsonc_package_targets libjsonc_capi_shared)
	else()
		set(jsonc_package_targets "${jsonc_selected_capi}")
	endif()

	list(GET jsonc_package_targets 0 jsonc_primary_package_target)

	set(jsonc_package_copy_commands)

	foreach(jsonc_target IN LISTS jsonc_package_targets)
		list(APPEND jsonc_package_copy_commands
			COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_LINKER_FILE:${jsonc_target}>" "${JSONC_SHARED_OUTPUT_DIR}/lib/"
			COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${jsonc_target}>" "${JSONC_SHARED_OUTPUT_DIR}/bin/")
	endforeach()

	if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
		set(jsonc_package_command
			${CMAKE_COMMAND}
			"-DJSONC_LIBRARY=$<TARGET_FILE:${jsonc_primary_package_target}>"
			"-DJSONC_READELF=${CMAKE_READELF}"
			"-DJSONC_PACKAGE_DIR=${JSONC_SHARED_OUTPUT_DIR}"
			"-DJSONC_ARTIFACTS_DIR=${JSONC_ARTIFACTS_DIR}"
			"-DJSONC_ARCH=${JSONC_ARCH}"
			-P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/package-linux.cmake")
	else()
		if(APPLE)
			set(JSONC_PLATFORM macos)

			if(CMAKE_OSX_DEPLOYMENT_TARGET)
				set(jsonc_package_version "-min-${CMAKE_OSX_DEPLOYMENT_TARGET}")
			endif()
		endif()

		set(jsonc_package_command
			${CMAKE_COMMAND} -E chdir "${JSONC_SHARED_OUTPUT_DIR}"
			${CMAKE_COMMAND} -E tar cfv "${JSONC_ARTIFACTS_DIR}/libjsonc-${JSONC_PLATFORM}-${JSONC_ARCH}${jsonc_package_version}.zip" --format=zip include lib bin LICENSE THIRD_PARTY_NOTICES)
	endif()

	add_custom_target(libjsonc_package
		COMMAND ${CMAKE_COMMAND} -E make_directory "${JSONC_ARTIFACTS_DIR}"
		COMMAND ${CMAKE_COMMAND} -E rm -rf "${JSONC_SHARED_OUTPUT_DIR}/include" "${JSONC_SHARED_OUTPUT_DIR}/lib" "${JSONC_SHARED_OUTPUT_DIR}/bin"
		COMMAND ${CMAKE_COMMAND} -E make_directory "${JSONC_SHARED_OUTPUT_DIR}/include" "${JSONC_SHARED_OUTPUT_DIR}/lib" "${JSONC_SHARED_OUTPUT_DIR}/bin"
		COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/include/sculk/cjsonc/libjsonc.h" "${JSONC_SHARED_OUTPUT_DIR}/include/libjsonc.h"
		COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${JSONC_SHARED_OUTPUT_DIR}/LICENSE"
		COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES" "${JSONC_SHARED_OUTPUT_DIR}/THIRD_PARTY_NOTICES"
		${jsonc_package_copy_commands}
		COMMAND ${jsonc_package_command}
		DEPENDS ${jsonc_package_targets}
		VERBATIM
		COMMENT "Copying and packaging shared library artifacts")
endif()

if(jsonc_capi_components)
	install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/sculk/cjsonc"
		DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/sculk")
endif()

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/sculk/jsonc"
	DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/sculk")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES"
	DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/libjsonc")
set(jsonc_available_components ${jsonc_cpp_components} ${jsonc_capi_components})
set(jsonc_config_install_dir "${CMAKE_INSTALL_LIBDIR}/cmake/libjsonc")

foreach(jsonc_component IN LISTS jsonc_available_components)
	if(jsonc_component STREQUAL "libjsonc" AND JSONC_BUILD_MODULES)
		install(TARGETS libjsonc_${jsonc_component} libjsonc_modules
			EXPORT libjsonc_${jsonc_component}Targets
			ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
			LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
			RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
			FILE_SET CXX_MODULES DESTINATION "${CMAKE_INSTALL_DATADIR}/libjsonc/modules")
		install(EXPORT libjsonc_${jsonc_component}Targets
			NAMESPACE libjsonc:: DESTINATION "${jsonc_config_install_dir}")
	else()
		install(TARGETS libjsonc_${jsonc_component}
			EXPORT libjsonc_${jsonc_component}Targets
			ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
			LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
			RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
		install(EXPORT libjsonc_${jsonc_component}Targets
			NAMESPACE libjsonc:: DESTINATION "${jsonc_config_install_dir}")
	endif()
endforeach()

configure_package_config_file(
	"${CMAKE_CURRENT_SOURCE_DIR}/cmake/libjsoncConfig.cmake.in"
	"${CMAKE_CURRENT_BINARY_DIR}/libjsoncConfig.cmake"
	INSTALL_DESTINATION "${jsonc_config_install_dir}"
)

if(NOT jsonc_capi_components)
	set(jsonc_version_arch_independent ARCH_INDEPENDENT)
endif()

write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/libjsoncConfigVersion.cmake"
	VERSION "${PROJECT_VERSION}"
	COMPATIBILITY SameMajorVersion
	${jsonc_version_arch_independent}
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/libjsoncConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/libjsoncConfigVersion.cmake"
	DESTINATION "${jsonc_config_install_dir}")

if(JSONC_BUILD_FUZZER)
	if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
		message(FATAL_ERROR "JSONC_BUILD_FUZZER requires Clang with libFuzzer and AddressSanitizer")
	endif()
	if(CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
		message(FATAL_ERROR "On Windows, JSONC_BUILD_FUZZER requires clang++ with the GNU-style frontend, not clang-cl")
	endif()

	add_executable(libjsonc_fuzzer tests/fuzzer.cpp)
	target_include_directories(libjsonc_fuzzer PRIVATE "${JSONC_PUBLIC_INCLUDE_DIR}")
	target_compile_definitions(libjsonc_fuzzer PRIVATE JSONC_USE_EXPECTED)
	target_compile_options(libjsonc_fuzzer PRIVATE -fsanitize=fuzzer,address)
	target_link_options(libjsonc_fuzzer PRIVATE -fsanitize=fuzzer,address)
	if(CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
		# LLVM's Windows libFuzzer uses the static CRT without STL container annotations.
		set_property(TARGET libjsonc_fuzzer PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
		target_compile_definitions(libjsonc_fuzzer PRIVATE _DISABLE_STL_ANNOTATION)
	endif()
endif()

if(JSONC_ENABLE_TEST)
	enable_testing()

	add_executable(libjsonc_properties tests/properties.cpp)
	target_include_directories(libjsonc_properties PRIVATE "${JSONC_PUBLIC_INCLUDE_DIR}")
	target_compile_definitions(libjsonc_properties PRIVATE JSONC_USE_EXPECTED)
	if(MSVC)
		target_compile_options(libjsonc_properties PRIVATE /EHsc)
	endif()
	add_test(NAME libjsonc_properties COMMAND libjsonc_properties)

	if(JSONC_BUILD_ALL_VARIANTS OR JSONC_BUILD_C_API)
		enable_language(C)
	endif()

	add_test(NAME libjsonc_install_package
		COMMAND ${CMAKE_COMMAND}
		"-DJSONC_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
		"-DJSONC_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
		"-DJSONC_TEST_CONFIG=$<CONFIG>"
		"-DJSONC_TEST_GENERATOR=${CMAKE_GENERATOR}"
		"-DJSONC_TEST_GENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
		"-DJSONC_TEST_GENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
		"-DJSONC_TEST_C_COMPILER=${CMAKE_C_COMPILER}"
		"-DJSONC_TEST_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
		"-DJSONC_TEST_TOOLCHAIN=${CMAKE_TOOLCHAIN_FILE}"
		"-DJSONC_TEST_PREFIX_PATH=${CMAKE_PREFIX_PATH}"
		"-DJSONC_TEST_COMPONENTS=${jsonc_available_components}"
		"-DJSONC_TEST_ALL_VARIANTS=${JSONC_BUILD_ALL_VARIANTS}"
		"-DJSONC_TEST_MODULES=${JSONC_BUILD_MODULES}"
		"-DJSONC_TEST_IMPORT_STD_GATE=${CMAKE_EXPERIMENTAL_CXX_IMPORT_STD}"
		"-DJSONC_TEST_BINDIR=${CMAKE_INSTALL_BINDIR}"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/install_package.cmake")
	file(GLOB_RECURSE JSONC_TEST_SOURCES CONFIGURE_DEPENDS
		"${CMAKE_CURRENT_SOURCE_DIR}/tests/example/*.cpp"
	)

	add_executable(libjsonc_example ${JSONC_TEST_SOURCES})
	target_include_directories(libjsonc_example PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}/tests/example"
	)
	target_link_libraries(libjsonc_example PRIVATE libjsonc::libjsonc)
	target_compile_definitions(libjsonc_example PRIVATE JSONC_USE_EXPECTED)

	if(JSONC_BUILD_MODULES)
		if(NOT CMAKE_GENERATOR MATCHES "Ninja")
			message(FATAL_ERROR "The module import test requires a Ninja generator for import std")
		endif()

		if(CMAKE_VERSION VERSION_LESS 3.30)
			message(FATAL_ERROR "The module import test requires CMake 3.30 or newer for import std")
		endif()

		if(CMAKE_VERSION VERSION_LESS 4.5 AND NOT "23" IN_LIST CMAKE_CXX_COMPILER_IMPORT_STD)
			message(FATAL_ERROR "The module import test requires import std support enabled before project() and a compatible compiler and standard library")
		endif()

		if(MSVC)
			# The generated std module must use the same exception mode as its importer.
			add_compile_options("$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,__cmake_cxx_std_23>:/EHsc>")
			target_compile_options(libjsonc_modules PRIVATE /EHsc)
		elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
			# libc++ intentionally declares the reserved standard module name.
			add_compile_options("$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,__cmake_cxx_std_23>:-Wno-reserved-module-identifier>")
		endif()

		add_executable(libjsonc_module_test tests/module_import.cpp)
		target_link_libraries(libjsonc_module_test PRIVATE libjsonc::modules)
		set_property(TARGET libjsonc_module_test PROPERTY CXX_SCAN_FOR_MODULES ON)

		if(CMAKE_VERSION VERSION_LESS 4.5)
			set_property(TARGET libjsonc_module_test PROPERTY CXX_MODULE_STD ON)
		endif()

		if(MSVC)
			target_compile_options(libjsonc_module_test PRIVATE /EHsc)
		endif()

		add_test(NAME libjsonc_module_import COMMAND libjsonc_module_test)
	endif()

	if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
		# GCC reports the historical GCC 4.4 long double union ABI change for the expected-mode test.
		set_property(SOURCE tests/numeric_conversions.cpp APPEND PROPERTY COMPILE_OPTIONS -Wno-psabi)
	endif()

	if(MSVC)
		add_library(libjsonc_expected_exception_fixture OBJECT tests/expected_exception_fixture.cpp)
		target_compile_options(libjsonc_expected_exception_fixture PRIVATE /EHsc)

		if(CMAKE_CXX_CLANG_TIDY)
			set_property(TARGET libjsonc_expected_exception_fixture APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
		endif()
	endif()

	foreach(jsonc_mode IN ITEMS exceptions no_exceptions auto_no_exceptions explicit_no_exceptions expected expected_exceptions expected_no_detail)
		add_executable(libjsonc_error_modes_${jsonc_mode} tests/error_modes.cpp tests/numeric_conversions.cpp)
		target_include_directories(libjsonc_error_modes_${jsonc_mode} PRIVATE "${JSONC_PUBLIC_INCLUDE_DIR}")
		target_compile_features(libjsonc_error_modes_${jsonc_mode} PRIVATE cxx_std_23)

		if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_MAX_PARSE_DEPTH=${JSONC_MAX_PARSE_DEPTH})
		endif()

		if(jsonc_mode STREQUAL "no_exceptions" OR jsonc_mode STREQUAL "explicit_no_exceptions")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_NO_EXCEPTION)
		elseif(jsonc_mode STREQUAL "auto_no_exceptions")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_TEST_AUTO_NO_EXCEPTIONS)
		elseif(jsonc_mode STREQUAL "exceptions")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_TEST_DEFAULT_EXCEPTIONS)
		elseif(jsonc_mode STREQUAL "expected" OR jsonc_mode STREQUAL "expected_exceptions" OR jsonc_mode STREQUAL "expected_no_detail")
			target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_USE_EXPECTED)

			if(jsonc_mode STREQUAL "expected_exceptions")
				target_compile_definitions(libjsonc_error_modes_${jsonc_mode} PRIVATE JSONC_TEST_EXPECTED_EXCEPTIONS)

				if(MSVC)
					target_sources(libjsonc_error_modes_${jsonc_mode} PRIVATE $<TARGET_OBJECTS:libjsonc_expected_exception_fixture>)
				endif()
			endif()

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

	add_test(NAME libjsonc_ordered_map_lifetime COMMAND libjsonc_ordered_map_lifetime)

	add_executable(libjsonc_json_allocator tests/json_allocator.cpp)
	target_include_directories(libjsonc_json_allocator PRIVATE "${JSONC_PUBLIC_INCLUDE_DIR}")
	target_compile_features(libjsonc_json_allocator PRIVATE cxx_std_23)

	if(MSVC)
		target_compile_options(libjsonc_json_allocator PRIVATE /EHsc)

		if(CMAKE_CXX_CLANG_TIDY)
			set_property(TARGET libjsonc_json_allocator APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
		endif()
	else()
		target_compile_options(libjsonc_json_allocator PRIVATE -Wall -Wextra -Wconversion -pedantic)
	endif()

	add_test(NAME libjsonc_json_allocator COMMAND libjsonc_json_allocator)

	foreach(jsonc_mode IN ITEMS expected expected_no_detail no_exceptions)
		add_executable(libjsonc_json_allocator_${jsonc_mode} tests/json_allocator_modes.cpp)
		target_include_directories(libjsonc_json_allocator_${jsonc_mode} PRIVATE "${JSONC_PUBLIC_INCLUDE_DIR}")
		target_compile_features(libjsonc_json_allocator_${jsonc_mode} PRIVATE cxx_std_23)

		if(jsonc_mode MATCHES "^expected")
			target_compile_definitions(libjsonc_json_allocator_${jsonc_mode} PRIVATE JSONC_USE_EXPECTED)

			if(jsonc_mode STREQUAL "expected_no_detail")
				target_compile_definitions(libjsonc_json_allocator_${jsonc_mode} PRIVATE JSONC_EXPECTED_NO_DETAIL_INFO)
			endif()
		else()
			target_compile_definitions(libjsonc_json_allocator_${jsonc_mode} PRIVATE JSONC_NO_EXCEPTION)
		endif()

		if(MSVC)
			target_compile_options(libjsonc_json_allocator_${jsonc_mode} PRIVATE /EHs-c-)
			target_compile_definitions(libjsonc_json_allocator_${jsonc_mode} PRIVATE _HAS_EXCEPTIONS=0)
		else()
			target_compile_options(libjsonc_json_allocator_${jsonc_mode} PRIVATE -fno-exceptions)
		endif()

		add_test(NAME libjsonc_json_allocator_${jsonc_mode} COMMAND libjsonc_json_allocator_${jsonc_mode})
	endforeach()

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

	add_test(NAME libjsonc_ordered_operation_trace COMMAND libjsonc_backend_equivalence)

	foreach(jsonc_value_type IN ITEMS ordered_json json sorted_json ordered_jsonc jsonc sorted_jsonc)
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

	if(MSVC)
		foreach(jsonc_invalid_case IN ITEMS size begin end dump as clear)
			add_test(NAME libjsonc_abort_invalid_state_${jsonc_invalid_case}
				COMMAND ${CMAKE_COMMAND}
				-DTEST_EXECUTABLE=$<TARGET_FILE:libjsonc_error_modes_expected_exceptions>
				-DTEST_CASE=invalid-${jsonc_invalid_case}
				-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/error_abort.cmake")
		endforeach()
	endif()

	foreach(jsonc_numeric_abort IN ITEMS negative-unsigned nonfinite-bool text-overflow implicit-overflow null-string null-string-assignment)
		add_test(NAME libjsonc_abort_numeric_${jsonc_numeric_abort}
			COMMAND ${CMAKE_COMMAND}
			-DTEST_EXECUTABLE=$<TARGET_FILE:libjsonc_error_modes_no_exceptions>
			-DTEST_CASE=numeric-${jsonc_numeric_abort}
			-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/error_abort.cmake")
	endforeach()

	if(JSONC_BUILD_ALL_VARIANTS OR JSONC_BUILD_C_API)
		find_package(Threads REQUIRED)

		add_executable(libjsonc_c_api_allocator_test tests/c_api_allocator.cpp)
		target_link_libraries(libjsonc_c_api_allocator_test PRIVATE libjsonc::capi Threads::Threads)
		target_compile_features(libjsonc_c_api_allocator_test PRIVATE cxx_std_23)

		if(MSVC)
			target_compile_options(libjsonc_c_api_allocator_test PRIVATE /EHsc)

			if(CMAKE_CXX_CLANG_TIDY)
				set_property(TARGET libjsonc_c_api_allocator_test APPEND PROPERTY CXX_CLANG_TIDY "--extra-arg=/EHsc")
			endif()
		endif()

		add_test(NAME libjsonc_c_api_allocator_custom COMMAND libjsonc_c_api_allocator_test)
		add_test(NAME libjsonc_c_api_allocator_default COMMAND libjsonc_c_api_allocator_test default)
		add_test(NAME libjsonc_c_api_allocator_race COMMAND libjsonc_c_api_allocator_test race)
		add_executable(libjsonc_c_api_allocator_c_test tests/c_api_allocator_c.c)
		target_link_libraries(libjsonc_c_api_allocator_c_test PRIVATE libjsonc::capi)
		add_test(NAME libjsonc_c_api_allocator_c COMMAND libjsonc_c_api_allocator_c_test)

		foreach(jsonc_c_test IN ITEMS c_api c_api_buffer_error)
			if(jsonc_c_test STREQUAL "c_api")
				set(jsonc_c_test_source tests/c_api.c)
			else()
				set(jsonc_c_test_source tests/c_api_buffer_error_test.c)
			endif()

			add_executable(libjsonc_${jsonc_c_test}_test ${jsonc_c_test_source})
			target_link_libraries(libjsonc_${jsonc_c_test}_test PRIVATE libjsonc::capi)

			if(jsonc_c_test STREQUAL "c_api")
				target_compile_definitions(libjsonc_${jsonc_c_test}_test PRIVATE
					JSONC_TEST_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
					JSONC_TEST_VERSION_MINOR=${PROJECT_VERSION_MINOR}
					JSONC_TEST_VERSION_PATCH=${PROJECT_VERSION_PATCH}
					JSONC_TEST_VERSION_STRING="v${PROJECT_VERSION}")

				if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "")
					target_compile_definitions(libjsonc_${jsonc_c_test}_test PRIVATE JSONC_MAX_PARSE_DEPTH=${JSONC_MAX_PARSE_DEPTH})
				endif()
			endif()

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
