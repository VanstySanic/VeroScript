// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains

import com.vanstysanic.veroscript.jetbrains.runtime.RuntimeLayout
import com.vanstysanic.veroscript.jetbrains.VeroScriptBundle.message
import org.junit.Assert.*
import org.junit.Assume.assumeFalse
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File
import java.nio.file.Files
import java.nio.file.Path
import java.nio.file.attribute.PosixFilePermissions

class RuntimeLayoutTest {
	@get:Rule val temporary = TemporaryFolder()
	private val version = "0.5.1"
	private val windows = System.getProperty("os.name").startsWith("Windows", true)

	@Test fun discoverySkipsOlderAndIncompleteCandidatesAndAcceptsQuotedUnicodeDirectories() {
		val old = runtime("older", "0.2.1")
		val incomplete = runtime("incomplete", version, complete = false)
		val current = runtime("current 中文", version)
		val later = runtime("later", version)
		val probed = mutableListOf<Path>()
		val value = listOf("\u0000invalid", "\"\"", old, old.resolve("."), incomplete, "\"$current\"", later).joinToString(File.pathSeparator)
		val selected = RuntimeLayout.select(null, value, version) { cli ->
			probed.add(cli.parent)
			Files.readString(cli)
		}
		assertEquals(current, selected.layout.home)
		assertEquals(version, selected.version)
		assertEquals(listOf(old, incomplete, current), probed)
	}

	@Test fun anExplicitOldRuntimeReportsItsVersionWithoutProbingPath() {
		val old = runtime("pinned", "0.3.1", complete = false)
		val current = runtime("current", version)
		val failure = assertThrows(IllegalArgumentException::class.java) {
			RuntimeLayout.select(old, current.toString(), version) { cli ->
				assertEquals(old, cli.parent)
				Files.readString(cli)
			}
		}
		assertDiagnostic(failure, old, "0.3.1", version)
	}

	@Test fun aPathWithoutAMatchReportsTheFirstVersionMismatch() {
		val old = runtime("pinned", "0.2.1")
		val differentPatch = runtime("other", "0.5.10")
		val prerelease = runtime("preview", "0.5.1-beta")
		val failure = assertThrows(IllegalArgumentException::class.java) {
			RuntimeLayout.select(null, listOf(old, differentPatch, prerelease).joinToString(File.pathSeparator), version, Files::readString)
		}
		assertDiagnostic(failure, old, "0.2.1", version)
	}

	@Test fun nonexistentCandidatesReportTheRequiredVersionAndReselectionEntry() {
		val failure = assertThrows(IllegalArgumentException::class.java) {
			RuntimeLayout.select(null, temporary.root.toString(), version) { fail("Unexpected probe"); "" }
		}
		assertTrue(failure.message.orEmpty().contains(version))
		assertTrue(failure.message.orEmpty().contains(message("runtime.configure")))
	}

	@Test fun discoverySkipsNonExecutableCliOnPosix() {
		assumeFalse("POSIX executable permissions", windows)
		val disabled = runtime("disabled", version)
		Files.setPosixFilePermissions(disabled.resolve("veroscript"), PosixFilePermissions.fromString("rw-------"))
		val current = runtime("current", version)
		val selected = RuntimeLayout.select(null, listOf(disabled, current).joinToString(File.pathSeparator), version) { cli ->
			assertEquals(current, cli.parent)
			Files.readString(cli)
		}
		assertEquals(current, selected.layout.home)
	}

	private fun runtime(name: String, version: String, complete: Boolean = true): Path {
		val home = temporary.newFolder(name).toPath()
		val tools = if (complete) listOf("", "-lsp", "-dap") else listOf("")
		for (tool in tools) {
			val file = home.resolve("veroscript$tool" + if (windows) ".exe" else "")
			Files.writeString(file, "VeroScript $version (bytecode 0.5.1) [fixture]\n")
			if (!windows) Files.setPosixFilePermissions(file, PosixFilePermissions.fromString("rwx------"))
		}
		if (complete) {
			Files.createDirectory(home.resolve("stdlib"))
			Files.createDirectory(home.resolve("localization"))
		}
		return home
	}

	private fun assertDiagnostic(failure: Exception, home: Path, actual: String, required: String) {
		val diagnostic = failure.message.orEmpty()
		assertTrue(diagnostic, diagnostic.contains(home.toString()))
		assertTrue(diagnostic, diagnostic.contains(actual))
		assertTrue(diagnostic, diagnostic.contains(required))
		assertTrue(diagnostic, diagnostic.contains(message("runtime.configure")))
	}
}
