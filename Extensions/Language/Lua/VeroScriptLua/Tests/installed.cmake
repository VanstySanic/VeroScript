# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

set(_prefix "${BUILD_DIRECTORY}/lua-install-consumer/${CONFIG}")
execute_process(
	COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIRECTORY}" --config "${CONFIG}"
		--component VeroScriptLua --prefix "${_prefix}"
	COMMAND_ERROR_IS_FATAL ANY
)
if(IS_ABSOLUTE "${MODULE_DIRECTORY}")
	message(FATAL_ERROR "Installed verification requires a relative Lua module destination")
endif()
if(BUNDLED_INTERPRETER)
	set(INTERPRETER "${_prefix}/${BUNDLED_INTERPRETER}")
endif()
set(_tools "${_prefix}/${TOOLS_DIRECTORY}")
set(_module "${_prefix}/${MODULE_DIRECTORY}/${MODULE_FILENAME}")
get_filename_component(_module_suffix "${_module}" LAST_EXT)
# Consume the installed tree without the configured SDK's search paths.
foreach(_variable PATH LD_LIBRARY_PATH DYLD_LIBRARY_PATH DYLD_FALLBACK_LIBRARY_PATH
	LUA_INIT LUA_INIT_5_4 LUA_PATH_5_4 LUA_CPATH_5_4)
	unset(ENV{${_variable}})
endforeach()
set(ENV{LUA_PATH} "${_tools}/?.lua")
set(ENV{LUA_CPATH} "${_prefix}/${MODULE_DIRECTORY}/?${_module_suffix}")
set(ENV{VEROSCRIPT_LUA_TEST_VERSION} "${EXPECTED_VERSION}")
execute_process(
	COMMAND "${INTERPRETER}" "${TEST_FILE}" "${_module}" "${BUNDLED_STDLIB}"
	COMMAND_ERROR_IS_FATAL ANY
)

execute_process(
	COMMAND "${INTERPRETER}" "${_tools}/vs-lua.lua" --version
	OUTPUT_VARIABLE _version OUTPUT_STRIP_TRAILING_WHITESPACE
	COMMAND_ERROR_IS_FATAL ANY
)
if(NOT _version STREQUAL EXPECTED_VERSION)
	message(FATAL_ERROR "Installed Lua tools version mismatch")
endif()
execute_process(
	COMMAND "${INTERPRETER}" "${TOOLING_TEST}" "${_module}"
		"${_tools}" "${INPUT}" "${EXPORTS}" installed
	COMMAND_ERROR_IS_FATAL ANY
)

set(_cli "${_tools}/vs-lua.lua")
set(_tool_input "${_prefix}/tool-input.lua")
set(_tool_output "${_prefix}/tool-output.lua")
configure_file("${EXPORTS}" "${_tool_input}" COPYONLY)
file(SHA256 "${_tool_input}" _before)
execute_process(COMMAND "${INTERPRETER}" "${_cli}" bindgen "${_tool_input}"
	"${_prefix}/./tool-input.lua" RESULT_VARIABLE _failure ERROR_VARIABLE _reason)
file(SHA256 "${_tool_input}" _after)
if(_failure STREQUAL "0" OR NOT _before STREQUAL _after OR NOT _reason MATCHES "input Lua source")
	message(FATAL_ERROR "Lua tools accepted the input as an output file")
endif()
execute_process(COMMAND "${INTERPRETER}" "${_cli}" check "${_tool_input}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${INTERPRETER}" "${_cli}" bindgen "${_tool_input}" "${_tool_output}"
	COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${INTERPRETER}" "${_cli}" bindgen "${_tool_input}" "${_tool_output}"
	COMMAND_ERROR_IS_FATAL ANY)
