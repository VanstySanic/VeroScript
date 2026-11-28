// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains

import com.google.gson.JsonObject
import com.google.gson.JsonParser
import com.google.gson.JsonElement
import java.nio.file.Files
import java.nio.file.Path
import java.net.ServerSocket
import java.net.Socket
import java.util.concurrent.CompletableFuture
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger

/** TCP protocol fixture only; it deliberately does not execute a VM. */
internal class DomainDapTestHost(
	private val advertise: Boolean?, private val domainId: String, private val enableOperations: Boolean = false
) : AutoCloseable {
	private val listener = ServerSocket(0)
	val port = listener.localPort
	val requests = CopyOnWriteArrayList<JsonObject>()
	private val incomingFrames = CopyOnWriteArrayList<ByteArray>()
	private val outgoingFrames = CopyOnWriteArrayList<ByteArray>()
	@Volatile var preparedLaunchCapability: JsonElement? = null
	@Volatile var preparedAttachCapability: JsonElement? = null
	@Volatile var returnedHostId = "host"
	@Volatile var returnedProgramId: String? = null
	@Volatile var expectedOwnerId: String? = null
	@Volatile var expectedProgramId: String? = null
	@Volatile var holdTarget = false
	@Volatile private var heldTarget: JsonObject? = null
	val isTargetHeld: Boolean get() = heldTarget != null
	@Volatile var rejectNextBreakpointUpdate = false
	@Volatile var fragmentResponses = false
	@Volatile var stopDuringAttach = false
	@Volatile var holdNextStackTrace = false
	@Volatile private var heldStackTrace: JsonObject? = null
	@Volatile var holdNextControl = false
	@Volatile private var heldControl: JsonObject? = null
	val isControlHeld: Boolean get() = heldControl != null
	@Volatile var holdNextBreakpointUpdate = false
	@Volatile var holdDisconnect = false
	@Volatile private var heldBreakpointUpdate: JsonObject? = null
	@Volatile private var heldDisconnect: JsonObject? = null
	val isBreakpointUpdateHeld: Boolean get() = heldBreakpointUpdate != null
	val isDisconnectHeld: Boolean get() = heldDisconnect != null
	private val sequence = AtomicInteger(1)
	private val accepted = CompletableFuture<Socket>()
	private val io = Executors.newSingleThreadExecutor { Thread(it, "VeroScript domain fixture").apply { isDaemon = true } }
	init { io.execute {
		try {
			val socket = listener.accept()
			accepted.complete(socket)
			val input = socket.getInputStream().buffered()
			while (!socket.isClosed) {
				val header = StringBuilder()
				while (!header.endsWith("\r\n\r\n")) {
					val byte = input.read()
					if (byte < 0) return@execute
					header.append(byte.toChar())
				}
				val length = Regex("Content-Length: (\\d+)").find(header)!!.groupValues[1].toInt()
				val payload = input.readNBytes(length)
				incomingFrames.add(header.toString().toByteArray(Charsets.US_ASCII) + payload)
				val request = JsonParser.parseString(String(payload, Charsets.UTF_8)).asJsonObject
				requests.add(request)
				reply(request)
			}
		}
		catch (_: java.io.IOException)
		{
		}
	} }
	private fun reply(request: JsonObject) {
		val command = request["command"].asString
		val target = command == "launch" || command == "attach"
		if (target && holdTarget) {
			holdTarget = false
			heldTarget = request
			return
		}
		if (command == "setBreakpoints" && holdNextBreakpointUpdate) {
			holdNextBreakpointUpdate = false
			heldBreakpointUpdate = request
			return
		}
		if (command == "disconnect" && holdDisconnect) {
			holdDisconnect = false
			heldDisconnect = request
			return
		}
		if (command == "stackTrace" && holdNextStackTrace) {
			holdNextStackTrace = false
			heldStackTrace = request
			return
		}
		if (command in setOf("continue", "next", "stepIn", "stepOut", "pause") && holdNextControl) {
			holdNextControl = false
			heldControl = request
			return
		}
		val rejectBreakpoint = command == "setBreakpoints" && rejectNextBreakpointUpdate
		val args = request.getAsJsonObject("arguments")
		val reject = rejectBreakpoint || target &&
			(expectedOwnerId?.let { args?.get("ownerId")?.asString != it } == true ||
				expectedProgramId?.let { args?.get("programId")?.asString != it } == true)
		if (rejectBreakpoint) rejectNextBreakpointUpdate = false
		if (target && stopDuringAttach) {
			stopDuringAttach = false
			event("stopped", """{"reason":"breakpoint","threadId":1}""")
		}
		val body = when (command) {
			"initialize" -> JsonParser.parseString("""{"supportsConfigurationDoneRequest":true,"supportsSetVariable":true${advertise?.let { ",\"veroscriptSupportsDomainAttach\":$it" }.orEmpty()}}""").asJsonObject.apply {
				preparedLaunchCapability?.let { add("veroscriptSupportsPreparedLaunch", it) }
				preparedAttachCapability?.let { add("veroscriptSupportsPreparedProgramAttach", it) }
			}.toString()
			"attach", "launch" -> JsonParser.parseString("""{"veroscriptDomainId":"$domainId","veroscriptTargetName":"游戏","veroscriptSourceRevision":"source-7","veroscriptBindingRevision":"bindings-3","veroscriptSources":[{"path":"/host/main.vs","version":"opaque-source"}],"veroscriptCanPause":$enableOperations,"veroscriptCanStep":$enableOperations,"veroscriptCanEvaluate":$enableOperations,"veroscriptCanSetVariable":$enableOperations,"veroscriptCanUseConditionalBreakpoints":$enableOperations}""").asJsonObject.apply {
				addProperty("veroscriptHostId", returnedHostId)
				returnedProgramId?.let { addProperty("veroscriptProgramId", it) }
			}.toString()
			"setBreakpoints" -> {
				val points = request["arguments"].asJsonObject["breakpoints"].asJsonArray
				"{\"breakpoints\":[" + points.mapIndexed { index, point -> """{"id":${index + 1},"verified":true,"line":${point.asJsonObject["line"]}}""" }.joinToString(",") + "]}"
			}
			"stackTrace" -> """{"stackFrames":[{"id":1,"name":"host callback","line":4,"column":1}],"totalFrames":1}"""
			"continue" -> """{"allThreadsContinued":true}"""
			else -> "{}"
		}
		send(JsonObject().apply {
			addProperty("type", "response"); addProperty("request_seq", request["seq"].asInt)
			addProperty("command", command); addProperty("success", !reject); add("body", JsonParser.parseString(body))
			if (reject) addProperty("message", if (target) "Host rejected prepared target identity" else "Host rejected breakpoint update")
		})
		if (command == "initialize") event("initialized", "{}")
		if (command == "continue") event("continued", """{"threadId":1,"allThreadsContinued":true}""")
	}
	fun event(name: String, body: String) = send(JsonObject().apply {
		addProperty("type", "event"); addProperty("event", name); add("body", JsonParser.parseString(body))
	})
	fun dropConnection() { accepted.get(10, TimeUnit.SECONDS).close() }
	fun writeWire(directory: Path) {
		Files.createDirectories(directory)
		for ((name, frames) in listOf("client-to-host.dap" to incomingFrames, "host-to-client.dap" to outgoingFrames)) {
			Files.newOutputStream(directory.resolve(name)).use { output -> frames.forEach { output.write(it) } }
		}
	}
	fun releaseBreakpointUpdate() {
		val request = requireNotNull(heldBreakpointUpdate)
		heldBreakpointUpdate = null
		reply(request)
	}
	fun releaseDisconnect() {
		val request = requireNotNull(heldDisconnect)
		heldDisconnect = null
		reply(request)
	}
	fun rejectHeldStackTrace() {
		val request = requireNotNull(heldStackTrace)
		send(JsonObject().apply {
			addProperty("type", "response")
			addProperty("request_seq", request["seq"].asInt)
			addProperty("command", "stackTrace")
			addProperty("success", false)
			addProperty("message", "The host call has ended")
		})
		heldStackTrace = null
	}
	fun rejectHeldControl() {
		val request = requireNotNull(heldControl)
		send(JsonObject().apply {
			addProperty("type", "response")
			addProperty("request_seq", request["seq"].asInt)
			addProperty("command", request["command"].asString)
			addProperty("success", false)
			addProperty("message", "The host call has ended")
		})
		heldControl = null
	}
	@Synchronized private fun send(message: JsonObject) {
		message.addProperty("seq", sequence.getAndIncrement())
		val body = message.toString().toByteArray(Charsets.UTF_8)
		accepted.get(10, TimeUnit.SECONDS).getOutputStream().apply {
			val header = "Content-Length: ${body.size}\r\n\r\n".toByteArray(Charsets.US_ASCII)
			outgoingFrames.add(header + body)
			if (fragmentResponses) {
				for (byte in header + body) { write(byte.toInt()); flush() }
			}
			else
			{
				write(header); write(body); flush()
			}
		}
	}
	override fun close() {
		listener.close(); accepted.getNow(null)?.close(); io.shutdownNow()
	}
}
