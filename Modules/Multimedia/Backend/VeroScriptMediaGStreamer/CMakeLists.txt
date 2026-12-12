# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(MediaGStreamer _vs_media_gst_version)
vs_read_product_version(Media _vs_media_gst_media_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptMediaGStreamer VERSION "${_vs_media_gst_version}" LANGUAGES C CXX)
	get_filename_component(VEROSCRIPT_MODULE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptHelpers.cmake")
	include(CTest)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Threads REQUIRED)

if(NOT TARGET VeroScript::Media)
	add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptMedia" "${CMAKE_CURRENT_BINARY_DIR}/Media")
endif()

set(VEROSCRIPT_GSTREAMER_ROOT "" CACHE PATH "Path to isolated GStreamer SDK root (e.g. <path-to-gstreamer-sdk>)")

set(_vs_gst_found FALSE)
set(_vs_gst_root_resolved "")
set(_vs_gst_include_dirs "")
set(_vs_gst_libs "")
set(_vs_gst_bin_dir "")

if(WIN32)
	set(_vs_gst_win_arch "x86_64")
	set(_vs_gst_win_env "GSTREAMER_1_0_ROOT_MSVC_X86_64")
	set(_vs_gst_win_pfiles "PFiles64")
	if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(ARM64|arm64)$" OR
	   CMAKE_GENERATOR_PLATFORM MATCHES "^(ARM64|arm64)$" OR
	   CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
		set(_vs_gst_win_arch "arm64")
		set(_vs_gst_win_env "GSTREAMER_1_0_ROOT_MSVC_ARM64")
		set(_vs_gst_win_pfiles "PFiles64")
	elseif(CMAKE_SIZEOF_VOID_P EQUAL 4 OR
	       CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(X86|x86|Win32|i[3-6]86)$" OR
	       CMAKE_GENERATOR_PLATFORM MATCHES "^(Win32|x86)$")
		set(_vs_gst_win_arch "x86")
		set(_vs_gst_win_env "GSTREAMER_1_0_ROOT_MSVC_X86")
		set(_vs_gst_win_pfiles "PFiles")
	endif()

	set(_vs_gst_candidates "")
	if(VEROSCRIPT_GSTREAMER_ROOT)
		list(APPEND _vs_gst_candidates
			"${VEROSCRIPT_GSTREAMER_ROOT}/1.0/msvc_${_vs_gst_win_arch}"
			"${VEROSCRIPT_GSTREAMER_ROOT}/${_vs_gst_win_pfiles}/gstreamer/1.0/msvc_${_vs_gst_win_arch}"
			"${VEROSCRIPT_GSTREAMER_ROOT}/msvc_${_vs_gst_win_arch}")
		if(NOT VEROSCRIPT_GSTREAMER_ROOT MATCHES "msvc_(x86_64|x86|arm64)" OR
		   CMAKE_MATCH_1 STREQUAL "${_vs_gst_win_arch}")
			list(APPEND _vs_gst_candidates "${VEROSCRIPT_GSTREAMER_ROOT}")
		endif()
	endif()
	if(DEFINED ENV{${_vs_gst_win_env}} AND NOT "$ENV{${_vs_gst_win_env}}" STREQUAL "")
		list(APPEND _vs_gst_candidates "$ENV{${_vs_gst_win_env}}")
	endif()

	foreach(_cand IN LISTS _vs_gst_candidates)
		if(EXISTS "${_cand}/include/gstreamer-1.0/gst/gst.h" AND EXISTS "${_cand}/lib/gstreamer-1.0.lib")
			set(_vs_gst_root_resolved "${_cand}")
			set(_vs_gst_include_dirs
				"${_cand}/include/gstreamer-1.0"
				"${_cand}/include/glib-2.0"
				"${_cand}/lib/glib-2.0/include")
			set(_vs_gst_libs
				"${_cand}/lib/gstreamer-1.0.lib"
				"${_cand}/lib/gstapp-1.0.lib"
				"${_cand}/lib/gstvideo-1.0.lib"
				"${_cand}/lib/gstaudio-1.0.lib"
				"${_cand}/lib/gstpbutils-1.0.lib"
				"${_cand}/lib/gobject-2.0.lib"
				"${_cand}/lib/glib-2.0.lib")
			set(_vs_gst_bin_dir "${_cand}/bin")
			set(_vs_gst_found TRUE)
			break()
		endif()
	endforeach()
