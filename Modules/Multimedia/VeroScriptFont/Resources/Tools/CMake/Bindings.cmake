# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

set(VEROSCRIPT_Font_BINDINGS_BUILT OFF)
if(VEROSCRIPT_VISUAL_SCRIPT_BINDINGS OR VEROSCRIPT_GUI_SCRIPTING)
	vs_select_source_core(VS_VEROSCRIPT_NATIVE_VERSION _vs_resource_core)
	add_library(VeroScriptFontBindings STATIC Private/VeroScriptFontBindings.cpp)
	add_library(VeroScript::FontBindings ALIAS VeroScriptFontBindings)
	target_link_libraries(VeroScriptFontBindings PUBLIC VeroScriptFont "$<BUILD_INTERFACE:${_vs_resource_core}>" "$<INSTALL_INTERFACE:VeroScript::Core>")
	set_target_properties(VeroScriptFontBindings PROPERTIES POSITION_INDEPENDENT_CODE ON EXPORT_NAME FontBindings)
	vs_apply_cxx_defaults(VeroScriptFontBindings)
	install(TARGETS VeroScriptFontBindings EXPORT VeroScriptFontBindingsTargets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT VeroScriptFontBindings)
	install(EXPORT VeroScriptFontBindingsTargets NAMESPACE VeroScript:: DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/VeroScriptFont" COMPONENT VeroScriptFontBindings)
	install(FILES Public/VeroScriptFontBindings.h DESTINATION include/VeroScriptVisual COMPONENT VeroScriptFontBindings)
	set(VEROSCRIPT_Font_BINDINGS_BUILT ON)
endif()
