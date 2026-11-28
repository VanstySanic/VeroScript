// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains

import com.google.gson.JsonElement
import com.google.gson.JsonNull
import com.google.gson.JsonObject
import com.google.gson.JsonPrimitive
import com.intellij.openapi.application.ApplicationManager
import com.intellij.openapi.progress.util.ProgressIndicatorBase
import com.intellij.openapi.project.Project
import com.intellij.testFramework.TestApplicationManager
import com.vanstysanic.veroscript.jetbrains.run.VeroScriptConfigurationType
import com.vanstysanic.veroscript.jetbrains.run.VeroScriptRunConfiguration
import com.vanstysanic.veroscript.jetbrains.run.VeroScriptRunOptions
import com.vanstysanic.veroscript.jetbrains.settings.VeroScriptProjectSettings
import org.junit.Assert.*
import org.junit.BeforeClass
import org.junit.Test
import java.lang.reflect.Proxy
import java.nio.file.Path
import java.util.concurrent.TimeUnit

class PreparedDebugTest {
	@Test fun matchingCapabilitiesSendOnlyIdentityAndKeepTheHostAlive() {
		for (mode in VeroScriptRunOptions.preparedModes) withFixture(mode, "supported") { fixture ->
			fixture.start()
			assertTrue(fixture.errors.toString(), fixture.errors.isEmpty())
			val request = fixture.host.requests.single { it["command"].asString in targets }
			val launch = mode == "preparedLaunch"
			assertEquals(if (launch) "launch" else "attach", request["command"].asString)
			val arguments = request["arguments"].asJsonObject
			assertEquals(setOf(if (launch) "launchMode" else "attachMode", "ownerId", "programId"), arguments.keySet())
			assertEquals(if (launch) "prepared" else "program", arguments[if (launch) "launchMode" else "attachMode"].asString)
			assertEquals("host", arguments["ownerId"].asString)
			assertEquals("program-1", arguments["programId"].asString)
			assertEquals("program-1", fixture.process.domainInfo!!.veroscriptProgramId)
			assertTrue(fixture.output.toString(), fixture.output.any { "host" in it && "program-1" in it })
			fixture.process.stop()
			await { fixture.process.processHandler.isProcessTerminated }
			assertDisconnect(fixture)
			assertTrue(fixture.errors.toString(), fixture.errors.isEmpty())
		}
	}

	@Test fun absentFalseMismatchedAndNonBooleanCapabilitiesNeverSendATargetRequest() {
		val unsupported = listOf(null, JsonPrimitive(false), JsonPrimitive("true"), JsonPrimitive(1), JsonNull.INSTANCE, JsonObject())
		for (mode in VeroScriptRunOptions.preparedModes) for ((index, capability) in unsupported.withIndex()) {
			withFixture(mode, "unsupported-$index", capability) { fixture ->
				// A different prepared capability and legacy domain support cannot authorize this request.
				if (mode == "preparedLaunch") {
					fixture.host.preparedAttachCapability = JsonPrimitive(true)
				}
				else
				{
					fixture.host.preparedLaunchCapability = JsonPrimitive(true)
				}
				fixture.start()
				await { fixture.process.processHandler.isProcessTerminated && fixture.errors.isNotEmpty() }
				assertFalse(fixture.host.requests.any { it["command"].asString in targets + "configurationDone" })
				assertDisconnect(fixture)
			}
		}
	}

	@Test fun rejectedOwnerAndProgramIdsDisconnectWithoutAnyLoadingFallback() {
		for (mode in VeroScriptRunOptions.preparedModes) for (badOwner in listOf(true, false)) {
			withFixture(mode, "rejected-$badOwner", ownerId = if (badOwner) "wrong-owner" else "host",
				programId = if (badOwner) "program-1" else "wrong-program") { fixture ->
				fixture.start()
				await { fixture.process.processHandler.isProcessTerminated && fixture.errors.isNotEmpty() }
				assertEquals(1, fixture.host.requests.count { it["command"].asString in targets })
				assertFalse(fixture.host.requests.any { it["command"].asString == "configurationDone" })
				assertDisconnect(fixture)
			}
		}
	}

	@Test fun missingOrMismatchedReturnedIdentityCannotBecomeAnActiveSession() {
		for (mode in VeroScriptRunOptions.preparedModes) for (fault in listOf("owner", "program", "missing-program")) {
			withFixture(mode, "response-$fault") { fixture ->
				when (fault) {
					"owner" -> fixture.host.returnedHostId = "other-host"
					"program" -> fixture.host.returnedProgramId = "other-program"
					else -> fixture.host.returnedProgramId = null
				}
				fixture.start()
				await { fixture.process.processHandler.isProcessTerminated && fixture.errors.isNotEmpty() }
				assertNull(fixture.process.domainInfo)
				assertFalse(fixture.host.requests.any { it["command"].asString == "configurationDone" })
				assertEquals(1, fixture.host.requests.count { it["command"].asString in targets })
				assertDisconnect(fixture)
			}
		}
	}