else()
	find_package(PkgConfig QUIET)
	if(PkgConfig_FOUND)
		pkg_check_modules(_vs_gst_pkg QUIET gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0 gstreamer-audio-1.0 gstreamer-pbutils-1.0)
		if(_vs_gst_pkg_FOUND)
			set(_vs_gst_root_resolved "pkg-config")
			set(_vs_gst_include_dirs ${_vs_gst_pkg_INCLUDE_DIRS})
			set(_vs_gst_libs ${_vs_gst_pkg_LINK_LIBRARIES})
			set(_vs_gst_found TRUE)
		endif()
	endif()
	if(NOT _vs_gst_found AND APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
		set(_vs_gst_fw_root "/Library/Frameworks/GStreamer.framework/Versions/1.0")
		if(EXISTS "${_vs_gst_fw_root}/include/gstreamer-1.0/gst/gst.h" AND EXISTS "${_vs_gst_fw_root}/lib")
			set(_vs_gst_root_resolved "${_vs_gst_fw_root}")
			set(_vs_gst_include_dirs
				"${_vs_gst_fw_root}/include/gstreamer-1.0"
				"${_vs_gst_fw_root}/include/glib-2.0"
				"${_vs_gst_fw_root}/lib/glib-2.0/include")
			set(_vs_gst_libs "-F/Library/Frameworks" "-framework GStreamer")
			set(_vs_gst_found TRUE)
		else()
			set(_vs_gst_mac_prefixes "/opt/homebrew" "/usr/local")
			if(VEROSCRIPT_GSTREAMER_ROOT)
				list(PREPEND _vs_gst_mac_prefixes "${VEROSCRIPT_GSTREAMER_ROOT}")
			endif()
			foreach(_prefix IN LISTS _vs_gst_mac_prefixes)
				if(EXISTS "${_prefix}/include/gstreamer-1.0/gst/gst.h" AND EXISTS "${_prefix}/lib/libgstreamer-1.0.dylib")
					set(_vs_gst_root_resolved "${_prefix}")
					set(_vs_gst_include_dirs
						"${_prefix}/include/gstreamer-1.0"
						"${_prefix}/include/glib-2.0"
						"${_prefix}/lib/glib-2.0/include")
					set(_vs_gst_libs
						"${_prefix}/lib/libgstreamer-1.0.dylib"
						"${_prefix}/lib/libgstapp-1.0.dylib"
						"${_prefix}/lib/libgstvideo-1.0.dylib"
						"${_prefix}/lib/libgstaudio-1.0.dylib"
						"${_prefix}/lib/libgstpbutils-1.0.dylib"
						"${_prefix}/lib/libgobject-2.0.dylib"
						"${_prefix}/lib/libglib-2.0.dylib")
					set(_vs_gst_found TRUE)
					break()
				endif()
			endforeach()
		endif()
	endif()
endif()

add_library(VeroScriptMediaGStreamer STATIC Private/VeroScriptMediaGStreamer.cpp)
add_library(VeroScript::MediaGStreamer ALIAS VeroScriptMediaGStreamer)
target_link_libraries(VeroScriptMediaGStreamer PUBLIC VeroScript::Media PRIVATE Threads::Threads)
target_include_directories(VeroScriptMediaGStreamer PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptMediaGStreamer>")
target_compile_definitions(VeroScriptMediaGStreamer PUBLIC
	VEROSCRIPT_MEDIA_GSTREAMER_MODULE_VERSION="${_vs_media_gst_version}")
target_compile_features(VeroScriptMediaGStreamer PUBLIC cxx_std_17)
set_target_properties(VeroScriptMediaGStreamer PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME MediaGStreamer)
vs_apply_cxx_defaults(VeroScriptMediaGStreamer)

if(_vs_gst_found)
	message(STATUS "VeroScriptMediaGStreamer: GStreamer SDK found (${_vs_gst_root_resolved})")
	target_compile_definitions(VeroScriptMediaGStreamer PRIVATE VEROSCRIPT_GSTREAMER_HAS_SDK=1)
	target_include_directories(VeroScriptMediaGStreamer PRIVATE "$<BUILD_INTERFACE:${_vs_gst_include_dirs}>")
	target_link_libraries(VeroScriptMediaGStreamer PRIVATE "$<BUILD_INTERFACE:${_vs_gst_libs}>")
	set(_vs_media_gst_has_sdk TRUE)
else()
	message(STATUS "VeroScriptMediaGStreamer: GStreamer SDK not found; building runtime-diagnostic fallback")
	target_compile_definitions(VeroScriptMediaGStreamer PRIVATE VEROSCRIPT_GSTREAMER_HAS_SDK=0)
	set(_vs_media_gst_has_sdk FALSE)
endif()

install(TARGETS VeroScriptMediaGStreamer EXPORT VeroScriptMediaGStreamerTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptMediaGStreamer)
install(EXPORT VeroScriptMediaGStreamerTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptMediaGStreamer" COMPONENT VeroScriptMediaGStreamer)
install(DIRECTORY Public/ DESTINATION include/VeroScriptMediaGStreamer COMPONENT VeroScriptMediaGStreamer
	FILES_MATCHING PATTERN "*.h")

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptMediaGStreamerConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaGStreamerConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptMediaGStreamer")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaGStreamerConfigVersion.cmake"
	VERSION "${_vs_media_gst_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaGStreamerConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaGStreamerConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptMediaGStreamer" COMPONENT VeroScriptMediaGStreamer)
install(FILES README.md DESTINATION share/VeroScriptMediaGStreamer COMPONENT VeroScriptMediaGStreamer)
install(FILES Resources/Licenses/NOTICE.txt DESTINATION licenses/GStreamer COMPONENT VeroScriptMediaGStreamer)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptMediaGStreamer)

if(BUILD_TESTING)
	add_executable(VeroScriptMediaGStreamerTests Resources/Tests/MediaGStreamerTests.cpp)
	target_link_libraries(VeroScriptMediaGStreamerTests PRIVATE VeroScript::MediaGStreamer Threads::Threads)
	if(_vs_gst_found)
		target_compile_definitions(VeroScriptMediaGStreamerTests PRIVATE VEROSCRIPT_GSTREAMER_HAS_SDK=1)
		target_include_directories(VeroScriptMediaGStreamerTests PRIVATE ${_vs_gst_include_dirs})
		target_link_libraries(VeroScriptMediaGStreamerTests PRIVATE ${_vs_gst_libs})
		if(WIN32)
			target_link_libraries(VeroScriptMediaGStreamerTests PRIVATE ole32)
		endif()
	else()
		target_compile_definitions(VeroScriptMediaGStreamerTests PRIVATE VEROSCRIPT_GSTREAMER_HAS_SDK=0)
	endif()
	vs_apply_cxx_defaults(VeroScriptMediaGStreamerTests)
	add_test(NAME VeroScriptMediaGStreamerTests COMMAND VeroScriptMediaGStreamerTests)
	if(_vs_gst_found AND WIN32 AND _vs_gst_bin_dir)
		set_tests_properties(VeroScriptMediaGStreamerTests PROPERTIES
			ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_vs_gst_bin_dir}"
			ENVIRONMENT "GST_PLUGIN_PATH=${_vs_gst_root_resolved}/lib/gstreamer-1.0"
			TIMEOUT 60)
	else()
		set_tests_properties(VeroScriptMediaGStreamerTests PROPERTIES TIMEOUT 30)
	endif()
endif()
