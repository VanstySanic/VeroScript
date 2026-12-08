// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Addon.h"

#include <array>
#include <charconv>
#include <cmath>

namespace VeroScript::JavaScript
{
	FStatusError::FStatusError(uint32_t Status, std::string Message)
		: std::runtime_error(std::move(Message)), Status(Status)
	{
	}

	FStatusError FStatusError::ScriptExit(int32_t Code)
	{
		FStatusError Error(VS_INTEROP_STATUS_ENGINE_ERROR,
			"Script requested exit with code " + std::to_string(Code));
		Error.ExitCode = Code;
		return Error;
	}

	void Check(napi_env Env, napi_status Status)
	{
		if (Status == napi_ok)
		{
			return;
		}
		bool Pending = false;
		if (Status == napi_pending_exception ||
			(napi_is_exception_pending(Env, &Pending) == napi_ok && Pending))
		{
			throw FPendingException{};
		}
		throw std::runtime_error("Node-API call failed (status " + std::to_string(Status) + ")");
	}

	void Require(vs_interop_status Status, const char* Operation)
	{
		if (Status != VS_INTEROP_STATUS_OK)
		{
			throw FStatusError(Status, std::string(Operation) + " (Interop status " + std::to_string(Status) + ")");
		}
	}

	void Raise(napi_env Env, const FStatusError& Error) noexcept
	{
		try
		{
			napi_value Exception{};
			Check(Env, napi_create_error(Env, nullptr, Text(Env, std::string_view(Error.what())), &Exception));
			Put(Env, Exception, "name", Text(Env, "VeroScriptError"));
			Put(Env, Exception, "status", Number(Env, Error.Status));
			if (Error.ExitCode)
			{
				Put(Env, Exception, "exitCode", Number(Env, *Error.ExitCode));
			}
			napi_throw(Env, Exception);
		}
		catch (const FPendingException&)
		{}
		catch (...)
		{
			napi_throw_error(Env, nullptr, Error.what());
		}
	}

	FCall::FCall(napi_env Env, napi_callback_info Info, size_t Required)
	{
		size_t Count = Capacity;
		Check(Env, napi_get_cb_info(Env, Info, &Count, Args, nullptr, nullptr));
		if (Count < Required)
		{
			throw std::invalid_argument("Missing argument");
		}
		for (size_t Index = Count; Index < Capacity; ++Index)
		{
			Args[Index] = Undefined(Env);
		}
	}

	napi_valuetype Type(napi_env Env, napi_value Value)
	{
		napi_valuetype Kind{};
		Check(Env, napi_typeof(Env, Value, &Kind));
		return Kind;
	}

	napi_value Undefined(napi_env Env)
	{
		napi_value Result{};
		Check(Env, napi_get_undefined(Env, &Result));
		return Result;
	}

	napi_value Null(napi_env Env)
	{
		napi_value Result{};
		Check(Env, napi_get_null(Env, &Result));
		return Result;
	}

	napi_value Boolean(napi_env Env, bool Value)
	{
		napi_value Result{};
		Check(Env, napi_get_boolean(Env, Value, &Result));
		return Result;
	}

	napi_value Number(napi_env Env, double Value)
	{
		napi_value Result{};
		Check(Env, napi_create_double(Env, Value, &Result));
		return Result;
	}

	napi_value Signed(napi_env Env, int64_t Value)
	{
		napi_value Result{};
		Check(Env, napi_create_bigint_int64(Env, Value, &Result));
		return Result;
	}

	napi_value Unsigned(napi_env Env, uint64_t Value)
	{
		napi_value Result{};
		Check(Env, napi_create_bigint_uint64(Env, Value, &Result));
		return Result;
	}

	napi_value Text(napi_env Env, std::string_view Value)
	{
		napi_value Result{};
		Check(Env, napi_create_string_utf8(Env, Value.empty() ? "" : Value.data(), Value.size(), &Result));
		return Result;
	}

	napi_value Text(napi_env Env, vs_interop_string_view Value)
	{
		return Text(Env, Value.size ? std::string_view(Value.data, static_cast<size_t>(Value.size)) : std::string_view{});
	}

	napi_value Object(napi_env Env)
	{
		napi_value Result{};
		Check(Env, napi_create_object(Env, &Result));
		return Result;
	}

	napi_value Array(napi_env Env, size_t Size)
	{
		if (Size > UINT32_MAX)
		{
			throw std::range_error("Array exceeds the JavaScript length limit");
		}
		napi_value Result{};
		Check(Env, napi_create_array_with_length(Env, Size, &Result));
		return Result;
	}

	napi_value At(napi_env Env, napi_value Object, uint32_t Index)
	{
		napi_value Result{};
		Check(Env, napi_get_element(Env, Object, Index, &Result));
		return Result;
	}

	void Put(napi_env Env, napi_value Object, uint32_t Index, napi_value Value)
	{
		Check(Env, napi_set_element(Env, Object, Index, Value));
	}