	@Test fun cancellationDuringPreparationReleasesTheDebuggerWithoutTerminatingTheHost() {
		for (mode in VeroScriptRunOptions.preparedModes) withFixture(mode, "cancel") { fixture ->
			fixture.host.holdTarget = true
			val indicator = ProgressIndicatorBase()
			val running = fixture.startAsync(indicator)
			await { fixture.host.isTargetHeld }
			indicator.cancel()
			running.get(5, TimeUnit.SECONDS)
			await { fixture.process.processHandler.isProcessTerminated }
			assertDisconnect(fixture)
			assertFalse(fixture.host.requests.any { it["command"].asString == "configurationDone" })
			assertEquals(1, fixture.host.requests.count { it["command"].asString in targets })
		}
	}

	@Test fun preparedSessionsRespectHostCapabilitiesAndCoroutineEventsPreserveTheStop() {
		for (mode in VeroScriptRunOptions.preparedModes) withFixture(mode, "lifecycle") { fixture ->
			fixture.host.stopDuringAttach = true
			fixture.start()
			await { fixture.positions.get() == 1 }
			assertTrue(fixture.process.canEvaluate)
			assertTrue(fixture.process.canSetVariable)
			fixture.process.breakpointHandlers.single().registerBreakpoint(DomainDebugTest.point(3, conditional = true))
			await { fixture.verified.get() == 1 }
			fixture.host.event("veroscriptCoroutine", """{"id":"18446744073709551615","threadId":1,"state":"yielded"}""")
			fixture.process.server.threads().get(5, TimeUnit.SECONDS)
			assertTrue(fixture.process.isCurrent(1))
			assertEquals(1, fixture.positions.get())
			fixture.process.startStepOver(null)
			await { fixture.host.requests.any { it["command"].asString == "next" } && fixture.resumed.get() > 0 }
			assertFalse(fixture.process.processHandler.isProcessTerminated)
			assertTrue(fixture.errors.toString(), fixture.errors.isEmpty())
		}
	}

	@Test fun disabledHostOperationsAndConnectionLossKeepTheExistingLifecycleRules() {
		for (mode in VeroScriptRunOptions.preparedModes) withFixture(mode, "disabled-operations", enableOperations = false) { fixture ->
			fixture.start()
			assertFalse(fixture.process.canEvaluate)
			assertFalse(fixture.process.canSetVariable)
			fixture.process.startPausing()
			fixture.host.event("stopped", """{"reason":"pause","threadId":1}""")
			await { fixture.positions.get() == 1 }
			fixture.process.startStepInto(null)
			fixture.process.breakpointHandlers.single().registerBreakpoint(DomainDebugTest.point(3, conditional = true))
			await { fixture.invalid.get() > 0 }
			assertFalse(fixture.host.requests.any { it["command"].asString in setOf("pause", "next", "stepIn", "stepOut") })
			assertFalse(fixture.process.processHandler.isProcessTerminated)
			fixture.host.dropConnection()
			await { fixture.process.processHandler.isProcessTerminated }
			assertEquals(1, fixture.process.processHandler.exitCode)
		}
	}

	@Test fun preparedConfigurationRejectsOverridesAndIdentityCannotSelectLegacyLoading() {
		for (mode in VeroScriptRunOptions.preparedModes) {
			val configuration = configuration()
			val options = configuration.options
			options.mode = mode
			options.ownerId = "host"
			options.programId = "program-1"
			assertTrue(configuration.resolve().isHostTarget)
			assertThrows(IllegalArgumentException::class.java) { configuration.resolve().commandLine() }
			val changes = listOf<Pair<() -> Unit, () -> Unit>>(
				({ options.program = "missing.vs" }) to { options.program = "" },
				({ options.arguments = "argument" }) to { options.arguments = "" },
				({ options.overrideArguments = true }) to { options.overrideArguments = false },
				({ options.workingDirectory = "missing" }) to { options.workingDirectory = "" },
				({ options.environment = """{"A":"B"}""" }) to { options.environment = "{}" },
				({ options.semantics = """{"defines":[]}""" }) to { options.semantics = "{}" },
				({ options.inputFile = "missing" }) to { options.inputFile = "" },
				({ options.inheritParentEnvironment = false }) to { options.inheritParentEnvironment = true },
				({ options.stopOnEntry = "true" }) to { options.stopOnEntry = "inherit" },
				({ options.maxCallDepth = 2 }) to { options.maxCallDepth = 0 },
				({ options.backend = "vm" }) to { options.backend = "mixed" },
				({ options.jitBackendPath = "missing" }) to { options.jitBackendPath = "" },
				({ options.domainId = "game" }) to { options.domainId = "" },
				({ options.attachMode = "domain" }) to { options.attachMode = "program" },
				({ options.ownerId = "" }) to { options.ownerId = "host" },
				({ options.programId = "" }) to { options.programId = "program-1" },
				({ options.ownerId = "host\u0000" }) to { options.ownerId = "host" },
				({ options.programId = "program\n" }) to { options.programId = "program-1" })
			for ((change, reset) in changes) {
				change()
				assertThrows(IllegalArgumentException::class.java) { configuration.resolve() }
				reset()
			}
			options.mode = "attach"
			assertThrows(IllegalArgumentException::class.java) { configuration.resolve() }
			options.mode = "run"
			assertThrows(IllegalArgumentException::class.java) { configuration.resolve() }
		}
	}

