cmake_minimum_required(VERSION 3.20)
project(libjsonc_c_package_consumer LANGUAGES C)

if(JSONC_TEST_COMPONENT MATCHES "^capi_static")
	enable_language(CXX)
endif()

find_package(libjsonc 2 CONFIG REQUIRED COMPONENTS ${JSONC_TEST_COMPONENT})
add_executable(package_c_consumer main.c)
target_link_libraries(package_c_consumer PRIVATE libjsonc::${JSONC_TEST_COMPONENT})
enable_testing()
add_test(NAME package_c_consumer COMMAND package_c_consumer)