	void Put(napi_env Env, napi_value Object, const char* Key, napi_value Value)
	{
		const napi_property_descriptor Property{Key, nullptr, nullptr, nullptr, nullptr, Value,
			static_cast<napi_property_attributes>(napi_writable | napi_enumerable | napi_configurable), nullptr};
		Check(Env, napi_define_properties(Env, Object, 1, &Property));
	}

	napi_value Get(napi_env Env, napi_value Object, const char* Key)
	{
		bool Own = false;
		Check(Env, napi_has_own_property(Env, Object, Text(Env, Key), &Own));
		if (!Own)
		{
			return Undefined(Env);
		}
		napi_value Result{};
		Check(Env, napi_get_named_property(Env, Object, Key, &Result));
		return Result;
	}

	uint32_t Length(napi_env Env, napi_value Value)
	{
		bool IsArray = false;
		Check(Env, napi_is_array(Env, Value, &IsArray));
		if (!IsArray)
		{
			throw std::invalid_argument("Expected an array");
		}
		uint32_t Size = 0;
		Check(Env, napi_get_array_length(Env, Value, &Size));
		return Size;
	}

	std::string String(napi_env Env, napi_value Value)
	{
		if (Type(Env, Value) != napi_string)
		{
			throw std::invalid_argument("Expected a string");
		}
		size_t Size = 0;
		Check(Env, napi_get_value_string_utf8(Env, Value, nullptr, 0, &Size));
		std::string Result(Size + 1, '\0');
		Check(Env, napi_get_value_string_utf8(Env, Value, Result.data(), Result.size(), &Size));
		Result.resize(Size);
		if (Result.find("\xEF\xBF\xBD") != std::string::npos)
		{
			// Node replaces unmatched UTF-16 surrogates when converting to UTF-8.
			// Reject those inputs while allowing a literal replacement character.
			const auto Units = WideString(Env, Value);
			for (size_t Index = 0; Index < Units.size(); ++Index)
			{
				const auto Unit = Units[Index];
				if (Unit >= 0xD800 && Unit <= 0xDBFF)
				{
					if (++Index >= Units.size() || Units[Index] < 0xDC00 || Units[Index] > 0xDFFF)
					{
						throw std::invalid_argument("Unpaired UTF-16 surrogate; use a wstring Value for raw code units");
					}
				}
				else if (Unit >= 0xDC00 && Unit <= 0xDFFF)
				{
					throw std::invalid_argument("Unpaired UTF-16 surrogate; use a wstring Value for raw code units");
				}
			}
		}
		return Result;
	}

	std::u16string WideString(napi_env Env, napi_value Value)
	{
		if (Type(Env, Value) != napi_string)
		{
			throw std::invalid_argument("Expected a string");
		}
		size_t Size = 0;
		Check(Env, napi_get_value_string_utf16(Env, Value, nullptr, 0, &Size));
		std::u16string Result(Size + 1, u'\0');
		Check(Env, napi_get_value_string_utf16(Env, Value, Result.data(), Result.size(), &Size));
		Result.resize(Size);
		return Result;
	}

	bool Bool(napi_env Env, napi_value Value)
	{
		if (Type(Env, Value) != napi_boolean)
		{
			throw std::invalid_argument("Expected a boolean");
		}
		bool Result = false;
		Check(Env, napi_get_value_bool(Env, Value, &Result));
		return Result;
	}

	double Double(napi_env Env, napi_value Value)
	{
		if (Type(Env, Value) != napi_number)
		{
			throw std::invalid_argument("Expected a number");
		}
		double Result = 0;
		Check(Env, napi_get_value_double(Env, Value, &Result));
		return Result;
	}

	int64_t Int(napi_env Env, napi_value Value, int64_t Min, int64_t Max)
	{
		int64_t Result = 0;
		if (Type(Env, Value) == napi_bigint)
		{
			bool Exact = false;
			Check(Env, napi_get_value_bigint_int64(Env, Value, &Result, &Exact));
			if (!Exact)
			{
				throw std::range_error("Integer exceeds the int64 range");
			}
		}
		else
		{
			const double Input = Double(Env, Value);
			if (std::trunc(Input) != Input || std::abs(Input) > 9007199254740991.0)
			{
				throw std::range_error("Expected a safe integer or bigint");
			}
			Result = static_cast<int64_t>(Input);
		}
		if (Result < Min || Result > Max)
		{
			throw std::range_error("Integer exceeds the declared range");
		}
		return Result;
	}

	uint64_t UInt(napi_env Env, napi_value Value, uint64_t Max)
	{
		uint64_t Result = 0;
		if (Type(Env, Value) == napi_bigint)
		{
			bool Exact = false;
			Check(Env, napi_get_value_bigint_uint64(Env, Value, &Result, &Exact));
			if (!Exact)
			{
				throw std::range_error("Integer exceeds the uint64 range");
			}
		}
		else
		{
			Result = static_cast<uint64_t>(Int(Env, Value, 0, INT64_MAX));
		}
		if (Result > Max)
		{
			throw std::range_error("Integer exceeds the declared range");
		}
		return Result;
	}

