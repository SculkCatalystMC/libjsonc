cmake_minimum_required(VERSION 3.20)

set(test_dir "${JSONC_BINARY_DIR}/install-package-test")
set(prefix "${test_dir}/prefix")
set(relocated "${test_dir}/relocated")
file(REMOVE_RECURSE "${test_dir}")
file(MAKE_DIRECTORY "${test_dir}")

execute_process(
	COMMAND "${CMAKE_COMMAND}" --install "${JSONC_BINARY_DIR}" --prefix "${prefix}" --config "${JSONC_TEST_CONFIG}"
	RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(NOT result STREQUAL "0")
	message(FATAL_ERROR "Package installation failed: ${output}${error}")
endif()

file(RENAME "${prefix}" "${relocated}")

string(REPLACE ";" "\\;" prefix_path "${relocated};${JSONC_TEST_PREFIX_PATH}")
set(configure_command "${CMAKE_COMMAND}"
	-G "${JSONC_TEST_GENERATOR}"
	"-DCMAKE_PREFIX_PATH=${prefix_path}"
	"-DCMAKE_CXX_COMPILER=${JSONC_TEST_CXX_COMPILER}"
	"-DCMAKE_BUILD_TYPE=${JSONC_TEST_CONFIG}")

if(JSONC_TEST_C_COMPILER)
	list(APPEND configure_command "-DCMAKE_C_COMPILER=${JSONC_TEST_C_COMPILER}")
endif()

if(JSONC_TEST_GENERATOR_PLATFORM)
	list(APPEND configure_command -A "${JSONC_TEST_GENERATOR_PLATFORM}")
endif()

if(JSONC_TEST_GENERATOR_TOOLSET)
	list(APPEND configure_command -T "${JSONC_TEST_GENERATOR_TOOLSET}")
endif()

if(JSONC_TEST_TOOLCHAIN)
	list(APPEND configure_command "-DCMAKE_TOOLCHAIN_FILE=${JSONC_TEST_TOOLCHAIN}")
endif()

if(CMAKE_HOST_WIN32)
	set(ENV{PATH} "${relocated}/${JSONC_TEST_BINDIR};$ENV{PATH}")
endif()

if(JSONC_TEST_ALL_VARIANTS)
	set(expected_components libjsonc capi_static capi_shared)

	foreach(component IN LISTS expected_components)
		if(NOT component IN_LIST JSONC_TEST_COMPONENTS)
			message(FATAL_ERROR "Full installation is missing the ${component} component")
		endif()
	endforeach()
endif()

foreach(component IN LISTS JSONC_TEST_COMPONENTS)
	if(component MATCHES "^capi_")
		set(consumer_source "${JSONC_SOURCE_DIR}/tests/package_c_consumer")
	else()
		set(consumer_source "${JSONC_SOURCE_DIR}/tests/package_consumer")
	endif()

	set(consumer_dir "${test_dir}/${component}")
	execute_process(COMMAND ${configure_command}
		-S "${consumer_source}" -B "${consumer_dir}" "-DJSONC_TEST_COMPONENT=${component}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "${component} configuration failed: ${output}${error}")
	endif()

	execute_process(COMMAND "${CMAKE_COMMAND}" --build "${consumer_dir}" --config "${JSONC_TEST_CONFIG}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "${component} build failed: ${output}${error}")
	endif()

	execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${consumer_dir}" -C "${JSONC_TEST_CONFIG}" --output-on-failure
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "${component} execution failed: ${output}${error}")
	endif()
endforeach()

if(JSONC_TEST_MODULES AND JSONC_TEST_GENERATOR MATCHES "Ninja")
	set(consumer_dir "${test_dir}/modules")
	execute_process(COMMAND ${configure_command}
		-S "${JSONC_SOURCE_DIR}/tests/module_package_consumer" -B "${consumer_dir}"
		"-DJSONC_TEST_SOURCE=${JSONC_SOURCE_DIR}/tests/module_import.cpp"
		"-DCMAKE_EXPERIMENTAL_CXX_IMPORT_STD=${JSONC_TEST_IMPORT_STD_GATE}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "Module package configuration failed: ${output}${error}")
	endif()

	execute_process(COMMAND "${CMAKE_COMMAND}" --build "${consumer_dir}" --config "${JSONC_TEST_CONFIG}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "Module package build failed: ${output}${error}")
	endif()

	execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${consumer_dir}" -C "${JSONC_TEST_CONFIG}" --output-on-failure
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "Module package execution failed: ${output}${error}")
	endif()
endif()

if(JSONC_TEST_ALL_VARIANTS)
	execute_process(COMMAND ${configure_command}
		-S "${JSONC_SOURCE_DIR}/tests/package_consumer" -B "${test_dir}/default-find"
		"-DJSONC_TEST_COMPONENT=libjsonc" "-DJSONC_TEST_DEFAULT_FIND=ON"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "Default package discovery failed: ${output}${error}")
	endif()

	foreach(conflict IN ITEMS linkage)
		execute_process(COMMAND ${configure_command}
			-S "${JSONC_SOURCE_DIR}/tests/package_consumer" -B "${test_dir}/conflict-${conflict}"
			"-DJSONC_TEST_COMPONENT=libjsonc" "-DJSONC_TEST_CONFLICT=${conflict}"
			RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

		if(result STREQUAL "0" OR NOT "${output}${error}" MATCHES "JSONC_(BACKEND|CAPI_LINKAGE)")
			message(FATAL_ERROR "Conflicting ${conflict} targets were not rejected: ${output}${error}")
		endif()
	endforeach()

	foreach(variant IN ITEMS libjsonc libjsonc-no_exception libjsonc-expected libjsonc-expected_code)
		set(backend libjsonc)
		set(capi_component capi_static)

		if(variant STREQUAL "libjsonc")
			set(error_mode "")
		else()
			string(REPLACE "libjsonc-" "" error_mode "${variant}")
		endif()

		execute_process(COMMAND ${configure_command}
			-S "${JSONC_SOURCE_DIR}/tests/package_consumer" -B "${test_dir}/mixed-${variant}"
			"-DJSONC_TEST_COMPONENT=${backend}" "-DJSONC_TEST_CAPI_COMPONENT=${capi_component}"
			"-DJSONC_TEST_ERROR_MODE=${error_mode}"
			RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

		if(NOT result STREQUAL "0")
			message(FATAL_ERROR "Matching ${variant} C++ and C API configuration failed: ${output}${error}")
		endif()

		execute_process(COMMAND "${CMAKE_COMMAND}" --build "${test_dir}/mixed-${variant}" --config "${JSONC_TEST_CONFIG}"
			RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

		if(NOT result STREQUAL "0")
			message(FATAL_ERROR "Matching ${variant} C++ and C API build failed: ${output}${error}")
		endif()

		execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${test_dir}/mixed-${variant}" -C "${JSONC_TEST_CONFIG}" --output-on-failure
			RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

		if(NOT result STREQUAL "0")
			message(FATAL_ERROR "Matching ${variant} C++ and C API execution failed: ${output}${error}")
		endif()
	endforeach()

	execute_process(COMMAND ${configure_command}
		-S "${JSONC_SOURCE_DIR}/tests/package_consumer" -B "${test_dir}/source-consumer"
		"-DJSONC_TEST_COMPONENT=libjsonc" "-DJSONC_TEST_SOURCE_CONSUMER=ON"
		"-DJSONC_TEST_SOURCE_DIR=${JSONC_SOURCE_DIR}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "Default subproject configuration failed: ${output}${error}")
	endif()

	execute_process(COMMAND "${CMAKE_COMMAND}" --build "${test_dir}/source-consumer" --config "${JSONC_TEST_CONFIG}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

	if(NOT result STREQUAL "0")
		message(FATAL_ERROR "Default subproject build failed: ${output}${error}")
	endif()
endif()

execute_process(COMMAND ${configure_command}
	-S "${JSONC_SOURCE_DIR}/tests/package_consumer" -B "${test_dir}/missing-component"
	"-DJSONC_TEST_COMPONENT=unavailable"
	RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(result STREQUAL "0" OR NOT "${output}${error}" MATCHES "component is not installed")
	message(FATAL_ERROR "Missing component was not reported: ${output}${error}")
endif()
