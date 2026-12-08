# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

# Producer/consumer helper; uses the same package client as the public CLI.
add_executable(VeroScriptModulePackageTool ModulePackageTool.cpp)
if(NOT VEROSCRIPT_MOBILE_TARGET AND CMAKE_SYSTEM_NAME MATCHES "^(Windows|Linux|Darwin)$")
	include("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptGui/Resources/Tools/CMake/VeroScriptGuiCompiler.cmake")
	vs_add_gui_project_analysis(VeroScriptModulePackageTool VEROSCRIPT_PACKAGE_TOOL_GUI_ANALYSIS)
endif()
target_link_libraries(VeroScriptModulePackageTool PRIVATE VeroScriptPackageManager VeroScript)
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(_packaging_contract "${CMAKE_CURRENT_BINARY_DIR}/VeroScriptPackagingContract.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_LIST_DIR}/../veroscript_target_contract.py"
	"${VEROSCRIPT_MODULE_ROOT}/VeroScript/Public/VeroScriptCompilerAbi.h"
	"${VEROSCRIPT_MODULE_ROOT}/VeroScript/Public/VeroScriptJitModule.h"
	"${VEROSCRIPT_MODULE_ROOT}/VeroScript/Public/VeroScriptVmModule.h"
	"${VEROSCRIPT_MODULE_ROOT}/VeroScript/Public/VeroScriptNativeExtension.h")
execute_process(COMMAND "${Python3_EXECUTABLE}"
	"${CMAKE_CURRENT_LIST_DIR}/../veroscript_target_contract.py" generate
	--repo-root "${VEROSCRIPT_MODULE_ROOT}" --output "${_packaging_contract}"
	COMMAND_ERROR_IS_FATAL ANY)
add_library(VeroScriptPackagingContract STATIC "${_packaging_contract}")
# The packager reads native object sections directly from this archive.
set_target_properties(VeroScriptPackagingContract PROPERTIES
	INTERPROCEDURAL_OPTIMIZATION FALSE
	INTERPROCEDURAL_OPTIMIZATION_RELEASE FALSE)
target_link_libraries(VeroScriptPackagingContract PRIVATE VeroScript)
vs_apply_cxx_defaults(VeroScriptPackagingContract)
vs_set_solution_folder(VeroScriptPackagingContract "Tools")
add_dependencies(VeroScriptModulePackageTool VeroScriptPackagingContract)
if(TARGET VeroScriptRuntimeVmAssets AND CMAKE_SYSTEM_NAME MATCHES "^(Windows|Linux|Darwin)$")
	add_dependencies(VeroScriptModulePackageTool VeroScriptRuntimeVmAssets)
endif()
if(TARGET VeroScriptBytecodeVm)
	target_link_libraries(VeroScriptModulePackageTool PRIVATE VeroScriptBytecodeVm)
	target_compile_definitions(VeroScriptModulePackageTool PRIVATE VEROSCRIPT_PACKAGE_TOOL_VM=1)
endif()

