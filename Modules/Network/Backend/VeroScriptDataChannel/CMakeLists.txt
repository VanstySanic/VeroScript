# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

enable_language(C)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_SHARED_LIBS OFF)
set(BUILD_SHARED_DEPS_LIBS OFF)
set(NO_MEDIA ON)
set(NO_WEBSOCKET ON)
set(NO_EXAMPLES ON)
set(NO_TESTS ON)
set(sctp_build_programs OFF)
set(sctp_werror OFF)
if(WIN32 AND NOT DEFINED OPENSSL_USE_STATIC_LIBS)
	set(OPENSSL_USE_STATIC_LIBS ON)
endif()
find_package(OpenSSL 3.0 REQUIRED)
set(_rtc "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/libdatachannel")
add_subdirectory("${_rtc}" rtc EXCLUDE_FROM_ALL)

add_library(VeroScriptDataChannel SHARED Private/VeroScriptDataChannel.cpp Private/DataChannelChannel.cpp)
add_library(VeroScript::DataChannel ALIAS VeroScriptDataChannel)
veroscript_network_target(VeroScriptDataChannel)
target_compile_definitions(VeroScriptDataChannel PRIVATE VEROSCRIPT_DATACHANNEL_BUILD)
target_link_libraries(VeroScriptDataChannel PUBLIC VeroScriptP2P PRIVATE datachannel-static)
set_target_properties(VeroScriptDataChannel PROPERTIES EXPORT_NAME DataChannel CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES)
if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Android)$")
	target_link_options(VeroScriptDataChannel PRIVATE "LINKER:--exclude-libs,ALL" "LINKER:--no-undefined")
endif()

include("${VEROSCRIPT_MODULE_ROOT}/Modules/Network/VeroScriptNetwork/Resources/Tools/CMake/VeroScriptNetworkProvider.cmake")
veroscript_network_provider(VeroScriptDataChannel)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	# Keep both shared libraries unloadable after the last service lease is released.
	target_compile_options(VeroScriptDataChannel PRIVATE -fno-gnu-unique)
	if(TARGET VeroScriptDataChannelModule)
		target_compile_options(VeroScriptDataChannelModule PRIVATE -fno-gnu-unique)
	endif()
endif()
install(TARGETS VeroScriptDataChannel EXPORT VeroScriptDataChannelTargets
	ARCHIVE DESTINATION lib COMPONENT VeroScriptDataChannel
	LIBRARY DESTINATION lib/veroscript/modules COMPONENT VeroScriptDataChannel
	RUNTIME DESTINATION lib/veroscript/modules COMPONENT VeroScriptDataChannel)
vs_install_windows_runtime(lib/veroscript/modules VeroScriptDataChannel)
install(FILES Public/VeroScriptDataChannel.h DESTINATION include/VeroScriptDataChannel COMPONENT VeroScriptDataChannel)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" ThirdParty/sources.json
	DESTINATION licenses/VeroScriptDataChannel COMPONENT VeroScriptDataChannel)
install(FILES ThirdParty/patches/rtc-cleanup-thread-exit.patch
	ThirdParty/patches/rtc-relay-only.patch ThirdParty/patches/rtc-send-buffering.patch
	DESTINATION licenses/VeroScriptDataChannel/patches COMPONENT VeroScriptDataChannel)
install(FILES "${_rtc}/LICENSE" DESTINATION licenses/VeroScriptDataChannel/libdatachannel COMPONENT VeroScriptDataChannel)
install(FILES "${_rtc}/deps/libjuice/LICENSE" DESTINATION licenses/VeroScriptDataChannel/libjuice COMPONENT VeroScriptDataChannel)
install(FILES "${_rtc}/deps/usrsctp/LICENSE.md" DESTINATION licenses/VeroScriptDataChannel/usrsctp COMPONENT VeroScriptDataChannel)
install(FILES Resources/Licenses/usrsctp-NOTICES.txt
	DESTINATION licenses/VeroScriptDataChannel/usrsctp RENAME NOTICE.txt COMPONENT VeroScriptDataChannel)
install(FILES "${_rtc}/deps/plog/LICENSE" DESTINATION licenses/VeroScriptDataChannel/plog COMPONENT VeroScriptDataChannel)
install(FILES Resources/Licenses/OpenSSL-LICENSE.txt DESTINATION licenses/VeroScriptDataChannel/openssl COMPONENT VeroScriptDataChannel)
install(EXPORT VeroScriptDataChannelTargets NAMESPACE VeroScript:: DESTINATION lib/cmake/VeroScriptDataChannel COMPONENT VeroScriptDataChannel)
vs_prepare_sdk_version_check(VeroScriptDataChannel "${VeroScriptDataChannel_VERSION}")
configure_package_config_file(Resources/Tools/CMake/VeroScriptDataChannelConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/VeroScriptDataChannelConfig.cmake" INSTALL_DESTINATION lib/cmake/VeroScriptDataChannel)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/VeroScriptDataChannelConfigVersion.cmake"
	VERSION "${VeroScriptDataChannel_VERSION}" COMPATIBILITY ExactVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/VeroScriptDataChannelConfig.cmake" "${CMAKE_CURRENT_BINARY_DIR}/VeroScriptDataChannelConfigVersion.cmake"
	DESTINATION lib/cmake/VeroScriptDataChannel COMPONENT VeroScriptDataChannel)
if(BUILD_TESTING)
	add_subdirectory(Resources/Tests)
endif()
