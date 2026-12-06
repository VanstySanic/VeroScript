# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
project(VeroScriptLuaNativeTest LANGUAGES CXX)
add_executable(VeroScriptLuaNativeTest "${GENERATED}")
target_compile_features(VeroScriptLuaNativeTest PRIVATE cxx_std_17)
if(MSVC)
	target_compile_options(VeroScriptLuaNativeTest PRIVATE /utf-8)
endif()
enable_testing()
add_test(NAME NativeApplication COMMAND VeroScriptLuaNativeTest)
