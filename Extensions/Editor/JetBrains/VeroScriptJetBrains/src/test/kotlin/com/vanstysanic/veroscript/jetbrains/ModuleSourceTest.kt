// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains

import com.google.gson.Gson
import com.google.gson.JsonObject
import com.vanstysanic.veroscript.jetbrains.language.VeroScriptFileType
import com.vanstysanic.veroscript.jetbrains.lsp.ModuleSourceParams
import com.vanstysanic.veroscript.jetbrains.lsp.VeroScriptModuleSourceServer
import com.vanstysanic.veroscript.jetbrains.lsp.VeroScriptModuleSources
import org.eclipse.lsp4j.InitializeResult
import org.eclipse.lsp4j.ServerCapabilities
import org.eclipse.lsp4j.jsonrpc.Endpoint
import org.eclipse.lsp4j.jsonrpc.services.ServiceEndpoints
import org.junit.Assert.*
import org.junit.Test
import java.util.concurrent.CompletableFuture

class ModuleSourceTest {
	@Test fun wireContractPreservesTheExactUri() {
		val methods = ServiceEndpoints.getSupportedMethods(VeroScriptModuleSourceServer::class.java)
		assertTrue("veroscript/moduleSource" in methods)
		assertTrue("initialize" in methods)
		assertEquals(mapOf("veroscriptModuleEnvironment" to mapOf("dynamicModuleSources" to true)),
			VeroScriptModuleSources().clientCapabilities())
		val endpoint = object : Endpoint {
			override fun request(method: String, parameter: Any?): CompletableFuture<Any> {
				assertEquals("veroscript/moduleSource", method)
				val json = Gson().toJsonTree(parameter).asJsonObject
				assertEquals(setOf("uri"), json.keySet())
				assertEquals(uri, json["uri"].asString)
				return CompletableFuture.completedFuture(response())
			}

			override fun notify(method: String, parameter: Any?) = error("Unexpected notification: $method")
		}
		val server = ServiceEndpoints.toServiceObject(endpoint, VeroScriptModuleSourceServer::class.java)
		assertEquals(response(), server.moduleSource(ModuleSourceParams(uri)).join())
	}

	@Test fun dynamicSourcesValidateTheSnapshotBeforeReusingAReadOnlyFile() {
		val sources = VeroScriptModuleSources()
		val initialization = dynamicInitialization()
		sources.initialized(initialization)
		val file = requireNotNull(sources.resolve(uri, initialization) {
			assertEquals(uri, it.uri)
			response()
		})
		assertEquals("绑定", file.name)
		assertEquals(VeroScriptFileType, file.assignedFileType)
		assertFalse(file.isWritable)
		assertEquals(sourceText, file.content.toString())
		assertSame(file, sources.resolve(uri, initialization) { response() })
		val otherProject = uri.replace("Reader", "Other")
		val otherFile = sources.resolve(otherProject, initialization) { response(otherProject, "F:/Other + & 工程") }
		assertNotNull(otherFile)
		assertNotSame(file, otherFile)
		assertNull(sources.resolve(uri, initialization) { null })
		for ((field, mismatch) in listOf("uri" to otherProject, "project" to "F:/Other", "generation" to "other",
			"compileFingerprint" to "other", "languageId" to "plaintext", "readOnly" to "true")) {
			assertNull(field, sources.resolve(uri, initialization) { response().apply { addProperty(field, mismatch) } })
		}
	}

	@Test fun delayedAndExpiredResultsCannotCrossConnections() {
		val sources = VeroScriptModuleSources()
		val first = dynamicInitialization()
		val second = dynamicInitialization()
		assertFalse(sources.supportsDynamicModuleSources)
		sources.initialized(first)
		assertTrue(sources.supportsDynamicModuleSources)
		assertNull(sources.resolve(uri, first) {
			sources.stopped()
			assertFalse(sources.supportsDynamicModuleSources)
			sources.initialized(second)
			response()
		})
		assertNull(sources.resolve(uri, first) { error("Old connection was reused") })
		assertNull(sources.resolve(uri, second) { null })
		val currentUri = uri.replace("snapshot=1", "snapshot=2")
		assertNotNull(sources.resolve(currentUri, second) { response(currentUri) })
	}

	@Test fun fixedSnapshotsAndServersWithoutSupportAreDistinguished() {
		val sources = VeroScriptModuleSources()
		val unsupported = InitializeResult(ServerCapabilities())
		sources.initialized(unsupported)
		assertNull(sources.resolve(uri, unsupported) { error("Missing capability was ignored") })
		val fixed = initialization(JsonObject().apply { addProperty("compileFingerprint", "fingerprint") })
		sources.initialized(fixed)
		assertFalse(sources.supportsDynamicModuleSources)
		assertNull(sources.resolve(uri, fixed) { error("Dynamic URI sent to a fixed environment") })
		val fixedUri = uri.substringBefore('?')
		assertNotNull(sources.resolve(fixedUri, fixed) {
			response(fixedUri).apply {
				remove("project")
				remove("generation")
			}
		})
		val dynamic = dynamicInitialization()
		sources.initialized(dynamic)
		for (invalid in listOf(fixedUri, "$uri&session=duplicate", uri.replace("%20", "%EE%"), "file:///F:/file.vs")) {
			assertNull(invalid, sources.resolve(invalid, dynamic) { error("Unexpected source request") })
		}
	}

	private fun dynamicInitialization() = initialization(JsonObject().apply { addProperty("dynamicModuleSources", true) })

	private fun initialization(moduleEnvironment: JsonObject) = InitializeResult(ServerCapabilities().apply {
		moduleEnvironment.addProperty("moduleSourceMethod", "veroscript/moduleSource")
		experimental = JsonObject().apply { add("veroscriptModuleEnvironment", moduleEnvironment) }
	})

	private fun response(sourceUri: String = uri, projectRoot: String = project) = JsonObject().apply {
		addProperty("uri", sourceUri)
		addProperty("compileFingerprint", "fingerprint")
		addProperty("project", projectRoot)
		addProperty("generation", "ready")
		addProperty("readOnly", true)
		addProperty("languageId", "veroscript")
		addProperty("text", sourceText)
	}

	private companion object {
		const val project = "F:/Reader + & 工程"
		const val uri = "veroscript-module:/pkg/%E7%BB%91%E5%AE%9A?" +
			"project=F:/Reader%20%2B%20%26%20%E5%B7%A5%E7%A8%8B&generation=ready&compileFingerprint=fingerprint&snapshot=1&session=one"
		const val sourceText = "int value = 42;\n"
	}
}
