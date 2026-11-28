# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

set(prefix "${work}/sdk")
foreach(component VeroScriptExecutionContract VeroScriptCppHost)
	execute_process(COMMAND "${CMAKE_COMMAND}" --install "${product_build}" --prefix "${prefix}"
		--config "${config}" --component "${component}" COMMAND_ERROR_IS_FATAL ANY)
endforeach()

set(generator_settings -G "${generator}")
if(make_program AND generator MATCHES "^Ninja")
	list(APPEND generator_settings "-DCMAKE_MAKE_PROGRAM=${make_program}")
endif()
if(platform)
	list(APPEND generator_settings -A "${platform}")
endif()
if(toolset)
	list(APPEND generator_settings -T "${toolset}")
endif()
if(NOT generator MATCHES "^Visual Studio|^Xcode$")
	list(APPEND generator_settings "-DCMAKE_CXX_COMPILER=${cxx}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -S "${consumer_source}" -B "${work}/build" ${generator_settings}
	"-DCMAKE_BUILD_TYPE=${config}" "-DCMAKE_CXX_STANDARD=${cxx_standard}"
	"-DCMAKE_PREFIX_PATH=${prefix}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${work}/build" --config "${config}" --parallel 2
	COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${ctest}" --test-dir "${work}/build" -C "${config}" --output-on-failure
	COMMAND_ERROR_IS_FATAL ANY)
