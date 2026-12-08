# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

if(NOT DEFINED OUTPUT_FILE OR OUTPUT_FILE STREQUAL "")
	message(FATAL_ERROR "OUTPUT_FILE is required")
endif()
if(NOT DEFINED PACKAGE_SEMANTIC_VERSION)
	message(FATAL_ERROR "PACKAGE_SEMANTIC_VERSION must be major.minor.patch")
endif()
if(NOT "${PACKAGE_SEMANTIC_VERSION}" MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
	message(FATAL_ERROR "PACKAGE_SEMANTIC_VERSION must be major.minor.patch")
endif()
if(NOT DEFINED PACKAGE_POINTER_SIZE OR NOT PACKAGE_POINTER_SIZE MATCHES "^(4|8)$")
	message(FATAL_ERROR "PACKAGE_POINTER_SIZE must be 4 or 8")
endif()

file(TO_CMAKE_PATH "${OUTPUT_FILE}" OUTPUT_FILE)

# Match write_basic_package_version_file() from the normal CMake install path.
# The pointer size is supplied because script mode has no configured language.
set(CMAKE_SIZEOF_VOID_P "${PACKAGE_POINTER_SIZE}")
set(_compatibility SameMajorVersion)
if(PACKAGE_EXACT_VERSION)
	set(_compatibility ExactVersion)
endif()
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
	"${OUTPUT_FILE}"
	VERSION "${PACKAGE_SEMANTIC_VERSION}"
	COMPATIBILITY "${_compatibility}")

if(DEFINED PACKAGE_NATIVE_VERSION)
	if(NOT PACKAGE_NATIVE_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
		message(FATAL_ERROR "PACKAGE_NATIVE_VERSION must be major.minor.patch")
	endif()
	file(READ "${CMAKE_CURRENT_LIST_DIR}/VeroScriptNativeVersionFilter.cmake.in" _native_filter)
	string(CONFIGURE "${_native_filter}" _native_filter @ONLY)
	# The generated CMake file can return early when the pointer size is unknown.
	file(READ "${OUTPUT_FILE}" _sdk_version_check)
	file(WRITE "${OUTPUT_FILE}" "${_native_filter}\n${_sdk_version_check}")
endif()
