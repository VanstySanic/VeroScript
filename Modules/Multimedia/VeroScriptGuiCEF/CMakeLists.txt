# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(GuiCEF _vs_gui_cef_version)
vs_read_product_version(Gui _vs_gui_cef_gui_version)
vs_read_product_version(CEF _vs_gui_cef_cef_version)
vs_read_product_version(Graphics _vs_gui_cef_graphics_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptGuiCEF VERSION "${_vs_gui_cef_version}" LANGUAGES C CXX)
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
	message(FATAL_ERROR "VeroScriptGuiCEF requires VeroScript::Gui (enable VEROSCRIPT_BUILD_GUI=ON)")
endif()
if(NOT TARGET VeroScript::CEF)
	add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptCEF" "${CMAKE_CURRENT_BINARY_DIR}/CEF")
endif()

add_library(VeroScriptGuiCEF STATIC Private/VeroScriptGuiCef.cpp)
add_library(VeroScript::GuiCEF ALIAS VeroScriptGuiCEF)
target_link_libraries(VeroScriptGuiCEF PUBLIC ${_vs_gui_target} VeroScript::CEF VeroScript::Graphics PRIVATE Threads::Threads)
target_include_directories(VeroScriptGuiCEF PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptGuiCEF>")
target_compile_features(VeroScriptGuiCEF PUBLIC cxx_std_17)
set_target_properties(VeroScriptGuiCEF PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME GuiCEF)
vs_apply_cxx_defaults(VeroScriptGuiCEF)

# Dynamic GUI extension module (vs-gui-cef) loaded via FGuiExtensionRegistry (GUI-28).
add_library(VeroScriptGuiCEFModule SHARED Private/VeroScriptGuiCefModule.cpp)
target_link_libraries(VeroScriptGuiCEFModule PRIVATE VeroScriptGuiCEF)
set_target_properties(VeroScriptGuiCEFModule PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME GuiCEFModule)
vs_apply_cxx_defaults(VeroScriptGuiCEFModule)

install(TARGETS VeroScriptGuiCEF VeroScriptGuiCEFModule EXPORT VeroScriptGuiCEFTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiCEF
	LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiCEF
	RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptGuiCEF)
vs_install_windows_runtime(bin VeroScriptGuiCEF)
install(EXPORT VeroScriptGuiCEFTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiCEF" COMPONENT VeroScriptGuiCEF)
install(DIRECTORY Public/ DESTINATION include/VeroScriptGuiCEF COMPONENT VeroScriptGuiCEF
	FILES_MATCHING PATTERN "*.h")
install(DIRECTORY Resources/Scripts/ DESTINATION share/VeroScriptGuiCEF/Resources/Scripts COMPONENT VeroScriptGuiCEF)
install(DIRECTORY Resources/Metadata/ DESTINATION share/VeroScriptGuiCEF/Resources/Metadata COMPONENT VeroScriptGuiCEF)

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptGuiCEFConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiCEFConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiCEF")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiCEFConfigVersion.cmake"
	VERSION "${_vs_gui_cef_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiCEFConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiCEFConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiCEF" COMPONENT VeroScriptGuiCEF)
install(FILES README.md DESTINATION share/VeroScriptGuiCEF COMPONENT VeroScriptGuiCEF)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptGuiCEF)

if(BUILD_TESTING)
	set(_vs_gui_cef_has_sdk OFF)
	if(VEROSCRIPT_CEF_ROOT AND EXISTS "${VEROSCRIPT_CEF_ROOT}/include/cef_version.h" AND EXISTS "${VEROSCRIPT_CEF_ROOT}/libcef_dll")
		if(WIN32 AND EXISTS "${VEROSCRIPT_CEF_ROOT}/Release/libcef.lib")
			set(_vs_gui_cef_has_sdk ON)
		elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND
		       EXISTS "${VEROSCRIPT_CEF_ROOT}/Release/Chromium Embedded Framework.framework")
			set(_vs_gui_cef_has_sdk ON)
		elseif(UNIX AND NOT APPLE AND EXISTS "${VEROSCRIPT_CEF_ROOT}/Release/libcef.so")
			set(_vs_gui_cef_has_sdk ON)
		endif()
	endif()

	add_executable(VeroScriptGuiCefTests Resources/Tests/GuiCefTests.cpp)
	target_link_libraries(VeroScriptGuiCefTests PRIVATE VeroScript::GuiCEF Threads::Threads)
	add_dependencies(VeroScriptGuiCefTests VeroScriptGuiCEFModule)
	target_compile_definitions(VeroScriptGuiCefTests PRIVATE
		VEROSCRIPT_GUI_CEF_MODULE_PATH="$<TARGET_FILE:VeroScriptGuiCEFModule>"
		VEROSCRIPT_CEF_HAS_SDK=$<BOOL:${_vs_gui_cef_has_sdk}>)
	if(TARGET VeroScriptCefHelper)
		add_dependencies(VeroScriptGuiCefTests VeroScriptCefHelper)
		target_compile_definitions(VeroScriptGuiCefTests PRIVATE
			VEROSCRIPT_CEF_HELPER_PATH="$<TARGET_FILE:VeroScriptCefHelper>")
	endif()
	vs_apply_cxx_defaults(VeroScriptGuiCefTests)
	add_test(NAME VeroScriptGuiCefTests COMMAND VeroScriptGuiCefTests)
	set_tests_properties(VeroScriptGuiCefTests PROPERTIES TIMEOUT 90)
endif()
