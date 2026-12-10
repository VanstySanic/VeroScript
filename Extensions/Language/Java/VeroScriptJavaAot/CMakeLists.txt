# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

# Share Core's native generator through its public target, including its
# capability checks, fallback coverage and exact program/implementation identity.
if(TARGET VeroScriptJava AND (NOT CMAKE_CROSSCOMPILING OR VS_VEROSCRIPT_JAVA_CROSS_BUILD))
	if(TARGET VeroScriptCppAot)
		set(_java_core_aot VeroScriptCppAot)
	else()
		set(VEROSCRIPT_JAVA_CPP_AOT_LIBRARY "" CACHE FILEPATH "Matching host VeroScriptCppAot library")
		set(VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR "" CACHE PATH "Directory containing VeroScriptCppCoreAot.h")
		if(NOT EXISTS "${VEROSCRIPT_JAVA_CPP_AOT_LIBRARY}"
			OR NOT EXISTS "${VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR}/VeroScriptCppCoreAot.h")
			message(FATAL_ERROR "Select the matching host VeroScriptCppAot library and headers")
		endif()
		if(TARGET VeroScript)
			set(_java_core VeroScript)
		else()
			find_package(VeroScript CONFIG REQUIRED)
			set(_java_core VeroScript::VeroScript)
		endif()
		add_library(VeroScriptJavaHostCoreAot STATIC IMPORTED)
		set_target_properties(VeroScriptJavaHostCoreAot PROPERTIES
			IMPORTED_LOCATION "${VEROSCRIPT_JAVA_CPP_AOT_LIBRARY}"
			INTERFACE_INCLUDE_DIRECTORIES "${VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR}"
			INTERFACE_LINK_LIBRARIES "${_java_core}")
		set(_java_core_aot VeroScriptJavaHostCoreAot)
	endif()

	add_executable(VeroScriptJavaAotGenerate Private/JavaAotGenerate.cpp)
	target_link_libraries(VeroScriptJavaAotGenerate PRIVATE "${_java_core_aot}")
	vs_use_shared_private_headers(VeroScriptJavaAotGenerate)
	get_target_property(_java_aot_core_standard VeroScript CXX_STANDARD)
	if(NOT _java_aot_core_standard)
		set(_java_aot_core_standard 20)
	endif()
	target_compile_definitions(VeroScriptJavaAotGenerate PRIVATE
		VS_JAVA_AOT_CXX_STANDARD=${_java_aot_core_standard}
		VS_JAVA_SDK_VERSION="${VS_VEROSCRIPT_JAVA_VERSION}")
	vs_apply_cxx_defaults(VeroScriptJavaAotGenerate)
	if(MINGW)
		target_link_options(VeroScriptJavaAotGenerate PRIVATE -municode)
	endif()
	install(TARGETS VeroScriptJavaAotGenerate RUNTIME DESTINATION java/tools COMPONENT VeroScriptJava)
	vs_install_windows_runtime("java/tools" VeroScriptJava)
	if(BUILD_TESTING AND TARGET VeroScriptJavaToolsTests)
		add_dependencies(VeroScriptJavaToolsTests VeroScriptJavaAotGenerate)
		if(WIN32)
			set(_java_aot_os win)
		elseif(APPLE)
			set(_java_aot_os macos)
		else()
			set(_java_aot_os linux)
		endif()
		set(_java_aot_cpu "${VS_JAVA_TARGET_ARCH}")
		add_test(NAME VeroScriptJavaAotTests COMMAND "${CMAKE_COMMAND}"
			"-DBUILD=${CMAKE_BINARY_DIR}" "-DCONFIG=$<CONFIG>" "-DGENERATOR_TOOL=$<TARGET_FILE:VeroScriptJavaAotGenerate>"
			"-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/../Resources/Tests/aot_host.vs"
			"-DHOST_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/../Resources/Tests/org/veroscript/tests/AotHost.java"
			"-DTARGET=${_java_aot_os}-${_java_aot_cpu}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/validation"
			"-DGENERATOR=${CMAKE_GENERATOR}" "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
			"-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}" "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
			"-DTOOLCHAIN=${CMAKE_TOOLCHAIN_FILE}" "-DOSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}"
			"-DOSX_SYSROOT=${CMAKE_OSX_SYSROOT}" "-DOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}"
			"-DLIBRARY_PREFIX=${CMAKE_SHARED_LIBRARY_PREFIX}" "-DLIBRARY_SUFFIX=${CMAKE_SHARED_LIBRARY_SUFFIX}"
			"-DJAVA=${Java_JAVA_EXECUTABLE}" "-DJAVAC=${Java_JAVAC_EXECUTABLE}" "-DNATIVE_DIRECTORY=$<TARGET_FILE_DIR:VeroScriptJava>"
			"-DCLASSPATH=${_java_tools_test_cp}" "-DSTDLIB=${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib"
			"-DJAVA_SDK_VERSION=${VS_VEROSCRIPT_JAVA_VERSION}" "-DCORE_VERSION=${PROJECT_VERSION}"
			-P "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Tools/CMake/TestAot.cmake")
		set_tests_properties(VeroScriptJavaAotTests PROPERTIES TIMEOUT 180 LABELS "Java;Aot;Interop" RUN_SERIAL TRUE)
	endif()
endif()
