# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(WebView _vs_webview_sdk_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptWebView VERSION "${_vs_webview_sdk_version}" LANGUAGES C CXX)
	get_filename_component(VEROSCRIPT_MODULE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptHelpers.cmake")
	include(CTest)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(VeroScriptWebView STATIC Private/VeroScriptWebView.cpp)
add_library(VeroScript::WebView ALIAS VeroScriptWebView)
target_include_directories(VeroScriptWebView PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptWebView>")
target_compile_features(VeroScriptWebView PUBLIC cxx_std_17)
set_target_properties(VeroScriptWebView PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME WebView)
vs_apply_cxx_defaults(VeroScriptWebView)

install(TARGETS VeroScriptWebView EXPORT VeroScriptWebViewTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptWebView)
install(EXPORT VeroScriptWebViewTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptWebView" COMPONENT VeroScriptWebView)
install(DIRECTORY Public/ DESTINATION include/VeroScriptWebView COMPONENT VeroScriptWebView
	FILES_MATCHING PATTERN "*.h")

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptWebViewConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptWebView")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewConfigVersion.cmake"
	VERSION "${_vs_webview_sdk_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptWebViewConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptWebView" COMPONENT VeroScriptWebView)
install(FILES README.md DESTINATION share/VeroScriptWebView COMPONENT VeroScriptWebView)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptWebView)

if(BUILD_TESTING)
	add_executable(VeroScriptWebViewContractTests Resources/Tests/WebViewContractTests.cpp)
	target_link_libraries(VeroScriptWebViewContractTests PRIVATE VeroScript::WebView)
	vs_apply_cxx_defaults(VeroScriptWebViewContractTests)
	add_test(NAME VeroScriptWebViewContractTests COMMAND VeroScriptWebViewContractTests)
	set_tests_properties(VeroScriptWebViewContractTests PROPERTIES TIMEOUT 30)
endif()
