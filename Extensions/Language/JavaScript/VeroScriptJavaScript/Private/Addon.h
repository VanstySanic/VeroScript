// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <node_api.h>
#include <VeroScriptInterop.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace VeroScript::JavaScript
{
	struct FPendingException {};

	struct FStatusError : std::runtime_error
	{
		uint32_t Status;
		std::optional<int32_t> ExitCode;
		FStatusError(uint32_t Status, std::string Message);
		static FStatusError ScriptExit(int32_t Code);
	};

	void Check(napi_env Env, napi_status Status);
	void Require(vs_interop_status Status, const char* Operation);
	void Raise(napi_env Env, const FStatusError& Error) noexcept;

	template<napi_value (*Operation)(napi_env, napi_callback_info)>
	napi_value Entry(napi_env Env, napi_callback_info Info) noexcept
	{
		try
		{
			return Operation(Env, Info);
		}
		catch (const FPendingException&)
		{
			return nullptr;
		}
		catch (const FStatusError& Error)
		{
			Raise(Env, Error);
		}
		catch (const std::invalid_argument& Error)
		{
			napi_throw_type_error(Env, nullptr, Error.what());
		}
		catch (const std::range_error& Error)
		{
			napi_throw_range_error(Env, nullptr, Error.what());
		}
		catch (const std::exception& Error)
		{
			napi_throw_error(Env, nullptr, Error.what());
		}
		catch (...)
		{
			napi_throw_error(Env, nullptr, "Unexpected native exception");
		}
		return nullptr;
	}

	struct FCall
	{
		static constexpr size_t Capacity = 8;
		napi_value Args[Capacity]{};
		FCall(napi_env Env, napi_callback_info Info, size_t Required);
		napi_value operator[](size_t Index) const { return Args[Index]; }
	};

	napi_valuetype Type(napi_env Env, napi_value Value);
	napi_value Undefined(napi_env Env);
	napi_value Null(napi_env Env);
	napi_value Boolean(napi_env Env, bool Value);
	napi_value Number(napi_env Env, double Value);
	napi_value Signed(napi_env Env, int64_t Value);
	napi_value Unsigned(napi_env Env, uint64_t Value);
	napi_value Text(napi_env Env, std::string_view Value);
	napi_value Text(napi_env Env, vs_interop_string_view Value);
	napi_value Object(napi_env Env);
	napi_value Array(napi_env Env, size_t Size);
	napi_value At(napi_env Env, napi_value Object, uint32_t Index);
	void Put(napi_env Env, napi_value Object, uint32_t Index, napi_value Value);
	void Put(napi_env Env, napi_value Object, const char* Key, napi_value Value);
	napi_value Get(napi_env Env, napi_value Object, const char* Key);
	uint32_t Length(napi_env Env, napi_value Value);
	std::string String(napi_env Env, napi_value Value);
	std::u16string WideString(napi_env Env, napi_value Value);
	bool Bool(napi_env Env, napi_value Value);
	double Double(napi_env Env, napi_value Value);
	int64_t Int(napi_env Env, napi_value Value, int64_t Min, int64_t Max);
	uint64_t UInt(napi_env Env, napi_value Value, uint64_t Max = UINT64_MAX);
	vs_interop_string_view View(std::string_view Value);
	std::string Copy(vs_interop_string_view Value);

	struct FValueDeleter
	{
		void operator()(vs_interop_value* Value) const { vs_interop_value_destroy(Value); }
	};
	using FValue = std::shared_ptr<vs_interop_value>;
	struct FValueSlot
	{
		FValue Data;
		bool ReadOnly{};
		bool Written{};
	};
	FValue NewValue();
	napi_value WrapValue(napi_env Env, FValue Value, FValueSlot** Slot = nullptr);
	FValue Value(napi_env Env, napi_value Object);
	napi_value Unbox(napi_env Env, const vs_interop_value* Value);
	FValue Box(napi_env Env, napi_value Item, std::string_view Kind = {});
	void Assign(napi_env Env, vs_interop_value* Destination, napi_value Item, std::string_view Kind = {});

	struct FArguments
	{
		std::vector<FValue> Owned;
		std::vector<vs_interop_value*> Items;
		FArguments(napi_env Env, napi_value Array, bool DeferWriteBack = false);
		vs_interop_value* const* Data() const { return Items.data(); }
		uint64_t Size() const { return Items.size(); }
		void MarkWritten() const noexcept;

	private:
		std::vector<FValueSlot*> PendingWrites;
	};

	struct FBinding;
	struct FHostStore;
	struct FSession
	{
		napi_env Env;
		vs_interop_session* Handle{};
		const std::thread::id Owner = std::this_thread::get_id();
		bool Busy = false;
		bool Finalizing = false;
		std::mutex OutputMutex;
		std::vector<std::string> Output;
		bool OutputLost = false;
		std::vector<std::unique_ptr<FBinding>> Bindings;
		std::shared_ptr<FHostStore> HostStore;

		explicit FSession(napi_env Env);
		~FSession();
		void Close();
	};
	FSession& Session(napi_env Env, napi_value Value, bool AllowClosed = false);
	struct FSessionOperation
	{
		FSession& State;
		explicit FSessionOperation(FSession& State);
		~FSessionOperation();
	};

	struct FBinding
	{
		FSession& State;
		napi_ref Callback{};
		bool ReturnsVoid{};
		bool HasReceiver{};
		std::string_view ReturnKind;
		std::vector<uint32_t> Flags;
		explicit FBinding(FSession& State) : State(State) {}
		~FBinding();
	};

	napi_value Diagnostics(napi_env Env, vs_interop_session* Session);
	napi_value Result(napi_env Env, vs_interop_session* Session, vs_interop_status Status,
		const vs_interop_run_result& Result, const char* Operation);
	void SessionStatus(vs_interop_session* Session, vs_interop_status Status, const char* Operation,
		bool HasDetailedInvalidArgument = false);
	void CheckValueCallResult(vs_interop_session* Session, vs_interop_status Status,
		const vs_interop_run_result& Data, const char* Operation);

	#define VS_JS_FUNCTION(Name, Function) \
		{Name, nullptr, Entry<Function>, nullptr, nullptr, nullptr, napi_default, nullptr}
	void AddValues(napi_env Env, napi_value Exports);
	void AddSession(napi_env Env, napi_value Exports);
	void AddBindings(napi_env Env, napi_value Exports);
	void AddHostTypes(napi_env Env, napi_value Exports);
	napi_value HostObjectId(napi_env Env, FSession& State, const void* Payload);
}