function(vs_add_extension_package_tests)
	if(NOT BUILD_TESTING OR CMAKE_CROSSCOMPILING OR NOT TARGET VeroScriptCli)
		return()
	endif()
	find_package(Python3 3.11 COMPONENTS Interpreter QUIET)
	if(NOT Python3_Interpreter_FOUND)
		return()
	endif()
	set(_kinds)
	if(TARGET VeroScriptAsmJitBackend AND VEROSCRIPT_ASMJIT_NATIVE_ENABLED)
		list(APPEND _kinds jit)
		add_dependencies(VeroScriptModulePackageTool VeroScriptAsmJitBackend)
	endif()
	if(TARGET VeroScriptJsonModule OR TARGET VeroScriptNetworkModule)
		list(APPEND _kinds feature)
		foreach(_module IN ITEMS Json Network Http WebSocket P2P Boost Curl DataChannel)
			if(TARGET VeroScript${_module}Module)
				add_dependencies(VeroScriptModulePackageTool VeroScript${_module}Module)
			endif()
		endforeach()
	endif()
	if(TARGET VeroScriptGuiToolsModule)
		get_target_property(_packaged_gui VeroScriptGuiToolsModule VEROSCRIPT_GUI_PACKAGED_ADAPTER)
	endif()
	if(_packaged_gui AND TARGET VeroScriptSdl3 AND TARGET VeroScriptRmlUiModule
		AND VEROSCRIPT_VISUAL_SCRIPT_BINDINGS AND VEROSCRIPT_SDL3_NATIVE_EXTENSION)
		list(APPEND _kinds foundation)
		foreach(_target IN ITEMS VeroScriptPlatformBindings VeroScriptGraphicsBindings VeroScriptAudioBindings
			VeroScriptSdl3 VeroScriptGuiToolsModule VeroScriptRmlUiModule VeroScriptStbModule VeroScriptFontBackendModule)
			if(TARGET ${_target})
				add_dependencies(VeroScriptModulePackageTool ${_target})
			endif()
		endforeach()
	endif()
	foreach(_kind IN LISTS _kinds)
		set(_fixture_args)
		if(_kind STREQUAL "foundation")
			set(_fixture "${CMAKE_BINARY_DIR}/ExtensionPackageTests/$<CONFIG>/gui-project.txt")
			set(_fixture_args --gui-fixture "${_fixture}")
		endif()
		add_test(NAME VeroScriptExtensionPackageTests.${_kind} COMMAND "${Python3_EXECUTABLE}"
			"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ExtensionPackageTests.py"
			--repo "${VEROSCRIPT_MODULE_ROOT}" --build "${CMAKE_BINARY_DIR}"
			--tool "$<TARGET_FILE:VeroScriptModulePackageTool>" --cli "$<TARGET_FILE:VeroScriptCli>"
			--config "$<CONFIG>" --kind "${_kind}" --work "${CMAKE_BINARY_DIR}/ExtensionPackageTests/$<CONFIG>"
			${_fixture_args}
			CONFIGURATIONS Release)
		set_tests_properties(VeroScriptExtensionPackageTests.${_kind} PROPERTIES TIMEOUT 1200 LABELS "PackageManager;Packaging")
		if(_kind STREQUAL "foundation")
			set_tests_properties(VeroScriptExtensionPackageTests.foundation PROPERTIES FIXTURES_SETUP InstalledGui)
			set(_runtime_args)
			if(TARGET VeroScriptRuntime)
				list(APPEND _runtime_args --runtime "$<TARGET_FILE:VeroScriptRuntime>")
				if(TARGET VeroScriptGuiToolsTests)
					add_dependencies(VeroScriptModulePackageTool VeroScriptGuiToolsTests)
					list(APPEND _runtime_args --sdk-baker "$<TARGET_FILE:VeroScriptGuiToolsTests>")
				endif()
			endif()
			if(TARGET VeroScriptLsp)
				list(APPEND _runtime_args --lsp "$<TARGET_FILE:VeroScriptLsp>")
				add_library(VeroScriptGuiAnalysisLoadProbe MODULE
					"${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptGui/Resources/Tests/AnalysisLoadProbe.cpp")
				vs_apply_cxx_defaults(VeroScriptGuiAnalysisLoadProbe)
				add_dependencies(VeroScriptModulePackageTool VeroScriptGuiAnalysisLoadProbe)
				list(APPEND _runtime_args --analysis-load-probe "$<TARGET_FILE:VeroScriptGuiAnalysisLoadProbe>")
			endif()
			if(TARGET VeroScriptIncompatibleVm)
				add_dependencies(VeroScriptModulePackageTool VeroScriptIncompatibleVm)
				list(APPEND _runtime_args --incompatible-vm "$<TARGET_FILE:VeroScriptIncompatibleVm>")
			endif()
			foreach(_case Source Artifact Dispatch Metadata)
				string(TOLOWER "${_case}" _scenario)
				add_test(NAME VeroScriptGuiCliIntegrationTests.${_case} COMMAND "${Python3_EXECUTABLE}"
					"${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptGui/Resources/Tests/CommandLineTests.py"
					--cli "$<TARGET_FILE:VeroScriptCli>" --application ON --fixture "${_fixture}"
					--stdlib "${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib"
					${_runtime_args} --scenario "${_scenario}" CONFIGURATIONS Release)
				set_tests_properties(VeroScriptGuiCliIntegrationTests.${_case} PROPERTIES FIXTURES_REQUIRED InstalledGui
					RUN_SERIAL TRUE TIMEOUT 1200 LABELS "VeroScript;Gui;CLI")
			endforeach()
		endif()
	endforeach()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL vs_add_extension_package_tests)
target_include_directories(VeroScriptModulePackageTool PRIVATE "${VEROSCRIPT_MODULE_ROOT}/VeroScriptPackageManager/ThirdParty")
target_compile_definitions(VeroScriptModulePackageTool PRIVATE
	VEROSCRIPT_PACKAGE_TOOL_STDLIB="${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
vs_apply_cxx_defaults(VeroScriptModulePackageTool)
vs_set_solution_folder(VeroScriptModulePackageTool "Tools")
if(BUILD_TESTING)
	find_package(Python3 3.11 COMPONENTS Interpreter QUIET)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET VeroScriptBytecodeVmBackend AND TARGET VeroScriptCli)
	add_test(NAME VeroScriptVmPackageTests COMMAND "${Python3_EXECUTABLE}"
		"${VEROSCRIPT_MODULE_ROOT}/Modules/Execution/VeroScriptBytecodeVm/Resources/Tests/Package.py"
		--repo "${VEROSCRIPT_MODULE_ROOT}" --build "${CMAKE_BINARY_DIR}"
		--tool "$<TARGET_FILE:VeroScriptModulePackageTool>" --cli "$<TARGET_FILE:VeroScriptCli>" --config "$<CONFIG>")
	set_tests_properties(VeroScriptVmPackageTests PROPERTIES LABELS "Vm;PackageManager" TIMEOUT 90)
endif()
