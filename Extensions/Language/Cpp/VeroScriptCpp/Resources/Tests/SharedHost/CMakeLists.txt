# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
project(VeroScriptCppSharedHostConsumer LANGUAGES CXX)

find_package(VeroScriptCppHost CONFIG REQUIRED)
find_package(VeroScriptExecutionContract CONFIG REQUIRED)
add_library(shared-host-provider SHARED Provider.cpp)
target_link_libraries(shared-host-provider PRIVATE VeroScript::VeroScriptExecutionContract)
set_target_properties(shared-host-provider PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)

add_executable(shared-host-consumer Main.cpp)
target_link_libraries(shared-host-consumer PRIVATE VeroScript::VeroScriptCppHost)
if(WIN32)
	add_custom_target(shared-host-runtime ALL
		COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:shared-host-consumer>"
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:VeroScript::VeroScriptCppHost>"
			"$<TARGET_FILE_DIR:shared-host-consumer>")
endif()

enable_testing()
add_test(NAME cpp-shared-host COMMAND shared-host-consumer "$<TARGET_FILE:shared-host-provider>")
