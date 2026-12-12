# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_LIST_DIR}/../../../Resources/Tools/CMake/VeroScriptNativeVersion.cmake")
vs_read_native_version(VS_VEROSCRIPT_NATIVE_VERSION)
foreach(_vs_dependency Platform Graphics Image Font RmlUi)
	vs_read_product_version("${_vs_dependency}" _vs_gui_dependency_${_vs_dependency}_version)
endforeach()

# The public release version also drives service matching and installed SDK metadata.
set(_vs_gui_version_header "${CMAKE_CURRENT_SOURCE_DIR}/Public/VeroScriptGuiVersion.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_vs_gui_version_header}")
file(READ "${_vs_gui_version_header}" _vs_gui_version_source)
string(REGEX MATCH "char Version\\[\\][ \t]*=[ \t]*\"([0-9]+\\.[0-9]+\\.[0-9]+)\""
	_vs_gui_version_declaration "${_vs_gui_version_source}")
if(NOT _vs_gui_version_declaration)
	message(FATAL_ERROR "VeroScriptGuiVersion.h must declare the GUI release version")
endif()
set(VEROSCRIPT_GUI_VERSION "${CMAKE_MATCH_1}")
vs_read_product_version(Gui _vs_gui_release_version "${VEROSCRIPT_GUI_VERSION}")
if(NOT _vs_gui_release_version STREQUAL VEROSCRIPT_GUI_VERSION)
	message(FATAL_ERROR "The Gui release version must match VeroScriptGuiVersion.h")
endif()

