# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

if(NOT DEFINED JAVA_BUILD_ROOT OR NOT DEFINED JAVA_CLASSES)
	message(FATAL_ERROR "Java class preparation requires explicit build-owned paths")
endif()
file(REAL_PATH "${JAVA_BUILD_ROOT}" _root)
if(EXISTS "${JAVA_CLASSES}")
	file(REAL_PATH "${JAVA_CLASSES}" _classes)
else()
	get_filename_component(_classes "${JAVA_CLASSES}" ABSOLUTE)
endif()
cmake_path(IS_PREFIX _root "${_classes}" NORMALIZE _inside)
if(NOT _inside OR _classes STREQUAL _root)
	message(FATAL_ERROR "Java class output escapes its build directory")
endif()
if(EXISTS "${JAVA_CLASSES}")
	file(REMOVE_RECURSE "${JAVA_CLASSES}")
endif()
file(MAKE_DIRECTORY "${JAVA_CLASSES}")

