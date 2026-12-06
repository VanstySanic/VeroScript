# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/package.json")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/package.json" _package_manifest)
string(JSON _javascript_version GET "${_package_manifest}" version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptJavaScript VERSION "${_javascript_version}" LANGUAGES CXX)
	include(CTest)
endif()
include(GNUInstallDirs)

set(VEROSCRIPT_NODE_INCLUDE_DIR "" CACHE PATH "Directory containing node_api.h")
set(VEROSCRIPT_NODE_LIBRARY "" CACHE FILEPATH "Node import library for the target architecture")
set(VEROSCRIPT_JAVASCRIPT_STDLIB "" CACHE PATH "Matching VeroScript standard library to bundle")
set(VEROSCRIPT_JAVASCRIPT_TEST_JIT "" CACHE FILEPATH "Matching JIT backend for tests")
set(VEROSCRIPT_JAVASCRIPT_TEST_VM "" CACHE FILEPATH "Optional matching external VM backend for tests")
set(VEROSCRIPT_JAVASCRIPT_AOT_COMPILER "" CACHE FILEPATH "Optional matching JavaScript AOT compiler to bundle")
if(NOT EXISTS "${VEROSCRIPT_NODE_INCLUDE_DIR}/node_api.h")
	message(FATAL_ERROR "Set VEROSCRIPT_NODE_INCLUDE_DIR to the Node.js SDK include directory")
endif()
if(TARGET VeroScriptInterop)
	set(_interop VeroScriptInterop)
else()
	find_package(VeroScriptInterop "${_javascript_version}" CONFIG REQUIRED)
	set(_interop VeroScript::VeroScriptInterop)
