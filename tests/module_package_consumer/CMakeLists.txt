cmake_minimum_required(VERSION 3.30)
project(libjsonc_module_package_consumer LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_VERSION VERSION_LESS 4.5 AND NOT "23" IN_LIST CMAKE_CXX_COMPILER_IMPORT_STD)
	message(FATAL_ERROR "CMake import std support must be enabled before project() with a compatible compiler and standard library")
endif()

find_package(libjsonc 2 CONFIG REQUIRED COMPONENTS libjsonc)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	add_compile_options("$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,__cmake_cxx_std_23>:-Wno-reserved-module-identifier>")
endif()

add_executable(module_package_consumer "${JSONC_TEST_SOURCE}")
target_link_libraries(module_package_consumer PRIVATE libjsonc::modules)
set_property(TARGET module_package_consumer PROPERTY CXX_SCAN_FOR_MODULES ON)
if(CMAKE_VERSION VERSION_LESS 4.5)
	set_property(TARGET module_package_consumer PROPERTY CXX_MODULE_STD ON)
endif()

enable_testing()
add_test(NAME module_package_consumer COMMAND module_package_consumer)
