# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(GuiWebView _vs_gui_webview_version)
vs_read_product_version(Gui _vs_gui_webview_gui_version)
vs_read_product_version(WebView _vs_gui_webview_webview_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptGuiWebView VERSION "${_vs_gui_webview_version}" LANGUAGES C CXX)
	get_filename_component(VEROSCRIPT_MODULE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptHelpers.cmake")
	include(CTest)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Threads REQUIRED)

if(TARGET VeroScript::Gui)
	set(_vs_gui_target VeroScript::Gui)
elseif(VEROSCRIPT_BUILD_GUI)
	set(_vs_gui_target VeroScriptGui)
else()
	message(FATAL_ERROR "VeroScriptGuiWebView requires VeroScript::Gui (enable VEROSCRIPT_BUILD_GUI=ON)")
endif()
if(NOT TARGET VeroScript::WebView)
	add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptWebView" "${CMAKE_CURRENT_BINARY_DIR}/WebView")
endif()

# Independent of WebView2/WKWebView/WebKitGTK backend at link time.
add_library(VeroScriptGuiWebView STATIC Private/VeroScriptGuiWebView.cpp)
add_library(VeroScript::GuiWebView ALIAS VeroScriptGuiWebView)
target_link_libraries(VeroScriptGuiWebView PUBLIC ${_vs_gui_target} VeroScript::WebView PRIVATE Threads::Threads)
target_include_directories(VeroScriptGuiWebView PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptGuiWebView>")
target_compile_features(VeroScriptGuiWebView PUBLIC cxx_std_17)
set_target_properties(VeroScriptGuiWebView PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME GuiWebView)
vs_apply_cxx_defaults(VeroScriptGuiWebView)

# Dynamic GUI extension module (vs-gui-webview) loaded via FGuiExtensionRegistry (GUI-28).
add_library(VeroScriptGuiWebViewModule SHARED Private/VeroScriptGuiWebViewModule.cpp)
target_link_libraries(VeroScriptGuiWebViewModule PRIVATE VeroScriptGuiWebView)
set_target_properties(VeroScriptGuiWebViewModule PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME GuiWebViewModule)
vs_apply_cxx_defaults(VeroScriptGuiWebViewModule)

install(TARGETS VeroScriptGuiWebView VeroScriptGuiWebViewModule EXPORT VeroScriptGuiWebViewTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiWebView
	LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiWebView
	RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptGuiWebView)
vs_install_windows_runtime(bin VeroScriptGuiWebView)
install(EXPORT VeroScriptGuiWebViewTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiWebView" COMPONENT VeroScriptGuiWebView)
install(DIRECTORY Public/ DESTINATION include/VeroScriptGuiWebView COMPONENT VeroScriptGuiWebView
	FILES_MATCHING PATTERN "*.h")
install(DIRECTORY Resources/Scripts/ DESTINATION share/VeroScriptGuiWebView/Resources/Scripts COMPONENT VeroScriptGuiWebView)
install(DIRECTORY Resources/Metadata/ DESTINATION share/VeroScriptGuiWebView/Resources/Metadata COMPONENT VeroScriptGuiWebView)

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptGuiWebViewConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiWebViewConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiWebView")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiWebViewConfigVersion.cmake"
	VERSION "${_vs_gui_webview_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiWebViewConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiWebViewConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiWebView" COMPONENT VeroScriptGuiWebView)
install(FILES README.md DESTINATION share/VeroScriptGuiWebView COMPONENT VeroScriptGuiWebView)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptGuiWebView)

if(BUILD_TESTING)
	add_executable(VeroScriptGuiWebViewTests Resources/Tests/GuiWebViewTests.cpp)
	target_link_libraries(VeroScriptGuiWebViewTests PRIVATE VeroScript::GuiWebView Threads::Threads)
	add_dependencies(VeroScriptGuiWebViewTests VeroScriptGuiWebViewModule)
	target_compile_definitions(VeroScriptGuiWebViewTests PRIVATE
		VEROSCRIPT_GUI_WEBVIEW_MODULE_PATH="$<TARGET_FILE:VeroScriptGuiWebViewModule>")
	if(TARGET VeroScript::WebViewBackend)
		target_link_libraries(VeroScriptGuiWebViewTests PRIVATE VeroScript::WebViewBackend)
		target_compile_definitions(VeroScriptGuiWebViewTests PRIVATE VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND=1)
		if(WIN32)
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
			set(_vs_gui_wv2_has_sdk OFF)
			if(VEROSCRIPT_WEBVIEW2_ROOT AND
			   EXISTS "${VEROSCRIPT_WEBVIEW2_ROOT}/build/native/include/WebView2.h" AND
			   EXISTS "${VEROSCRIPT_WEBVIEW2_ROOT}/build/native/${_vs_wv2_arch}/WebView2LoaderStatic.lib")
				set(_vs_gui_wv2_has_sdk ON)
			endif()
			target_compile_definitions(VeroScriptGuiWebViewTests PRIVATE
				VEROSCRIPT_WEBVIEW2_HAS_SDK=$<BOOL:${_vs_gui_wv2_has_sdk}> NOMINMAX WIN32_LEAN_AND_MEAN)
			target_link_libraries(VeroScriptGuiWebViewTests PRIVATE ole32 user32)
		endif()
	else()
		target_compile_definitions(VeroScriptGuiWebViewTests PRIVATE VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND=0)
	endif()
	vs_apply_cxx_defaults(VeroScriptGuiWebViewTests)
	add_test(NAME VeroScriptGuiWebViewTests COMMAND VeroScriptGuiWebViewTests)
	set_tests_properties(VeroScriptGuiWebViewTests PROPERTIES TIMEOUT 90)
endif()
