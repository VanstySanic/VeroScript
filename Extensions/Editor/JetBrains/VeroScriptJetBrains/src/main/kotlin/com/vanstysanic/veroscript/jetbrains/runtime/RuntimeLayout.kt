// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains.runtime

import com.intellij.execution.ExecutionException
import com.intellij.openapi.application.ApplicationManager
import com.intellij.openapi.progress.ProgressManager
import com.intellij.openapi.project.Project
import com.vanstysanic.veroscript.jetbrains.VeroScriptBundle.message
import com.vanstysanic.veroscript.jetbrains.settings.SemanticOptions
import com.vanstysanic.veroscript.jetbrains.settings.VeroScriptApplicationSettings
import com.vanstysanic.veroscript.jetbrains.settings.VeroScriptLocalSettings
import java.io.IOException
import java.nio.file.Files
import java.nio.file.InvalidPathException
import java.nio.file.Path
import java.util.Properties
import java.util.concurrent.TimeUnit

private val executableSuffix = if (System.getProperty("os.name").startsWith("Windows", true)) ".exe" else ""
private fun isExecutable(path: Path) =
	Files.isRegularFile(path) && (executableSuffix.isNotEmpty() || Files.isExecutable(path))

private open class RuntimeSelectionFailure(message: String, cause: Throwable? = null) : IllegalArgumentException(message, cause)
private class RuntimeVersionMismatch(path: Path, actual: String, required: String) :
	RuntimeSelectionFailure(message("runtime.versionMismatch", path, actual, required, message("runtime.configure")))

data class RuntimeLayout(val home: Path) {
	fun tool(name: String): Path {
		val path = home.resolve("veroscript$name$executableSuffix")
		if (!isExecutable(path)) throw RuntimeSelectionFailure(message("runtime.toolMissing", path))
		return path
	}

	val stdlib: Path get() = home.resolve("stdlib")

	private fun validateLayout() {
		tool("-lsp")
		tool("-dap")
		if (!Files.isDirectory(stdlib)) throw RuntimeSelectionFailure(message("runtime.stdlibMissing", stdlib))
		if (!Files.isDirectory(home.resolve("localization"))) throw RuntimeSelectionFailure(message("runtime.localizationMissing"))
	}

	data class Selection(val layout: RuntimeLayout, val version: String)

	companion object {
		private val requiredVersion by lazy {
			val properties = Properties()
			requireNotNull(RuntimeLayout::class.java.getResourceAsStream("/Runtime/version.properties"))
				.use(properties::load)
			requireNotNull(properties.getProperty("version"))
		}
		private val versionLine = Regex("""^VeroScript\s+(\d+\.\d+\.\d+)(?=\s|$)""")

		private fun pathCandidates(value: String) = value.splitToSequence(java.io.File.pathSeparator)
			.map { it.trim().removeSurrounding("\"") }
			.filter { it.isNotBlank() }
			.mapNotNull {
				try {
					Path.of(it).toAbsolutePath().normalize()
				}
				catch (_: InvalidPathException)
				{
					null
				}
			}
			.distinct()
			.map(::RuntimeLayout)
			.filter { isExecutable(it.home.resolve("veroscript$executableSuffix")) }

		/** Use the same version and layout policy for direct settings and every PATH candidate. */
		internal fun select(configured: Path?, path: String, required: String,
			probe: (Path) -> String = ::probeVersion): Selection {
			var firstFailure: RuntimeSelectionFailure? = null
			var firstMismatch: RuntimeSelectionFailure? = null
			val candidates = if (configured != null) sequenceOf(RuntimeLayout(configured.toAbsolutePath().normalize()))
			else pathCandidates(path)
			for (runtime in candidates) {
				ProgressManager.checkCanceled()
				try {
					val cli = runtime.tool("")
					val actual = versionLine.find(probe(cli).trimStart())?.groupValues?.get(1)
						?: message("runtime.versionUnknown")
					if (actual != required) throw RuntimeVersionMismatch(cli, actual, required)
					runtime.validateLayout()
					return Selection(runtime, actual)
				}
				catch (failure: RuntimeVersionMismatch)
				{
					if (configured != null) throw failure
					if (firstMismatch == null) firstMismatch = failure
				}
				catch (failure: RuntimeSelectionFailure)
				{
					val diagnostic = RuntimeSelectionFailure(
						message("runtime.invalid", runtime.home, failure.message.orEmpty(), message("runtime.configure")), failure)
					if (configured != null) throw diagnostic
					if (firstFailure == null) firstFailure = diagnostic
				}
			}
			throw firstMismatch ?: firstFailure ?:
				RuntimeSelectionFailure(message("runtime.pathUnavailable", required, message("runtime.configure")))
		}

		private fun probeVersion(cli: Path): String = try {
			val process = ProcessBuilder(cli.toString(), "--version")
				.redirectError(ProcessBuilder.Redirect.DISCARD).start()
			try {
				val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(5)
				while (!process.waitFor(100, TimeUnit.MILLISECONDS)) {
					ProgressManager.checkCanceled()
					if (System.nanoTime() >= deadline) throw RuntimeSelectionFailure(message("runtime.versionTimeout"))
				}
				if (process.exitValue() != 0) throw RuntimeSelectionFailure(message("runtime.versionFailed"))
				process.inputStream.use { it.readNBytes(minOf(it.available(), 4096)).toString(Charsets.UTF_8) }
			}
			finally
			{
				process.destroyForcibly()
				process.inputStream.close()
				process.outputStream.close()
			}
		}
		catch (failure: IOException)
		{
			throw RuntimeSelectionFailure(message("runtime.versionFailed"), failure)
		}

		/** Call from a background task. An explicitly blank override tests PATH instead of saved settings. */
		fun resolve(project: Project, configuredHome: String? = null): Selection {
			val configured = configuredHome ?: project.getService(VeroScriptLocalSettings::class.java).state.runtimeHome.ifBlank {
				ApplicationManager.getApplication().getService(VeroScriptApplicationSettings::class.java).state.runtimeHome
			}
			val home = configured.takeIf { it.isNotBlank() }?.let {
				try {
					val root = project.basePath?.let(Path::of)
					if (root != null) SemanticOptions.absolute(it, root)
					else Path.of(it).takeIf(Path::isAbsolute) ?: throw RuntimeSelectionFailure(message("runtime.projectDirectory"))
				}
				catch (failure: InvalidPathException)
				{
					throw RuntimeSelectionFailure(message("runtime.invalid", it, failure.reason, message("runtime.configure")), failure)
				}
			}
			return select(home, System.getenv("PATH").orEmpty(), requiredVersion)
		}

		/** Run/Debug may start on the EDT. Keep subprocess waits in cancellable modal progress there. */
		fun resolveForExecution(project: Project): RuntimeLayout = try {
			if (ApplicationManager.getApplication().isDispatchThread) {
				ProgressManager.getInstance().runProcessWithProgressSynchronously<RuntimeLayout, RuntimeException>(
					{ resolve(project).layout }, message("runtime.selecting"), true, project)
			}
			else resolve(project).layout
		}
		catch (failure: RuntimeSelectionFailure)
		{
			throw ExecutionException(failure.message.orEmpty(), failure)
		}
	}
}
