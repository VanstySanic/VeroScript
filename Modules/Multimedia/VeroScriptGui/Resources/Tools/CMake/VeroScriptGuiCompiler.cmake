# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

include_guard(GLOBAL)

function(vs_generate_gui_library_header gui_root output)
	file(READ "${gui_root}/Resources/Scripts/VeroScriptGui.vs" VEROSCRIPT_GUI_LIBRARY_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Widget.vs" VEROSCRIPT_GUI_WIDGET_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Runtime.vs" VEROSCRIPT_GUI_RUNTIME_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Binding.vs" VEROSCRIPT_GUI_BINDING_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Controls.vs" VEROSCRIPT_GUI_CONTROLS_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Resources.vs" VEROSCRIPT_GUI_RESOURCES_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/CompositeSupport.vs" VEROSCRIPT_GUI_COMPOSITE_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Collections.vs" VEROSCRIPT_GUI_COLLECTIONS_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Virtualization.vs" VEROSCRIPT_GUI_VIRTUALIZATION_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Table.vs" VEROSCRIPT_GUI_TABLE_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Navigation.vs" VEROSCRIPT_GUI_NAVIGATION_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Menus.vs" VEROSCRIPT_GUI_MENUS_SOURCE)
	file(READ "${gui_root}/Resources/Scripts/Gui/Dialogs.vs" VEROSCRIPT_GUI_DIALOGS_SOURCE)
	set(_vs_gui_compilation_identity "")
	foreach(_vs_gui_source ../../../Shared/Private/VeroScriptFloatParsing.h
		../../../Shared/Private/VeroScriptFloatFormatting.h
		../VeroScriptGraphics/Private/VeroScriptGraphicsColor.cpp
		Private/Compilation/VeroScriptGuiCompilation.cpp
		Private/Compilation/VeroScriptGuiSchema.cpp Public/VeroScriptGuiSchema.h Public/VeroScriptGuiWidget.h
		Public/VeroScriptGuiContext.h Private/VeroScriptGuiContext.cpp Resources/Scripts/VeroScriptGui.vs
		Resources/Scripts/Gui/Widget.vs Resources/Scripts/Gui/Runtime.vs
		Resources/Scripts/Gui/Binding.vs Resources/Scripts/Gui/Resources.vs Resources/Scripts/Gui/Controls.vs
		Resources/Scripts/Gui/CompositeSupport.vs Resources/Scripts/Gui/Collections.vs Resources/Scripts/Gui/Table.vs
		Resources/Scripts/Gui/Virtualization.vs
		Resources/Scripts/Gui/Navigation.vs Resources/Scripts/Gui/Menus.vs Resources/Scripts/Gui/Dialogs.vs
		Public/VeroScriptGuiControls.h Private/VeroScriptGuiControlPaint.h Private/VeroScriptGuiControls.cpp
		Private/VeroScriptGuiControlInput.cpp Private/VeroScriptGuiAdditionalControls.cpp Private/VeroScriptGuiControlPaint.cpp
		Private/Compilation/VeroScriptGuiSource.cpp Private/Compilation/VeroScriptGuiSource.h
		Private/Compilation/VeroScriptGuiCompilerRegistration.h Private/Compilation/VeroScriptGuiCompilerRegistry.cpp
		Private/Compilation/VeroScriptGuiSourceImports.cpp Private/Compilation/VeroScriptGuiSourceImports.h
		Private/Bindings/VeroScriptGuiScriptLibrary.cpp Private/Bindings/VeroScriptGuiScriptLibrary.h
		Private/Compilation/VeroScriptGuiMarkupGeneration.cpp Private/Compilation/VeroScriptGuiMarkupGeneration.h
		Private/Compilation/VeroScriptGuiScriptExpression.cpp Private/Compilation/VeroScriptGuiScriptExpression.h
		Private/Compilation/VeroScriptGuiMarkupParser.cpp Private/Compilation/VeroScriptGuiMarkupCompiler.cpp
		Private/Compilation/VeroScriptGuiMarkupInternal.cpp Private/Compilation/VeroScriptGuiMarkupInternal.h
		Private/Compilation/VeroScriptGuiStyleSheet.cpp Public/VeroScriptGuiMarkup.h
		Private/VeroScriptGuiAnimation.cpp Public/VeroScriptGuiAnimation.h
		Private/VeroScriptGuiStyle.cpp Private/VeroScriptGuiTypes.cpp Public/VeroScriptGuiTypes.h
		Private/VeroScriptGuiEvent.cpp Private/Compilation/VeroScriptGuiEventDefinitions.cpp Public/VeroScriptGuiEvent.h
		Private/VeroScriptGuiPointer.cpp Public/VeroScriptGuiPointer.h
		Private/Tools/VeroScriptGuiArtifact.h
		Public/VeroScriptGuiStyle.h Public/VeroScriptGuiCompilation.h Public/VeroScriptGuiScript.h
		Public/VeroScriptGuiBackend.h Public/VeroScriptGuiResources.h Public/VeroScriptGuiPaint.h
		Private/Bindings/VeroScriptGuiScript.cpp Private/Bindings/VeroScriptGuiScriptBindings.cpp
		Private/Bindings/VeroScriptGuiBindingRegistry.cpp
		Private/Bindings/VeroScriptGuiScriptInternal.h
		Private/Bindings/VeroScriptGuiRuntimeBindings.cpp Private/Bindings/VeroScriptGuiStyleBindings.cpp
		Private/Bindings/VeroScriptGuiResourceBindings.cpp Private/Bindings/VeroScriptGuiPaintBindings.cpp
		Private/Bindings/VeroScriptGuiControlBindings.cpp Private/Bindings/VeroScriptGuiLifecycleBindings.cpp
		Private/Bindings/VeroScriptGuiNotificationBindings.cpp)
		get_filename_component(_vs_gui_source_path "${gui_root}/${_vs_gui_source}" ABSOLUTE)
		set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_vs_gui_source_path}")
		file(SHA256 "${_vs_gui_source_path}" _vs_gui_source_hash)
		string(APPEND _vs_gui_compilation_identity "${_vs_gui_source}:${_vs_gui_source_hash}\n")
	endforeach()
	foreach(_vs_resource Image Font)
		foreach(_vs_resource_source Public/VeroScript${_vs_resource}.h Public/VeroScript${_vs_resource}Bindings.h Private/VeroScript${_vs_resource}Bindings.cpp)
			set(_vs_resource_path "${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia/VeroScript${_vs_resource}/${_vs_resource_source}")
			set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_vs_resource_path}")
			file(SHA256 "${_vs_resource_path}" _vs_resource_hash)
			string(APPEND _vs_gui_compilation_identity "${_vs_resource}:${_vs_resource_source}:${_vs_resource_hash}\n")
		endforeach()
	endforeach()
	string(SHA256 VEROSCRIPT_GUI_COMPILATION_FINGERPRINT "${_vs_gui_compilation_identity}")
	configure_file("${gui_root}/Resources/Tools/CMake/VeroScriptGuiEmbeddedLibrary.h.in" "${output}" @ONLY)