# Standalone entry point for the Gui/RmlUi SDK.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(VeroScriptGuiFramework VERSION "${VEROSCRIPT_GUI_VERSION}" LANGUAGES C CXX)
	include(CTest)
	include(GNUInstallDirs)
	include(CMakePackageConfigHelpers)
	find_package(Threads REQUIRED)
	get_filename_component(VEROSCRIPT_MODULE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptHelpers.cmake")
	option(VEROSCRIPT_VISUAL_SCRIPT_BINDINGS "Build the public foundation script adapters" OFF)
	if(VEROSCRIPT_VISUAL_SCRIPT_BINDINGS)
		vs_select_source_core(VS_VEROSCRIPT_NATIVE_VERSION _vs_gui_core)
		if(NOT TARGET VeroScript)
			add_library(VeroScript ALIAS ${_vs_gui_core})
		endif()
	endif()
	option(VEROSCRIPT_GUI_USE_VISUAL_SDK "Reuse an installed Visual SDK instead of building its public contracts" OFF)
	if(VEROSCRIPT_GUI_USE_VISUAL_SDK)
		vs_read_native_version(_vs_visual_sdk_version)
		find_package(VeroScriptVisual ${_vs_visual_sdk_version} EXACT CONFIG REQUIRED COMPONENTS Platform Graphics)
	else()
		add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptPlatform" Platform)
		add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptGraphics" Graphics)
	endif()
	set(VEROSCRIPT_GUI_STANDALONE ON)
endif()

find_package(Threads REQUIRED)

foreach(_vs_resource Image Font)
	if(NOT TARGET VeroScript::${_vs_resource})
		add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScript${_vs_resource}" "${CMAKE_CURRENT_BINARY_DIR}/${_vs_resource}")
	endif()
	get_target_property(_vs_resource_imported VeroScript::${_vs_resource} IMPORTED)
	if(NOT _vs_resource_imported)
		get_target_property(_vs_resource_binary VeroScript::${_vs_resource} BINARY_DIR)
		# A GUI component is a usable bundle, including the separate resource packages.
		install(CODE "block(SCOPE_FOR VARIABLES PROPAGATE CMAKE_INSTALL_MANIFEST_FILES CMAKE_ABSOLUTE_DESTINATION_FILES)\nset(CMAKE_INSTALL_COMPONENT VeroScript${_vs_resource})\ninclude(\"${_vs_resource_binary}/cmake_install.cmake\")\nendblock()"
			COMPONENT VeroScriptGui)
		install(CODE "block(SCOPE_FOR VARIABLES PROPAGATE CMAKE_INSTALL_MANIFEST_FILES CMAKE_ABSOLUTE_DESTINATION_FILES)\nset(CMAKE_INSTALL_COMPONENT VeroScript${_vs_resource}Bindings)\ninclude(\"${_vs_resource_binary}/cmake_install.cmake\")\nendblock()"
			COMPONENT VeroScriptGui)
	endif()
endforeach()

option(VEROSCRIPT_GUI_BUILD_RESOURCE_BACKENDS "Build the default Stb and FontBackend resource providers" ON)
if(VEROSCRIPT_GUI_BUILD_RESOURCE_BACKENDS)
	foreach(_vs_backend Stb FontBackend)
		if(NOT TARGET VeroScript::${_vs_backend})
			add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/Backend/VeroScript${_vs_backend}" "${CMAKE_CURRENT_BINARY_DIR}/${_vs_backend}")
		endif()
		get_target_property(_vs_backend_imported VeroScript::${_vs_backend} IMPORTED)
		if(NOT _vs_backend_imported)
			get_target_property(_vs_backend_binary VeroScript::${_vs_backend} BINARY_DIR)
			install(CODE "block(SCOPE_FOR VARIABLES PROPAGATE CMAKE_INSTALL_MANIFEST_FILES CMAKE_ABSOLUTE_DESTINATION_FILES)\nset(CMAKE_INSTALL_COMPONENT VeroScript${_vs_backend})\ninclude(\"${_vs_backend_binary}/cmake_install.cmake\")\nendblock()"
				COMPONENT VeroScriptGui)
			install(CODE "block(SCOPE_FOR VARIABLES PROPAGATE CMAKE_INSTALL_MANIFEST_FILES CMAKE_ABSOLUTE_DESTINATION_FILES)\nset(CMAKE_INSTALL_COMPONENT VeroScript${_vs_backend}Bindings)\ninclude(\"${_vs_backend_binary}/cmake_install.cmake\")\nendblock()"
				COMPONENT VeroScriptGui)
		endif()
	endforeach()
endif()

add_library(VeroScriptGui STATIC
	Private/VeroScriptGuiControls.cpp Private/VeroScriptGuiAdditionalControls.cpp Private/VeroScriptGuiControlInput.cpp Private/VeroScriptGuiControlPaint.cpp
	Private/VeroScriptGuiSelection.cpp
	Private/VeroScriptGuiPointer.cpp
	Private/VeroScriptGuiResources.cpp
	Private/VeroScriptGuiPaint.cpp
	Private/VeroScriptGuiAnimation.cpp
	Private/VeroScriptGuiApplication.cpp
	Private/VeroScriptGuiDragDrop.cpp
	Private/VeroScriptGuiPanelMigration.cpp
	Private/VeroScriptGuiAccessibility.cpp
	Private/VeroScriptGuiUiaBridge.cpp
	Private/VeroScriptGuiInspector.cpp
	Private/VeroScriptGuiReplay.cpp
	Private/VeroScriptGuiAnimatedImage.cpp
	Private/VeroScriptGuiExtensionBridge.cpp
	Private/VeroScriptGuiExternalTexture.cpp
	Private/VeroScriptGuiStyle.cpp
	Private/VeroScriptGuiTypes.cpp Private/VeroScriptGuiBackend.cpp Private/VeroScriptGuiEvent.cpp
	Private/Compilation/VeroScriptGuiEventDefinitions.cpp
	Private/VeroScriptGuiWidget.cpp Private/VeroScriptGuiContext.cpp Private/VeroScriptGuiMarkup.cpp
	Private/Compilation/VeroScriptGuiMarkupInternal.cpp Private/Compilation/VeroScriptGuiMarkupParser.cpp
	Private/Compilation/VeroScriptGuiStyleSheet.cpp Private/Compilation/VeroScriptGuiMarkupCompiler.cpp
	Private/Compilation/VeroScriptGuiMarkupRuntime.cpp)
add_library(VeroScript::Gui ALIAS VeroScriptGui)
vs_use_shared_private_headers(VeroScriptGui)
target_link_libraries(VeroScriptGui PUBLIC VeroScript::Platform VeroScript::Graphics VeroScript::Image VeroScript::Font Threads::Threads)
if(WIN32)
	target_link_libraries(VeroScriptGui PRIVATE uiautomationcore oleaut32)
elseif(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
	target_link_libraries(VeroScriptGui PRIVATE ${CMAKE_DL_LIBS})
endif()
target_include_directories(VeroScriptGui PUBLIC
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>" "$<INSTALL_INTERFACE:include/VeroScriptVisual>")
target_compile_features(VeroScriptGui PUBLIC cxx_std_17)
set_target_properties(VeroScriptGui PROPERTIES POSITION_INDEPENDENT_CODE ON EXPORT_NAME Gui
	VERSION "${VEROSCRIPT_GUI_VERSION}")
vs_apply_cxx_defaults(VeroScriptGui)
vs_set_solution_folder(VeroScriptGui "Libraries/Gui")
install(TARGETS VeroScriptGui EXPORT VeroScriptGuiTargets
	ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiNative)
install(DIRECTORY Public/ DESTINATION include/VeroScriptVisual COMPONENT VeroScriptGuiNative FILES_MATCHING PATTERN "*.h"
	PATTERN "VeroScriptGuiScript.h" EXCLUDE PATTERN "VeroScriptGuiSchema.h" EXCLUDE
	PATTERN "VeroScriptGuiCompilation.h" EXCLUDE PATTERN "VeroScriptGuiLocalization.h" EXCLUDE
	PATTERN "VeroScriptGuiTools.h" EXCLUDE PATTERN "VeroScriptGuiServices.h" EXCLUDE
	PATTERN "VeroScriptGuiCommandLine.h" EXCLUDE PATTERN "VeroScriptGuiModule.h" EXCLUDE)
install(FILES README.md DESTINATION share/VeroScriptGui COMPONENT VeroScriptGuiNative)
install(FILES "${VEROSCRIPT_MODULE_ROOT}/LICENSE" DESTINATION licenses/VeroScript COMPONENT VeroScriptGuiNative)
install(DIRECTORY Resources/Docs/ DESTINATION share/VeroScriptGui/Resources/Docs COMPONENT VeroScriptGuiNative)
install(DIRECTORY Resources/Examples/ DESTINATION share/VeroScriptGui/Resources/Examples COMPONENT VeroScriptGuiNative)
install(DIRECTORY Resources/Tests/Installed/ DESTINATION share/VeroScriptGui/Resources/Tests/Installed COMPONENT VeroScriptGuiNative)
install(DIRECTORY Resources/Scripts/ DESTINATION share/VeroScriptGui/Resources/Scripts COMPONENT VeroScriptGuiNative)

option(VEROSCRIPT_GUI_SCRIPTING "Build the Core/C++ adapter for ML script blocks and expressions" OFF)
if(VEROSCRIPT_GUI_SCRIPTING)
	vs_select_source_core(VS_VEROSCRIPT_NATIVE_VERSION _vs_gui_core _vs_gui_core_id)
	foreach(_vs_resource Image Font)
		if(NOT TARGET VeroScript::${_vs_resource}Bindings)
			find_package(VeroScript${_vs_resource} ${_vs_gui_dependency_${_vs_resource}_version} EXACT CONFIG REQUIRED COMPONENTS Bindings)
		endif()
	endforeach()
	if(TARGET VeroScriptCpp)
		set(_vs_gui_cpp VeroScriptCpp)
	else()
		if(NOT TARGET VeroScript::VeroScriptCpp)
			find_package(VeroScriptCpp CONFIG REQUIRED COMPONENTS Runtime)
		endif()
		set(_vs_gui_cpp VeroScript::VeroScriptCpp)
	endif()
	get_target_property(_vs_gui_cpp_imported "${_vs_gui_cpp}" IMPORTED)
	if(_vs_gui_cpp_imported)
		get_target_property(VEROSCRIPT_GUI_CPP_VERSION "${_vs_gui_cpp}" VEROSCRIPT_CPP_TARGET_VERSION)
		get_target_property(_vs_gui_cpp_id "${_vs_gui_cpp}" VEROSCRIPT_CORE_TARGET_BUILD_ID)
		if(NOT VEROSCRIPT_GUI_CPP_VERSION)
			set(VEROSCRIPT_GUI_CPP_VERSION "${VeroScriptCpp_VERSION}")
			set(_vs_gui_cpp_id "${VeroScriptCpp_BUILD_ID}")
		endif()
		if(NOT _vs_gui_core_id OR NOT _vs_gui_cpp_id STREQUAL _vs_gui_core_id)
			message(FATAL_ERROR "VeroScriptGui source requires the C++ Runtime SDK built with the selected Core ${VS_VEROSCRIPT_NATIVE_VERSION} SDK")
		endif()
	else()
		vs_read_product_version(Cpp VEROSCRIPT_GUI_CPP_VERSION)
	endif()
	if(NOT VEROSCRIPT_GUI_CPP_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
		message(FATAL_ERROR "VeroScriptGui source requires an explicit C++ Runtime SDK product version")
	endif()
	include(Resources/Tools/CMake/VeroScriptGuiCompiler.cmake)
	vs_generate_gui_library_header("${CMAKE_CURRENT_SOURCE_DIR}"
		"${CMAKE_CURRENT_BINARY_DIR}/Generated/VeroScriptGuiEmbeddedLibrary.h")
	add_library(VeroScriptGuiScript STATIC Private/Bindings/VeroScriptGuiScript.cpp
		Private/Bindings/VeroScriptGuiScriptBindings.cpp
		Private/Bindings/VeroScriptGuiBindingRegistry.cpp
		Private/Tools/VeroScriptGuiTools.cpp
		Private/Tools/VeroScriptGuiCommandLine.cpp Private/Tools/VeroScriptGuiCommandInput.cpp
		Private/Tools/VeroScriptGuiArtifact.cpp Private/Tools/VeroScriptGuiArtifactRuntime.cpp
		Private/Bindings/VeroScriptGuiLocalization.cpp
		Private/Bindings/VeroScriptGuiServices.cpp
		Private/Bindings/VeroScriptGuiStyleBindings.cpp
		Private/Bindings/VeroScriptGuiResourceBindings.cpp
		Private/Bindings/VeroScriptGuiRuntimeBindings.cpp Private/Bindings/VeroScriptGuiEventBindings.cpp Private/Bindings/VeroScriptGuiControlBindings.cpp
		Private/Bindings/VeroScriptGuiLifecycleBindings.cpp
		Private/Bindings/VeroScriptGuiNotificationBindings.cpp
		Private/Bindings/VeroScriptGuiPaintBindings.cpp
		Private/Bindings/VeroScriptGuiScriptLibrary.cpp
		Private/Bindings/VeroScriptGuiScriptCatalog.cpp
		Private/Compilation/VeroScriptGuiSchema.cpp
		Private/Compilation/VeroScriptGuiSource.cpp
		Private/Compilation/VeroScriptGuiSourceImports.cpp
		Private/Compilation/VeroScriptGuiMarkupGeneration.cpp
		Private/Compilation/VeroScriptGuiCompilation.cpp Private/Compilation/VeroScriptGuiCompilerRegistry.cpp
		Private/Compilation/VeroScriptGuiScriptExpression.cpp)
	add_library(VeroScript::GuiScript ALIAS VeroScriptGuiScript)
	target_link_libraries(VeroScriptGuiScript PUBLIC VeroScriptGui VeroScript::ImageBindings VeroScript::FontBindings
		"$<BUILD_INTERFACE:${_vs_gui_cpp}>" "$<INSTALL_INTERFACE:VeroScript::VeroScriptCpp>")
	target_include_directories(VeroScriptGuiScript PRIVATE Private "${CMAKE_CURRENT_BINARY_DIR}/Generated")
	vs_use_shared_private_headers(VeroScriptGuiScript)
	set_target_properties(VeroScriptGuiScript PROPERTIES POSITION_INDEPENDENT_CODE ON EXPORT_NAME GuiScript)
	vs_apply_cxx_defaults(VeroScriptGuiScript)
	vs_set_solution_folder(VeroScriptGuiScript "Libraries/Gui")
	install(TARGETS VeroScriptGuiScript EXPORT VeroScriptGuiBindingsTargets
		ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiBindings)
	install(FILES Public/VeroScriptGuiScript.h Public/VeroScriptGuiSchema.h Public/VeroScriptGuiCompilation.h
		Public/VeroScriptGuiLocalization.h
		Public/VeroScriptGuiTools.h
		Public/VeroScriptGuiServices.h
		Public/VeroScriptGuiCommandLine.h
		Public/VeroScriptGuiModule.h
		DESTINATION include/VeroScriptVisual COMPONENT VeroScriptGuiBindings)

	set(_vs_gui_static_tools_default OFF)
	if(CMAKE_SYSTEM_NAME MATCHES "^(Android|iOS|Emscripten)$" OR
		(MSVC AND CMAKE_MSVC_RUNTIME_LIBRARY AND NOT CMAKE_MSVC_RUNTIME_LIBRARY MATCHES "DLL"))
		set(_vs_gui_static_tools_default ON)
	endif()
	option(VEROSCRIPT_GUI_STATIC_TOOLS "Build a statically registered GUI CLI adapter" ${_vs_gui_static_tools_default})
	if(VEROSCRIPT_GUI_STATIC_TOOLS)
		add_library(VeroScriptGuiToolsModule STATIC Private/Tools/VeroScriptGuiModule.cpp)
		target_compile_definitions(VeroScriptGuiToolsModule PUBLIC VEROSCRIPT_GUI_STATIC_TOOLS=1)
	else()
		add_library(VeroScriptGuiToolsModule SHARED Private/Tools/VeroScriptGuiModule.cpp)
	endif()
	if(TARGET VeroScriptApplication AND TARGET VeroScriptPackageManager AND NOT VEROSCRIPT_GUI_STATIC_TOOLS)
		set(_vs_packaged_gui_sources
			Private/Tools/VeroScriptGuiPackageAdapter.cpp
			Private/Tools/VeroScriptGuiPackageCommands.cpp
			Private/Tools/VeroScriptGuiNativeCore.cpp
			Private/Tools/VeroScriptGuiCommandInput.cpp
			Private/Tools/VeroScriptGuiArtifact.cpp Private/Tools/VeroScriptGuiArtifactRuntime.cpp
			Private/Bindings/VeroScriptGuiScriptBindings.cpp Private/Bindings/VeroScriptGuiScriptLibrary.cpp
			Private/Bindings/VeroScriptGuiLocalization.cpp Private/Bindings/VeroScriptGuiServices.cpp
			Private/Bindings/VeroScriptGuiStyleBindings.cpp Private/Bindings/VeroScriptGuiResourceBindings.cpp
			Private/Bindings/VeroScriptGuiRuntimeBindings.cpp Private/Bindings/VeroScriptGuiEventBindings.cpp
			Private/Bindings/VeroScriptGuiControlBindings.cpp Private/Bindings/VeroScriptGuiLifecycleBindings.cpp
			Private/Bindings/VeroScriptGuiNotificationBindings.cpp Private/Bindings/VeroScriptGuiPaintBindings.cpp
			Private/Compilation/VeroScriptGuiSchema.cpp Private/Compilation/VeroScriptGuiSource.cpp
			Private/Compilation/VeroScriptGuiSourceImports.cpp Private/Compilation/VeroScriptGuiMarkupGeneration.cpp
			Private/Compilation/VeroScriptGuiCompilation.cpp Private/Compilation/VeroScriptGuiScriptExpression.cpp)
		target_sources(VeroScriptGuiToolsModule PRIVATE ${_vs_packaged_gui_sources}
			"${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptImage/Private/VeroScriptImageBindings.cpp"
			"${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptFont/Private/VeroScriptFontBindings.cpp")
		target_compile_definitions(VeroScriptGuiToolsModule PRIVATE VEROSCRIPT_GUI_NATIVE_ADAPTER=1 VEROSCRIPT_WITH_APPLICATION=1)
		target_include_directories(VeroScriptGuiToolsModule PRIVATE Private "${CMAKE_CURRENT_BINARY_DIR}/Generated"
			"${VEROSCRIPT_MODULE_ROOT}/VeroScriptApplication/Public"
			"${VEROSCRIPT_MODULE_ROOT}/VeroScriptPackageManager/Public"
			"${VEROSCRIPT_MODULE_ROOT}/VeroScriptPackageManager/ThirdParty"
			"${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptImage/Public"
			"${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScriptFont/Public")
		# The native script features call the host's SDK operations. The module
		# links the visual implementation only, with no embedded Core or C++ Session.
		target_link_libraries(VeroScriptGuiToolsModule PRIVATE VeroScriptGui)
		vs_use_shared_private_headers(VeroScriptGuiToolsModule)
		set_target_properties(VeroScriptGuiToolsModule PROPERTIES
			VEROSCRIPT_GUI_PACKAGED_ADAPTER ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)
		if(APPLE)
			target_link_options(VeroScriptGuiToolsModule PRIVATE "LINKER:-exported_symbol,_veroscript_extension_query"
				"LINKER:-exported_symbol,_veroscript_gui_tools_query")
		elseif(UNIX)
			target_link_options(VeroScriptGuiToolsModule PRIVATE "LINKER:--exclude-libs,ALL" "LINKER:-z,defs")
		endif()
	endif()
	target_compile_definitions(VeroScriptGuiToolsModule PRIVATE VEROSCRIPT_GUI_MODULE_EXPORTS=1)
	target_compile_features(VeroScriptGuiToolsModule PRIVATE cxx_std_17)
	target_include_directories(VeroScriptGuiToolsModule PUBLIC
		"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>" "$<INSTALL_INTERFACE:include/VeroScriptVisual>")
	# Use the exact execution SDK headers without linking its implementation.
	target_include_directories(VeroScriptGuiToolsModule PRIVATE "$<TARGET_PROPERTY:${_vs_gui_cpp},INTERFACE_INCLUDE_DIRECTORIES>")
	if(TARGET VeroScript)
		target_include_directories(VeroScriptGuiToolsModule PRIVATE "$<TARGET_PROPERTY:VeroScript,INTERFACE_INCLUDE_DIRECTORIES>")
	elseif(TARGET VeroScriptCore)
		target_include_directories(VeroScriptGuiToolsModule PRIVATE "$<TARGET_PROPERTY:VeroScriptCore,INTERFACE_INCLUDE_DIRECTORIES>")
	elseif(TARGET VeroScript::Core)
		target_include_directories(VeroScriptGuiToolsModule PRIVATE "$<TARGET_PROPERTY:VeroScript::Core,INTERFACE_INCLUDE_DIRECTORIES>")
	else()
		target_include_directories(VeroScriptGuiToolsModule PRIVATE "$<TARGET_PROPERTY:VeroScript::VeroScript,INTERFACE_INCLUDE_DIRECTORIES>")
	endif()
	set_target_properties(VeroScriptGuiToolsModule PROPERTIES POSITION_INDEPENDENT_CODE ON EXPORT_NAME GuiToolsModule)
	vs_apply_cxx_defaults(VeroScriptGuiToolsModule)
	vs_install_windows_runtime(bin VeroScriptGuiBindings)
	vs_set_solution_folder(VeroScriptGuiToolsModule "Libraries/Gui")
	install(TARGETS VeroScriptGuiToolsModule EXPORT VeroScriptGuiBindingsTargets
		RUNTIME DESTINATION bin COMPONENT VeroScriptGuiBindings
		LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiBindings
		ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptGuiBindings)
endif()

if(BUILD_TESTING)
	add_executable(VeroScriptGuiApplicationTests Resources/Tests/ApplicationTests.cpp)
	target_link_libraries(VeroScriptGuiApplicationTests PRIVATE VeroScriptGui)
	vs_apply_cxx_defaults(VeroScriptGuiApplicationTests)
	add_test(NAME VeroScriptGuiApplicationTests COMMAND VeroScriptGuiApplicationTests)
	set_tests_properties(VeroScriptGuiApplicationTests PROPERTIES TIMEOUT 30)
	if(VEROSCRIPT_GUI_SCRIPTING)
		add_executable(VeroScriptGuiNativeBindingTests Resources/Tests/NativeBindingRegistrationTests.cpp)
		target_link_libraries(VeroScriptGuiNativeBindingTests PRIVATE VeroScriptGuiScript)
		target_include_directories(VeroScriptGuiNativeBindingTests PRIVATE Private)
		vs_apply_cxx_defaults(VeroScriptGuiNativeBindingTests)
		add_test(NAME VeroScriptGuiNativeBindingTests COMMAND VeroScriptGuiNativeBindingTests)
		# The source-backed application check compiles the complete GUI script library.
		# Match the cold-compilation budget of the other script integration checks.
		set_tests_properties(VeroScriptGuiApplicationTests PROPERTIES TIMEOUT 600)
		if(TARGET VeroScript::Stb AND TARGET VeroScript::FontBackend)
			add_executable(VeroScriptGuiResourceModulesTests Resources/Tests/ResourceModulesTests.cpp)
			target_link_libraries(VeroScriptGuiResourceModulesTests PRIVATE VeroScript::ImageBindings VeroScript::FontBindings VeroScript::Stb VeroScript::FontBackend ${_vs_gui_cpp})
			vs_apply_cxx_defaults(VeroScriptGuiResourceModulesTests)
			add_test(NAME VeroScriptGuiResourceModulesTests COMMAND VeroScriptGuiResourceModulesTests)
		endif()
		add_executable(VeroScriptGuiToolsTests Resources/Tests/ToolsTests.cpp)
		target_link_libraries(VeroScriptGuiToolsTests PRIVATE VeroScriptGuiScript)
		if(TARGET VeroScriptApplication AND TARGET VeroScriptPackageRuntime)
			target_link_libraries(VeroScriptGuiToolsTests PRIVATE VeroScriptPackageRuntime)
			target_compile_definitions(VeroScriptGuiToolsTests PRIVATE VEROSCRIPT_GUI_TEST_PACKAGE_RUNTIME=1)
		endif()
		target_compile_definitions(VeroScriptGuiToolsTests PRIVATE
			VEROSCRIPT_GUI_STDLIB="${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
		vs_apply_cxx_defaults(VeroScriptGuiToolsTests)
		if(VEROSCRIPT_GUI_STATIC_TOOLS)
			target_link_libraries(VeroScriptGuiToolsTests PRIVATE VeroScriptGuiToolsModule)
		else()
			add_dependencies(VeroScriptGuiToolsTests VeroScriptGuiToolsModule)
		endif()
		foreach(_vs_gui_tool_case Content Check Artifact Host SourceImports SourceDetection BackendSelection)
			if(NOT VEROSCRIPT_GUI_STATIC_TOOLS)
				add_test(NAME "VeroScriptGuiToolsTests.${_vs_gui_tool_case}" COMMAND VeroScriptGuiToolsTests
					"$<TARGET_FILE:VeroScriptGuiToolsModule>" --scenario "${_vs_gui_tool_case}")
			else()
				add_test(NAME "VeroScriptGuiToolsTests.${_vs_gui_tool_case}" COMMAND VeroScriptGuiToolsTests
					--scenario "${_vs_gui_tool_case}")
			endif()
			# Each group retains at most three independent cold compilations of the full library.
			set_tests_properties("VeroScriptGuiToolsTests.${_vs_gui_tool_case}" PROPERTIES TIMEOUT 1200)
		endforeach()
		if(WIN32)
			add_test(NAME VeroScriptGuiToolsTests.ArtifactResourceBases
				COMMAND VeroScriptGuiToolsTests --check-artifact-resource-bases)
			set_tests_properties(VeroScriptGuiToolsTests.ArtifactResourceBases PROPERTIES TIMEOUT 30)
		endif()
		set_tests_properties(VeroScriptGuiToolsTests.SourceDetection PROPERTIES TIMEOUT 30)
		set_tests_properties(VeroScriptGuiToolsTests.BackendSelection PROPERTIES TIMEOUT 60)
		add_executable(VeroScriptGuiMarkupGenerationTests Resources/Tests/MarkupGenerationTests.cpp)
		target_link_libraries(VeroScriptGuiMarkupGenerationTests PRIVATE VeroScriptGuiScript)
		target_compile_definitions(VeroScriptGuiMarkupGenerationTests PRIVATE
			VEROSCRIPT_GUI_STDLIB="${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
		vs_apply_cxx_defaults(VeroScriptGuiMarkupGenerationTests)
		# Keep independent cold-compilation groups within their own integration deadline.
		foreach(_vs_gui_generation_case Runtime ScriptDiagnostics ExpressionDiagnostics Artifact ImportPolicy ImportPolicyRuntime IdleController NativeImportPolicy)
			add_test(NAME "VeroScriptGuiMarkupGenerationTests.${_vs_gui_generation_case}"
				COMMAND VeroScriptGuiMarkupGenerationTests "${_vs_gui_generation_case}")
			set_tests_properties("VeroScriptGuiMarkupGenerationTests.${_vs_gui_generation_case}"
				PROPERTIES TIMEOUT 1200)
		endforeach()
		target_link_libraries(VeroScriptGuiApplicationTests PRIVATE VeroScriptGuiScript)
		target_compile_definitions(VeroScriptGuiApplicationTests PRIVATE VEROSCRIPT_GUI_SCRIPTING_TESTS=1
			VEROSCRIPT_GUI_STDLIB="${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
		add_executable(VeroScriptGuiSchemaTests Resources/Tests/SchemaTests.cpp)
		target_link_libraries(VeroScriptGuiSchemaTests PRIVATE VeroScriptGuiScript)
		target_include_directories(VeroScriptGuiSchemaTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
		target_compile_definitions(VeroScriptGuiSchemaTests PRIVATE
			VEROSCRIPT_GUI_STDLIB="${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
		vs_apply_cxx_defaults(VeroScriptGuiSchemaTests)
		add_test(NAME VeroScriptGuiSchemaTests COMMAND VeroScriptGuiSchemaTests)
		set_tests_properties(VeroScriptGuiSchemaTests PROPERTIES TIMEOUT 60)
		add_executable(VeroScriptGuiScriptExpressionTests Resources/Tests/ScriptExpressionTests.cpp)
		target_link_libraries(VeroScriptGuiScriptExpressionTests PRIVATE VeroScriptGuiScript)
		target_include_directories(VeroScriptGuiScriptExpressionTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
		vs_apply_cxx_defaults(VeroScriptGuiScriptExpressionTests)
		add_test(NAME VeroScriptGuiScriptExpressionTests COMMAND VeroScriptGuiScriptExpressionTests)
		set_tests_properties(VeroScriptGuiScriptExpressionTests PROPERTIES TIMEOUT 30)
		add_executable(VeroScriptGuiScriptTests Resources/Tests/ScriptTests.cpp)
		target_link_libraries(VeroScriptGuiScriptTests PRIVATE VeroScriptGuiScript)
		target_include_directories(VeroScriptGuiScriptTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
		target_compile_definitions(VeroScriptGuiScriptTests PRIVATE
			VEROSCRIPT_GUI_STDLIB="${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib"
			VEROSCRIPT_GUI_MARKUP_EXAMPLES="${CMAKE_CURRENT_SOURCE_DIR}/Resources/Examples/Markup")
		vs_apply_cxx_defaults(VeroScriptGuiScriptTests)
		add_executable(VeroScriptGuiNotificationTests Resources/Tests/NotificationTests.cpp)
		target_link_libraries(VeroScriptGuiNotificationTests PRIVATE VeroScriptGuiScript)
		target_compile_definitions(VeroScriptGuiNotificationTests PRIVATE
			VEROSCRIPT_GUI_STDLIB="${VEROSCRIPT_MODULE_ROOT}/VeroScript/Resources/Scripts/stdlib")
		vs_apply_cxx_defaults(VeroScriptGuiNotificationTests)
		add_test(NAME VeroScriptGuiNotificationTests COMMAND VeroScriptGuiNotificationTests)
		set_tests_properties(VeroScriptGuiNotificationTests PROPERTIES TIMEOUT 600)
		# Independent script scenarios can run in parallel without one aggregate cold-compilation deadline.
		foreach(_vs_gui_script_case NativeTree SourceSnapshots ConstQueries BackendSelection InternalChildOwnership PublicRuntime Synchronization ComponentProperties ExternalState Components
				Environment Attributes Files ReservedNames Inline)
			add_test(NAME "VeroScriptGuiScriptTests.${_vs_gui_script_case}"
				COMMAND VeroScriptGuiScriptTests "${_vs_gui_script_case}")
			set_tests_properties("VeroScriptGuiScriptTests.${_vs_gui_script_case}" PROPERTIES TIMEOUT 600)
		endforeach()
		# These scenarios create isolated instances from multiple sources, each with cold compilation.
		set_tests_properties(VeroScriptGuiScriptTests.Environment VeroScriptGuiScriptTests.ExternalState
			PROPERTIES TIMEOUT 1200)
		# Inline also compiles an invalid third source before checking resource collection.
		set_tests_properties(VeroScriptGuiScriptTests.Inline PROPERTIES TIMEOUT 1800)
		if(TARGET VeroScriptAsmJitBackend)
			add_dependencies(VeroScriptGuiNotificationTests VeroScriptAsmJitBackend)
			add_test(NAME VeroScriptGuiNotificationTests.Jit
				COMMAND VeroScriptGuiNotificationTests "$<TARGET_FILE:VeroScriptAsmJitBackend>")
			set_tests_properties(VeroScriptGuiNotificationTests.Jit PROPERTIES
				TIMEOUT 600 LABELS "VeroScript;Gui;Jit")
			add_dependencies(VeroScriptGuiScriptTests VeroScriptAsmJitBackend)
			add_test(NAME VeroScriptGuiScriptTests.JitSynchronization
				COMMAND VeroScriptGuiScriptTests JitSynchronization "$<TARGET_FILE:VeroScriptAsmJitBackend>")
			set_tests_properties(VeroScriptGuiScriptTests.JitSynchronization PROPERTIES
				TIMEOUT 600 LABELS "VeroScript;Gui;Jit")
		endif()
	endif()
	add_executable(VeroScriptGuiMarkupTests Resources/Tests/MarkupTests.cpp)
	target_link_libraries(VeroScriptGuiMarkupTests PRIVATE VeroScriptGui)
	target_compile_definitions(VeroScriptGuiMarkupTests PRIVATE
		VEROSCRIPT_GUI_MARKUP_EXAMPLES="${CMAKE_CURRENT_SOURCE_DIR}/Resources/Examples/Markup")
	vs_apply_cxx_defaults(VeroScriptGuiMarkupTests)
	add_test(NAME VeroScriptGuiMarkupTests COMMAND VeroScriptGuiMarkupTests)
	set_tests_properties(VeroScriptGuiMarkupTests PROPERTIES TIMEOUT 30)
	add_executable(VeroScriptGuiTests Resources/Tests/GuiTests.cpp)
	target_link_libraries(VeroScriptGuiTests PRIVATE VeroScriptGui)
	vs_apply_cxx_defaults(VeroScriptGuiTests)
	add_test(NAME VeroScriptGuiTests COMMAND VeroScriptGuiTests)
	set_tests_properties(VeroScriptGuiTests PROPERTIES TIMEOUT 30)
	add_executable(VeroScriptGuiLifecycleTests Resources/Tests/LifecycleTests.cpp)
	target_link_libraries(VeroScriptGuiLifecycleTests PRIVATE VeroScriptGui)
	vs_apply_cxx_defaults(VeroScriptGuiLifecycleTests)
	add_test(NAME VeroScriptGuiLifecycleTests COMMAND VeroScriptGuiLifecycleTests)
	set_tests_properties(VeroScriptGuiLifecycleTests PROPERTIES TIMEOUT 30)
	add_executable(VeroScriptGuiSysTests Resources/Tests/GuiSysTests.cpp)
	target_link_libraries(VeroScriptGuiSysTests PRIVATE VeroScriptGui)
	if(WIN32)
		target_link_libraries(VeroScriptGuiSysTests PRIVATE uiautomationcore oleaut32)
	endif()
	vs_apply_cxx_defaults(VeroScriptGuiSysTests)
	if(NOT CMAKE_SYSTEM_NAME MATCHES "^(iOS|Emscripten)$")
		add_library(VeroScriptGuiSampleExtension SHARED Resources/Tests/SampleGuiExtension.cpp)
		target_link_libraries(VeroScriptGuiSampleExtension PRIVATE VeroScriptGui)
		vs_apply_cxx_defaults(VeroScriptGuiSampleExtension)
		add_dependencies(VeroScriptGuiSysTests VeroScriptGuiSampleExtension)
		add_test(NAME VeroScriptGuiSysTests COMMAND VeroScriptGuiSysTests "$<TARGET_FILE:VeroScriptGuiSampleExtension>")
	else()
		add_test(NAME VeroScriptGuiSysTests COMMAND VeroScriptGuiSysTests)
	endif()
	set_tests_properties(VeroScriptGuiSysTests PROPERTIES TIMEOUT 60)
endif()

if(VEROSCRIPT_GUI_STANDALONE)
	option(VEROSCRIPT_GUI_BUILD_RMLUI "Build the vendored RmlUi adapter" ON)
	if(VEROSCRIPT_GUI_BUILD_RMLUI)
		add_subdirectory("${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/Backend/VeroScriptRmlUi" RmlUi)
	endif()
	foreach(_vs_contract Platform Graphics)
		if(TARGET VeroScript${_vs_contract})
			get_target_property(_vs_contract_binary VeroScript${_vs_contract} BINARY_DIR)
			install(CODE "block(SCOPE_FOR VARIABLES PROPAGATE CMAKE_INSTALL_MANIFEST_FILES CMAKE_ABSOLUTE_DESTINATION_FILES)\nset(CMAKE_INSTALL_COMPONENT VeroScript${_vs_contract})\ninclude(\"${_vs_contract_binary}/cmake_install.cmake\")\nendblock()"
				COMPONENT VeroScriptGui)
		endif()
	endforeach()
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptFoundationSdk.cmake")
	vs_configure_foundation_release()
endif()
include(Resources/Tools/CMake/InstallSdk.cmake)

if(VEROSCRIPT_GUI_STANDALONE AND BUILD_TESTING AND VEROSCRIPT_GUI_SCRIPTING)
	include("${VEROSCRIPT_MODULE_ROOT}/Resources/Tools/CMake/VeroScriptVmTests.cmake")
endif()
