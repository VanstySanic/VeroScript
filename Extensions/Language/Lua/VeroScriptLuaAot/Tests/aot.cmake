# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

file(MAKE_DIRECTORY "${WORK}")
set(_cpp "${WORK}/lua-native.cpp")
execute_process(COMMAND "${CMAKE_COMMAND}"
	"-DINPUT=${INPUT}" "-DOUTPUT=${_cpp}" "-DLUA=${LUA}"
	"-DVEROSCRIPT=${VEROSCRIPT}" -P "${DRIVER}"
	COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${_cpp}" _before)
set(_bad "${WORK}/invalid.lua")
file(WRITE "${_bad}" "local value = { and }\n")
execute_process(COMMAND "${CMAKE_COMMAND}"
	"-DINPUT=${_bad}" "-DOUTPUT=${_cpp}" "-DLUA=${LUA}"
	"-DVEROSCRIPT=${VEROSCRIPT}" -P "${DRIVER}"
	RESULT_VARIABLE _failure ERROR_QUIET)
file(SHA256 "${_cpp}" _after)
file(GLOB _staging "${WORK}/.veroscript-lua-*")
if(_failure STREQUAL "0" OR NOT _before STREQUAL _after OR _staging)
	message(FATAL_ERROR "Failed generation altered existing output or left staging files")
endif()

set(_generator -G "${GENERATOR}")
if(PLATFORM)
	list(APPEND _generator -A "${PLATFORM}")
endif()
if(TOOLSET)
	list(APPEND _generator -T "${TOOLSET}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -S "${NATIVE_PROJECT}" -B "${WORK}/build"
	${_generator} "-DGENERATED=${_cpp}"
	COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${WORK}/build" --config "${CONFIG}"
	COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${WORK}/build"
	-C "${CONFIG}" --output-on-failure COMMAND_ERROR_IS_FATAL ANY)
