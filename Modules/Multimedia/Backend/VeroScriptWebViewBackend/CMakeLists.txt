# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(WebViewBackend _vs_webview_backend_version)
vs_read_product_version(WebView _vs_webview_backend_webview_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptWebViewBackend VERSION "${_vs_webview_backend_version}" LANGUAGES C CXX)
	get_filename_component(VEROSCRIPT_MODULE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptHelpers.cmake")
	include(CTest)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Threads REQUIRED)

if(NOT TARGET VeroScript::WebView)
	add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptWebView" "${CMAKE_CURRENT_BINARY_DIR}/WebView")
endif()

set(VEROSCRIPT_WEBVIEW2_ROOT "" CACHE PATH "Path to extracted Microsoft.Web.WebView2 NuGet package (e.g. <path-to-webview2-sdk>)")

set(_vs_webview_sources "")
set(_vs_webview2_found FALSE)
set(_vs_webkitgtk_found FALSE)

if(WIN32)
	list(APPEND _vs_webview_sources Private/VeroScriptWebViewWin32.cpp)
	set(_vs_wv2_arch "x64")
	if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(ARM64|arm64)$" OR
	   CMAKE_GENERATOR_PLATFORM MATCHES "^(ARM64|arm64)$" OR
	   CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
		set(_vs_wv2_arch "arm64")
	elseif(CMAKE_SIZEOF_VOID_P EQUAL 4 OR
	       CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(X86|x86|Win32|i[3-6]86)$" OR
	       CMAKE_GENERATOR_PLATFORM MATCHES "^(Win32|x86)$")
		set(_vs_wv2_arch "x86")
	endif()
	if(VEROSCRIPT_WEBVIEW2_ROOT AND
	   EXISTS "${VEROSCRIPT_WEBVIEW2_ROOT}/build/native/include/WebView2.h" AND
	   EXISTS "${VEROSCRIPT_WEBVIEW2_ROOT}/build/native/${_vs_wv2_arch}/WebView2LoaderStatic.lib")
		set(_vs_webview2_found TRUE)
	endif()
elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
	if(NOT CMAKE_OBJCXX_COMPILER_LOADED)
		enable_language(OBJCXX)
	endif()
	list(APPEND _vs_webview_sources Private/VeroScriptWebViewMacOS.mm)
else()
	list(APPEND _vs_webview_sources Private/VeroScriptWebViewLinux.cpp)
	if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
		find_package(PkgConfig QUIET)
		if(PkgConfig_FOUND)
			pkg_check_modules(_vs_webkitgtk QUIET webkit2gtk-4.1 gtk+-3.0)
			if(_vs_webkitgtk_FOUND)
				set(_vs_webkitgtk_found TRUE)
			endif()
		endif()
	endif()
endif()

