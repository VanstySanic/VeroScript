# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
foreach(_parameter INPUT OUTPUT LUA VEROSCRIPT)
	if(NOT DEFINED ${_parameter} OR "${${_parameter}}" STREQUAL "")
		message(FATAL_ERROR "VeroScriptLuaAot requires -D${_parameter}=...")
	endif()
endforeach()

if(NOT DEFINED LUA_TOOL)
	set(LUA_TOOL "${CMAKE_CURRENT_LIST_DIR}/vs-lua.lua")
endif()
file(REAL_PATH "${INPUT}" _input)
get_filename_component(_output "${OUTPUT}" ABSOLUTE)
get_filename_component(_directory "${_output}" DIRECTORY)
if(NOT EXISTS "${_input}" OR IS_DIRECTORY "${_input}" OR NOT IS_DIRECTORY "${_directory}"
	OR IS_DIRECTORY "${_output}" OR IS_SYMLINK "${_output}" OR NOT _output MATCHES "\\.cpp$")
	message(FATAL_ERROR "Expected an input Lua file and an output .cpp file in an existing directory")
endif()
file(REAL_PATH "${_directory}" _real_directory)
get_filename_component(_output_name "${_output}" NAME)
set(_output_identity "${_real_directory}/${_output_name}")
if(WIN32)
	string(TOLOWER "${_input}" _input)
	string(TOLOWER "${_output_identity}" _output_identity)
endif()
if(_input STREQUAL _output_identity)
	message(FATAL_ERROR "AOT output would replace its source input")
endif()

string(RANDOM LENGTH 24 ALPHABET "0123456789abcdef" _id)
set(_script "${_directory}/.veroscript-lua-${_id}.vs")
set(_native "${_directory}/.veroscript-lua-${_id}.cpp")
if(EXISTS "${_script}" OR IS_SYMLINK "${_script}" OR EXISTS "${_native}" OR IS_SYMLINK "${_native}")
	message(FATAL_ERROR "AOT staging filename collision")
endif()

execute_process(
	COMMAND "${LUA}" "${LUA_TOOL}" transpile "${INPUT}" "${_script}"
	RESULT_VARIABLE _result
	ERROR_VARIABLE _diagnostic
)
if(_result STREQUAL "0")
	execute_process(
		COMMAND "${VEROSCRIPT}" aot --target=cpp "${_script}" -o "${_native}"
		RESULT_VARIABLE _result
		ERROR_VARIABLE _diagnostic
	)
endif()
if(_result STREQUAL "0")
	if(NOT EXISTS "${_native}")
		set(_diagnostic "The VeroScript AOT compiler produced no C++ output.")
		set(_result 1)
	else()
		file(RENAME "${_native}" "${_output}" RESULT _result)
		if(NOT _result STREQUAL "0")
			set(_diagnostic "${_result}")
		endif()
	endif()
endif()
file(REMOVE "${_script}" "${_native}")
if(NOT _result STREQUAL "0")
	message(FATAL_ERROR "${_diagnostic}")
endif()
