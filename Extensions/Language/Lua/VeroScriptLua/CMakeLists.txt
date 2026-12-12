# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
set(_veroscript_lua_version 0.6.1)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptLua VERSION "${_veroscript_lua_version}" LANGUAGES C CXX)
	include(CTest)
endif()
include(GNUInstallDirs)

set(VEROSCRIPT_LUA_SOURCE_DIR "" CACHE PATH "Optional PUC Lua 5.4 src directory (bundles Lua on Windows)")
set(VEROSCRIPT_LUA_EXECUTABLE "" CACHE FILEPATH "Lua 5.4 interpreter for tests")
option(VEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER "Build a local interpreter for installed SDK verification" OFF)
set(_veroscript_lua_static_default OFF)
if(ANDROID OR IOS)
	set(_veroscript_lua_static_default ON)
endif()
option(VEROSCRIPT_LUA_STATIC "Build VeroScriptLua as a static module for mobile/embedded Lua hosts (luaL_requiref)" "${_veroscript_lua_static_default}")
if(VEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER AND NOT VEROSCRIPT_LUA_SOURCE_DIR)
	message(FATAL_ERROR "VEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER requires VEROSCRIPT_LUA_SOURCE_DIR")
endif()
set(_veroscript_lua_bundled OFF)
if(VEROSCRIPT_LUA_SOURCE_DIR)
	set(_veroscript_lua_bundled ON)
	enable_language(C)
	set(_lua_include "${VEROSCRIPT_LUA_SOURCE_DIR}")
	if(NOT EXISTS "${_lua_include}/lua.h" OR NOT EXISTS "${_lua_include}/lua.c")
		message(FATAL_ERROR "VEROSCRIPT_LUA_SOURCE_DIR must identify the Lua src directory")
	endif()
	file(STRINGS "${_lua_include}/lua.h" _lua_version REGEX "^#define LUA_VERSION_NUM")
	if(NOT _lua_version MATCHES "[ \t]504$")
		message(FATAL_ERROR "VeroScriptLua requires PUC Lua 5.4")
	endif()
	if(WIN32 OR VEROSCRIPT_LUA_STATIC OR (BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING) OR VEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER)
		file(GLOB _lua_sources CONFIGURE_DEPENDS "${_lua_include}/*.c")
		list(REMOVE_ITEM _lua_sources "${_lua_include}/lua.c" "${_lua_include}/luac.c" "${_lua_include}/onelua.c")
		set(_lua_runtime_type SHARED)
		if(VEROSCRIPT_LUA_STATIC OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND VEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER))
			set(_lua_runtime_type STATIC)
		endif()
		add_library(VeroScriptLuaRuntime ${_lua_runtime_type} ${_lua_sources})
		target_include_directories(VeroScriptLuaRuntime PUBLIC
			$<BUILD_INTERFACE:${_lua_include}>
			$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/VeroScriptLua/lua54>)
		set_target_properties(VeroScriptLuaRuntime PROPERTIES
			OUTPUT_NAME lua54
			POSITION_INDEPENDENT_CODE ON)
		if(WIN32)
			if(_lua_runtime_type STREQUAL "SHARED")
				target_compile_definitions(VeroScriptLuaRuntime PUBLIC LUA_BUILD_AS_DLL)
			endif()
			set(_lua_library VeroScriptLuaRuntime)
		elseif(IOS)
			target_compile_definitions(VeroScriptLuaRuntime PRIVATE LUA_USE_IOS)
			set(_lua_library VeroScriptLuaRuntime)
		elseif(ANDROID)
			target_compile_definitions(VeroScriptLuaRuntime PRIVATE LUA_USE_POSIX)
			target_link_libraries(VeroScriptLuaRuntime PRIVATE m)
			set(_lua_library VeroScriptLuaRuntime)
		elseif(APPLE)
			target_compile_definitions(VeroScriptLuaRuntime PRIVATE LUA_USE_MACOSX)
			if(VEROSCRIPT_LUA_STATIC)
				set(_lua_library VeroScriptLuaRuntime)
			endif()
		elseif(UNIX)
			target_compile_definitions(VeroScriptLuaRuntime PRIVATE LUA_USE_POSIX LUA_USE_DLOPEN)
			target_link_libraries(VeroScriptLuaRuntime PRIVATE m ${CMAKE_DL_LIBS})
			if(VEROSCRIPT_LUA_STATIC)
				set(_lua_library VeroScriptLuaRuntime)
			endif()
		endif()
		if(NOT ANDROID AND NOT IOS AND (WIN32 OR VEROSCRIPT_LUA_BUILD_SMOKE_INTERPRETER OR NOT CMAKE_CROSSCOMPILING))
			add_executable(VeroScriptLuaInterpreter "${_lua_include}/lua.c")
			target_link_libraries(VeroScriptLuaInterpreter PRIVATE VeroScriptLuaRuntime)
			if(_lua_runtime_type STREQUAL "STATIC")
				set_target_properties(VeroScriptLuaInterpreter PROPERTIES ENABLE_EXPORTS ON)
			endif()
			if(BUILD_TESTING)
				set(VEROSCRIPT_LUA_EXECUTABLE "$<TARGET_FILE:VeroScriptLuaInterpreter>")
			endif()
		endif()
	endif()