	@Test fun legacyOptionsAndContextActionsKeepTheirOriginalDefaults() {
		val legacy = com.intellij.util.xmlb.XmlSerializer.deserialize(com.intellij.openapi.util.JDOMUtil.load(
			"""<VeroScriptRunOptions><option name="mode" value="attach"/><option name="attachMode" value="program"/></VeroScriptRunOptions>"""), VeroScriptRunOptions::class.java)
		assertEquals("attach", legacy.mode)
		assertEquals("program", legacy.attachMode)
		assertTrue(legacy.ownerId.isNullOrEmpty())
		assertTrue(legacy.programId.isNullOrEmpty())
		for (contextMode in listOf("run", "check")) {
			val options = VeroScriptRunOptions().apply {
				mode = "preparedLaunch"
				ownerId = "host"
				programId = "program-1"
			}
			options.selectContextMode(contextMode)
			assertEquals(contextMode, options.mode)
			assertEquals("program", options.attachMode)
			assertTrue(options.ownerId.isNullOrEmpty())
			assertTrue(options.programId.isNullOrEmpty())
		}
	}

	private fun withFixture(mode: String, label: String, capability: JsonElement? = JsonPrimitive(true),
		ownerId: String = "host", programId: String = "program-1", enableOperations: Boolean = true,
		action: (DomainDebugTest.Fixture) -> Unit) {
		val fixture = DomainDebugTest.Fixture(enableOperations = enableOperations, mode = mode, ownerId = ownerId, programId = programId)
		fixture.host.returnedProgramId = "program-1"
		fixture.host.expectedOwnerId = "host"
		fixture.host.expectedProgramId = "program-1"
		if (mode == "preparedLaunch") {
			fixture.host.preparedLaunchCapability = capability
		}
		else
		{
			fixture.host.preparedAttachCapability = capability
		}
		try {
			action(fixture)
		}
		finally
		{
			try {
				fixture.close()
			}
			finally
			{
				System.getenv("VEROSCRIPT_TEST_EVIDENCE_DIR")?.takeIf { it.isNotBlank() }?.let {
					fixture.host.writeWire(Path.of(it).resolve("$mode-$label"))
				}
			}
		}
	}

	private fun configuration(): VeroScriptRunConfiguration {
		val settings = VeroScriptProjectSettings()
		val project = Proxy.newProxyInstance(javaClass.classLoader, arrayOf(Project::class.java)) { instance, method, args ->
			when (method.name) {
				"getBasePath" -> Path.of(".").toAbsolutePath().toString()
				"getService" -> if (args?.firstOrNull() == VeroScriptProjectSettings::class.java) settings
				else error("Prepared configuration must not resolve Runtime")
				"hashCode" -> System.identityHashCode(instance)
				"equals" -> instance === args?.firstOrNull()
				else -> null
			}
		} as Project
		return VeroScriptRunConfiguration(project, VeroScriptConfigurationType().configurationFactories.single(), "Prepared")
	}

	private fun assertDisconnect(fixture: DomainDebugTest.Fixture) {
		val disconnect = fixture.host.requests.single { it["command"].asString == "disconnect" }
		assertFalse(disconnect["arguments"].asJsonObject["terminateDebuggee"].asBoolean)
		assertFalse(fixture.host.requests.any { it["command"].asString == "terminate" })
	}

	companion object {
		private val targets = setOf("launch", "attach")
		@JvmStatic @BeforeClass fun initializeApplication() { TestApplicationManager.getInstance() }
		private fun await(condition: () -> Boolean) {
			val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10)
			while (!condition() && System.nanoTime() < deadline) {
				ApplicationManager.getApplication().invokeAndWait {}
				Thread.sleep(10)
			}
			assertTrue("Timed out waiting for prepared host state", condition())
		}
	}
}
