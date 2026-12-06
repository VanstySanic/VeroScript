// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains.lsp

import com.google.gson.JsonObject
import com.google.gson.JsonPrimitive
import com.intellij.testFramework.LightVirtualFile
import com.vanstysanic.veroscript.jetbrains.language.VeroScriptFileType
import org.eclipse.lsp4j.InitializeResult
import org.eclipse.lsp4j.jsonrpc.services.JsonRequest
import org.eclipse.lsp4j.services.LanguageServer
import java.lang.ref.WeakReference
import java.net.URI
import java.net.URLDecoder
import java.util.concurrent.CompletableFuture

internal const val MODULE_SOURCE_SCHEME = "veroscript-module:"
private const val MODULE_ENVIRONMENT = "veroscriptModuleEnvironment"
private const val DYNAMIC_SOURCES = "dynamicModuleSources"
private const val MODULE_SOURCE_METHOD = "veroscript/moduleSource"

internal interface VeroScriptModuleSourceServer : LanguageServer {
	@JsonRequest(MODULE_SOURCE_METHOD, useSegment = false)
	fun moduleSource(params: ModuleSourceParams): CompletableFuture<JsonObject?>
}

internal data class ModuleSourceParams(val uri: String)

internal class VeroScriptModuleSourceFile(name: String, text: String) : LightVirtualFile(name, VeroScriptFileType, text) {
	init {
		// Module names may lack the normal VeroScript extension.
		setFileType(VeroScriptFileType)
		isWritable = false
	}
}

internal class VeroScriptModuleSources {
	@Volatile private var connection: Connection? = null

	val supportsDynamicModuleSources: Boolean get() = connection?.dynamic == true

	fun clientCapabilities() = mapOf(MODULE_ENVIRONMENT to mapOf(DYNAMIC_SOURCES to true))

	fun initialized(result: InitializeResult) {
		connection = result.moduleSourceCapability()?.let { Connection(result, it) }
	}

	fun stopped() {
		connection = null
	}

	fun resolve(uri: String, initialization: InitializeResult, request: (ModuleSourceParams) -> JsonObject?): VeroScriptModuleSourceFile? {
		val current = connection?.takeIf { it.initialization === initialization } ?: return null
		val target = current.target(uri) ?: return null
		val source = request(ModuleSourceParams(uri)) ?: return null
		if (connection !== current || source.string("uri") != uri || source.string("languageId") != "veroscript" ||
			source.get("readOnly") != JsonPrimitive(true) || source.string("compileFingerprint") != target.fingerprint ||
			source.get("project") != target.project?.let(::JsonPrimitive) ||
			source.get("generation") != target.generation?.let(::JsonPrimitive)) return null
		val text = source.string("text") ?: return null
		// Revalidate on every resolution. The weak cache only reuses editor file identity.
		return current.file(uri, target.name, text).takeIf { connection === current }
	}

	private class Connection(val initialization: InitializeResult, private val capability: JsonObject) {
		val dynamic = capability.get(DYNAMIC_SOURCES) == JsonPrimitive(true)
		private val files = LinkedHashMap<String, WeakReference<VeroScriptModuleSourceFile>>(16, 0.75f, true)

		fun target(uri: String): ModuleSourceTarget? {
			if (!uri.startsWith(MODULE_SOURCE_SCHEME) || uri.length > 4096) return null
			val parsed = try {
				URI.create(uri)
			}
			catch (_: IllegalArgumentException)
			{
				return null
			}
			if (parsed.rawAuthority != null || parsed.rawFragment != null) return null
			val name = parsed.path?.substringAfterLast('/')?.takeIf(String::isNotEmpty) ?: return null
			if (!dynamic) {
				val fingerprint = capability.string("compileFingerprint")?.takeIf(String::isNotEmpty) ?: return null
				return if (parsed.rawQuery == null) ModuleSourceTarget(name, fingerprint) else null
			}
			// Decode individual query values only for response validation. Keep the request URI byte-for-byte.
			val fields = mutableMapOf<String, String>()
			for (field in parsed.rawQuery?.split('&') ?: return null) {
				val equals = field.indexOf('=')
				if (equals <= 0 || equals == field.lastIndex) return null
				val key = field.substring(0, equals)
				val value = URLDecoder.decode(field.substring(equals + 1), Charsets.UTF_8)
				if (fields.put(key, value) != null) return null
			}
			val project = fields["project"] ?: return null
			val generation = fields["generation"] ?: return null
			val fingerprint = fields["compileFingerprint"] ?: return null
			if ("snapshot" !in fields || "session" !in fields) return null
			return ModuleSourceTarget(name, fingerprint, project, generation)
		}

		@Synchronized
		fun file(uri: String, name: String, text: String): VeroScriptModuleSourceFile {
			files[uri]?.get()?.takeIf { it.content == text }?.let { return it }
			return VeroScriptModuleSourceFile(name, text).also {
				files[uri] = WeakReference(it)
				if (files.size > 128) files.remove(files.keys.first())
			}
		}
	}

	private data class ModuleSourceTarget(val name: String, val fingerprint: String, val project: String? = null, val generation: String? = null)
}

internal fun InitializeResult.supportsDynamicModuleSources() = moduleSourceCapability()?.get(DYNAMIC_SOURCES) == JsonPrimitive(true)

private fun InitializeResult.moduleSourceCapability(): JsonObject? {
	val capability = (capabilities.experimental as? JsonObject)?.get(MODULE_ENVIRONMENT) as? JsonObject
	return capability?.takeIf { it.string("moduleSourceMethod") == MODULE_SOURCE_METHOD }
}

private fun JsonObject.string(key: String): String? = (get(key) as? JsonPrimitive)?.takeIf(JsonPrimitive::isString)?.asString
