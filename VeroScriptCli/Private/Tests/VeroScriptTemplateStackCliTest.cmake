# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

file(WRITE "${VERO_SOURCE}" [=[
template<int N> int endless() { return endless<N + 1>(); }
void main() { print(endless<0>()); }
]=])
execute_process(
	COMMAND "${VERO_CLI}" "${VERO_SOURCE}"
	RESULT_VARIABLE _result
	ERROR_VARIABLE _error)
file(REMOVE "${VERO_SOURCE}")
if(NOT _result STREQUAL "3" OR _error STREQUAL "")
	message(FATAL_ERROR "Expected a compile-time diagnostic, got ${_result}\n${_error}")
endif()
