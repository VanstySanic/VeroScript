# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(CEF _vs_cef_sdk_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptCEF VERSION "${_vs_cef_sdk_version}" LANGUAGES C CXX)
	get_filename_component(VEROSCRIPT_MODULE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptHelpers.cmake")
	include(CTest)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Threads REQUIRED)

set(VEROSCRIPT_CEF_ROOT "" CACHE PATH "Path to isolated CEF binary distribution (e.g. <path-to-cef-sdk>)")

set(_vs_cef_found FALSE)
set(_vs_cef_link_items "")
if(VEROSCRIPT_CEF_ROOT AND EXISTS "${VEROSCRIPT_CEF_ROOT}/include/cef_version.h" AND EXISTS "${VEROSCRIPT_CEF_ROOT}/libcef_dll")
	if(WIN32 AND EXISTS "${VEROSCRIPT_CEF_ROOT}/Release/libcef.lib")
		set(_vs_cef_found TRUE)
		set(_vs_cef_link_items "${VEROSCRIPT_CEF_ROOT}/Release/libcef.lib")
	elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND
	       EXISTS "${VEROSCRIPT_CEF_ROOT}/Release/Chromium Embedded Framework.framework")
		set(_vs_cef_found TRUE)
		set(_vs_cef_link_items "${VEROSCRIPT_CEF_ROOT}/Release/Chromium Embedded Framework.framework")
	elseif(UNIX AND NOT APPLE AND EXISTS "${VEROSCRIPT_CEF_ROOT}/Release/libcef.so")
		set(_vs_cef_found TRUE)
		set(_vs_cef_link_items "${VEROSCRIPT_CEF_ROOT}/Release/libcef.so")
	endif()
endif()

