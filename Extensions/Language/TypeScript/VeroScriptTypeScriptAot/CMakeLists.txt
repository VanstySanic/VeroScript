# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
	project(VeroScriptTypeScriptAot VERSION 0.4.1 LANGUAGES CXX)
endif()
# Release distribution builds an executable for the target without running it here.
option(VEROSCRIPT_TYPESCRIPT_AOT_TARGET_TOOL "Build the TypeScript AOT generator for target execution" OFF)
if(CMAKE_CROSSCOMPILING AND NOT VEROSCRIPT_TYPESCRIPT_AOT_TARGET_TOOL)
	message(FATAL_ERROR "The TypeScript AOT generator must be built on the host unless target execution is enabled")
endif()

if(TARGET VeroScript)
	if(DEFINED VS_VEROSCRIPT_NATIVE_VERSION AND VS_VEROSCRIPT_NATIVE_VERSION VERSION_LESS "0.4.1")
		message(FATAL_ERROR "The TypeScript AOT generator requires a Core SDK of at least 0.4.1")
	endif()
	set(_core VeroScript)
else()
	find_package(VeroScript CONFIG REQUIRED)
	if(NOT DEFINED VeroScript_VERSION OR VeroScript_VERSION VERSION_LESS "0.4.1")
		message(FATAL_ERROR "The TypeScript AOT generator requires a Core SDK of at least 0.4.1")
	endif()
	set(_core VeroScript::VeroScript)
endif()

add_executable(VeroScriptTypeScriptAot Private/Generate.cpp Private/TypeScriptEmitter.cpp)
target_compile_features(VeroScriptTypeScriptAot PRIVATE cxx_std_17)
target_link_libraries(VeroScriptTypeScriptAot PRIVATE "${_core}")
include(GNUInstallDirs)
install(TARGETS VeroScriptTypeScriptAot RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
	COMPONENT VeroScriptTypeScriptTools)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE" DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/VeroScriptTypeScriptTools"
	COMPONENT VeroScriptTypeScriptTools)
if(MSVC)
	target_compile_options(VeroScriptTypeScriptAot PRIVATE /W4 /permissive- /utf-8)
elseif(MINGW)
	target_link_options(VeroScriptTypeScriptAot PRIVATE -municode)
endif()
