// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains.lsp

import com.intellij.openapi.Disposable
import com.intellij.openapi.application.ApplicationManager
import com.intellij.openapi.components.Service
import com.intellij.openapi.project.Project
import com.intellij.platform.lsp.api.LspServerManager
import com.intellij.platform.lsp.api.LspServerSupportProvider
import com.vanstysanic.veroscript.jetbrains.runtime.RuntimeLayout
import com.vanstysanic.veroscript.jetbrains.settings.VeroScriptProjectSettings
import java.util.concurrent.atomic.AtomicLong

/** Discovery and version probing never run on the editor thread. */
@Service(Service.Level.PROJECT)
class VeroScriptLspStartup(private val project: Project) : Disposable {
	private val epoch = AtomicLong()
	private val running = AtomicLong()
	@Volatile private var readyRuntime: RuntimeLayout? = null

	fun request(starter: LspServerSupportProvider.LspServerStarter) {
		val existing = readyRuntime
		if (existing != null) {
			starter.ensureServerStarted(VeroScriptLspDescriptor(project, existing))
			return
		}
		val ticket = epoch.get() + 1
		if (!running.compareAndSet(0, ticket)) return
		ApplicationManager.getApplication().executeOnPooledThread {
			val result = runCatching {
				val runtime = RuntimeLayout.resolve(project).layout
				if (!project.isDisposed && epoch.get() + 1 == ticket) {
					project.getService(VeroScriptDependencyWatcher::class.java).refresh(runtime)
				}
				runtime
			}
			ApplicationManager.getApplication().invokeLater {
				running.compareAndSet(ticket, 0)
				if (project.isDisposed || epoch.get() + 1 != ticket || !VeroScriptProjectSettings.get(project).state.enabled) return@invokeLater
				result.fold({ runtime ->
					readyRuntime = runtime
					// The callback starter only collects descriptors during fileOpened.
					LspServerManager.getInstance(project)
						.ensureServerStarted(VeroScriptLspProvider::class.java, VeroScriptLspDescriptor(project, runtime))
				}, { project.getService(VeroScriptLspStatus::class.java).configurationError(it as? Exception ?: RuntimeException(it)) })
			}
		}
	}

	fun invalidate() {
		epoch.incrementAndGet()
		readyRuntime = null
		running.set(0)
	}
	override fun dispose() { invalidate() }
}
