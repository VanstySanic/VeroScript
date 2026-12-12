# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_product_version(Media _vs_media_sdk_version)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptMedia VERSION "${_vs_media_sdk_version}" LANGUAGES C CXX)
	get_filename_component(VEROSCRIPT_MODULE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptHelpers.cmake")
	include(CTest)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(VeroScriptMedia STATIC Private/VeroScriptMedia.cpp)
add_library(VeroScript::Media ALIAS VeroScriptMedia)
target_include_directories(VeroScriptMedia PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>"
	"$<INSTALL_INTERFACE:include/VeroScriptMedia>")
target_compile_features(VeroScriptMedia PUBLIC cxx_std_17)
set_target_properties(VeroScriptMedia PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME Media)
vs_apply_cxx_defaults(VeroScriptMedia)

install(TARGETS VeroScriptMedia EXPORT VeroScriptMediaTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptMedia)
install(EXPORT VeroScriptMediaTargets NAMESPACE VeroScript::
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptMedia" COMPONENT VeroScriptMedia)
install(DIRECTORY Public/ DESTINATION include/VeroScriptMedia COMPONENT VeroScriptMedia
	FILES_MATCHING PATTERN "*.h")

configure_package_config_file(
	Resources/Tools/CMake/VeroScriptMediaConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaConfig.cmake"
	INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptMedia")
write_basic_package_version_file(
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaConfigVersion.cmake"
	VERSION "${_vs_media_sdk_version}" COMPATIBILITY ExactVersion)

install(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaConfig.cmake"
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptMediaConfigVersion.cmake"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptMedia" COMPONENT VeroScriptMedia)
install(FILES README.md DESTINATION share/VeroScriptMedia COMPONENT VeroScriptMedia)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION . COMPONENT VeroScriptMedia)

if(BUILD_TESTING)
	add_executable(VeroScriptMediaContractTests Resources/Tests/MediaContractTests.cpp)
	target_link_libraries(VeroScriptMediaContractTests PRIVATE VeroScript::Media)
	vs_apply_cxx_defaults(VeroScriptMediaContractTests)
	add_test(NAME VeroScriptMediaContractTests COMMAND VeroScriptMediaContractTests)
	set_tests_properties(VeroScriptMediaContractTests PROPERTIES TIMEOUT 30)
endif()
