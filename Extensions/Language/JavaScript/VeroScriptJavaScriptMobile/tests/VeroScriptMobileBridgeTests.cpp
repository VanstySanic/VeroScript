// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptMobileBridge.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

using namespace VeroScript::Mobile::Js;

namespace
{
	void Require(bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "FAIL [VeroScriptMobileBridgeTests]: " << Message << "\n";
			std::exit(1);
		}
	}

	void TestBase64Validation()
	{
		std::vector<uint8_t> Out;

		// Valid empty, 1-, 2-, 3-, and 7-byte payloads.
		Require(FMobileBridge::DecodeBase64("", Out) && Out.empty(), "empty base64");
		const std::vector<uint8_t> Samples[] = {
			{ 0x00 },
			{ 0x00, 0xFF },
			{ 0x01, 0x02, 0x03 },
			{ 0x00, 0x01, 0x7F, 0x80, 0xFE, 0xFF, 0x42 },
		};
		for (const std::vector<uint8_t>& Sample : Samples)
		{
			const std::string Encoded = FMobileBridge::EncodeBase64(Sample.data(), Sample.size());
			Require(FMobileBridge::DecodeBase64(Encoded, Out) && Out == Sample, "valid base64 round-trip");
		}

		// Malformed padding and mid-string '=' must be rejected.
		const char* InvalidInputs[] = {
			"AA=A",
			"AA==AAAA",
			"=AAA",
			"A=AA",
			"====",
			"AB==",   // non-zero unused lower 4 bits in C1
			"ABC=",   // non-zero unused lower 2 bits in C2
			"ABC",    // length not multiple of 4
			"!!!!",   // invalid characters
		};
		for (const char* Bad : InvalidInputs)
		{
			Out = { 0xDE, 0xAD };
			Require(!FMobileBridge::DecodeBase64(Bad, Out) && Out.empty(), Bad);
		}
	}

	void TestInt32Uint32Bounds()
	{
		FMobileBridge Bridge;
		FSessionConfig Config;
		std::string Err;
		const uint64_t Sid = Bridge.CreateSession(Config, Err);
		Require(Sid != 0, ("create session: " + Err).c_str());

		FRunResult Res;
		Require(Bridge.LoadSource(
			Sid,
			"int echo_i32(int v) { return v; }\n"
			"unsigned int echo_u32(unsigned int v) { return v; }\n"
			"int main() { return 0; }\n",
			"bounds.vs",
			Res,
			Err) && Res.Success, ("load bounds.vs: " + Err).c_str());
		Require(Bridge.Run(Sid, "script", Res, Err) && Res.Success, ("run bounds.vs: " + Err).c_str());

		FEncodedValue Out;
		// Valid Int32 / Uint32 boundaries.
		{
			FEncodedValue Arg;
			Arg.Kind = EValueKind::Int32;
			Arg.NumberValue = static_cast<double>(std::numeric_limits<int32_t>::min());
			Require(Bridge.CallFunction(Sid, "echo_i32", { Arg }, Out, nullptr, nullptr, Err), "INT32_MIN accepted");
			Require(Out.NumberValue == static_cast<double>(std::numeric_limits<int32_t>::min()), "INT32_MIN round-trip");

			Arg.NumberValue = static_cast<double>(std::numeric_limits<int32_t>::max());
			Require(Bridge.CallFunction(Sid, "echo_i32", { Arg }, Out, nullptr, nullptr, Err), "INT32_MAX accepted");
			Require(Out.NumberValue == static_cast<double>(std::numeric_limits<int32_t>::max()), "INT32_MAX round-trip");

			Arg.Kind = EValueKind::Uint32;
			Arg.NumberValue = 0.0;
			Require(Bridge.CallFunction(Sid, "echo_u32", { Arg }, Out, nullptr, nullptr, Err), "0u accepted");
			Arg.NumberValue = static_cast<double>(std::numeric_limits<uint32_t>::max());
			Require(Bridge.CallFunction(Sid, "echo_u32", { Arg }, Out, nullptr, nullptr, Err), "UINT32_MAX accepted");
		}

		// Invalid NaN, +/-Inf, and out-of-range values must fail cleanly without UB.
		const double BadInt32[] = {
			std::numeric_limits<double>::quiet_NaN(),
			std::numeric_limits<double>::infinity(),
			-std::numeric_limits<double>::infinity(),
			static_cast<double>(std::numeric_limits<int32_t>::max()) + 1.0,
			static_cast<double>(std::numeric_limits<int32_t>::min()) - 1.0,
		};
		for (double Val : BadInt32)
		{
			FEncodedValue Arg;
			Arg.Kind = EValueKind::Int32;
			Arg.NumberValue = Val;
			Err.clear();
			Require(!Bridge.CallFunction(Sid, "echo_i32", { Arg }, Out, nullptr, nullptr, Err) && !Err.empty(),
				"reject non-finite/OOB Int32");
		}

		const double BadUint32[] = {
			std::numeric_limits<double>::quiet_NaN(),
			std::numeric_limits<double>::infinity(),
			-std::numeric_limits<double>::infinity(),
			-1.0,
			static_cast<double>(std::numeric_limits<uint32_t>::max()) + 1.0,
		};
		for (double Val : BadUint32)
		{
			FEncodedValue Arg;
			Arg.Kind = EValueKind::Uint32;
			Arg.NumberValue = Val;
			Err.clear();
			Require(!Bridge.CallFunction(Sid, "echo_u32", { Arg }, Out, nullptr, nullptr, Err) && !Err.empty(),
				"reject non-finite/OOB Uint32");
		}

		Require(Bridge.DestroySession(Sid, Err), "destroy bounds session");
	}

	void TestDestroyAllSessionsDuringActiveCallbackAndConcurrency()
	{
		// Case A: DestroyAllSessions() invoked from a background thread while a synchronous host callback is executing.
		{
			FMobileBridge Bridge;
			FSessionConfig Config;
			std::string Err;
			const uint64_t Sid = Bridge.CreateSession(Config, Err);
			Require(Sid != 0, "create concurrent destroy session");

			std::atomic<bool> EnteredCallback{ false };
			std::atomic<bool> DestroyFinished{ false };

			FCallbackSpec Spec;
			Spec.Name = "host_wait_destroy";
			Spec.ReturnType = "int64";
			Spec.ParameterTypes = { "int64" };
			Require(Bridge.RegisterSyncCallback(Sid, Spec,
				[&](const std::vector<FEncodedValue>& Args, FCallContext&, FEncodedValue& OutResult, std::string&) -> bool
				{
					EnteredCallback.store(true, std::memory_order_release);
					while (!DestroyFinished.load(std::memory_order_acquire))
					{
						std::this_thread::yield();
					}
					OutResult = Args[0];
					return true;
				}, Err), "register host_wait_destroy");

			FRunResult Res;
			Require(Bridge.LoadSource(
				Sid,
				"int64 run_it(int64 x) { return host_wait_destroy(x); }\n"
				"int main() { return 0; }\n",
				"concurrent_destroy.vs",
				Res,
				Err) && Res.Success, "load concurrent_destroy.vs");
			Require(Bridge.Run(Sid, "script", Res, Err) && Res.Success, "run concurrent_destroy.vs");

			std::thread Destroyer([&]()
			{
				while (!EnteredCallback.load(std::memory_order_acquire))
				{
					std::this_thread::yield();
				}
				Bridge.DestroyAllSessions();
				DestroyFinished.store(true, std::memory_order_release);
			});

			FEncodedValue Arg;
			Arg.Kind = EValueKind::Int64;
			Arg.TextValue = "42";
			FEncodedValue Out;
			// Call must complete safely without UAF even though DestroyAllSessions() ran concurrently.
			(void)Bridge.CallFunction(Sid, "run_it", { Arg }, Out, nullptr, nullptr, Err);
			Destroyer.join();

			// Subsequent call on the destroyed session must be cleanly rejected.
			FRunResult After;
			Require(!Bridge.Run(Sid, "script", After, Err), "session rejected after deferred destroy");
		}

		// Case B: DestroyAllSessions() invoked directly inside a synchronous callback on the same thread.
		{
			FMobileBridge Bridge;
			FSessionConfig Config;
			std::string Err;
			const uint64_t Sid = Bridge.CreateSession(Config, Err);
			Require(Sid != 0, "create same-thread destroy session");

			FCallbackSpec Spec;
			Spec.Name = "host_trigger_reload";
			Spec.ReturnType = "int64";
			Spec.ParameterTypes = { "int64" };
			Require(Bridge.RegisterSyncCallback(Sid, Spec,
				[&](const std::vector<FEncodedValue>& Args, FCallContext&, FEncodedValue& OutResult, std::string&) -> bool
				{
					Bridge.DestroyAllSessions();
					OutResult = Args[0];
					return true;
				}, Err), "register host_trigger_reload");

			FRunResult Res;
			Require(Bridge.LoadSource(
				Sid,
				"int64 trigger(int64 x) { return host_trigger_reload(x); }\n"
				"int main() { return 0; }\n",
				"reload_destroy.vs",
				Res,
				Err) && Res.Success, "load reload_destroy.vs");
			Require(Bridge.Run(Sid, "script", Res, Err) && Res.Success, "run reload_destroy.vs");

			FEncodedValue Arg;
			Arg.Kind = EValueKind::Int64;
			Arg.TextValue = "7";
			FEncodedValue Out;
			(void)Bridge.CallFunction(Sid, "trigger", { Arg }, Out, nullptr, nullptr, Err);

			FRunResult After;
			Require(!Bridge.Run(Sid, "script", After, Err), "session rejected after same-thread deferred destroy");
		}
	}
	void TestBytesVsStringRoundTripAndNonOwnerBatchClose()
	{
		// 1. Distinguish bytes (empty, NUL/high bytes) vs string (including Base64-like text) without coercion.
		{
			FMobileBridge Bridge;
			FSessionConfig Config;
			std::string Err;
			const uint64_t Sid = Bridge.CreateSession(Config, Err);
			Require(Sid != 0, "create bytes/string session");

			FRunResult Res;
			Require(Bridge.LoadSource(
				Sid,
				"array<uint8> echo_bytes(array<uint8> b) { return b; }\n"
				"string echo_string(string s) { return s; }\n"
				"int exit_13() { exit(13); return 0; }\n"
				"int main() { return 0; }\n",
				"bytes_vs_string.vs",
				Res,
				Err) && Res.Success, ("load bytes_vs_string.vs: " + Err).c_str());
			Require(Bridge.Run(Sid, "script", Res, Err) && Res.Success, "run bytes_vs_string.vs");

			// Empty bytes roundtrip
			FEncodedValue EmptyBytes;
			EmptyBytes.Kind = EValueKind::Bytes;
			EmptyBytes.TextValue = "";
			FEncodedValue Out;
			Require(Bridge.CallFunction(Sid, "echo_bytes", { EmptyBytes }, Out, nullptr, nullptr, Err), "echo empty bytes");
			Require(Out.Kind == EValueKind::Bytes && Out.TextValue.empty(), "empty bytes stays Kind=Bytes");

			// Binary payload with NUL and high bytes roundtrip
			const std::vector<uint8_t> Binary = { 0x00, 0x01, 0x7F, 0x80, 0xFE, 0xFF, 0x00, 0x42 };
			FEncodedValue BinArg;
			BinArg.Kind = EValueKind::Bytes;
			BinArg.TextValue = FMobileBridge::EncodeBase64(Binary.data(), Binary.size());
			Require(Bridge.CallFunction(Sid, "echo_bytes", { BinArg }, Out, nullptr, nullptr, Err), "echo binary bytes");
			Require(Out.Kind == EValueKind::Bytes, "binary bytes stays Kind=Bytes");
			std::vector<uint8_t> Decoded;
			Require(FMobileBridge::DecodeBase64(Out.TextValue, Decoded) && Decoded == Binary, "binary bytes exact match");

			// Plain string that looks like Base64 stays Kind=String (never coerced to Bytes)
			FEncodedValue Base64Text;
			Base64Text.Kind = EValueKind::String;
			Base64Text.TextValue = "AAECfw==";
			Require(Bridge.CallFunction(Sid, "echo_string", { Base64Text }, Out, nullptr, nullptr, Err), "echo base64-like string");
			Require(Out.Kind == EValueKind::String && Out.TextValue == "AAECfw==", "base64-like string stays Kind=String");

			// Script exit(13) reports ExitRequested=true and ExitCode=13
			int32_t ExitCode = 0;
			bool ExitRequested = false;
			Require(!Bridge.CallFunction(Sid, "exit_13", {}, Out, &ExitCode, &ExitRequested, Err), "exit(13) signals exit");
			Require(ExitRequested && ExitCode == 13, "exit(13) reports ExitRequested=true ExitCode=13");

			Require(Bridge.DestroySession(Sid, Err), "destroy bytes/string session");
		}

		// 2. Non-owner thread DestroyAllSessions() on an idle session defers destruction to owner thread
		//    instead of leaking on VS_INTEROP_STATUS_WRONG_THREAD.
		{
			FMobileBridge Bridge;
			FSessionConfig Config;
			std::string Err;
			const uint64_t Sid = Bridge.CreateSession(Config, Err);
			Require(Sid != 0, "create non-owner batch close session");

			std::thread OffThread([&]()
			{
				Bridge.DestroyAllSessions();
			});
			OffThread.join();

			// Handle must be queued for owner-thread destruction, not dropped!
			Require(Bridge.PendingDestroyCount() == 1, "idle session queued for owner-thread destroy");

			// Owner thread drains pending destroys cleanly.
			Bridge.DrainPendingDestroys();
			Require(Bridge.PendingDestroyCount() == 0, "owner thread drained pending destroy");

			FRunResult After;
			Require(!Bridge.Run(Sid, "script", After, Err), "session rejected after deferred owner-thread destroy");
		}
	}
}

int main()
{
	TestBase64Validation();
	TestInt32Uint32Bounds();
	TestDestroyAllSessionsDuringActiveCallbackAndConcurrency();
	TestBytesVsStringRoundTripAndNonOwnerBatchClose();
	std::cout << "PASS [VeroScriptMobileBridgeTests]: Base64, Int32/Uint32 bounds, and concurrent/reentrant DestroyAllSessions passed.\n";
	return 0;
}
