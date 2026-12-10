# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

option(VS_BUILD_VEROSCRIPT_JAVA "Build the Java runtime SDK" ON)
option(VS_VEROSCRIPT_JAVA_PACKAGE_BUILD "Require the Java SDK build prerequisites" OFF)
option(VS_VEROSCRIPT_JAVA_CROSS_BUILD "Build a desktop Java SDK without running target JVM tests" OFF)
set(VS_VEROSCRIPT_JAVA_VERSION "${PROJECT_VERSION}" CACHE STRING "Java SDK and Maven artifact version")
if(NOT VS_BUILD_VEROSCRIPT_JAVA)
	return()
endif()
if(NOT VS_VEROSCRIPT_JAVA_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
	message(FATAL_ERROR "VS_VEROSCRIPT_JAVA_VERSION must contain three numeric components")
endif()
if(VEROSCRIPT_MOBILE_TARGET OR EMSCRIPTEN OR (CMAKE_CROSSCOMPILING AND
	(NOT VS_VEROSCRIPT_JAVA_CROSS_BUILD OR NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)))
	if(VS_VEROSCRIPT_JAVA_PACKAGE_BUILD)
		message(FATAL_ERROR "Java SDK packaging requires a desktop build on the target OS. For cross-architecture builds, set VS_VEROSCRIPT_JAVA_CROSS_BUILD=ON. Android uses VeroScriptAndroid.")
	endif()
	message(STATUS "VeroScriptJava: skipped (desktop native builds only)")
	return()
endif()
if(APPLE AND VS_VEROSCRIPT_JAVA_PACKAGE_BUILD)
	list(LENGTH CMAKE_OSX_ARCHITECTURES _java_architecture_count)
	if(_java_architecture_count GREATER 1)
		message(FATAL_ERROR "Java SDK classifiers require a single macOS architecture. Configure arm64 or x86_64 in a separate build directory.")
	endif()
endif()
set(_java_interop_type "")
if(TARGET VeroScriptInterop)
	get_target_property(_java_interop_type VeroScriptInterop TYPE)
endif()
if(NOT _java_interop_type STREQUAL "SHARED_LIBRARY")
	if(VS_VEROSCRIPT_JAVA_PACKAGE_BUILD)
		message(FATAL_ERROR "VeroScriptJava requires a shared VeroScriptInterop")
	endif()
	message(STATUS "VeroScriptJava: skipped (a shared VeroScriptInterop is required)")
	return()
endif()
find_package(Java 17 QUIET COMPONENTS Development)
if(NOT Java_FOUND)
	if(VS_VEROSCRIPT_JAVA_PACKAGE_BUILD)
		message(FATAL_ERROR "Java SDK packaging requires JDK 17 or newer")
	endif()
	message(STATUS "VeroScriptJava: skipped (JDK 17 or newer is required)")
	return()
endif()
# Visual Studio -A ARM64/Win32 can select a foreign architecture without
# setting CMAKE_CROSSCOMPILING. Compare with the actual host JVM as well.
execute_process(COMMAND "${Java_JAVA_EXECUTABLE}" -XshowSettings:properties -version
	RESULT_VARIABLE _java_probe_status ERROR_VARIABLE _java_settings OUTPUT_QUIET)
if(NOT _java_probe_status EQUAL 0)
	message(FATAL_ERROR "Cannot inspect the selected Java runtime architecture")
endif()
string(REGEX MATCH "os[.]arch = ([^\r\n]+)" _java_arch_match "${_java_settings}")
string(STRIP "${CMAKE_MATCH_1}" _java_host_arch)
string(TOLOWER "${_java_host_arch}" _java_host_arch)
if(_java_host_arch MATCHES "^(amd64|x86_64|x64)$")
	set(_java_host_arch x64)
elseif(_java_host_arch MATCHES "^(aarch64|arm64)$")
	set(_java_host_arch arm64)
elseif(_java_host_arch MATCHES "^(x86|i386|i686)$")
	set(_java_host_arch x86)
endif()
if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64")
	set(_java_target_arch arm64)
elseif(CMAKE_GENERATOR_PLATFORM STREQUAL "Win32")
	set(_java_target_arch x86)
elseif(CMAKE_GENERATOR_PLATFORM STREQUAL "x64")
	set(_java_target_arch x64)
elseif(APPLE AND CMAKE_OSX_ARCHITECTURES)
	if(CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
		set(_java_target_arch arm64)
	elseif(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
		set(_java_target_arch x64)
	else()
		set(_java_target_arch universal)
	endif()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
	set(_java_target_arch arm64)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
	set(_java_target_arch x86)
else()
	set(_java_target_arch x64)
endif()
set(VS_JAVA_CAN_RUN_NATIVE_TESTS TRUE)
if(VS_VEROSCRIPT_JAVA_CROSS_BUILD OR CMAKE_CROSSCOMPILING OR NOT _java_host_arch STREQUAL _java_target_arch)
	set(VS_JAVA_CAN_RUN_NATIVE_TESTS FALSE)
	message(STATUS "Java native execution tests skipped: JVM=${_java_host_arch}, target=${_java_target_arch}")
endif()
set(VS_JAVA_CAN_RUN_NATIVE_TESTS "${VS_JAVA_CAN_RUN_NATIVE_TESTS}" PARENT_SCOPE)
set(VS_JAVA_TARGET_ARCH "${_java_target_arch}" PARENT_SCOPE)
# Only JNI headers are needed by a library loaded into an existing JVM.
get_filename_component(_java_bin "${Java_JAVAC_EXECUTABLE}" REALPATH)
get_filename_component(_java_bin "${_java_bin}" DIRECTORY)
get_filename_component(_java_home "${_java_bin}" DIRECTORY)
set(_java_jni_include "${_java_home}/include")
if(WIN32)
	set(_java_jni_platform win32)
elseif(APPLE)
	set(_java_jni_platform darwin)
else()
	set(_java_jni_platform linux)
endif()
if(NOT EXISTS "${_java_jni_include}/jni.h" OR NOT EXISTS "${_java_jni_include}/${_java_jni_platform}/jni_md.h")
	if(VS_VEROSCRIPT_JAVA_PACKAGE_BUILD)
		message(FATAL_ERROR "Selected JDK does not provide matching JNI headers")
	endif()
	message(STATUS "VeroScriptJava: skipped (selected JDK does not provide matching JNI headers)")
	return()
endif()
set(_java_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(_java_classes "${CMAKE_CURRENT_BINARY_DIR}/classes")
set(_java_jar "${CMAKE_CURRENT_BINARY_DIR}/veroscript-java-${VS_VEROSCRIPT_JAVA_VERSION}.jar")
file(GLOB_RECURSE _java_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/main/java/*.java")
file(GLOB_RECURSE _java_test_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/test/java/*.java")
set(_java_prepare_classes "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Tools/CMake/PrepareClasses.cmake")
set(_java_main_inputs "${CMAKE_CURRENT_BINARY_DIR}/java-main-inputs.txt")
file(GENERATE OUTPUT "${_java_main_inputs}"
	CONTENT "${Java_JAVAC_EXECUTABLE}\n${Java_JAR_EXECUTABLE}\n${VS_VEROSCRIPT_JAVA_VERSION}\n${_java_sources}\n")
add_custom_command(
	OUTPUT "${_java_generated}/org_veroscript_Native.h" "${_java_generated}/VeroScriptJavaContract.h" "${_java_jar}"
	COMMAND "${CMAKE_COMMAND}" -E make_directory "${_java_generated}" "${_java_classes}"
	COMMAND "${CMAKE_COMMAND}" "-DJAVA_BUILD_ROOT=${CMAKE_CURRENT_BINARY_DIR}" "-DJAVA_CLASSES=${_java_classes}"
		-P "${_java_prepare_classes}"
	COMMAND "${Java_JAVAC_EXECUTABLE}" --release 17 -proc:none -encoding UTF-8 -Xlint:all -Werror
		-h "${_java_generated}" -d "${_java_classes}" ${_java_sources}
	COMMAND "${CMAKE_COMMAND}" "-DJAVA_SOURCE_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/src/main/java"
		"-DJAVA_CLASSES=${_java_classes}" "-DJAVA_VERSION=${VS_VEROSCRIPT_JAVA_VERSION}" "-DJAVA_GENERATED=${_java_generated}"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Tools/CMake/WriteBuildIdentity.cmake"
	COMMAND "${Java_JAR_EXECUTABLE}" --create --file "${_java_jar}" -C "${_java_classes}" .
	DEPENDS ${_java_sources} "${_java_main_inputs}" "${_java_prepare_classes}"
		"${Java_JAVAC_EXECUTABLE}" "${Java_JAR_EXECUTABLE}" Resources/Tools/CMake/WriteBuildIdentity.cmake
	VERBATIM)
add_custom_target(VeroScriptJavaJar DEPENDS "${_java_generated}/org_veroscript_Native.h" "${_java_generated}/VeroScriptJavaContract.h" "${_java_jar}")
file(GLOB _java_native CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Private/*.cpp")
add_library(VeroScriptJava SHARED ${_java_native})
add_dependencies(VeroScriptJava VeroScriptJavaJar)
target_include_directories(VeroScriptJava PRIVATE "${_java_generated}" "${_java_jni_include}"
	"${_java_jni_include}/${_java_jni_platform}")
target_include_directories(VeroScriptJava PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>
	$<INSTALL_INTERFACE:include/VeroScriptJava>)
target_link_libraries(VeroScriptJava PRIVATE VeroScriptInterop)
target_compile_features(VeroScriptJava PRIVATE cxx_std_17)
target_link_libraries(VeroScriptJava PRIVATE ${CMAKE_DL_LIBS})
target_compile_definitions(VeroScriptJava PRIVATE VS_JAVA_BUILD=1)
if(MSVC)
	target_link_options(VeroScriptJava PRIVATE "/PDBALTPATH:$<TARGET_PDB_FILE_NAME:VeroScriptJava>")
	target_link_options(VeroScriptInterop PRIVATE "/PDBALTPATH:$<TARGET_PDB_FILE_NAME:VeroScriptInterop>")
endif()
set_target_properties(VeroScriptJava PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)
vs_apply_cxx_defaults(VeroScriptJava)
vs_set_solution_folder(VeroScriptJava "Libraries")
if(APPLE)
	set_target_properties(VeroScriptJava PROPERTIES INSTALL_RPATH "@loader_path")
elseif(UNIX)
	set_target_properties(VeroScriptJava PROPERTIES INSTALL_RPATH "$ORIGIN")
endif()
# Deploy an exact Interop dependency beside the JNI library after every build.
add_custom_target(VeroScriptJavaRuntime
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:VeroScriptInterop>" "$<TARGET_FILE_DIR:VeroScriptJava>"
	DEPENDS VeroScriptJava VeroScriptInterop VERBATIM)
if(BUILD_TESTING AND _java_test_sources AND VS_JAVA_CAN_RUN_NATIVE_TESTS)
	set(_java_test_classes "${CMAKE_CURRENT_BINARY_DIR}/test-classes")
	set(_java_test_inputs "${CMAKE_CURRENT_BINARY_DIR}/java-test-inputs.txt")
	file(GENERATE OUTPUT "${_java_test_inputs}" CONTENT "${_java_test_sources}\n")
	add_custom_command(OUTPUT "${_java_test_classes}/.stamp"
		COMMAND "${CMAKE_COMMAND}" "-DJAVA_BUILD_ROOT=${CMAKE_CURRENT_BINARY_DIR}" "-DJAVA_CLASSES=${_java_test_classes}"
			-P "${_java_prepare_classes}"
		COMMAND "${Java_JAVAC_EXECUTABLE}" --release 17 -proc:none -encoding UTF-8 -Xlint:all -Werror
			-cp "${_java_jar}" -d "${_java_test_classes}" ${_java_test_sources}
		COMMAND "${CMAKE_COMMAND}" -E touch "${_java_test_classes}/.stamp"
		DEPENDS VeroScriptJavaJar "${_java_jar}" ${_java_test_sources} "${_java_test_inputs}" "${_java_prepare_classes}" VERBATIM)
	if(WIN32)
		set(_java_classpath "${_java_jar};${_java_test_classes}")
	else()
		set(_java_classpath "${_java_jar}:${_java_test_classes}")
	endif()
	set(_java_native_access)
	if(Java_VERSION VERSION_GREATER_EQUAL 24)
		list(APPEND _java_native_access --enable-native-access=ALL-UNNAMED)
	endif()
	add_test(NAME VeroScriptJavaTests COMMAND "${Java_JAVA_EXECUTABLE}" ${_java_native_access} -Xcheck:jni
		"-Dveroscript.native.directory=$<TARGET_FILE_DIR:VeroScriptJava>"
		"-Dveroscript.stdlib.directory=${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib"
		-cp "${_java_classpath}" org.veroscript.SdkTests)
	set_tests_properties(VeroScriptJavaTests PROPERTIES TIMEOUT 120 LABELS "Java;Interop;SDK")
	add_library(VeroScriptJavaWrongBridge SHARED Private/Tests/WrongBridge.cpp)
	target_include_directories(VeroScriptJavaWrongBridge PRIVATE "${_java_jni_include}"
		"${_java_jni_include}/${_java_jni_platform}" "${VEROSCRIPT_MODULE_ROOT}/VeroScriptInterop/Public")
	set_target_properties(VeroScriptJavaWrongBridge PROPERTIES OUTPUT_NAME VeroScriptJava
		RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/wrong-bridge/$<CONFIG>"
		LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/wrong-bridge/$<CONFIG>"
		ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/wrong-bridge/$<CONFIG>")
	add_custom_target(VeroScriptJavaTests ALL
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:VeroScriptInterop>"
			"$<TARGET_FILE_DIR:VeroScriptJavaWrongBridge>"
		DEPENDS "${_java_test_classes}/.stamp" VeroScriptJavaRuntime VeroScriptJavaWrongBridge VERBATIM)
	add_test(NAME VeroScriptJavaCompatibilityTests COMMAND "${Java_JAVA_EXECUTABLE}" ${_java_native_access}
		-Xcheck:jni "-Dveroscript.native.directory=$<TARGET_FILE_DIR:VeroScriptJavaWrongBridge>"
		-cp "${_java_classpath}" org.veroscript.CompatibilityTests)
	set_tests_properties(VeroScriptJavaCompatibilityTests PROPERTIES TIMEOUT 30 LABELS "Java;Interop;SDK")
	if(TARGET VeroScriptAsmJitBackend)
		add_dependencies(VeroScriptJavaTests VeroScriptAsmJitBackend)
		set_tests_properties(VeroScriptJavaTests PROPERTIES
			ENVIRONMENT "VEROSCRIPT_JAVA_TEST_JIT=$<TARGET_FILE:VeroScriptAsmJitBackend>")
	endif()
endif()
install(TARGETS VeroScriptJava
	RUNTIME DESTINATION java/native COMPONENT VeroScriptJava
	LIBRARY DESTINATION java/native COMPONENT VeroScriptJava
	ARCHIVE DESTINATION java/lib COMPONENT VeroScriptJava)
install(FILES "$<TARGET_FILE:VeroScriptInterop>" DESTINATION java/native COMPONENT VeroScriptJava)
vs_install_windows_runtime("java/native" VeroScriptJava)
foreach(_java_notice_owner IN ITEMS VeroScriptApplication VeroScriptPackageRuntime)
	if(TARGET ${_java_notice_owner})
		if(_java_notice_owner STREQUAL "VeroScriptApplication")
			set(_java_vendor "${VEROSCRIPT_MODULE_ROOT}/VeroScriptApplication/ThirdParty")
			set(_java_notice_group application)
		else()
			set(_java_vendor "${VEROSCRIPT_MODULE_ROOT}/VeroScriptPackageManager/ThirdParty")
			set(_java_notice_group package-runtime)
		endif()
		foreach(_java_notice IN ITEMS "miniz/LICENSE" "json/LICENSE.MIT" "sha256/LICENSE" "sources.json")
			get_filename_component(_java_notice_directory "${_java_notice}" DIRECTORY)
			install(FILES "${_java_vendor}/${_java_notice}"
				DESTINATION "java/native/licenses/${_java_notice_group}/${_java_notice_directory}"
				COMPONENT VeroScriptJava)
		endforeach()
	endif()
endforeach()
install(FILES "${_java_jar}" DESTINATION java COMPONENT VeroScriptJava)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION "." COMPONENT VeroScriptJava)
install(DIRECTORY Public/ DESTINATION include/VeroScriptJava COMPONENT VeroScriptJava)

