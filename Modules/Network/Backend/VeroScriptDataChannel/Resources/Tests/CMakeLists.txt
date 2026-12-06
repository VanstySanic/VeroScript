# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

add_executable(VeroScriptP2PTests P2PTests.cpp)
target_link_libraries(VeroScriptP2PTests PRIVATE VeroScript::DataChannel LibJuice::LibJuiceStatic Threads::Threads)
vs_apply_cxx_defaults(VeroScriptP2PTests)
add_test(NAME VeroScriptP2PDirectTests COMMAND VeroScriptP2PTests direct)
add_test(NAME VeroScriptP2PTurnTests COMMAND VeroScriptP2PTests relay)
set_tests_properties(VeroScriptP2PDirectTests VeroScriptP2PTurnTests PROPERTIES TIMEOUT 50 LABELS "VeroScript;Network;P2P")

if(WIN32)
	set_tests_properties(VeroScriptP2PDirectTests VeroScriptP2PTurnTests PROPERTIES
		ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:VeroScriptDataChannel>")
endif()
