// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains

import com.intellij.execution.process.ProcessEvent
import com.intellij.execution.process.ProcessListener
import com.intellij.execution.process.ProcessOutputType
import com.intellij.openapi.util.Key
import com.intellij.testFramework.TestApplicationManager
import com.vanstysanic.veroscript.jetbrains.lsp.VeroScriptLspDescriptor
import com.vanstysanic.veroscript.jetbrains.runtime.RuntimeLayout
import org.eclipse.lsp4j.*
import org.eclipse.lsp4j.launch.LSPLauncher
import org.eclipse.lsp4j.services.LanguageClient
import org.eclipse.lsp4j.services.LanguageServer
import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.BeforeClass
import org.junit.Test
import java.io.OutputStreamWriter
import java.io.PipedInputStream
import java.io.PipedOutputStream
import java.net.URI
import java.nio.file.Files
import java.nio.file.Path
import java.util.concurrent.CompletableFuture
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit

/** Exercises Rider's process-handler bridge rather than launching a raw ProcessBuilder pipe. */
class LspSynchronizationTest {
	@Test fun sdkTransportClearsIncompleteFunctionDiagnosticsAfterCodeActions() {
		val home = System.getenv("VEROSCRIPT_TEST_RUNTIME")
		assumeTrue("Set VEROSCRIPT_TEST_RUNTIME for the SDK process transport", !home.isNullOrBlank())
		withRiderFolderProject("vero Rider LSP 空格 ") { project, directory ->
			val file = directory.resolve("test.vs")
			val descriptor = VeroScriptLspDescriptor(project, RuntimeLayout(Path.of(home)))
			withServer(descriptor) { server, reports ->
				val uri = file.toUri().toString()
				val identifier = TextDocumentIdentifier(uri)
				val prefix = "// 😀 Unicode and a large formatted result exercise UTF-8 chunk boundaries.\n" +
					"// " + "formatted data ".repeat(1200) + "\npublic static class A final { const int a=100; }\n"
				val suffix = "\nint main(){print(A::a);}\n"
				var version = 1
				var source = prefix + suffix
				Files.writeString(file, source)
				server.textDocumentService.didOpen(DidOpenTextDocumentParams(TextDocumentItem(uri, "veroscript", version, source)))
				val initialDeadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10)
				while (true) {
					val report = reports.poll(maxOf(0, initialDeadline - System.nanoTime()), TimeUnit.NANOSECONDS)
					assertNotNull("Missing initial diagnostics for version $version", report)
					if (report.version == version) break
				}
				for (body in listOf("void t", "void t(", "void t()", "void t(){", "void t(){}", "void t()\n{\n}")) {
					source = prefix + body + suffix
					server.textDocumentService.didChange(DidChangeTextDocumentParams(VersionedTextDocumentIdentifier(uri, ++version),
						listOf(TextDocumentContentChangeEvent(source))))
					val actions = server.textDocumentService.codeAction(CodeActionParams(identifier,
						Range(Position(3, 0), Position(3, 0)), CodeActionContext(emptyList())))
					val tokens = server.textDocumentService.semanticTokensFull(SemanticTokensParams(identifier))
					assertNotNull(actions.get(10, TimeUnit.SECONDS))
					assertNotNull(tokens.get(10, TimeUnit.SECONDS))
					if (body.endsWith('}')) {
						val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10)
						while (true) {
							val report = reports.poll(maxOf(0, deadline - System.nanoTime()), TimeUnit.NANOSECONDS)
							assertNotNull("Missing diagnostics for completed function version $version", report)
							if (report.version == version) {
								assertTrue(report.toString(), report.diagnostics.none { it.severity == DiagnosticSeverity.Error })
								break
							}
						}
					}
				}
				// Rider cancels obsolete requests while typing; completed frames must still be consumed.
				repeat(24) { step ->
					source = prefix + (if (step % 2 == 0) "void t"
					else "void t(){}") + suffix
					server.textDocumentService.didChange(DidChangeTextDocumentParams(VersionedTextDocumentIdentifier(uri, ++version),
						listOf(TextDocumentContentChangeEvent(source))))
					server.textDocumentService.codeAction(CodeActionParams(identifier,
						Range(Position(3, 0), Position(3, 0)), CodeActionContext(emptyList()))).cancel(true)
					server.textDocumentService.semanticTokensFull(SemanticTokensParams(identifier)).cancel(true)
				}
				assertNotNull(server.textDocumentService.semanticTokensFull(SemanticTokensParams(identifier)).get(10, TimeUnit.SECONDS))
				while (true) {
					val report = reports.poll(10, TimeUnit.SECONDS)
					assertNotNull("Missing diagnostics after cancelled requests", report)
					if (report.version == version) {
						assertTrue(report.toString(), report.diagnostics.none { it.severity == DiagnosticSeverity.Error })
						break
					}
				}
			}
		}
	}

	@Test fun sdkTransportRefreshesOpenImporterFromUnsavedMarkupAndRestoresDiskOnClose() {
		val home = System.getenv("VEROSCRIPT_TEST_RUNTIME")
		assumeTrue("Set VEROSCRIPT_TEST_RUNTIME to the matching LSP candidate", !home.isNullOrBlank())
		withRiderFolderProject("vero Rider markup 空格 ") { project, directory ->
			val markup = directory.resolve("page.vswml")
			val importer = directory.resolve("importer.vs")
			// Use the native overlay protocol fixture to exercise sync without a GUI package install.
			val onDisk = "export int old_value(){return 1;}\n"
			val updated = "// unsaved definition\n" + onDisk.replace("old_value", "next_value")
			val script = "import \"page.vswml\";\nint read(){return next_value();}\n"
			val markupId = TextDocumentIdentifier(markup.toUri().toString())
			val importerId = TextDocumentIdentifier(importer.toUri().toString())
			Files.writeString(markup, onDisk)
			Files.writeString(importer, script)
			val descriptor = VeroScriptLspDescriptor(project, RuntimeLayout(Path.of(home)))
			val initialize = descriptor.createInitializeParams()
			assertTrue(initialize.workspaceFolders.orEmpty().any { Path.of(URI.create(it.uri)) == directory })
			withServer(descriptor, initialize) { server, reports ->
				val documents = server.textDocumentService
				documents.didOpen(DidOpenTextDocumentParams(TextDocumentItem(markupId.uri, "veroscript-gui-markup", 1, onDisk)))
				documents.didOpen(DidOpenTextDocumentParams(TextDocumentItem(importerId.uri, "veroscript", 1, script)))
				val missing: (List<Diagnostic>) -> Boolean = { items ->
					items.any { it.severity == DiagnosticSeverity.Error && "next_value" in it.message }
				}
				awaitDiagnostics(reports, importerId, missing)
				documents.didChange(DidChangeTextDocumentParams(VersionedTextDocumentIdentifier(markupId.uri, 2),
					listOf(TextDocumentContentChangeEvent(updated))))
				awaitDiagnostics(reports, importerId) { items -> items.none { it.severity == DiagnosticSeverity.Error } }
				val symbol = Position(1, script.lineSequence().elementAt(1).indexOf("next_value"))
				val definition = DefinitionParams(importerId, symbol)
				val location = documents.definition(definition).get(10, TimeUnit.SECONDS).left.single()
				assertEquals(markup, Path.of(URI.create(location.uri)))
				assertEquals(Position(1, "export ".length), location.range.start)
				val options = FormattingOptions(4, true)
				val position = Position(1, updated.lineSequence().elementAt(1).indexOf(';') + 1)
				assertTrue(documents.formatting(DocumentFormattingParams(markupId, options)).get(10, TimeUnit.SECONDS).isEmpty())
				assertTrue(documents.rangeFormatting(DocumentRangeFormattingParams(markupId, options,
					Range(Position(1, 0), position))).get(10, TimeUnit.SECONDS).isEmpty())
				assertTrue(documents.onTypeFormatting(DocumentOnTypeFormattingParams(markupId, options, position, ";"))
					.get(10, TimeUnit.SECONDS).isEmpty())
				assertEquals(onDisk, Files.readString(markup))
				documents.didClose(DidCloseTextDocumentParams(markupId))
				awaitDiagnostics(reports, importerId, missing)
				assertTrue(documents.definition(definition).get(10, TimeUnit.SECONDS).left.isEmpty())
				assertEquals(onDisk, Files.readString(markup))
			}
		}
	}

	private fun awaitDiagnostics(reports: LinkedBlockingQueue<PublishDiagnosticsParams>,
		file: TextDocumentIdentifier, accepts: (List<Diagnostic>) -> Boolean) {
		val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(30)
		while (true) {
			val report = requireNotNull(reports.poll(maxOf(0, deadline - System.nanoTime()), TimeUnit.NANOSECONDS)) {
				"Missing expected diagnostics for ${file.uri}"
			}
			if (report.uri == file.uri && accepts(report.diagnostics)) {
				assertEquals(1, report.version)
				return
			}
		}
	}

	private fun withServer(descriptor: VeroScriptLspDescriptor,
		initialize: InitializeParams = descriptor.createInitializeParams(),
		test: (LanguageServer, LinkedBlockingQueue<PublishDiagnosticsParams>) -> Unit) {
		val handler = descriptor.startServerProcess()
		val output = PipedOutputStream()
		val input = PipedInputStream(output)
		val writer = OutputStreamWriter(output, Charsets.UTF_8)
		val reports = LinkedBlockingQueue<PublishDiagnosticsParams>()
		handler.addProcessListener(object : ProcessListener {
			override fun onTextAvailable(event: ProcessEvent, outputType: Key<*>) {
				if (ProcessOutputType.isStdout(outputType)) {
					writer.write(event.text)
					writer.flush()
				}
			}
		})
		val client = object : LanguageClient {
			override fun telemetryEvent(value: Any?) {}
			override fun publishDiagnostics(params: PublishDiagnosticsParams) { reports.offer(params) }
			override fun showMessage(params: MessageParams) {}
			override fun logMessage(params: MessageParams) {}
			override fun showMessageRequest(params: ShowMessageRequestParams) = CompletableFuture.completedFuture<MessageActionItem>(null)
			override fun registerCapability(params: RegistrationParams) = CompletableFuture.completedFuture<Void>(null)
			override fun configuration(params: ConfigurationParams): CompletableFuture<List<Any>> =
				CompletableFuture.completedFuture(params.items.map { emptyMap<String, Any>() })
		}
		val launcher = LSPLauncher.createClientLauncher(client, input, requireNotNull(handler.processInput))
		val listener = launcher.startListening()
		handler.startNotify()
		val server = launcher.remoteProxy
		try {
			server.initialize(initialize).get(10, TimeUnit.SECONDS)
			server.initialized(InitializedParams())
			test(server, reports)
			server.shutdown().get(5, TimeUnit.SECONDS)
			server.exit()
			assertTrue(handler.waitFor(5000))
			assertEquals(0, handler.exitCode)
		}
		finally
		{
			if (!handler.isProcessTerminated) handler.destroyProcess()
			handler.waitFor(5000)
			listener.cancel(true)
			writer.close()
			input.close()
		}
	}

	companion object {
		@JvmStatic @BeforeClass fun initializeApplication() { TestApplicationManager.getInstance() }
	}
}