else()
	find_package(Lua 5.4 EXACT REQUIRED)
	set(_lua_include "${LUA_INCLUDE_DIR}")
	if(WIN32 OR VEROSCRIPT_LUA_STATIC)
		set(_lua_library ${LUA_LIBRARIES})
	endif()
	if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND NOT VEROSCRIPT_LUA_EXECUTABLE)
		find_program(_lua_interpreter NAMES lua5.4 lua54 lua REQUIRED)
		set(VEROSCRIPT_LUA_EXECUTABLE "${_lua_interpreter}")
	endif()
endif()

if(TARGET VeroScriptInterop)
	if(PROJECT_NAME STREQUAL "VeroScript" AND PROJECT_VERSION VERSION_LESS _veroscript_lua_version)
		message(FATAL_ERROR "VeroScriptLua ${_veroscript_lua_version} requires a matching or newer Interop SDK")
	endif()
	set(_interop_target VeroScriptInterop)
else()
	find_package(VeroScriptInterop "${_veroscript_lua_version}" CONFIG REQUIRED)
	set(_interop_target VeroScript::VeroScriptInterop)
endif()

set(VEROSCRIPT_LUA_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/lua/5.4" CACHE STRING "Lua C module install directory")
if(VEROSCRIPT_LUA_STATIC)
	add_library(VeroScriptLua STATIC
		Private/LuaCore.cpp
		Private/LuaValues.cpp
		Private/LuaSession.cpp
		Private/LuaBindings.cpp
		Private/LuaHostObjects.cpp
		Private/LuaPackages.cpp
		Private/LuaServices.cpp
	)
	add_library(VeroScript::VeroScriptLua ALIAS VeroScriptLua)
	target_compile_features(VeroScriptLua PRIVATE cxx_std_17)
	target_include_directories(VeroScriptLua
		PUBLIC
			$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>
			$<BUILD_INTERFACE:${_lua_include}>
			$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/VeroScriptLua>
	)
	if(_veroscript_lua_bundled)
		target_link_libraries(VeroScriptLua PUBLIC ${_interop_target} ${_lua_library})
	else()
		target_link_libraries(VeroScriptLua PUBLIC
			${_interop_target}
			$<BUILD_INTERFACE:${_lua_library}>
			$<INSTALL_INTERFACE:VeroScript::LuaExternal>
		)
	endif()
	set_target_properties(VeroScriptLua PROPERTIES
		OUTPUT_NAME VeroScriptLua
		POSITION_INDEPENDENT_CODE ON
		CXX_EXTENSIONS OFF
		CXX_VISIBILITY_PRESET hidden
		VISIBILITY_INLINES_HIDDEN ON
	)
	target_compile_definitions(VeroScriptLua PRIVATE VEROSCRIPT_LUA_VERSION="${_veroscript_lua_version}")
	if(MSVC)
		target_compile_options(VeroScriptLua PRIVATE /W4 /permissive- /utf-8)
	else()
		target_compile_options(VeroScriptLua PRIVATE -Wall -Wextra -Wpedantic)
	endif()

	include(CMakePackageConfigHelpers)
	install(TARGETS VeroScriptLua EXPORT VeroScriptLuaTargets
		ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptLua)
	if(TARGET VeroScriptLuaRuntime)
		install(TARGETS VeroScriptLuaRuntime EXPORT VeroScriptLuaTargets
			ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptLua)
		install(FILES
			"${_lua_include}/lua.h"
			"${_lua_include}/luaconf.h"
			"${_lua_include}/lualib.h"
			"${_lua_include}/lauxlib.h"
			"${_lua_include}/lua.hpp"
			DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/VeroScriptLua/lua54"
			COMPONENT VeroScriptLua)
	endif()
	install(FILES Public/VeroScriptLua.h
		DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/VeroScriptLua"
		COMPONENT VeroScriptLua)
	install(EXPORT VeroScriptLuaTargets
		NAMESPACE VeroScript::
		DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptLua"
		COMPONENT VeroScriptLua)
	configure_package_config_file(
		"${CMAKE_CURRENT_SOURCE_DIR}/VeroScriptLuaConfig.cmake.in"
		"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptLuaConfig.cmake"
		INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptLua"
	)
	write_basic_package_version_file(
		"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptLuaConfigVersion.cmake"
		VERSION "${_veroscript_lua_version}"
		COMPATIBILITY ExactVersion
	)
	install(FILES
		"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptLuaConfig.cmake"
		"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptLuaConfigVersion.cmake"
		DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptLua"
		COMPONENT VeroScriptLua)
else()
	add_library(VeroScriptLua MODULE
		Private/LuaCore.cpp
		Private/LuaValues.cpp
		Private/LuaSession.cpp
		Private/LuaBindings.cpp
		Private/LuaHostObjects.cpp
		Private/LuaPackages.cpp
		Private/LuaServices.cpp
	)
	target_compile_features(VeroScriptLua PRIVATE cxx_std_17)
	target_include_directories(VeroScriptLua PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Public" "${_lua_include}")
	target_link_libraries(VeroScriptLua PRIVATE ${_interop_target} ${_lua_library})
	set_target_properties(VeroScriptLua PROPERTIES
		PREFIX ""
		OUTPUT_NAME veroscript
		CXX_EXTENSIONS OFF
		CXX_VISIBILITY_PRESET hidden
		VISIBILITY_INLINES_HIDDEN ON
	)
	target_compile_definitions(VeroScriptLua PRIVATE VEROSCRIPT_LUA_VERSION="${_veroscript_lua_version}")
	if(WIN32)
		target_sources(VeroScriptLua PRIVATE Private/VeroScriptLua.def)
	endif()
	if(MSVC)
		target_compile_options(VeroScriptLua PRIVATE /W4 /permissive- /utf-8)
	else()
		target_compile_options(VeroScriptLua PRIVATE -Wall -Wextra -Wpedantic)
	endif()
	if(APPLE)
		target_link_options(VeroScriptLua PRIVATE "LINKER:-undefined,dynamic_lookup")
		set_target_properties(VeroScriptLua PROPERTIES SUFFIX ".so" INSTALL_RPATH "@loader_path")
	elseif(UNIX)
		set_target_properties(VeroScriptLua PROPERTIES INSTALL_RPATH "$ORIGIN")
	endif()

	set(VEROSCRIPT_LUA_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/lua/5.4" CACHE STRING "Lua C module install directory")
	install(TARGETS VeroScriptLua LIBRARY DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}" COMPONENT VeroScriptLua)
endif()

set(_lua_installed_interpreter "")
if(WIN32 AND VEROSCRIPT_LUA_SOURCE_DIR)
	install(TARGETS VeroScriptLuaInterpreter VeroScriptLuaRuntime
		RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptLua)
	# The upstream header carries the Lua copyright and license text.
	install(FILES "${_lua_include}/lua.h"
		DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/VeroScriptLua"
		COMPONENT VeroScriptLua)
	set(_lua_installed_interpreter "${CMAKE_INSTALL_BINDIR}/$<TARGET_FILE_NAME:VeroScriptLuaInterpreter>")
endif()

set(_lua_extensions "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(_lua_tools "${CMAKE_CURRENT_BINARY_DIR}/lua-tools")
set(VEROSCRIPT_LUA_TOOLS_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/lua/5.4" CACHE STRING
	"Install directory for VeroScript Lua source tools")
foreach(_item IN ITEMS
	"VeroScriptLuaFrontend/frontend"
	"VeroScriptLuaBindGen/bindgen"
	"VeroScriptLuaTranspiler/transpiler")
	string(REPLACE "/" ";" _pair "${_item}")
	list(GET _pair 0 _module)
	list(GET _pair 1 _name)
	set(_source "${_lua_extensions}/${_module}/lua/veroscript_tools/${_name}.lua")
	configure_file("${_source}" "${_lua_tools}/veroscript_tools/${_name}.lua" COPYONLY)
	install(FILES "${_source}" DESTINATION "${VEROSCRIPT_LUA_TOOLS_INSTALL_DIR}/veroscript_tools"
		COMPONENT VeroScriptLua)
endforeach()
configure_file("${_lua_extensions}/VeroScriptLuaFrontend/lua/vs-lua.lua" "${_lua_tools}/vs-lua.lua" COPYONLY)
configure_file("${_lua_extensions}/VeroScriptLuaAot/Resources/Tools/CMake/VeroScriptLuaAot.cmake"
	"${_lua_tools}/VeroScriptLuaAot.cmake" COPYONLY)
install(FILES "${_lua_tools}/vs-lua.lua" "${_lua_tools}/VeroScriptLuaAot.cmake"
	DESTINATION "${VEROSCRIPT_LUA_TOOLS_INSTALL_DIR}" COMPONENT VeroScriptLua)
install(FILES Lua/veroscript.lua DESTINATION "${VEROSCRIPT_LUA_TOOLS_INSTALL_DIR}" COMPONENT VeroScriptLua)

set(VEROSCRIPT_LUA_STDLIB "" CACHE PATH "Matching VeroScript standard library to install with the Lua module")
if(NOT VEROSCRIPT_LUA_STDLIB AND VEROSCRIPT_MODULE_ROOT)
	set(VEROSCRIPT_LUA_STDLIB "${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
endif()
if(VEROSCRIPT_LUA_STDLIB)
	if(NOT EXISTS "${VEROSCRIPT_LUA_STDLIB}/concurrent.vs")
		message(FATAL_ERROR "VEROSCRIPT_LUA_STDLIB must identify a VeroScript standard library")
	endif()
	install(DIRECTORY "${VEROSCRIPT_LUA_STDLIB}/" DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}/stdlib"
		COMPONENT VeroScriptLua)
endif()

get_target_property(_interop_type "${_interop_target}" TYPE)
if(_interop_type STREQUAL "SHARED_LIBRARY")
	set(_interop_filename "$<TARGET_FILE_NAME:${_interop_target}>")
	if(UNIX AND NOT APPLE)
		set(_interop_filename "$<TARGET_SONAME_FILE_NAME:${_interop_target}>")
	endif()
	install(FILES "$<TARGET_FILE:${_interop_target}>" DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}"
		RENAME "${_interop_filename}" COMPONENT VeroScriptLua)
endif()

if(VeroScriptInterop_SDK_PREFIX)
	install(DIRECTORY "${VeroScriptInterop_SDK_PREFIX}/bin/localization/"
		DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}/localization" OPTIONAL COMPONENT VeroScriptLua)
	install(DIRECTORY "${VeroScriptInterop_SDK_PREFIX}/licenses/"
		DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}/licenses" OPTIONAL COMPONENT VeroScriptLua)
	if(WIN32)
		file(GLOB _crt CONFIGURE_DEPENDS LIST_DIRECTORIES false
			"${VeroScriptInterop_SDK_PREFIX}/bin/msvcp*.dll"
			"${VeroScriptInterop_SDK_PREFIX}/bin/vcruntime*.dll"
			"${VeroScriptInterop_SDK_PREFIX}/bin/vccorlib*.dll"
			"${VeroScriptInterop_SDK_PREFIX}/bin/concrt*.dll")
		install(FILES ${_crt} DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}" COMPONENT VeroScriptLua)
		set(_crt_notice "${VeroScriptInterop_SDK_PREFIX}/bin/licenses/MicrosoftVisualCpp/NOTICE.txt")
		if(_crt)
			install(FILES "${_crt_notice}"
				DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}/licenses/MicrosoftVisualCpp" COMPONENT VeroScriptLua)
		endif()
		if(_lua_installed_interpreter)
			install(FILES ${_crt} DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptLua)
			if(_crt)
				install(FILES "${_crt_notice}"
					DESTINATION "${CMAKE_INSTALL_BINDIR}/licenses/MicrosoftVisualCpp" COMPONENT VeroScriptLua)
			endif()
		endif()
	endif()
endif()
set(_lua_license "${CMAKE_CURRENT_SOURCE_DIR}/../../../../LICENSE")
if(EXISTS "${_lua_license}")
	install(FILES "${_lua_license}" DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}" COMPONENT VeroScriptLua)
elseif(VeroScriptInterop_SDK_PREFIX)
	install(FILES "${VeroScriptInterop_SDK_PREFIX}/LICENSE"
		DESTINATION "${VEROSCRIPT_LUA_INSTALL_DIR}" OPTIONAL COMPONENT VeroScriptLua)
endif()

set(VEROSCRIPT_LUA_TEST_CLI "" CACHE FILEPATH "Matched VeroScript CLI for the Lua AOT test")
set(VEROSCRIPT_LUA_TEST_JIT "" CACHE FILEPATH "Optional matched JIT backend for Lua tests")
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
	set(VEROSCRIPT_LUA_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/lua/5.4" CACHE STRING "Lua C module install directory")
if(VEROSCRIPT_LUA_STATIC)
		add_executable(VeroScriptLuaStaticHostTest Tests/MobileStaticHostTest.cpp)
		target_compile_features(VeroScriptLuaStaticHostTest PRIVATE cxx_std_17)
		target_link_libraries(VeroScriptLuaStaticHostTest PRIVATE VeroScriptLua)
		add_test(NAME VeroScriptLuaStaticHost COMMAND VeroScriptLuaStaticHostTest "${VEROSCRIPT_LUA_STDLIB}")
		set_tests_properties(VeroScriptLuaStaticHost PROPERTIES TIMEOUT 45)
	else()
	function(vs_lua_test_environment name)
		if(_interop_type STREQUAL "STATIC_LIBRARY")
			return()
		endif()
		if(WIN32)
			set(_loader_path PATH)
		elseif(APPLE)
			set(_loader_path DYLD_LIBRARY_PATH)
		else()
			set(_loader_path LD_LIBRARY_PATH)
		endif()
		set(_environment "${_loader_path}=path_list_prepend:$<TARGET_FILE_DIR:${_interop_target}>")
		if(EXISTS "${VeroScriptInterop_SDK_PREFIX}/bin/localization/en-US/runtime.json")
			list(APPEND _environment "VERO_LOCALIZATION_DIR=set:${VeroScriptInterop_SDK_PREFIX}/bin/localization")
		endif()
		set_tests_properties("${name}" PROPERTIES ENVIRONMENT_MODIFICATION "${_environment}")
	endfunction()

	function(vs_lua_test name file backend)
		add_test(NAME "${name}" COMMAND "${VEROSCRIPT_LUA_EXECUTABLE}"
			"${CMAKE_CURRENT_SOURCE_DIR}/Tests/${file}"
			"$<TARGET_FILE:VeroScriptLua>" "${VEROSCRIPT_LUA_STDLIB}"
			"${backend}" "${VEROSCRIPT_LUA_TEST_JIT}")
		set_tests_properties("${name}" PROPERTIES TIMEOUT 45)
		vs_lua_test_environment("${name}")
	endfunction()
	vs_lua_test(VeroScriptLuaValues values.lua vm)
	set_tests_properties(VeroScriptLuaValues PROPERTIES ENVIRONMENT
		"VEROSCRIPT_LUA_TEST_VERSION=${_veroscript_lua_version}")
	vs_lua_test(VeroScriptLuaSession session.lua vm)
	vs_lua_test(VeroScriptLuaBindings bindings.lua vm)
	vs_lua_test(VeroScriptLuaClasses classes.lua vm)
	add_test(NAME VeroScriptLuaTooling COMMAND "${VEROSCRIPT_LUA_EXECUTABLE}"
		"${CMAKE_CURRENT_SOURCE_DIR}/Tests/tooling.lua" "$<TARGET_FILE:VeroScriptLua>" "${_lua_tools}"
		"${_lua_extensions}/VeroScriptLuaTranspiler/Tests/typed.lua"
		"${_lua_extensions}/VeroScriptLuaBindGen/Tests/exports.lua")
	set_tests_properties(VeroScriptLuaTooling PROPERTIES TIMEOUT 45)
	vs_lua_test_environment(VeroScriptLuaTooling)
	add_test(NAME VeroScriptLuaNumericAbi COMMAND "${VEROSCRIPT_LUA_EXECUTABLE}"
		"${_lua_extensions}/VeroScriptLuaTranspiler/Tests/numeric_abi.lua" "${_lua_tools}")
	set_tests_properties(VeroScriptLuaNumericAbi PROPERTIES TIMEOUT 10)
	if(VEROSCRIPT_LUA_TEST_CLI)
		add_test(NAME VeroScriptLuaAot COMMAND "${CMAKE_COMMAND}"
			"-DWORK=${CMAKE_CURRENT_BINARY_DIR}/aot-test/$<CONFIG>"
			"-DINPUT=${_lua_extensions}/VeroScriptLuaTranspiler/Tests/typed.lua"
			"-DVEROSCRIPT=${VEROSCRIPT_LUA_TEST_CLI}"
			"-DLUA=${VEROSCRIPT_LUA_EXECUTABLE}"
			"-DDRIVER=${_lua_tools}/VeroScriptLuaAot.cmake"
			"-DNATIVE_PROJECT=${_lua_extensions}/VeroScriptLuaAot/Tests/Native"
			"-DGENERATOR=${CMAKE_GENERATOR}" "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
			"-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}" "-DCONFIG=$<CONFIG>"
			-P "${_lua_extensions}/VeroScriptLuaAot/Tests/aot.cmake")
		set_tests_properties(VeroScriptLuaAot PROPERTIES TIMEOUT 180)
	endif()

	if(VEROSCRIPT_LUA_TEST_JIT)
		vs_lua_test(VeroScriptLuaMixed session.lua mixed)
		vs_lua_test(VeroScriptLuaJit session.lua jit)
		vs_lua_test(VeroScriptLuaClassesMixed classes.lua mixed)
		vs_lua_test(VeroScriptLuaClassesJit classes.lua jit)
	endif()

	if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND NOT IS_ABSOLUTE "${VEROSCRIPT_LUA_INSTALL_DIR}"
		AND NOT IS_ABSOLUTE "${VEROSCRIPT_LUA_TOOLS_INSTALL_DIR}"
		AND (NOT _lua_installed_interpreter OR NOT IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}"))
		add_test(NAME VeroScriptLuaInstalled
			COMMAND "${CMAKE_COMMAND}"
				"-DBUILD_DIRECTORY=${CMAKE_BINARY_DIR}"
				"-DCONFIG=$<CONFIG>"
				"-DINTERPRETER=${VEROSCRIPT_LUA_EXECUTABLE}"
				"-DBUNDLED_INTERPRETER=${_lua_installed_interpreter}"
				"-DMODULE_DIRECTORY=${VEROSCRIPT_LUA_INSTALL_DIR}"
				"-DMODULE_FILENAME=$<TARGET_FILE_NAME:VeroScriptLua>"
				"-DTEST_FILE=${CMAKE_CURRENT_SOURCE_DIR}/Tests/values.lua"
				"-DEXPECTED_VERSION=${_veroscript_lua_version}"
				"-DTOOLS_DIRECTORY=${VEROSCRIPT_LUA_TOOLS_INSTALL_DIR}"
				"-DBUNDLED_STDLIB=$<BOOL:${VEROSCRIPT_LUA_STDLIB}>"
				"-DTOOLING_TEST=${CMAKE_CURRENT_SOURCE_DIR}/Tests/tooling.lua"
				"-DINPUT=${_lua_extensions}/VeroScriptLuaTranspiler/Tests/typed.lua"
				"-DEXPORTS=${_lua_extensions}/VeroScriptLuaBindGen/Tests/exports.lua"
				-P "${CMAKE_CURRENT_SOURCE_DIR}/Tests/installed.cmake")
		set_tests_properties(VeroScriptLuaInstalled PROPERTIES TIMEOUT 45)
	endif()
	endif()
endif()
