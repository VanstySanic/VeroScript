# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
project(VeroScriptLuaMobileExample LANGUAGES C CXX)

find_package(VeroScriptLua CONFIG REQUIRED)

if(ANDROID)
	add_library(veroscript_lua_mobile_example SHARED MobileLuaHost.cpp)
	target_link_options(veroscript_lua_mobile_example PRIVATE "-Wl,-z,max-page-size=16384")
else()
	add_library(veroscript_lua_mobile_example STATIC MobileLuaHost.cpp)
endif()

target_compile_features(veroscript_lua_mobile_example PRIVATE cxx_std_17)
target_link_libraries(veroscript_lua_mobile_example PRIVATE VeroScript::VeroScriptLua)
