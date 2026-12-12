// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptInterop.h"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace VeroScript::Mobile::Js
{
	enum class EValueKind : uint8_t
	{
		Undefined,
		Null,
		Boolean,
		Int32,
		Uint32,
		Int64,
		Uint64,
		Float,
		Double,
		String,
		Bytes,
	};

	struct FEncodedValue
	{
		EValueKind Kind = EValueKind::Undefined;
		bool BooleanValue = false;
		double NumberValue = 0.0;
		std::string TextValue;
	};

	struct FDiagnostic
	{
		std::string Message;
		std::string MessageId;
		std::string FileLabel;
		uint32_t Line = 0;
		uint32_t Column = 0;
		uint32_t Severity = 0;
	};

	struct FRunResult
	{
		bool Success = false;
		bool ExitRequested = false;
		int32_t ExitCode = 0;
		std::vector<FDiagnostic> Diagnostics;
	};

	struct FRuntimeInfo
	{
		std::string Version;
		std::string Platform;
		uint32_t AbiVersion = 0;
		uint64_t Capabilities = 0;
	};

	struct FSessionConfig
	{
		std::vector<std::string> StdlibPaths;
		std::vector<std::string> ImportPaths;
		std::vector<std::string> Defines;
		uint64_t MaxCallDepth = 0;
		uint64_t MaxInstructions = 0;
		uint64_t TimeoutMilliseconds = 0;
	};

	struct FCallbackSpec
	{
		std::string Name;
		std::string ReturnType;
		std::vector<std::string> ParameterTypes;
		std::vector<uint32_t> RefParameterIndices;
	};

	class FCallContext
	{
	public:
		FCallContext(vs_interop_call_context* InNative, bool* InActiveFlag) noexcept;

		FEncodedValue CallNested(const std::string& Name, const std::vector<FEncodedValue>& Args, std::string& OutError);
		bool SetRefArgument(uint32_t Index, const FEncodedValue& Value, std::string& OutError);

	private:
		vs_interop_call_context* Native = nullptr;
		bool* ActiveFlag = nullptr;
	};

	using FSyncCallbackHandler = std::function<bool(
		const std::vector<FEncodedValue>& Args,
		FCallContext& Context,
		FEncodedValue& OutResult,
		std::string& OutError)>;

	/**
	 * Pure C++ React Native Turbo Native Module backend for VeroScript.
	 *
	 * Thread-ownership & reentrancy contract:
	 * - Each Session records the std::thread::id of the JS runtime thread that created it.
	 * - Synchronous script calls and callbacks must run on that owning thread.
	 * - Cross-thread notifications are queued via PostAsyncEvent() and drained on the owning thread.
	 * - Direct re-entry on Session while a synchronous callback is executing is rejected;
	 *   nested calls must use FCallContext::CallNested().
	 * - DestroyAllSessions() tears down all sessions and callback handles cleanly on RN reload.
	 */
	class FMobileBridge
	{
	public:
		FMobileBridge();
		~FMobileBridge();

		FMobileBridge(const FMobileBridge&) = delete;
		FMobileBridge& operator=(const FMobileBridge&) = delete;

		static FRuntimeInfo GetRuntimeInfo();
		static std::string GetLanguage();
		static bool SetLanguage(const std::string& Tag, std::string& OutError);
		static bool LoadCatalogs(const std::string& Directory, std::string& OutError);

		static bool ParseInt64(const std::string& Text, int64_t& OutValue);
		static bool ParseUint64(const std::string& Text, uint64_t& OutValue);
		static std::string FormatInt64(int64_t Value);
		static std::string FormatUint64(uint64_t Value);
		static std::string EncodeBase64(const uint8_t* Data, size_t Size);
		static bool DecodeBase64(const std::string& Text, std::vector<uint8_t>& OutBytes);

		uint64_t CreateSession(const FSessionConfig& Config, std::string& OutError);
		bool DestroySession(uint64_t SessionId, std::string& OutError);
		void DestroyAllSessions();
		void DrainPendingDestroys();
		size_t PendingDestroyCount() const;

		bool LoadSource(uint64_t SessionId, const std::string& Source, const std::string& FileLabel,
			FRunResult& OutResult, std::string& OutError);
		bool Run(uint64_t SessionId, const std::string& Mode, FRunResult& OutResult, std::string& OutError);
		bool CallFunction(uint64_t SessionId, const std::string& Name, const std::vector<FEncodedValue>& Args,
			FEncodedValue& OutResult, int32_t* OutExitCode, bool* OutExitRequested, std::string& OutError);

		bool RegisterSyncCallback(uint64_t SessionId, const FCallbackSpec& Spec,
			FSyncCallbackHandler Handler, std::string& OutError);

		std::vector<std::string> DrainOutput(uint64_t SessionId, std::string& OutError);
		void PostAsyncEvent(uint64_t SessionId, std::string Payload);
		std::vector<std::string> DrainAsyncEvents(uint64_t SessionId, std::string& OutError);

	private:
		struct FCallbackBinding;
		struct FSessionRecord;
		struct FActiveCallGuard;

		std::shared_ptr<FSessionRecord> AcquireSessionOnOwnerThread(
			uint64_t SessionId, bool bEnterActiveCall, std::string& OutError);
		void ReapPendingDestroysOnCurrentThread();

		mutable std::mutex Mutex;
		uint64_t NextSessionId = 1;
		std::unordered_map<uint64_t, std::shared_ptr<FSessionRecord>> Sessions;
		std::vector<std::shared_ptr<FSessionRecord>> PendingOwnerDestroys;
	};
}