	vs_interop_string_view View(std::string_view Value)
	{
		return {Value.data(), static_cast<uint64_t>(Value.size())};
	}

	std::string Copy(vs_interop_string_view Value)
	{
		return Value.size ? std::string(Value.data, static_cast<size_t>(Value.size)) : std::string{};
	}

	napi_value RuntimeInfo(napi_env Env, napi_callback_info)
	{
		auto Result = Object(Env);
		Put(Env, Result, "version", Text(Env, vs_interop_get_runtime_version()));
		Put(Env, Result, "platform", Text(Env, vs_interop_get_host_platform()));
		Put(Env, Result, "abiVersion", Number(Env, vs_interop_get_abi_version()));
		Put(Env, Result, "capabilities", Unsigned(Env, vs_interop_get_capabilities()));
		return Result;
	}

	namespace
	{
		using FBuffer = std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)>;

		std::array<uint32_t, 3> VersionComponents(std::string_view Text)
		{
			std::array<uint32_t, 3> Version{};
			for (size_t Index = 0; Index < Version.size(); ++Index)
			{
				if (Text.empty())
				{
					throw std::runtime_error("Invalid VeroScript runtime version");
				}
				const auto Parsed = std::from_chars(Text.data(), Text.data() + Text.size(), Version[Index]);
				if (Parsed.ec != std::errc{})
				{
					throw std::runtime_error("Invalid VeroScript runtime version");
				}
				Text.remove_prefix(static_cast<size_t>(Parsed.ptr - Text.data()));
				if (Index + 1 != Version.size())
				{
					if (Text.empty() || Text.front() != '.')
					{
						throw std::runtime_error("Invalid VeroScript runtime version");
					}
					Text.remove_prefix(1);
				}
			}
			return Version;
		}

		std::string_view TextOf(const FBuffer& Buffer)
		{
			const auto Bytes = vs_interop_buffer_view(Buffer.get());
			return Bytes.size ? std::string_view(reinterpret_cast<const char*>(Bytes.data), static_cast<size_t>(Bytes.size)) :
				std::string_view{};
		}

		napi_value GetLanguage(napi_env Env, napi_callback_info)
		{
			return Text(Env, vs_interop_locale_get_language());
		}

		napi_value SetLanguage(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			Require(vs_interop_locale_set_language(View(String(Env, Call[0]))), "Select language");
			return Undefined(Env);
		}

		napi_value Languages(napi_env Env, napi_callback_info)
		{
			vs_interop_buffer* Raw{};
			const auto Status = vs_interop_locale_get_available_languages(&Raw);
			const FBuffer Out(Raw, vs_interop_buffer_destroy);
			Require(Status, "Read available languages");
			return Text(Env, TextOf(Out));
		}

		napi_value LoadCatalogs(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			vs_interop_buffer* Raw{};
			const auto Status = vs_interop_locale_load_catalog_directory(View(String(Env, Call[0])), &Raw);
			const FBuffer Error(Raw, vs_interop_buffer_destroy);
			if (Status != VS_INTEROP_STATUS_OK && Error)
			{
				throw FStatusError(Status, std::string(TextOf(Error)));
			}
			Require(Status, "Load localization catalogs");
			return Undefined(Env);
		}
	}

	napi_value Initialize(napi_env Env, napi_value Exports)
	{
		try
		{
			if (vs_interop_get_abi_version() != VS_INTEROP_ABI_VERSION)
			{
				throw std::runtime_error("VeroScriptInterop ABI does not match the JavaScript addon");
			}
			const auto RuntimeVersion = Copy(vs_interop_get_runtime_version());
			if (VersionComponents(RuntimeVersion) < VersionComponents(VEROSCRIPT_JAVASCRIPT_VERSION))
			{
				throw std::runtime_error("The JavaScript addon requires VeroScriptInterop " VEROSCRIPT_JAVASCRIPT_VERSION
					                         " or later, loaded " + RuntimeVersion);
			}
			const napi_property_descriptor Functions[]{
				VS_JS_FUNCTION("runtimeInfo", RuntimeInfo), VS_JS_FUNCTION("getLanguage", GetLanguage),
				VS_JS_FUNCTION("setLanguage", SetLanguage), VS_JS_FUNCTION("availableLanguages", Languages),
				VS_JS_FUNCTION("loadCatalogs", LoadCatalogs)
			};
			Check(Env, napi_define_properties(Env, Exports, sizeof(Functions) / sizeof(*Functions), Functions));
			AddValues(Env, Exports);
			AddSession(Env, Exports);
			AddBindings(Env, Exports);
			AddHostTypes(Env, Exports);
			return Exports;
		}
		catch (const FPendingException&)
		{}
		catch (const std::exception& Error)
		{
			napi_throw_error(Env, nullptr, Error.what());
		}
		return nullptr;
	}
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, VeroScript::JavaScript::Initialize)