endfunction()

# Desktop analysis hosts can use the compiler without configuring the Visual targets.
function(vs_create_gui_project_analysis_library)
	set(_multimedia "${VEROSCRIPT_MODULE_ROOT}/Modules/Multimedia")
	set(_gui "${_multimedia}/VeroScriptGui")
	set(_generated "${CMAKE_CURRENT_BINARY_DIR}/GuiAnalysisGenerated")
	vs_generate_gui_library_header("${_gui}" "${_generated}/VeroScriptGuiEmbeddedLibrary.h")
	file(SHA256 "${_gui}/Resources/Scripts/VeroScriptGui.vs" _framework_sha256)
	add_library(VeroScriptGuiProjectAnalysis STATIC
		"${_gui}/Private/Compilation/VeroScriptGuiProjectAnalysis.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiCompilation.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiCompilerRegistry.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiEventDefinitions.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiMarkupCompiler.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiMarkupGeneration.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiMarkupInternal.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiMarkupParser.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiSchema.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiScriptExpression.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiSource.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiSourceImports.cpp"
		"${_gui}/Private/Compilation/VeroScriptGuiStyleSheet.cpp"
		"${_gui}/Private/VeroScriptGuiAnimation.cpp"
		"${_gui}/Private/Bindings/VeroScriptGuiScriptLibrary.cpp"
		"${_gui}/Private/VeroScriptGuiTypes.cpp"
		"${_multimedia}/VeroScriptGraphics/Private/VeroScriptGraphicsColor.cpp")
	target_include_directories(VeroScriptGuiProjectAnalysis PUBLIC "${_gui}/Private/Compilation"
		PRIVATE "${_gui}/Private" "${_gui}/Public" "${_generated}"
		"${_multimedia}/VeroScriptGraphics/Public" "${_multimedia}/VeroScriptPlatform/Public"
		"${_multimedia}/VeroScriptImage/Public" "${_multimedia}/VeroScriptFont/Public"
		"${VEROSCRIPT_MODULE_ROOT}/Extensions/Language/Cpp/VeroScriptCpp/Public"
		"$<TARGET_PROPERTY:VeroScript,INTERFACE_INCLUDE_DIRECTORIES>"
		"$<TARGET_PROPERTY:VeroScriptPackageRuntime,INTERFACE_INCLUDE_DIRECTORIES>")
	target_compile_definitions(VeroScriptGuiProjectAnalysis PRIVATE VEROSCRIPT_GUI_ANALYSIS_COMPILER=1
		"VEROSCRIPT_GUI_FRAMEWORK_SHA256=\"${_framework_sha256}\"")
	vs_use_shared_private_headers(VeroScriptGuiProjectAnalysis)
	vs_apply_cxx_defaults(VeroScriptGuiProjectAnalysis)
	vs_set_solution_folder(VeroScriptGuiProjectAnalysis "Tools")
endfunction()

function(vs_add_gui_project_analysis target capability_definition)
	if(NOT TARGET VeroScriptGuiProjectAnalysis)
		vs_create_gui_project_analysis_library()
	endif()
	target_link_libraries(${target} PRIVATE VeroScriptGuiProjectAnalysis)
	target_compile_definitions(${target} PRIVATE "${capability_definition}=1")
endfunction()
