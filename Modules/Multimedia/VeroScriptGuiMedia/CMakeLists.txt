# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(GuiMedia _vs_gui_media_version)
vs_read_product_version(Gui _vs_gui_media_gui_version)
vs_read_product_version(Media _vs_gui_media_media_version)
vs_read_product_version(Graphics _vs_gui_media_graphics_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptGuiMedia VERSION "${_vs_gui_media_version}" LANGUAGES C CXX)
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
	message(FATAL_ERROR "VeroScriptGuiMedia requires VeroScript::Gui (enable VEROSCRIPT_BUILD_GUI=ON)")
endif()
if(NOT TARGET VeroScript::Media)
	add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptMedia" "${CMAKE_CURRENT_BINARY_DIR}/Media")
endif()

# Independent of any specific media provider (e.g. GStreamer) at link time.
add_library(VeroScriptGuiMedia STATIC Private/VeroScriptGuiMedia.cpp)
add_library(VeroScript::GuiMedia ALIAS VeroScriptGuiMedia)
target_link_libraries(VeroScriptGuiMedia PUBLIC ${_vs_gui_target} VeroScript::Media VeroScript::Graphics PRIVATE Threads::Threads)
target_include_directories(VeroScriptGuiMedia PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptGuiMedia>")
target_compile_features(VeroScriptGuiMedia PUBLIC cxx_std_17)
set_target_properties(VeroScriptGuiMedia PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME GuiMedia)
vs_apply_cxx_defaults(VeroScriptGuiMedia)

# Dynamic GUI extension module (vs-gui-media) loaded via FGuiExtensionRegistry (GUI-28).
add_library(VeroScriptGuiMediaModule SHARED Private/VeroScriptGuiMediaModule.cpp)
target_link_libraries(VeroScriptGuiMediaModule PRIVATE VeroScriptGuiMedia)
set_target_properties(VeroScriptGuiMediaModule PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME GuiMediaModule)
vs_apply_cxx_defaults(VeroScriptGuiMediaModule)

install(TARGETS VeroScriptGuiMedia VeroScriptGuiMediaModule EXPORT VeroScriptGuiMediaTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiMedia
	LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiMedia
	RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT VeroScriptGuiMedia)
vs_install_windows_runtime(bin VeroScriptGuiMedia)
install(EXPORT VeroScriptGuiMediaTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiMedia" COMPONENT VeroScriptGuiMedia)
install(DIRECTORY Public/ DESTINATION include/VeroScriptGuiMedia COMPONENT VeroScriptGuiMedia
	FILES_MATCHING PATTERN "*.h")
install(DIRECTORY Resources/Scripts/ DESTINATION share/VeroScriptGuiMedia/Resources/Scripts COMPONENT VeroScriptGuiMedia)
install(DIRECTORY Resources/Metadata/ DESTINATION share/VeroScriptGuiMedia/Resources/Metadata COMPONENT VeroScriptGuiMedia)

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptGuiMediaConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiMediaConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiMedia")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiMediaConfigVersion.cmake"
	VERSION "${_vs_gui_media_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiMediaConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptGuiMediaConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptGuiMedia" COMPONENT VeroScriptGuiMedia)
install(FILES README.md DESTINATION share/VeroScriptGuiMedia COMPONENT VeroScriptGuiMedia)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptGuiMedia)

