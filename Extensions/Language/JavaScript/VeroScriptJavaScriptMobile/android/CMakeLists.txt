# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
project(VeroScriptReactNative LANGUAGES CXX)

find_package(VeroScriptInterop CONFIG REQUIRED)

option(VEROSCRIPT_RN_BUILD_SHARED "Build the Android shared TurboModule bridge library" ON)

if(VEROSCRIPT_RN_BUILD_SHARED)
	add_library(veroscript_react_native SHARED
		../cpp/VeroScriptMobileBridge.cpp
		../cpp/VeroScriptReactNativeTurboModule.cpp
	)
	if(ANDROID)
		target_link_options(veroscript_react_native PRIVATE "-Wl,-z,max-page-size=16384")
	endif()
else()
	add_library(veroscript_react_native STATIC
		../cpp/VeroScriptMobileBridge.cpp
		../cpp/VeroScriptReactNativeTurboModule.cpp
	)
endif()

target_compile_features(veroscript_react_native PRIVATE cxx_std_17)
target_include_directories(veroscript_react_native PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../cpp")
target_link_libraries(veroscript_react_native PRIVATE VeroScript::VeroScriptInterop)
set_target_properties(veroscript_react_native PROPERTIES
	CXX_EXTENSIONS OFF
	POSITION_INDEPENDENT_CODE ON
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON
)
if(NOT MSVC)
	target_compile_options(veroscript_react_native PRIVATE -Wall -Wextra -Wpedantic)
endif()
