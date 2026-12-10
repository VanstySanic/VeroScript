# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

find_package(Java 17 REQUIRED COMPONENTS Development)
set(_java_tools_root "${CMAKE_CURRENT_LIST_DIR}/../../..")
file(GLOB_RECURSE _java_tools_sources CONFIGURE_DEPENDS
	"${_java_tools_root}/VeroScriptJavaFrontend/src/main/java/*.java"
	"${_java_tools_root}/VeroScriptJavaBindGen/src/main/java/*.java"
	"${_java_tools_root}/VeroScriptJavaTranspiler/src/main/java/*.java"
	"${_java_tools_root}/Resources/Tools/Java/*.java")
set(_java_tools_classes "${CMAKE_CURRENT_BINARY_DIR}/tools-classes")
set(_java_runtime_jar "${CMAKE_CURRENT_BINARY_DIR}/VeroScriptJava/veroscript-java-${VS_VEROSCRIPT_JAVA_VERSION}.jar")
set(_java_tools_jar "${CMAKE_CURRENT_BINARY_DIR}/veroscript-java-tools-${VS_VEROSCRIPT_JAVA_VERSION}.jar")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/tools-inputs.txt" CONTENT "${_java_tools_sources}\n")
add_custom_command(OUTPUT "${_java_tools_jar}"
	COMMAND "${CMAKE_COMMAND}" "-DJAVA_BUILD_ROOT=${CMAKE_CURRENT_BINARY_DIR}" "-DJAVA_CLASSES=${_java_tools_classes}"
		-P "${_java_tools_root}/VeroScriptJava/Resources/Tools/CMake/PrepareClasses.cmake"
	COMMAND "${Java_JAVAC_EXECUTABLE}" --release 17 -parameters -proc:none -encoding UTF-8 -Xlint:all -Werror
		-cp "${_java_runtime_jar}" -d "${_java_tools_classes}" ${_java_tools_sources}
	COMMAND "${Java_JAR_EXECUTABLE}" --create --file "${_java_tools_jar}" --main-class org.veroscript.tools.JavaTools -C "${_java_tools_classes}" .
	DEPENDS VeroScriptJavaJar "${_java_runtime_jar}" ${_java_tools_sources} "${CMAKE_CURRENT_BINARY_DIR}/tools-inputs.txt"
	VERBATIM)
add_custom_target(VeroScriptJavaTools ALL DEPENDS "${_java_tools_jar}")
install(FILES "${_java_tools_jar}" DESTINATION java COMPONENT VeroScriptJava)
if(BUILD_TESTING AND VS_JAVA_CAN_RUN_NATIVE_TESTS)
	file(GLOB_RECURSE _java_tools_tests CONFIGURE_DEPENDS "${_java_tools_root}/Resources/Tests/*.java")
	if(WIN32)
		set(_java_tools_cp "${_java_runtime_jar};${_java_tools_jar}")
		set(_java_tools_test_cp "${_java_tools_cp};${CMAKE_CURRENT_BINARY_DIR}/tools-test-classes")
	else()
		set(_java_tools_cp "${_java_runtime_jar}:${_java_tools_jar}")
		set(_java_tools_test_cp "${_java_tools_cp}:${CMAKE_CURRENT_BINARY_DIR}/tools-test-classes")
	endif()
	if(_java_tools_tests)
		add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/tools-test-classes/.stamp"
			COMMAND "${CMAKE_COMMAND}" "-DJAVA_BUILD_ROOT=${CMAKE_CURRENT_BINARY_DIR}" "-DJAVA_CLASSES=${CMAKE_CURRENT_BINARY_DIR}/tools-test-classes"
				-P "${_java_tools_root}/VeroScriptJava/Resources/Tools/CMake/PrepareClasses.cmake"
			COMMAND "${Java_JAVAC_EXECUTABLE}" --release 17 -parameters -proc:none -encoding UTF-8 -Xlint:all -Werror
				-cp "${_java_tools_cp}" -d "${CMAKE_CURRENT_BINARY_DIR}/tools-test-classes" ${_java_tools_tests}
			COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/tools-test-classes/.stamp"
			DEPENDS VeroScriptJavaTools "${_java_tools_jar}" "${_java_runtime_jar}" ${_java_tools_tests} VERBATIM)
		add_custom_target(VeroScriptJavaToolsTests ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/tools-test-classes/.stamp" VeroScriptJavaRuntime)
		add_test(NAME VeroScriptJavaToolsTests COMMAND "${Java_JAVA_EXECUTABLE}" -Xcheck:jni
			"-Dveroscript.native.directory=$<TARGET_FILE_DIR:VeroScriptJava>"
			"-Dveroscript.stdlib.directory=${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib"
			-cp "${_java_tools_test_cp}" org.veroscript.tests.ToolsTests)
		set_tests_properties(VeroScriptJavaToolsTests PROPERTIES TIMEOUT 120 LABELS "Java;Frontend;BindGen;Transpiler")
		add_test(NAME VeroScriptJavaPlatformTests COMMAND "${Java_JAVA_EXECUTABLE}" -cp "${_java_tools_test_cp}" org.veroscript.PlatformTests)
		set_tests_properties(VeroScriptJavaPlatformTests PROPERTIES TIMEOUT 30 LABELS "Java;CrossPlatform")
	endif()
endif()
