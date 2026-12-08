# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.26)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptRustAot VERSION 0.4.1 LANGUAGES CXX)
endif()

include(GNUInstallDirs)
include("${CMAKE_CURRENT_LIST_DIR}/Resources/Tools/CMake/VeroScriptRustAot.cmake")

install(FILES Resources/Tools/CMake/VeroScriptRustAot.cmake
	DESTINATION "${CMAKE_INSTALL_DATADIR}/VeroScriptRust/cmake" COMPONENT VeroScriptRustAot)
set(_license "${CMAKE_CURRENT_LIST_DIR}/../LICENSE")
if(NOT EXISTS "${_license}")
	set(_license "${CMAKE_CURRENT_LIST_DIR}/../../../../LICENSE")
endif()
install(FILES "${_license}"
	DESTINATION "${CMAKE_INSTALL_DATADIR}/VeroScriptRust" COMPONENT VeroScriptRustAot)

option(VEROSCRIPT_RUST_BUILD_AOT_GENERATOR "Build the Rust SDK's Core AOT generator" OFF)
if(VEROSCRIPT_RUST_BUILD_AOT_GENERATOR)
	if(CMAKE_CROSSCOMPILING)
		message(FATAL_ERROR "The Rust Core AOT generator must be built on the host")
	endif()
	if(TARGET VeroScriptCppAot)
		set(core_aot VeroScriptCppAot)
	else()
		set(VEROSCRIPT_RUST_CPP_AOT_LIBRARY "" CACHE FILEPATH "Matching host VeroScriptCppAot library")
		set(VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR "" CACHE PATH "Directory containing VeroScriptCppCoreAot.h")
		if(NOT EXISTS "${VEROSCRIPT_RUST_CPP_AOT_LIBRARY}"
			OR NOT EXISTS "${VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR}/VeroScriptCppCoreAot.h")
			message(FATAL_ERROR "Select the matching host Core AOT library and headers")
		endif()
		if(TARGET VeroScript)
			set(core VeroScript)
		else()
			find_package(VeroScript CONFIG REQUIRED)
			if(NOT DEFINED VeroScript_NATIVE_VERSION OR VeroScript_NATIVE_VERSION VERSION_LESS "0.4.1")
				message(FATAL_ERROR "The Rust AOT module requires a native Core SDK >= 0.4.1")
			endif()
			set(core VeroScript::VeroScript)
		endif()
		add_library(VeroScriptRustHostCoreAot STATIC IMPORTED)
		set_target_properties(VeroScriptRustHostCoreAot PROPERTIES
			IMPORTED_LOCATION "${VEROSCRIPT_RUST_CPP_AOT_LIBRARY}"
			INTERFACE_INCLUDE_DIRECTORIES "${VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR}"
			INTERFACE_LINK_LIBRARIES "${core}")
		set(core_aot VeroScriptRustHostCoreAot)
	endif()
	add_executable(VeroScriptRustCoreAotGenerate Private/Generate.cpp)
	target_compile_features(VeroScriptRustCoreAotGenerate PRIVATE cxx_std_17)
	target_link_libraries(VeroScriptRustCoreAotGenerate PRIVATE "${core_aot}")
	if(MINGW)
		target_link_options(VeroScriptRustCoreAotGenerate PRIVATE -municode)
	endif()
	install(TARGETS VeroScriptRustCoreAotGenerate
		RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptRustAot)
endif()