add_library(VeroScriptCEF STATIC Private/VeroScriptCef.cpp)
add_library(VeroScript::CEF ALIAS VeroScriptCEF)
target_include_directories(VeroScriptCEF PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptCEF>")
target_compile_features(VeroScriptCEF PUBLIC cxx_std_17)
target_link_libraries(VeroScriptCEF PRIVATE Threads::Threads)
set_target_properties(VeroScriptCEF PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME CEF)
vs_apply_cxx_defaults(VeroScriptCEF)

if(_vs_cef_found)
	message(STATUS "VeroScriptCEF: CEF binary distribution found (${VEROSCRIPT_CEF_ROOT})")
	set(_vs_cef_has_sdk TRUE)
	# Collect libcef_dll_wrapper sources cleanly using the host project's CRT and C++20.
	file(GLOB_RECURSE _vs_cef_wrapper_sources
		"${VEROSCRIPT_CEF_ROOT}/libcef_dll/*.cc"
		"${VEROSCRIPT_CEF_ROOT}/libcef_dll/*.c")
	if(WIN32)
		list(FILTER _vs_cef_wrapper_sources EXCLUDE REGEX ".*_mac\\.(cc|mm)$|.*_linux\\.cc$|.*_posix\\.cc$")
	elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
		enable_language(OBJCXX)
		file(GLOB_RECURSE _vs_cef_wrapper_mm_sources "${VEROSCRIPT_CEF_ROOT}/libcef_dll/*.mm")
		list(APPEND _vs_cef_wrapper_sources ${_vs_cef_wrapper_mm_sources})
		list(FILTER _vs_cef_wrapper_sources EXCLUDE REGEX ".*_win\\.cc$|.*_linux\\.cc$")
	else()
		list(FILTER _vs_cef_wrapper_sources EXCLUDE REGEX ".*_win\\.cc$|.*_mac\\.(cc|mm)$")
	endif()

	add_library(VeroScriptCefWrapper STATIC ${_vs_cef_wrapper_sources})
	target_include_directories(VeroScriptCefWrapper PUBLIC "$<BUILD_INTERFACE:${VEROSCRIPT_CEF_ROOT}>")
	target_compile_definitions(VeroScriptCefWrapper PUBLIC WRAPPING_CEF_SHARED)
	if(WIN32)
		target_compile_definitions(VeroScriptCefWrapper PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
	endif()
	target_compile_features(VeroScriptCefWrapper PUBLIC cxx_std_20)
	set_target_properties(VeroScriptCefWrapper PROPERTIES POSITION_INDEPENDENT_CODE ON)
	if(MSVC)
		target_compile_options(VeroScriptCefWrapper PRIVATE /W0)
	endif()
	install(TARGETS VeroScriptCefWrapper EXPORT VeroScriptCEFTargets
		ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptCEF)

	target_compile_definitions(VeroScriptCEF PRIVATE VEROSCRIPT_CEF_HAS_SDK=1)
	if(WIN32)
		target_compile_definitions(VeroScriptCEF PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
	endif()
	target_compile_features(VeroScriptCEF PRIVATE cxx_std_20)
	target_include_directories(VeroScriptCEF PRIVATE "$<BUILD_INTERFACE:${VEROSCRIPT_CEF_ROOT}>")
	target_link_libraries(VeroScriptCEF PRIVATE VeroScriptCefWrapper "$<BUILD_INTERFACE:${_vs_cef_link_items}>")

	if(WIN32)
		add_executable(VeroScriptCefHelper WIN32 Private/VeroScriptCefHelperMain.cpp)
	else()
		add_executable(VeroScriptCefHelper Private/VeroScriptCefHelperMain.cpp)
	endif()
	target_compile_definitions(VeroScriptCefHelper PRIVATE VEROSCRIPT_CEF_HAS_SDK=1)
	if(WIN32)
		target_compile_definitions(VeroScriptCefHelper PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
	endif()
	target_compile_features(VeroScriptCefHelper PRIVATE cxx_std_20)
	target_include_directories(VeroScriptCefHelper PRIVATE "${VEROSCRIPT_CEF_ROOT}")
	target_link_libraries(VeroScriptCefHelper PRIVATE VeroScriptCefWrapper ${_vs_cef_link_items})
	if(APPLE)
		set_target_properties(VeroScriptCefHelper PROPERTIES BUILD_RPATH "@loader_path" INSTALL_RPATH "@loader_path")
	elseif(UNIX)
		set_target_properties(VeroScriptCefHelper PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
	endif()
	vs_apply_cxx_defaults(VeroScriptCefHelper)

	# Stage CEF runtime binaries & resources next to VeroScriptCefHelper for local execution/tests and install.
	if(WIN32)
		add_custom_command(TARGET VeroScriptCefHelper POST_BUILD
			COMMAND "${CMAKE_COMMAND}" -E copy_directory "${VEROSCRIPT_CEF_ROOT}/Release" "$<TARGET_FILE_DIR:VeroScriptCefHelper>"
			COMMAND "${CMAKE_COMMAND}" -E copy_directory "${VEROSCRIPT_CEF_ROOT}/Resources" "$<TARGET_FILE_DIR:VeroScriptCefHelper>"
			COMMENT "Staging CEF runtime and resources next to VeroScriptCefHelper")
		install(DIRECTORY "${VEROSCRIPT_CEF_ROOT}/Release/" DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptCEF
			FILES_MATCHING PATTERN "*.dll" PATTERN "*.bin" PATTERN "*.json")
		install(DIRECTORY "${VEROSCRIPT_CEF_ROOT}/Resources/" DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptCEF)
	elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
		install(DIRECTORY "${VEROSCRIPT_CEF_ROOT}/Release/Chromium Embedded Framework.framework"
			DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptCEF USE_SOURCE_PERMISSIONS)
	elseif(UNIX)
		add_custom_command(TARGET VeroScriptCefHelper POST_BUILD
			COMMAND "${CMAKE_COMMAND}" -E copy_directory "${VEROSCRIPT_CEF_ROOT}/Release" "$<TARGET_FILE_DIR:VeroScriptCefHelper>"
			COMMAND "${CMAKE_COMMAND}" -E copy_directory "${VEROSCRIPT_CEF_ROOT}/Resources" "$<TARGET_FILE_DIR:VeroScriptCefHelper>"
			COMMENT "Staging CEF runtime and resources next to VeroScriptCefHelper")
		install(DIRECTORY "${VEROSCRIPT_CEF_ROOT}/Release/" DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptCEF
			FILES_MATCHING PATTERN "*.so" PATTERN "*.so.*" PATTERN "*.bin" PATTERN "*.json")
		install(DIRECTORY "${VEROSCRIPT_CEF_ROOT}/Resources/" DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptCEF)
	endif()
else()
	message(STATUS "VeroScriptCEF: CEF SDK not supplied; building diagnostic fallback")
	set(_vs_cef_has_sdk FALSE)
	target_compile_definitions(VeroScriptCEF PRIVATE VEROSCRIPT_CEF_HAS_SDK=0)
	add_executable(VeroScriptCefHelper Private/VeroScriptCefHelperMain.cpp)
	target_compile_definitions(VeroScriptCefHelper PRIVATE VEROSCRIPT_CEF_HAS_SDK=0)
	vs_apply_cxx_defaults(VeroScriptCefHelper)
endif()

install(TARGETS VeroScriptCEF EXPORT VeroScriptCEFTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptCEF)
install(TARGETS VeroScriptCefHelper
	RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptCEF)
vs_install_windows_runtime(bin VeroScriptCEF)
install(EXPORT VeroScriptCEFTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptCEF" COMPONENT VeroScriptCEF)
install(DIRECTORY Public/ DESTINATION include/VeroScriptCEF COMPONENT VeroScriptCEF
	FILES_MATCHING PATTERN "*.h")

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptCEFConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptCEFConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptCEF")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptCEFConfigVersion.cmake"
	VERSION "${_vs_cef_sdk_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptCEFConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptCEFConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptCEF" COMPONENT VeroScriptCEF)
install(FILES README.md DESTINATION share/VeroScriptCEF COMPONENT VeroScriptCEF)
install(FILES Resources/Licenses/NOTICE.txt DESTINATION licenses/CEF COMPONENT VeroScriptCEF)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptCEF)

if(BUILD_TESTING)
	add_executable(VeroScriptCefTests Resources/Tests/CefTests.cpp)
	target_link_libraries(VeroScriptCefTests PRIVATE VeroScript::CEF Threads::Threads)
	add_dependencies(VeroScriptCefTests VeroScriptCefHelper)
	target_compile_definitions(VeroScriptCefTests PRIVATE
		VEROSCRIPT_CEF_HAS_SDK=$<BOOL:${_vs_cef_found}>
		VEROSCRIPT_CEF_HELPER_PATH="$<TARGET_FILE:VeroScriptCefHelper>")
	if(APPLE)
		set_target_properties(VeroScriptCefTests PROPERTIES BUILD_RPATH "@loader_path")
	elseif(UNIX)
		set_target_properties(VeroScriptCefTests PROPERTIES BUILD_RPATH "$ORIGIN")
	endif()
	vs_apply_cxx_defaults(VeroScriptCefTests)
	add_test(NAME VeroScriptCefTests COMMAND VeroScriptCefTests)
	set_tests_properties(VeroScriptCefTests PROPERTIES TIMEOUT 60)
endif()
