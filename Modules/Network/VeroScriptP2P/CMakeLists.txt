# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

add_library(VeroScriptP2P STATIC Private/VeroScriptP2P.cpp)
add_library(VeroScript::P2P ALIAS VeroScriptP2P)
veroscript_network_target(VeroScriptP2P)
target_link_libraries(VeroScriptP2P PUBLIC VeroScriptNetwork)
set_target_properties(VeroScriptP2P PROPERTIES EXPORT_NAME P2P)
veroscript_network_binding(VeroScriptP2P)
if(TARGET VeroScriptP2PModule AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	# GNU-unique symbols cause glibc to keep the extension loaded after dlclose.
	target_compile_options(VeroScriptP2PModule PRIVATE -fno-gnu-unique)
endif()
install(TARGETS VeroScriptP2P EXPORT VeroScriptP2PTargets ARCHIVE DESTINATION lib COMPONENT VeroScriptP2P)
install(FILES Public/VeroScriptP2P.h DESTINATION include/VeroScriptP2P COMPONENT VeroScriptP2P)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION licenses/VeroScriptP2P COMPONENT VeroScriptP2P)
install(DIRECTORY Resources/Localization DESTINATION share/VeroScriptP2P/Resources COMPONENT VeroScriptP2P)

if(BUILD_TESTING)
	add_executable(VeroScriptP2PChannelConcurrencyTests Private/Tests/P2PChannelConcurrencyTests.cpp)
	target_link_libraries(VeroScriptP2PChannelConcurrencyTests PRIVATE VeroScript::P2P Threads::Threads)
	vs_apply_cxx_defaults(VeroScriptP2PChannelConcurrencyTests)
	add_test(NAME VeroScriptP2PChannelConcurrencyTests COMMAND VeroScriptP2PChannelConcurrencyTests)
	set_tests_properties(VeroScriptP2PChannelConcurrencyTests PROPERTIES TIMEOUT 20 LABELS "VeroScript;Network;P2P")
endif()
