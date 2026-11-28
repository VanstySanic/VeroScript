// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains.debug

import com.google.gson.JsonElement
import org.eclipse.lsp4j.debug.Capabilities

/** Native DAP extensions. Missing capabilities are deliberately unsupported. */
class VeroScriptDapCapabilities : Capabilities() {
	var veroscriptSupportsDomainAttach = false
	// A string such as "true" is not an explicit JSON capability opt-in.
	var veroscriptSupportsPreparedLaunch: JsonElement? = null
	var veroscriptSupportsPreparedProgramAttach: JsonElement? = null
	fun supportsPreparedLaunch() = explicitTrue(veroscriptSupportsPreparedLaunch)
	fun supportsPreparedProgramAttach() = explicitTrue(veroscriptSupportsPreparedProgramAttach)
	private fun explicitTrue(value: JsonElement?) = value?.takeIf { it.isJsonPrimitive && it.asJsonPrimitive.isBoolean }?.asBoolean == true
}

class DomainDebugInfo {
	var veroscriptHostId: String? = null
	var veroscriptDomainId: String? = null
	var veroscriptProgramId: String? = null
	var veroscriptTargetName: String? = null
	var veroscriptSourceRevision: String? = null
	var veroscriptBindingRevision: String? = null
	var veroscriptSources: List<DomainDebugSource> = emptyList()
	var veroscriptCanPause = false
	var veroscriptCanStep = false
	var veroscriptCanEvaluate = false
	var veroscriptCanUseConditionalBreakpoints = false
	var veroscriptCanSetVariable = false
	var veroscriptCanTerminate = false
}

class DomainDebugSource {
	var path: String? = null
	var version: String? = null
}