add_library(VeroScriptWebViewBackend STATIC ${_vs_webview_sources})
add_library(VeroScript::WebViewBackend ALIAS VeroScriptWebViewBackend)
target_link_libraries(VeroScriptWebViewBackend PUBLIC VeroScript::WebView PRIVATE Threads::Threads)
target_include_directories(VeroScriptWebViewBackend PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptWebViewBackend>")
target_compile_definitions(VeroScriptWebViewBackend PUBLIC
	VEROSCRIPT_WEBVIEW_BACKEND_MODULE_VERSION="${_vs_webview_backend_version}")
target_compile_features(VeroScriptWebViewBackend PUBLIC cxx_std_17)
set_target_properties(VeroScriptWebViewBackend PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME WebViewBackend)
if(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
	set_target_properties(VeroScriptWebViewBackend PROPERTIES
		OBJCXX_STANDARD 17
		OBJCXX_STANDARD_REQUIRED ON
		OBJCXX_EXTENSIONS OFF)
endif()
vs_apply_cxx_defaults(VeroScriptWebViewBackend)

set(_vs_webview2_has_sdk FALSE)
set(_vs_webkitgtk_has_sdk FALSE)
if(WIN32)
	if(_vs_webview2_found)
		message(STATUS "VeroScriptWebViewBackend: WebView2 SDK found (${VEROSCRIPT_WEBVIEW2_ROOT}, arch=${_vs_wv2_arch})")
		set(_vs_webview2_has_sdk TRUE)
		target_compile_definitions(VeroScriptWebViewBackend PRIVATE VEROSCRIPT_WEBVIEW2_HAS_SDK=1 NOMINMAX WIN32_LEAN_AND_MEAN)
		target_include_directories(VeroScriptWebViewBackend PRIVATE "$<BUILD_INTERFACE:${VEROSCRIPT_WEBVIEW2_ROOT}/build/native/include>")
		target_link_libraries(VeroScriptWebViewBackend PRIVATE
			"$<BUILD_INTERFACE:${VEROSCRIPT_WEBVIEW2_ROOT}/build/native/${_vs_wv2_arch}/WebView2LoaderStatic.lib>"
			ole32 user32 shlwapi version)
	else()
		message(STATUS "VeroScriptWebViewBackend: WebView2 SDK not supplied; building diagnostic fallback")
		target_compile_definitions(VeroScriptWebViewBackend PRIVATE VEROSCRIPT_WEBVIEW2_HAS_SDK=0 NOMINMAX WIN32_LEAN_AND_MEAN)
	endif()
elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
	target_compile_options(VeroScriptWebViewBackend PRIVATE -fobjc-arc)
	target_link_libraries(VeroScriptWebViewBackend PRIVATE "-framework Cocoa" "-framework WebKit")
else()
	if(_vs_webkitgtk_found)
		set(_vs_webkitgtk_has_sdk TRUE)
		target_compile_definitions(VeroScriptWebViewBackend PRIVATE VEROSCRIPT_WEBKITGTK_HAS_SDK=1)
		target_include_directories(VeroScriptWebViewBackend PRIVATE "$<BUILD_INTERFACE:${_vs_webkitgtk_INCLUDE_DIRS}>")
		target_link_libraries(VeroScriptWebViewBackend PRIVATE "$<BUILD_INTERFACE:${_vs_webkitgtk_LINK_LIBRARIES}>")
	else()
		target_compile_definitions(VeroScriptWebViewBackend PRIVATE VEROSCRIPT_WEBKITGTK_HAS_SDK=0)
	endif()
endif()

install(TARGETS VeroScriptWebViewBackend EXPORT VeroScriptWebViewBackendTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptWebViewBackend)
install(EXPORT VeroScriptWebViewBackendTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptWebViewBackend" COMPONENT VeroScriptWebViewBackend)
install(DIRECTORY Public/ DESTINATION include/VeroScriptWebViewBackend COMPONENT VeroScriptWebViewBackend
	FILES_MATCHING PATTERN "*.h")

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptWebViewBackendConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewBackendConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptWebViewBackend")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewBackendConfigVersion.cmake"
	VERSION "${_vs_webview_backend_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewBackendConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewBackendConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptWebViewBackend" COMPONENT VeroScriptWebViewBackend)
install(FILES README.md DESTINATION share/VeroScriptWebViewBackend COMPONENT VeroScriptWebViewBackend)
install(FILES Resources/Licenses/NOTICE.WebView2.txt DESTINATION licenses/WebView2 RENAME NOTICE.txt COMPONENT VeroScriptWebViewBackend)
install(FILES Resources/Licenses/NOTICE.WebKitGTK.txt DESTINATION licenses/WebKitGTK RENAME NOTICE.txt COMPONENT VeroScriptWebViewBackend)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptWebViewBackend)

if(BUILD_TESTING)
	add_executable(VeroScriptWebViewBackendTests Resources/Tests/WebViewBackendTests.cpp)
	target_link_libraries(VeroScriptWebViewBackendTests PRIVATE VeroScript::WebViewBackend Threads::Threads)
	if(WIN32)
		target_compile_definitions(VeroScriptWebViewBackendTests PRIVATE
			VEROSCRIPT_WEBVIEW2_HAS_SDK=$<BOOL:${_vs_webview2_found}> NOMINMAX WIN32_LEAN_AND_MEAN)
		target_link_libraries(VeroScriptWebViewBackendTests PRIVATE ole32 user32)
	endif()
	vs_apply_cxx_defaults(VeroScriptWebViewBackendTests)
	add_test(NAME VeroScriptWebViewBackendTests COMMAND VeroScriptWebViewBackendTests)
	set_tests_properties(VeroScriptWebViewBackendTests PROPERTIES TIMEOUT 60)
endif()
