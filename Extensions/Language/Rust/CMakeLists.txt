# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.26)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptRust VERSION 0.5.1 LANGUAGES NONE)
	include(CTest)
endif()

find_program(VeroScriptRust_CARGO NAMES cargo REQUIRED)
if(TARGET VeroScriptInterop)
	if(DEFINED VS_VEROSCRIPT_NATIVE_VERSION AND VS_VEROSCRIPT_NATIVE_VERSION VERSION_LESS "0.5.1")
		message(FATAL_ERROR "VeroScriptRust 0.5.1 requires VeroScriptInterop 0.5.1 or newer")
	endif()
	set(_interop VeroScriptInterop)
else()
	find_package(VeroScriptInterop 0.5.1 CONFIG REQUIRED)
	set(_interop VeroScript::VeroScriptInterop)
endif()
get_target_property(_interop_type ${_interop} TYPE)
if(NOT _interop_type STREQUAL "SHARED_LIBRARY")
	message(FATAL_ERROR "The Rust CMake entry requires a shared VeroScriptInterop target")
endif()

set(VEROSCRIPT_RUST_CARGO_TARGET "" CACHE STRING "Optional Rust target triple for the selected Interop SDK")
set(VEROSCRIPT_RUST_TEST_CLI "" CACHE FILEPATH "Optional matching CLI for Rust toolchain end-to-end tests")
set(VEROSCRIPT_RUST_STDLIB "" CACHE PATH "Standard library used by the Rust tests")
set(VEROSCRIPT_RUST_TEST_VM "" CACHE FILEPATH "Optional external VM backend used by the Rust tests")
set(VEROSCRIPT_RUST_TEST_JIT "" CACHE FILEPATH "Optional matching JIT backend used by the Rust tests")

set(_cargo_target)
set(_cargo_host_target)
set(_run_host_tests TRUE)
if(VEROSCRIPT_RUST_CARGO_TARGET)
	list(APPEND _cargo_target --target "${VEROSCRIPT_RUST_CARGO_TARGET}")
	execute_process(
		COMMAND "${VeroScriptRust_CARGO}" -vV
		OUTPUT_VARIABLE _cargo_version
		COMMAND_ERROR_IS_FATAL ANY)
	string(REGEX MATCH "host: ([a-zA-Z0-9_-]+)" _cargo_host "${_cargo_version}")
	if(NOT _cargo_host)
		message(FATAL_ERROR "Could not determine the Rust toolchain's host target")
	endif()
	list(APPEND _cargo_host_target --target "${CMAKE_MATCH_1}")
	if(NOT "${VEROSCRIPT_RUST_CARGO_TARGET}" STREQUAL "${CMAKE_MATCH_1}")
		set(_run_host_tests FALSE)
	endif()
endif()

set(_cargo_env
	"${CMAKE_COMMAND}" -E env
	--unset=VEROSCRIPT_INTEROP_STATIC_ARCHIVE
	"CARGO_TARGET_DIR=${CMAKE_CURRENT_BINARY_DIR}/cargo"
	"VEROSCRIPT_INTEROP_LIB_DIR=$<TARGET_LINKER_FILE_DIR:${_interop}>"
	"VEROSCRIPT_INTEROP_LINK_KIND=dylib")
option(VEROSCRIPT_RUST_OFFLINE "Use only cached Cargo dependencies" OFF)
set(_cargo_common --locked --profile "$<IF:$<CONFIG:Debug>,dev,release>")

if(VEROSCRIPT_RUST_OFFLINE)
	list(APPEND _cargo_common --offline)
endif()

add_custom_target(VeroScriptRust
	COMMAND ${_cargo_env} "${VeroScriptRust_CARGO}" build ${_cargo_common}
		--package veroscript --package veroscript-sys ${_cargo_target}
	COMMAND ${_cargo_env} "${VeroScriptRust_CARGO}" build ${_cargo_common}
		--package veroscript-rust-tools ${_cargo_host_target}
	DEPENDS ${_interop}
	WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
	VERBATIM)

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND _run_host_tests)
	if(WIN32)
		set(_library_path PATH)
	elseif(APPLE)
		set(_library_path DYLD_LIBRARY_PATH)
	else()
		set(_library_path LD_LIBRARY_PATH)
	endif()
	set(_test_env)
	if(VEROSCRIPT_RUST_TEST_CLI)
		list(APPEND _test_env "VEROSCRIPT_RUST_TEST_CLI=${VEROSCRIPT_RUST_TEST_CLI}")
	endif()
	if(VEROSCRIPT_RUST_STDLIB)
		list(APPEND _test_env "VEROSCRIPT_STDLIB_DIR=${VEROSCRIPT_RUST_STDLIB}")
	endif()
	if(VEROSCRIPT_RUST_TEST_VM)
		list(APPEND _test_env "VEROSCRIPT_TEST_VM_BACKEND=${VEROSCRIPT_RUST_TEST_VM}")
	endif()
	if(VEROSCRIPT_RUST_TEST_JIT)
		list(APPEND _test_env "VEROSCRIPT_TEST_JIT_BACKEND=${VEROSCRIPT_RUST_TEST_JIT}")
	endif()
	add_test(NAME VeroScriptRustTests
		COMMAND ${_cargo_env} ${_test_env}
			--modify "${_library_path}=path_list_prepend:$<TARGET_FILE_DIR:${_interop}>"
			"${VeroScriptRust_CARGO}" test ${_cargo_common}
				--workspace --all-targets ${_cargo_target}
		WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