endif()
if(NOT VEROSCRIPT_JAVASCRIPT_STDLIB AND VEROSCRIPT_MODULE_ROOT)
	set(VEROSCRIPT_JAVASCRIPT_STDLIB "${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
endif()
if(VEROSCRIPT_JAVASCRIPT_STDLIB AND NOT IS_DIRECTORY "${VEROSCRIPT_JAVASCRIPT_STDLIB}")
	message(FATAL_ERROR "VEROSCRIPT_JAVASCRIPT_STDLIB must be a directory")
endif()

add_library(VeroScriptJavaScript MODULE
	Private/Addon.cpp Private/Values.cpp Private/Session.cpp Private/Bindings.cpp Private/HostTypes.cpp)
target_compile_features(VeroScriptJavaScript PRIVATE cxx_std_17)
target_include_directories(VeroScriptJavaScript SYSTEM PRIVATE "${VEROSCRIPT_NODE_INCLUDE_DIR}")
target_compile_definitions(VeroScriptJavaScript PRIVATE NAPI_VERSION=8
	VEROSCRIPT_JAVASCRIPT_VERSION="${_javascript_version}")
target_link_libraries(VeroScriptJavaScript PRIVATE ${_interop})
set(_package "${CMAKE_CURRENT_BINARY_DIR}/package/$<CONFIG>")
set_target_properties(VeroScriptJavaScript PROPERTIES
	PREFIX "" SUFFIX ".node" OUTPUT_NAME veroscript
	RUNTIME_OUTPUT_DIRECTORY "${_package}"
	LIBRARY_OUTPUT_DIRECTORY "${_package}"
	CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
if(MSVC)
	target_compile_options(VeroScriptJavaScript PRIVATE /W4 /permissive- /utf-8)
else()
	target_compile_options(VeroScriptJavaScript PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(WIN32)
	if(NOT EXISTS "${VEROSCRIPT_NODE_LIBRARY}")
		message(FATAL_ERROR "Set VEROSCRIPT_NODE_LIBRARY to node.lib for the target architecture")
	endif()
	target_link_libraries(VeroScriptJavaScript PRIVATE "${VEROSCRIPT_NODE_LIBRARY}")
elseif(APPLE)
	target_link_options(VeroScriptJavaScript PRIVATE "LINKER:-undefined,dynamic_lookup")
	set_target_properties(VeroScriptJavaScript PROPERTIES BUILD_RPATH "@loader_path" INSTALL_RPATH "@loader_path")
elseif(UNIX)
	set_target_properties(VeroScriptJavaScript PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()

# The source manifest describes the SDK. Each installed npm archive contains
# one native target and must let npm reject a platform mismatch at install time.
string(TOLOWER "${CMAKE_SYSTEM_NAME}" _node_os)
if(WIN32)
	set(_node_os win32)
endif()
set(_target_arches "${CMAKE_SYSTEM_PROCESSOR}")
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
	set(_target_arches "${CMAKE_OSX_ARCHITECTURES}")
elseif(WIN32 AND CMAKE_VS_PLATFORM_NAME)
	set(_target_arches "${CMAKE_VS_PLATFORM_NAME}")
elseif(WIN32 AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID)
	set(_target_arches "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}")
endif()
set(_node_arches)
foreach(_target_arch IN LISTS _target_arches)
	string(TOLOWER "${_target_arch}" _arch)
	if(_arch MATCHES "^(amd64|x86_64|x64)$")
		if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
			list(APPEND _node_arches ia32)
		else()
			list(APPEND _node_arches x64)
		endif()
	elseif(_arch MATCHES "^(arm64|aarch64)$")
		list(APPEND _node_arches arm64)
	elseif(_arch MATCHES "^(win32|x86|i[3-6]86)$")
		list(APPEND _node_arches ia32)
	elseif(_arch MATCHES "^(arm|armv[67].*)$")
		list(APPEND _node_arches arm)
	else()
		set(_node_arches)
		break()
	endif()
endforeach()
string(JSON _package_manifest REMOVE "${_package_manifest}" private)
string(JSON _package_manifest SET "${_package_manifest}" os "[\"${_node_os}\"]")
if(_node_arches)
	list(REMOVE_DUPLICATES _node_arches)
	list(JOIN _node_arches "\",\"" _node_arch_json)
	string(JSON _package_manifest SET "${_package_manifest}" cpu "[\"${_node_arch_json}\"]")
endif()
set(_native_manifest "${CMAKE_CURRENT_BINARY_DIR}/package.json")
file(WRITE "${_native_manifest}" "${_package_manifest}\n")

set(_package_files "${_native_manifest}" index.cjs index.mjs index.d.ts index.d.cts binding-definition.cjs README.md)
set(VEROSCRIPT_JAVASCRIPT_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/veroscript/javascript" CACHE STRING "Node.js package install directory")
add_custom_target(VeroScriptJavaScriptPackage ALL
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${_package_files} "${_package}/"
	COMMAND "${CMAKE_COMMAND}" -E copy_directory Tools "${_package}/Tools"
	WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
	DEPENDS VeroScriptJavaScript VERBATIM)
get_target_property(_interop_type ${_interop} TYPE)
if(_interop_type STREQUAL "SHARED_LIBRARY")
	set(_library_name "$<TARGET_FILE_NAME:${_interop}>")
	if(UNIX AND NOT APPLE)
		set(_library_name "$<TARGET_SONAME_FILE_NAME:${_interop}>")
	endif()
	add_custom_command(TARGET VeroScriptJavaScriptPackage POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"$<TARGET_FILE:${_interop}>" "${_package}/${_library_name}" VERBATIM)
	install(FILES "$<TARGET_FILE:${_interop}>"
		DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}" COMPONENT VeroScriptJavaScript
		RENAME "${_library_name}")
endif()
install(TARGETS VeroScriptJavaScript
	LIBRARY DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}" COMPONENT VeroScriptJavaScript)
install(FILES ${_package_files} DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}" COMPONENT VeroScriptJavaScript)
install(DIRECTORY Tools/ DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}/Tools"
	COMPONENT VeroScriptJavaScript PATTERN "cli.cjs" EXCLUDE)
install(PROGRAMS Tools/cli.cjs DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}/Tools" COMPONENT VeroScriptJavaScript)
if(VEROSCRIPT_JAVASCRIPT_STDLIB)
	add_custom_command(TARGET VeroScriptJavaScriptPackage POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E copy_directory "${VEROSCRIPT_JAVASCRIPT_STDLIB}" "${_package}/stdlib" VERBATIM)
	install(DIRECTORY "${VEROSCRIPT_JAVASCRIPT_STDLIB}/"
		DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}/stdlib" COMPONENT VeroScriptJavaScript)
endif()
if(VEROSCRIPT_JAVASCRIPT_AOT_COMPILER)
	if(NOT EXISTS "${VEROSCRIPT_JAVASCRIPT_AOT_COMPILER}" OR IS_DIRECTORY "${VEROSCRIPT_JAVASCRIPT_AOT_COMPILER}")
		message(FATAL_ERROR "VEROSCRIPT_JAVASCRIPT_AOT_COMPILER must identify an executable file")
	endif()
	set(_aot_name "veroscript-js-aot${CMAKE_EXECUTABLE_SUFFIX}")
	add_custom_command(TARGET VeroScriptJavaScriptPackage POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"${VEROSCRIPT_JAVASCRIPT_AOT_COMPILER}" "${_package}/${_aot_name}" VERBATIM)
	install(PROGRAMS "${VEROSCRIPT_JAVASCRIPT_AOT_COMPILER}" RENAME "${_aot_name}"
		DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}" COMPONENT VeroScriptJavaScript)
endif()
if(EXISTS "${VeroScriptInterop_SDK_PREFIX}/LICENSE" AND VeroScriptInterop_SDK_PREFIX)
	set(_license "${VeroScriptInterop_SDK_PREFIX}/LICENSE")
else()
	set(_license "${CMAKE_CURRENT_SOURCE_DIR}/../../../../LICENSE")
endif()
if(EXISTS "${_license}")
	add_custom_command(TARGET VeroScriptJavaScriptPackage POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_license}" "${_package}/LICENSE" VERBATIM)
	install(FILES "${_license}" DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}" COMPONENT VeroScriptJavaScript)
endif()
if(VeroScriptInterop_SDK_PREFIX)
	function(_vs_js_bundle_dir source name)
		if(IS_DIRECTORY "${source}")
			add_custom_command(TARGET VeroScriptJavaScriptPackage POST_BUILD
				COMMAND "${CMAKE_COMMAND}" -E copy_directory "${source}" "${_package}/${name}" VERBATIM)
			install(DIRECTORY "${source}/" DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}/${name}" COMPONENT VeroScriptJavaScript)
		endif()
	endfunction()
	_vs_js_bundle_dir("${VeroScriptInterop_SDK_PREFIX}/bin/localization" localization)
	_vs_js_bundle_dir("${VeroScriptInterop_SDK_PREFIX}/licenses" licenses)
	if(WIN32)
		file(GLOB _interop_crt CONFIGURE_DEPENDS LIST_DIRECTORIES false
			"${VeroScriptInterop_SDK_PREFIX}/bin/msvcp*.dll"
			"${VeroScriptInterop_SDK_PREFIX}/bin/vcruntime*.dll"
			"${VeroScriptInterop_SDK_PREFIX}/bin/concrt*.dll")
		if(_interop_crt)
			add_custom_command(TARGET VeroScriptJavaScriptPackage POST_BUILD
				COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${_interop_crt} "${_package}/" VERBATIM)
			install(FILES ${_interop_crt} DESTINATION "${VEROSCRIPT_JAVASCRIPT_INSTALL_DIR}" COMPONENT VeroScriptJavaScript)
		endif()
	endif()
endif()
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
	find_program(VEROSCRIPT_NODE_EXECUTABLE NAMES node nodejs REQUIRED)
	function(vs_javascript_test name backend)
		add_test(NAME "${name}" COMMAND "${VEROSCRIPT_NODE_EXECUTABLE}"
			--expose-gc --test "${CMAKE_CURRENT_SOURCE_DIR}/Tests/integration.cjs")
		set_tests_properties("${name}" PROPERTIES TIMEOUT 60
			ENVIRONMENT "VS_JS_PACKAGE=${_package};VS_JS_STDLIB=${VEROSCRIPT_JAVASCRIPT_STDLIB};VS_JS_BACKEND=${backend};VS_JS_JIT=${VEROSCRIPT_JAVASCRIPT_TEST_JIT};VS_JS_VM=${VEROSCRIPT_JAVASCRIPT_TEST_VM}")
	endfunction()
	vs_javascript_test(VeroScriptJavaScriptVm vm)
	if(VEROSCRIPT_JAVASCRIPT_TEST_JIT)
		vs_javascript_test(VeroScriptJavaScriptMixed mixed)
		vs_javascript_test(VeroScriptJavaScriptJit jit)
	endif()
	set(VEROSCRIPT_JAVASCRIPT_TSC "" CACHE FILEPATH "Optional TypeScript compiler tsc.js")
	if(VEROSCRIPT_JAVASCRIPT_TSC)
		add_test(NAME VeroScriptJavaScriptTypes COMMAND "${VEROSCRIPT_NODE_EXECUTABLE}"
			"${VEROSCRIPT_JAVASCRIPT_TSC}" --module node16 --target es2022 --strict --noEmit
			"${CMAKE_CURRENT_SOURCE_DIR}/Tests/typing.mts")
		set_tests_properties(VeroScriptJavaScriptTypes PROPERTIES TIMEOUT 30)
		get_filename_component(_typescript_directory "${VEROSCRIPT_JAVASCRIPT_TSC}" DIRECTORY)
		add_test(NAME VeroScriptJavaScriptSourceTools COMMAND "${VEROSCRIPT_NODE_EXECUTABLE}"
			--test "${CMAKE_CURRENT_SOURCE_DIR}/Tests/tools.cjs")
		set_tests_properties(VeroScriptJavaScriptSourceTools PROPERTIES TIMEOUT 90
			ENVIRONMENT "VS_JS_PACKAGE=${_package};VEROSCRIPT_JS_TYPESCRIPT=${_typescript_directory}/typescript.js;VEROSCRIPT_JS_AOT=${VEROSCRIPT_JAVASCRIPT_AOT_COMPILER}")
	endif()
endif()
