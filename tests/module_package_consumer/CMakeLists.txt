cmake_minimum_required(VERSION 3.30)
project(libjsonc_module_package_consumer LANGUAGES CXX)

if(CMAKE_VERSION VERSION_LESS 4.5 AND NOT "23" IN_LIST CMAKE_CXX_COMPILER_IMPORT_STD)
	message(FATAL_ERROR "CMake import std support must be enabled before project() with a compatible compiler and standard library")
endif()

find_package(libjsonc 2 CONFIG REQUIRED COMPONENTS libjsonc)

add_executable(module_package_consumer "${JSONC_TEST_SOURCE}")
target_link_libraries(module_package_consumer PRIVATE libjsonc::modules)
set_property(TARGET module_package_consumer PROPERTY CXX_SCAN_FOR_MODULES ON)
set_property(TARGET module_package_consumer PROPERTY CXX_EXTENSIONS OFF)
if(CMAKE_VERSION VERSION_LESS 4.5)
	set_property(TARGET module_package_consumer PROPERTY CXX_MODULE_STD ON)
endif()

enable_testing()
add_test(NAME module_package_consumer COMMAND module_package_consumer)