if(BUILD_TESTING)
	add_executable(VeroScriptGuiMediaTests Resources/Tests/GuiMediaTests.cpp)
	target_link_libraries(VeroScriptGuiMediaTests PRIVATE VeroScript::GuiMedia Threads::Threads)
	add_dependencies(VeroScriptGuiMediaTests VeroScriptGuiMediaModule)
	target_compile_definitions(VeroScriptGuiMediaTests PRIVATE
		VEROSCRIPT_GUI_MEDIA_MODULE_PATH="$<TARGET_FILE:VeroScriptGuiMediaModule>")
	if(TARGET VeroScript::MediaGStreamer)
		target_link_libraries(VeroScriptGuiMediaTests PRIVATE VeroScript::MediaGStreamer)
		target_compile_definitions(VeroScriptGuiMediaTests PRIVATE VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER=1)
		if(DEFINED _vs_gst_found AND _vs_gst_found)
			target_compile_definitions(VeroScriptGuiMediaTests PRIVATE VEROSCRIPT_GSTREAMER_HAS_SDK=1)
			target_include_directories(VeroScriptGuiMediaTests PRIVATE ${_vs_gst_include_dirs})
			target_link_libraries(VeroScriptGuiMediaTests PRIVATE ${_vs_gst_libs})
			if(WIN32 AND DEFINED _vs_gst_bin_dir AND _vs_gst_bin_dir)
				set(_vs_gui_media_gst_root "${_vs_gst_root_resolved}")
				set(_vs_gui_media_gst_bin "${_vs_gst_bin_dir}")
			endif()
		elseif(WIN32)
			set(_vs_gui_gst_arch "x86_64")
			set(_vs_gui_gst_env "GSTREAMER_1_0_ROOT_MSVC_X86_64")
			set(_vs_gui_gst_pfiles "PFiles64")
			if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(ARM64|arm64)$" OR
			   CMAKE_GENERATOR_PLATFORM MATCHES "^(ARM64|arm64)$" OR
			   CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
				set(_vs_gui_gst_arch "arm64")
				set(_vs_gui_gst_env "GSTREAMER_1_0_ROOT_MSVC_ARM64")
				set(_vs_gui_gst_pfiles "PFiles64")
			elseif(CMAKE_SIZEOF_VOID_P EQUAL 4 OR
			       CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(X86|x86|Win32|i[3-6]86)$" OR
			       CMAKE_GENERATOR_PLATFORM MATCHES "^(Win32|x86)$")
				set(_vs_gui_gst_arch "x86")
				set(_vs_gui_gst_env "GSTREAMER_1_0_ROOT_MSVC_X86")
				set(_vs_gui_gst_pfiles "PFiles")
			endif()
			set(_vs_gui_gst_candidates "")
			if(VEROSCRIPT_GSTREAMER_ROOT)
				list(APPEND _vs_gui_gst_candidates
					"${VEROSCRIPT_GSTREAMER_ROOT}/1.0/msvc_${_vs_gui_gst_arch}"
					"${VEROSCRIPT_GSTREAMER_ROOT}/${_vs_gui_gst_pfiles}/gstreamer/1.0/msvc_${_vs_gui_gst_arch}"
					"${VEROSCRIPT_GSTREAMER_ROOT}/msvc_${_vs_gui_gst_arch}")
				if(NOT VEROSCRIPT_GSTREAMER_ROOT MATCHES "msvc_(x86_64|x86|arm64)" OR
				   CMAKE_MATCH_1 STREQUAL "${_vs_gui_gst_arch}")
					list(APPEND _vs_gui_gst_candidates "${VEROSCRIPT_GSTREAMER_ROOT}")
				endif()
			endif()
			if(DEFINED ENV{${_vs_gui_gst_env}} AND NOT "$ENV{${_vs_gui_gst_env}}" STREQUAL "")
				list(APPEND _vs_gui_gst_candidates "$ENV{${_vs_gui_gst_env}}")
			endif()
			foreach(_cand IN LISTS _vs_gui_gst_candidates)
				if(EXISTS "${_cand}/include/gstreamer-1.0/gst/gst.h" AND EXISTS "${_cand}/lib/gstreamer-1.0.lib")
					set(_vs_gui_media_gst_root "${_cand}")
					set(_vs_gui_media_gst_bin "${_cand}/bin")
					target_compile_definitions(VeroScriptGuiMediaTests PRIVATE VEROSCRIPT_GSTREAMER_HAS_SDK=1)
					target_include_directories(VeroScriptGuiMediaTests PRIVATE
						"${_cand}/include/gstreamer-1.0"
						"${_cand}/include/glib-2.0"
						"${_cand}/lib/glib-2.0/include")
					target_link_libraries(VeroScriptGuiMediaTests PRIVATE
						"${_cand}/lib/gstreamer-1.0.lib"
						"${_cand}/lib/gobject-2.0.lib"
						"${_cand}/lib/glib-2.0.lib")
					break()
				endif()
			endforeach()
		endif()
	else()
		target_compile_definitions(VeroScriptGuiMediaTests PRIVATE VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER=0)
	endif()
	vs_apply_cxx_defaults(VeroScriptGuiMediaTests)
	add_test(NAME VeroScriptGuiMediaTests COMMAND VeroScriptGuiMediaTests)
	if(WIN32 AND DEFINED _vs_gui_media_gst_bin AND _vs_gui_media_gst_bin)
		set_tests_properties(VeroScriptGuiMediaTests PROPERTIES
			ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_vs_gui_media_gst_bin}"
			ENVIRONMENT "GST_PLUGIN_PATH=${_vs_gui_media_gst_root}/lib/gstreamer-1.0"
			TIMEOUT 60)
	else()
		set_tests_properties(VeroScriptGuiMediaTests PROPERTIES TIMEOUT 60)
	endif()
endif()
