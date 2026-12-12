// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptMobileBridge.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>

namespace VeroScript::Mobile::Js
{
	namespace
	{
		vs_interop_string_view ToView(const std::string& Text) noexcept
		{
			return { Text.data(), Text.size() };
		}

		std::string FromView(vs_interop_string_view View)
		{
			return View.data ? std::string(View.data, static_cast<size_t>(View.size)) : std::string();
		}

		vs_interop_native_type ParseNativeType(const std::string& Name)
		{
			if (Name == "void") return VS_INTEROP_NATIVE_VOID;
			if (Name == "bool" || Name == "boolean") return VS_INTEROP_NATIVE_BOOL;
			if (Name == "int8") return VS_INTEROP_NATIVE_INT8;
			if (Name == "uint8") return VS_INTEROP_NATIVE_UINT8;
			if (Name == "int16") return VS_INTEROP_NATIVE_INT16;
			if (Name == "uint16") return VS_INTEROP_NATIVE_UINT16;
			if (Name == "int" || Name == "int32") return VS_INTEROP_NATIVE_INT32;
			if (Name == "uint" || Name == "uint32") return VS_INTEROP_NATIVE_UINT32;
			if (Name == "int64") return VS_INTEROP_NATIVE_INT64;
			if (Name == "uint64") return VS_INTEROP_NATIVE_UINT64;
			if (Name == "float") return VS_INTEROP_NATIVE_FLOAT;
			if (Name == "double") return VS_INTEROP_NATIVE_DOUBLE;
			if (Name == "string") return VS_INTEROP_NATIVE_STRING;
			if (Name == "bytes" || Name == "array<uint8>") return VS_INTEROP_NATIVE_ARRAY;
			return VS_INTEROP_NATIVE_VARIANT;
		}

		bool WriteEncodedToInterop(const FEncodedValue& Input, vs_interop_value* Dest, std::string& OutError)
		{
			vs_interop_status Status = VS_INTEROP_STATUS_OK;
			switch (Input.Kind)
			{
			case EValueKind::Undefined:
				Status = vs_interop_value_reset(Dest);
				break;
			case EValueKind::Null:
				Status = vs_interop_value_set_null(Dest);
				break;
			case EValueKind::Boolean:
				Status = vs_interop_value_set_bool(Dest, Input.BooleanValue ? 1 : 0);
				break;
			case EValueKind::Int32:
			{
				if (!std::isfinite(Input.NumberValue) ||
					Input.NumberValue < static_cast<double>(std::numeric_limits<int32_t>::min()) ||
					Input.NumberValue > static_cast<double>(std::numeric_limits<int32_t>::max()))
				{
					OutError = "Int32 value is non-finite or out of range";
					return false;
				}
				Status = vs_interop_value_set_int32(Dest, static_cast<int32_t>(Input.NumberValue));
				break;
			}
			case EValueKind::Uint32:
			{
				if (!std::isfinite(Input.NumberValue) ||
					Input.NumberValue < 0.0 ||
					Input.NumberValue > static_cast<double>(std::numeric_limits<uint32_t>::max()))
				{
					OutError = "Uint32 value is non-finite or out of range";
					return false;
				}
				Status = vs_interop_value_set_uint32(Dest, static_cast<uint32_t>(Input.NumberValue));
				break;
			}
			case EValueKind::Int64:
			{
				int64_t Parsed = 0;
				if (!FMobileBridge::ParseInt64(Input.TextValue, Parsed))
				{
					OutError = "Invalid int64 decimal string: " + Input.TextValue;
					return false;
				}
				Status = vs_interop_value_set_int64(Dest, Parsed);
				break;
			}
			case EValueKind::Uint64:
			{
				uint64_t Parsed = 0;
				if (!FMobileBridge::ParseUint64(Input.TextValue, Parsed))
				{
					OutError = "Invalid uint64 decimal string: " + Input.TextValue;
					return false;
				}
				Status = vs_interop_value_set_uint64(Dest, Parsed);
				break;
			}
			case EValueKind::Float:
				Status = vs_interop_value_set_float(Dest, static_cast<float>(Input.NumberValue));
				break;
			case EValueKind::Double:
				Status = vs_interop_value_set_double(Dest, Input.NumberValue);
				break;
			case EValueKind::String:
				Status = vs_interop_value_set_string(Dest, ToView(Input.TextValue));
				break;
			case EValueKind::Bytes:
			{
				std::vector<uint8_t> Bytes;
				if (!FMobileBridge::DecodeBase64(Input.TextValue, Bytes))
				{
					OutError = "Invalid Base64 byte payload";
					return false;
				}
				std::vector<vs_interop_value*> Elements;
				Elements.reserve(Bytes.size());
				auto CleanupElements = [&]()
				{
					for (auto* Elem : Elements)
					{
						vs_interop_value_destroy(Elem);
					}
				};
				for (uint8_t Byte : Bytes)
				{
					vs_interop_value* Elem = nullptr;
					if (vs_interop_value_create(&Elem) != VS_INTEROP_STATUS_OK ||
						vs_interop_value_set_uint8(Elem, Byte) != VS_INTEROP_STATUS_OK)
					{
						if (Elem)
						{
							vs_interop_value_destroy(Elem);
						}
						CleanupElements();
						OutError = "Failed to allocate byte element for VeroScript Interop array<uint8>";
						return false;
					}
					Elements.push_back(Elem);
				}
				const std::vector<const vs_interop_value*> ConstElements(Elements.begin(), Elements.end());
				Status = vs_interop_value_create_array(
					Dest,
					{ "uint8", 5 },
					ConstElements.empty() ? nullptr : ConstElements.data(),
					ConstElements.size());
				CleanupElements();
				break;
			}
			}
			if (Status != VS_INTEROP_STATUS_OK)
			{
				OutError = "Failed to marshal value to VeroScript Interop (status " + std::to_string(static_cast<int>(Status)) + ")";
				return false;
			}
			return true;
		}

		bool ReadInteropToEncoded(const vs_interop_value* Source, FEncodedValue& OutValue, std::string& OutError)
		{
			const vs_interop_value_kind Kind = vs_interop_value_get_kind(Source);
			OutValue = {};
			switch (Kind)
			{
			case VS_INTEROP_VALUE_INVALID:
				OutValue.Kind = EValueKind::Undefined;
				return true;
			case VS_INTEROP_VALUE_NULL:
				OutValue.Kind = EValueKind::Null;
				return true;
			case VS_INTEROP_VALUE_BOOL:
			{
				uint8_t V = 0;
				vs_interop_value_get_bool(Source, &V);
				OutValue.Kind = EValueKind::Boolean;
				OutValue.BooleanValue = V != 0;
				return true;
			}
			case VS_INTEROP_VALUE_INT8:
			{
				int8_t V = 0;
				vs_interop_value_get_int8(Source, &V);
				OutValue.Kind = EValueKind::Int32;
				OutValue.NumberValue = static_cast<double>(V);
				return true;
			}
			case VS_INTEROP_VALUE_UINT8:
			{
				uint8_t V = 0;
				vs_interop_value_get_uint8(Source, &V);
				OutValue.Kind = EValueKind::Uint32;
				OutValue.NumberValue = static_cast<double>(V);
				return true;
			}
			case VS_INTEROP_VALUE_INT16:
			{
				int16_t V = 0;
				vs_interop_value_get_int16(Source, &V);
				OutValue.Kind = EValueKind::Int32;
				OutValue.NumberValue = static_cast<double>(V);
				return true;
			}
			case VS_INTEROP_VALUE_UINT16:
			{
				uint16_t V = 0;
				vs_interop_value_get_uint16(Source, &V);
				OutValue.Kind = EValueKind::Uint32;
				OutValue.NumberValue = static_cast<double>(V);
				return true;
			}
			case VS_INTEROP_VALUE_INT32:
			{
				int32_t V = 0;
				vs_interop_value_get_int32(Source, &V);
				OutValue.Kind = EValueKind::Int32;
				OutValue.NumberValue = static_cast<double>(V);
				return true;
			}
			case VS_INTEROP_VALUE_UINT32:
			{
				uint32_t V = 0;
				vs_interop_value_get_uint32(Source, &V);
				OutValue.Kind = EValueKind::Uint32;
				OutValue.NumberValue = static_cast<double>(V);
				return true;
			}
			case VS_INTEROP_VALUE_INT64:
			{
				int64_t V = 0;
				vs_interop_value_get_int64(Source, &V);
				OutValue.Kind = EValueKind::Int64;
				OutValue.TextValue = FMobileBridge::FormatInt64(V);
				return true;
			}
			case VS_INTEROP_VALUE_UINT64:
			{
				uint64_t V = 0;
				vs_interop_value_get_uint64(Source, &V);
				OutValue.Kind = EValueKind::Uint64;
				OutValue.TextValue = FMobileBridge::FormatUint64(V);
				return true;
			}
			case VS_INTEROP_VALUE_FLOAT:
			{
				float V = 0.0f;
				vs_interop_value_get_float(Source, &V);
				OutValue.Kind = EValueKind::Float;
				OutValue.NumberValue = static_cast<double>(V);
				return true;
			}
			case VS_INTEROP_VALUE_DOUBLE:
			{
				double V = 0.0;
				vs_interop_value_get_double(Source, &V);
				OutValue.Kind = EValueKind::Double;
				OutValue.NumberValue = V;
				return true;
			}
			case VS_INTEROP_VALUE_STRING:
			{
				vs_interop_string_view View{};
				if (vs_interop_value_get_string(Source, &View) == VS_INTEROP_STATUS_OK)
				{
					OutValue.Kind = EValueKind::String;
					OutValue.TextValue = FromView(View);
					return true;
				}
				break;
			}
			case VS_INTEROP_VALUE_ARRAY:
			case VS_INTEROP_VALUE_NATIVE_ARRAY:
			{
				vs_interop_string_view TypeView{};
				std::string TypeName;
				if (vs_interop_value_get_type_name(Source, &TypeView) == VS_INTEROP_STATUS_OK)
				{
					TypeName = FromView(TypeView);
				}
				const bool bIsByteArray = (TypeName == "array<uint8>" || TypeName == "uint8[]" ||
					TypeName == "array<unsigned char>" || TypeName == "unsigned char[]");
				uint64_t Count = 0;
				if (vs_interop_value_sequence_count(Source, &Count) == VS_INTEROP_STATUS_OK)
				{
					if (Count == 0 && bIsByteArray)
					{
						OutValue.Kind = EValueKind::Bytes;
						OutValue.TextValue.clear();
						return true;
					}
					std::vector<uint8_t> Bytes;
					Bytes.reserve(static_cast<size_t>(Count));
					bool bAllUint8 = bIsByteArray || Count > 0;
					vs_interop_value* Elem = nullptr;
					if (vs_interop_value_create(&Elem) == VS_INTEROP_STATUS_OK && Elem)
					{
						for (uint64_t Index = 0; Index < Count; ++Index)
						{
							if (vs_interop_value_sequence_get(Source, Index, Elem) != VS_INTEROP_STATUS_OK ||
								vs_interop_value_get_kind(Elem) != VS_INTEROP_VALUE_UINT8)
							{
								bAllUint8 = false;
								break;
							}
							uint8_t Byte = 0;
							if (vs_interop_value_get_uint8(Elem, &Byte) != VS_INTEROP_STATUS_OK)
							{
								bAllUint8 = false;
								break;
							}
							Bytes.push_back(Byte);
						}
						vs_interop_value_destroy(Elem);
					}
					else
					{
						bAllUint8 = false;
					}
					if (bAllUint8)
					{
						OutValue.Kind = EValueKind::Bytes;
						OutValue.TextValue = FMobileBridge::EncodeBase64(Bytes.data(), Bytes.size());
						return true;
					}
				}
				OutValue.Kind = EValueKind::Undefined;
				return true;
			}
			default:
			{
				OutValue.Kind = EValueKind::Undefined;
				return true;
			}
			}
			OutError = "Unsupported VeroScript Interop value kind";
			return false;
		}

		std::string ReadSessionError(vs_interop_session* Session, vs_interop_status Status)
		{
			if (Session)
			{
				uint64_t Required = 0;
				if (vs_interop_session_copy_last_error(Session, nullptr, 0, &Required) == VS_INTEROP_STATUS_BUFFER_TOO_SMALL &&
					Required > 1)
				{
					std::string Buffer(static_cast<size_t>(Required), '\0');
					if (vs_interop_session_copy_last_error(Session, Buffer.data(), Required, &Required) == VS_INTEROP_STATUS_OK)
					{
						if (!Buffer.empty() && Buffer.back() == '\0')
						{
							Buffer.pop_back();
						}
						return Buffer;
					}
				}
			}
			return "VeroScript Interop error (status " + std::to_string(static_cast<int>(Status)) + ")";
		}

		std::vector<FDiagnostic> ReadDiagnostics(vs_interop_session* Session)
		{
			std::vector<FDiagnostic> Result;
			const uint64_t Count = vs_interop_session_diagnostic_count(Session);
			Result.reserve(static_cast<size_t>(Count));
			for (uint64_t Index = 0; Index < Count; ++Index)
			{
				vs_interop_diagnostic Entry{};
				Entry.struct_size = sizeof(Entry);
				uint32_t Severity = 0;
				if (vs_interop_session_get_diagnostic(Session, Index, &Entry) == VS_INTEROP_STATUS_OK)
				{
					vs_interop_session_get_diagnostic_severity(Session, Index, &Severity);
					Result.push_back({
						FromView(Entry.message),
						FromView(Entry.message_id),
						FromView(Entry.file_label),
						static_cast<uint32_t>(Entry.line),
						static_cast<uint32_t>(Entry.column),
						Severity,
					});
				}
			}
			return Result;
		}
	}

	struct FMobileBridge::FCallbackBinding
	{
		FSessionRecord* Session = nullptr;
		FSyncCallbackHandler Handler;
	};

	struct FMobileBridge::FSessionRecord
	{
		~FSessionRecord()
		{
			if (Native && OwnerThread == std::this_thread::get_id())
			{
				if (vs_interop_session_destroy(Native) == VS_INTEROP_STATUS_OK)
				{
					Native = nullptr;
				}
			}
		}

		std::mutex StateMutex;
		std::condition_variable CancelCv;
		vs_interop_session* Native = nullptr;
		std::thread::id OwnerThread = std::this_thread::get_id();
		uint32_t ActiveCalls = 0;
		uint32_t PendingCancels = 0;
		bool DestroyRequested = false;
		std::mutex OutputMutex;
		std::vector<std::string> OutputLines;
		std::mutex EventMutex;
		std::vector<std::string> AsyncEvents;
		std::vector<std::unique_ptr<FCallbackBinding>> Bindings;
	};

	struct FMobileBridge::FActiveCallGuard
	{
		explicit FActiveCallGuard(std::shared_ptr<FSessionRecord> InSession) noexcept
			: Session(std::move(InSession))
		{
		}

		~FActiveCallGuard()
		{
			if (!Session)
			{
				return;
			}
			vs_interop_session* ToDestroy = nullptr;
			{
				std::unique_lock<std::mutex> Lock(Session->StateMutex);
				if (Session->ActiveCalls > 0)
				{
					--Session->ActiveCalls;
				}
				if (Session->ActiveCalls == 0 && Session->DestroyRequested && Session->Native)
				{
					Session->CancelCv.wait(Lock, [&]() { return Session->PendingCancels == 0; });
					if (Session->Native && Session->OwnerThread == std::this_thread::get_id())
					{
						ToDestroy = Session->Native;
						Session->Native = nullptr;
					}
				}
			}
			if (ToDestroy)
			{
				if (vs_interop_session_destroy(ToDestroy) == VS_INTEROP_STATUS_WRONG_THREAD)
				{
					const std::lock_guard<std::mutex> Lock(Session->StateMutex);
					Session->Native = ToDestroy;
				}
			}
		}

		std::shared_ptr<FSessionRecord> Session;
	};

	FCallContext::FCallContext(vs_interop_call_context* InNative, bool* InActiveFlag) noexcept
		: Native(InNative)
		, ActiveFlag(InActiveFlag)
	{
	}

	FEncodedValue FCallContext::CallNested(const std::string& Name, const std::vector<FEncodedValue>& Args, std::string& OutError)
	{
		if (!Native || !ActiveFlag || !*ActiveFlag)
		{
			OutError = "VeroScript callback context is no longer active";
			return {};
		}
		std::vector<vs_interop_value*> NativeArgs;
		NativeArgs.reserve(Args.size());
		auto Cleanup = [&]()
		{
			for (auto* Ptr : NativeArgs)
			{
				vs_interop_value_destroy(Ptr);
			}
		};
		for (const auto& Arg : Args)
		{
			vs_interop_value* V = nullptr;
			if (vs_interop_value_create(&V) != VS_INTEROP_STATUS_OK || !WriteEncodedToInterop(Arg, V, OutError))
			{
				if (V)
				{
					vs_interop_value_destroy(V);
				}
				Cleanup();
				return {};
			}
			NativeArgs.push_back(V);
		}

		vs_interop_value* ReturnValue = nullptr;
		vs_interop_value_create(&ReturnValue);
		vs_interop_nested_result NestedResult{};
		NestedResult.struct_size = sizeof(NestedResult);
		const vs_interop_status Status = vs_interop_call_context_invoke_function(
			Native,
			ToView(Name),
			NativeArgs.data(),
			NativeArgs.size(),
			ReturnValue,
			&NestedResult);
		Cleanup();

		FEncodedValue Encoded;
		if (Status != VS_INTEROP_STATUS_OK)
		{
			OutError = "Nested script call failed (status " + std::to_string(static_cast<int>(Status)) + ")";
		}
		else if (NestedResult.outcome == VS_INTEROP_NESTED_EXITED)
		{
			OutError = "Nested script call requested exit (code " + std::to_string(NestedResult.exit_code) + ")";
		}
		else
		{
			ReadInteropToEncoded(ReturnValue, Encoded, OutError);
		}
		if (ReturnValue)
		{
			vs_interop_value_destroy(ReturnValue);
		}
		return Encoded;
	}

	bool FCallContext::SetRefArgument(uint32_t Index, const FEncodedValue& Value, std::string& OutError)
	{
		if (!Native || !ActiveFlag || !*ActiveFlag)
		{
			OutError = "VeroScript callback context is no longer active";
			return false;
		}
		vs_interop_value* MutableArg = nullptr;
		const vs_interop_status Status = vs_interop_call_context_get_mutable_argument(Native, Index, &MutableArg);
		if (Status != VS_INTEROP_STATUS_OK || !MutableArg)
		{
			OutError = "Failed to access mutable ref argument at index " + std::to_string(Index);
			return false;
		}
		return WriteEncodedToInterop(Value, MutableArg, OutError);
	}

	FMobileBridge::FMobileBridge() = default;

	FMobileBridge::~FMobileBridge()
	{
		DestroyAllSessions();
	}

	FRuntimeInfo FMobileBridge::GetRuntimeInfo()
	{
		return {
			FromView(vs_interop_get_runtime_version()),
			FromView(vs_interop_get_host_platform()),
			vs_interop_get_abi_version(),
			vs_interop_get_capabilities(),
		};
	}

	std::string FMobileBridge::GetLanguage()
	{
		return FromView(vs_interop_locale_get_language());
	}

	bool FMobileBridge::SetLanguage(const std::string& Tag, std::string& OutError)
	{
		const vs_interop_status Status = vs_interop_locale_set_language(ToView(Tag));
		if (Status != VS_INTEROP_STATUS_OK)
		{
			OutError = "Failed to set VeroScript language tag: " + Tag;
			return false;
		}
		return true;
	}

	bool FMobileBridge::LoadCatalogs(const std::string& Directory, std::string& OutError)
	{
		vs_interop_buffer* Buffer = nullptr;
		const vs_interop_status Status = vs_interop_locale_merge_catalog_directory(ToView(Directory), 0, &Buffer);
		if (Status != VS_INTEROP_STATUS_OK)
		{
			if (Buffer)
			{
				const auto View = vs_interop_buffer_view(Buffer);
				OutError.assign(reinterpret_cast<const char*>(View.data), static_cast<size_t>(View.size));
				vs_interop_buffer_destroy(Buffer);
			}
			else
			{
				OutError = "Failed to load VeroScript localization catalogs from " + Directory;
			}
			return false;
		}
		if (Buffer)
		{
			vs_interop_buffer_destroy(Buffer);
		}
		return true;
	}

	bool FMobileBridge::ParseInt64(const std::string& Text, int64_t& OutValue)
	{
		if (Text.empty())
		{
			return false;
		}
		const auto Result = std::from_chars(Text.data(), Text.data() + Text.size(), OutValue, 10);
		return Result.ec == std::errc{} && Result.ptr == Text.data() + Text.size();
	}

	bool FMobileBridge::ParseUint64(const std::string& Text, uint64_t& OutValue)
	{
		if (Text.empty())
		{
			return false;
		}
		const auto Result = std::from_chars(Text.data(), Text.data() + Text.size(), OutValue, 10);
		return Result.ec == std::errc{} && Result.ptr == Text.data() + Text.size();
	}

	std::string FMobileBridge::FormatInt64(int64_t Value)
	{
		char Buffer[32];
		const auto Result = std::to_chars(Buffer, Buffer + sizeof(Buffer), Value, 10);
		return std::string(Buffer, Result.ptr);
	}

	std::string FMobileBridge::FormatUint64(uint64_t Value)
	{
		char Buffer[32];
		const auto Result = std::to_chars(Buffer, Buffer + sizeof(Buffer), Value, 10);
		return std::string(Buffer, Result.ptr);
	}

	std::string FMobileBridge::EncodeBase64(const uint8_t* Data, size_t Size)
	{
		static constexpr char Table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string Out;
		Out.reserve(((Size + 2) / 3) * 4);
		for (size_t I = 0; I < Size; I += 3)
		{
			const uint32_t B0 = Data[I];
			const bool Has1 = I + 1 < Size;
			const bool Has2 = I + 2 < Size;
			const uint32_t B1 = Has1 ? Data[I + 1] : 0;
			const uint32_t B2 = Has2 ? Data[I + 2] : 0;
			const uint32_t Triple = (B0 << 16) | (B1 << 8) | B2;
			Out.push_back(Table[(Triple >> 18) & 0x3F]);
			Out.push_back(Table[(Triple >> 12) & 0x3F]);
			Out.push_back(Has1 ? Table[(Triple >> 6) & 0x3F] : '=');
			Out.push_back(Has2 ? Table[Triple & 0x3F] : '=');
		}
		return Out;
	}

	bool FMobileBridge::DecodeBase64(const std::string& Text, std::vector<uint8_t>& OutBytes)
	{
		OutBytes.clear();
		if (Text.empty())
		{
			return true;
		}
		if (Text.size() % 4 != 0)
		{
			return false;
		}
		auto DecodeChar = [](char Ch) -> int
		{
			if (Ch >= 'A' && Ch <= 'Z') return Ch - 'A';
			if (Ch >= 'a' && Ch <= 'z') return Ch - 'a' + 26;
			if (Ch >= '0' && Ch <= '9') return Ch - '0' + 52;
			if (Ch == '+') return 62;
			if (Ch == '/') return 63;
			return -1;
		};
		const size_t Padding = (Text[Text.size() - 2] == '=') ? 2 :
			(Text.back() == '=' ? 1 : 0);
		if (Text[Text.size() - 2] == '=' && Text.back() != '=')
		{
			return false;
		}
		const size_t ByteLen = (Text.size() / 4) * 3 - Padding;
		OutBytes.reserve(ByteLen);
		for (size_t I = 0; I < Text.size(); I += 4)
		{
			const bool IsFinalBlock = (I + 4 == Text.size());
			const bool Pad2 = (Text[I + 2] == '=');
			const bool Pad3 = (Text[I + 3] == '=');
			if (Text[I] == '=' || Text[I + 1] == '=')
			{
				OutBytes.clear();
				return false;
			}
			if (!IsFinalBlock && (Pad2 || Pad3))
			{
				OutBytes.clear();
				return false;
			}
			if (Pad2 && !Pad3)
			{
				OutBytes.clear();
				return false;
			}
			const int C0 = DecodeChar(Text[I]);
			const int C1 = DecodeChar(Text[I + 1]);
			const int C2 = Pad2 ? 0 : DecodeChar(Text[I + 2]);
			const int C3 = Pad3 ? 0 : DecodeChar(Text[I + 3]);
			if (C0 < 0 || C1 < 0 || C2 < 0 || C3 < 0)
			{
				OutBytes.clear();
				return false;
			}
			// Reject non-canonical non-zero unused padding bits (RFC 4648).
			if (Pad2 && (C1 & 0x0F) != 0)
			{
				OutBytes.clear();
				return false;
			}
			if (!Pad2 && Pad3 && (C2 & 0x03) != 0)
			{
				OutBytes.clear();
				return false;
			}
			const uint32_t Triple = (static_cast<uint32_t>(C0) << 18) |
				(static_cast<uint32_t>(C1) << 12) |
				(static_cast<uint32_t>(C2) << 6) |
				static_cast<uint32_t>(C3);
			OutBytes.push_back(static_cast<uint8_t>((Triple >> 16) & 0xFF));
			if (!Pad2)
			{
				OutBytes.push_back(static_cast<uint8_t>((Triple >> 8) & 0xFF));
			}
			if (!Pad3)
			{
				OutBytes.push_back(static_cast<uint8_t>(Triple & 0xFF));
			}
		}
		return true;
	}

	uint64_t FMobileBridge::CreateSession(const FSessionConfig& Config, std::string& OutError)
	{
		ReapPendingDestroysOnCurrentThread();
		if (vs_interop_get_abi_version() != VS_INTEROP_ABI_VERSION)
		{
			OutError = "VeroScript Interop ABI mismatch";
			return 0;
		}
		auto Record = std::make_shared<FSessionRecord>();
		Record->OwnerThread = std::this_thread::get_id();

		vs_interop_session_options Options{};
		Options.struct_size = sizeof(Options);
		Options.user_data = Record.get();
		Options.print_callback = [](vs_interop_string_view Line, void* UserData) noexcept
		{
			auto* Session = static_cast<FSessionRecord*>(UserData);
			try
			{
				const std::lock_guard<std::mutex> Lock(Session->OutputMutex);
				Session->OutputLines.push_back(FromView(Line));
			}
			catch (...)
			{
			}
		};

		const vs_interop_status CreateStatus = vs_interop_session_create(&Options, &Record->Native);
		if (CreateStatus != VS_INTEROP_STATUS_OK || !Record->Native)
		{
			OutError = ReadSessionError(nullptr, CreateStatus);
			return 0;
		}

		std::vector<vs_interop_string_view> StdlibViews;
		StdlibViews.reserve(Config.StdlibPaths.size());
		for (const auto& Path : Config.StdlibPaths) StdlibViews.push_back(ToView(Path));
		std::vector<vs_interop_string_view> ImportViews;
		ImportViews.reserve(Config.ImportPaths.size());
		for (const auto& Path : Config.ImportPaths) ImportViews.push_back(ToView(Path));
		std::vector<vs_interop_string_view> DefineViews;
		DefineViews.reserve(Config.Defines.size());
		for (const auto& Def : Config.Defines) DefineViews.push_back(ToView(Def));

		vs_interop_config NativeConfig{};
		NativeConfig.struct_size = sizeof(NativeConfig);
		NativeConfig.execution_backend = VS_INTEROP_BACKEND_VM;
		NativeConfig.stdlib_search_paths = { StdlibViews.data(), StdlibViews.size() };
		NativeConfig.import_paths = { ImportViews.data(), ImportViews.size() };
		NativeConfig.defines = { DefineViews.data(), DefineViews.size() };
		NativeConfig.max_call_depth = Config.MaxCallDepth;
		NativeConfig.max_instructions = Config.MaxInstructions;
		NativeConfig.timeout_milliseconds = Config.TimeoutMilliseconds;

		const vs_interop_status ConfigStatus = vs_interop_session_apply_config(Record->Native, &NativeConfig);
		if (ConfigStatus != VS_INTEROP_STATUS_OK)
		{
			OutError = ReadSessionError(Record->Native, ConfigStatus);
			vs_interop_session_destroy(Record->Native);
			Record->Native = nullptr;
			return 0;
		}

		const std::lock_guard<std::mutex> Lock(Mutex);
		const uint64_t Id = NextSessionId++;
		Sessions.emplace(Id, std::move(Record));
		return Id;
	}

	std::shared_ptr<FMobileBridge::FSessionRecord> FMobileBridge::AcquireSessionOnOwnerThread(
		uint64_t SessionId, bool bEnterActiveCall, std::string& OutError)
	{
		ReapPendingDestroysOnCurrentThread();
		std::shared_ptr<FSessionRecord> Record;
		{
			const std::lock_guard<std::mutex> Lock(Mutex);
			const auto It = Sessions.find(SessionId);
			if (It == Sessions.end() || !It->second)
			{
				OutError = "VeroScript mobile session handle is closed or invalid";
				return nullptr;
			}
			Record = It->second;
		}
		const std::lock_guard<std::mutex> StateLock(Record->StateMutex);
		if (!Record->Native || Record->DestroyRequested)
		{
			OutError = "VeroScript mobile session handle is closed or invalid";
			return nullptr;
		}
		if (Record->OwnerThread != std::this_thread::get_id())
		{
			OutError = "VeroScript Session requires its owning JS runtime thread; use PostAsyncEvent for cross-thread delivery";
			return nullptr;
		}
		if (Record->ActiveCalls > 0)
		{
			OutError = "VeroScript Session is active inside a synchronous host callback; use CallContext for nested calls";
			return nullptr;
		}
		if (bEnterActiveCall)
		{
			++Record->ActiveCalls;
		}
		return Record;
	}

	bool FMobileBridge::DestroySession(uint64_t SessionId, std::string& OutError)
	{
		ReapPendingDestroysOnCurrentThread();
		std::shared_ptr<FSessionRecord> Owned;
		{
			const std::lock_guard<std::mutex> Lock(Mutex);
			const auto It = Sessions.find(SessionId);
			if (It == Sessions.end())
			{
				return true;
			}
			Owned = It->second;
			const std::lock_guard<std::mutex> StateLock(Owned->StateMutex);
			if (Owned->OwnerThread != std::this_thread::get_id())
			{
				OutError = "VeroScript Session must be closed on its owning JS runtime thread";
				return false;
			}
			if (Owned->ActiveCalls > 0)
			{
				OutError = "Cannot destroy VeroScript Session while a synchronous callback is active";
				return false;
			}
			Owned->DestroyRequested = true;
			Sessions.erase(It);
		}
		vs_interop_session* ToDestroy = nullptr;
		{
			const std::lock_guard<std::mutex> StateLock(Owned->StateMutex);
			if (Owned->ActiveCalls == 0 && Owned->Native)
			{
				ToDestroy = Owned->Native;
				Owned->Native = nullptr;
			}
		}
		if (ToDestroy)
		{
			vs_interop_session_destroy(ToDestroy);
		}
		return true;
	}

	void FMobileBridge::ReapPendingDestroysOnCurrentThread()
	{
		const auto CurrentThread = std::this_thread::get_id();
		std::vector<std::shared_ptr<FSessionRecord>> Ready;
		{
			const std::lock_guard<std::mutex> Lock(Mutex);
			auto It = PendingOwnerDestroys.begin();
			while (It != PendingOwnerDestroys.end())
			{
				auto& Rec = *It;
				if (!Rec)
				{
					It = PendingOwnerDestroys.erase(It);
					continue;
				}
				bool bDone = false;
				bool bCanReap = false;
				{
					const std::lock_guard<std::mutex> StateLock(Rec->StateMutex);
					if (!Rec->Native)
					{
						bDone = true;
					}
					else if (Rec->OwnerThread == CurrentThread && Rec->ActiveCalls == 0 && Rec->PendingCancels == 0)
					{
						bCanReap = true;
					}
				}
				if (bDone)
				{
					It = PendingOwnerDestroys.erase(It);
				}
				else if (bCanReap)
				{
					Ready.push_back(std::move(Rec));
					It = PendingOwnerDestroys.erase(It);
				}
				else
				{
					++It;
				}
			}
		}
		std::vector<std::shared_ptr<FSessionRecord>> Retry;
		for (auto& Rec : Ready)
		{
			vs_interop_session* ToDestroy = nullptr;
			{
				const std::lock_guard<std::mutex> StateLock(Rec->StateMutex);
				if (Rec->Native && Rec->OwnerThread == CurrentThread && Rec->ActiveCalls == 0 && Rec->PendingCancels == 0)
				{
					ToDestroy = Rec->Native;
					Rec->Native = nullptr;
				}
			}
			if (ToDestroy)
			{
				if (vs_interop_session_destroy(ToDestroy) == VS_INTEROP_STATUS_WRONG_THREAD)
				{
					const std::lock_guard<std::mutex> StateLock(Rec->StateMutex);
					Rec->Native = ToDestroy;
					Retry.push_back(std::move(Rec));
				}
			}
		}
		if (!Retry.empty())
		{
			const std::lock_guard<std::mutex> Lock(Mutex);
			PendingOwnerDestroys.insert(
				PendingOwnerDestroys.end(),
				std::make_move_iterator(Retry.begin()),
				std::make_move_iterator(Retry.end()));
		}
	}

	void FMobileBridge::DrainPendingDestroys()
	{
		ReapPendingDestroysOnCurrentThread();
	}

	size_t FMobileBridge::PendingDestroyCount() const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		return PendingOwnerDestroys.size();
	}

	void FMobileBridge::DestroyAllSessions()
	{
		std::unordered_map<uint64_t, std::shared_ptr<FSessionRecord>> Snapshot;
		{
			const std::lock_guard<std::mutex> Lock(Mutex);
			Snapshot.swap(Sessions);
		}
		const auto CurrentThread = std::this_thread::get_id();
		std::vector<std::shared_ptr<FSessionRecord>> Deferred;
		for (auto& Entry : Snapshot)
		{
			auto& Rec = Entry.second;
			if (!Rec)
			{
				continue;
			}
			vs_interop_session* ToDestroy = nullptr;
			vs_interop_session* ToCancel = nullptr;
			bool bDeferToOwner = false;
			{
				const std::lock_guard<std::mutex> StateLock(Rec->StateMutex);
				Rec->DestroyRequested = true;
				if (!Rec->Native)
				{
					continue;
				}
				if (Rec->ActiveCalls == 0)
				{
					if (Rec->OwnerThread == CurrentThread && Rec->PendingCancels == 0)
					{
						ToDestroy = Rec->Native;
						Rec->Native = nullptr;
					}
					else
					{
						bDeferToOwner = true;
					}
				}
				else
				{
					// Pin Native with PendingCancels so FActiveCallGuard cannot destroy it mid-cancel.
					ToCancel = Rec->Native;
					++Rec->PendingCancels;
				}
			}
			if (ToCancel)
			{
				vs_interop_session_request_cancel(ToCancel);
				const std::lock_guard<std::mutex> StateLock(Rec->StateMutex);
				if (Rec->PendingCancels > 0)
				{
					--Rec->PendingCancels;
				}
				if (Rec->PendingCancels == 0)
				{
					Rec->CancelCv.notify_all();
				}
			}
			if (ToDestroy)
			{
				if (vs_interop_session_destroy(ToDestroy) == VS_INTEROP_STATUS_WRONG_THREAD)
				{
					const std::lock_guard<std::mutex> StateLock(Rec->StateMutex);
					Rec->Native = ToDestroy;
					bDeferToOwner = true;
				}
			}
			if (bDeferToOwner)
			{
				Deferred.push_back(std::move(Rec));
			}
		}
		if (!Deferred.empty())
		{
			const std::lock_guard<std::mutex> Lock(Mutex);
			PendingOwnerDestroys.insert(
				PendingOwnerDestroys.end(),
				std::make_move_iterator(Deferred.begin()),
				std::make_move_iterator(Deferred.end()));
		}
		ReapPendingDestroysOnCurrentThread();
	}

	bool FMobileBridge::LoadSource(uint64_t SessionId, const std::string& Source, const std::string& FileLabel,
		FRunResult& OutResult, std::string& OutError)
	{
		auto Session = AcquireSessionOnOwnerThread(SessionId, true, OutError);
		if (!Session)
		{
			return false;
		}
		const FActiveCallGuard Guard(Session);
		vs_interop_run_result NativeResult{};
		NativeResult.struct_size = sizeof(NativeResult);
		const vs_interop_status Status = vs_interop_session_load_source(
			Session->Native,
			ToView(Source),
			ToView(FileLabel.empty() ? std::string("<react-native>") : FileLabel),
			&NativeResult);
		if (Status != VS_INTEROP_STATUS_OK)
		{
			OutError = ReadSessionError(Session->Native, Status);
			return false;
		}
		OutResult.Success = NativeResult.success != 0;
		OutResult.ExitRequested = NativeResult.exit_requested != 0;
		OutResult.ExitCode = NativeResult.exit_code;
		OutResult.Diagnostics = ReadDiagnostics(Session->Native);
		return true;
	}

	bool FMobileBridge::Run(uint64_t SessionId, const std::string& Mode, FRunResult& OutResult, std::string& OutError)
	{
		auto Session = AcquireSessionOnOwnerThread(SessionId, true, OutError);
		if (!Session)
		{
			return false;
		}
		const FActiveCallGuard Guard(Session);
		vs_interop_run_mode RunMode = VS_INTEROP_RUN_SCRIPT;
		if (Mode == "eval") RunMode = VS_INTEROP_RUN_EVAL;
		else if (Mode == "evalOnce") RunMode = VS_INTEROP_RUN_EVAL_ONCE;

		vs_interop_run_result NativeResult{};
		NativeResult.struct_size = sizeof(NativeResult);
		const vs_interop_status Status = vs_interop_session_run(Session->Native, RunMode, &NativeResult);
		if (Status != VS_INTEROP_STATUS_OK)
		{
			OutError = ReadSessionError(Session->Native, Status);
			return false;
		}
		OutResult.Success = NativeResult.success != 0;
		OutResult.ExitRequested = NativeResult.exit_requested != 0;
		OutResult.ExitCode = NativeResult.exit_code;
		OutResult.Diagnostics = ReadDiagnostics(Session->Native);
		return true;
	}

	bool FMobileBridge::CallFunction(uint64_t SessionId, const std::string& Name, const std::vector<FEncodedValue>& Args,
		FEncodedValue& OutResult, int32_t* OutExitCode, bool* OutExitRequested, std::string& OutError)
	{
		auto Session = AcquireSessionOnOwnerThread(SessionId, true, OutError);
		if (!Session)
		{
			return false;
		}
		const FActiveCallGuard Guard(Session);
		std::vector<vs_interop_value*> NativeArgs;
		NativeArgs.reserve(Args.size());
		auto Cleanup = [&]()
		{
			for (auto* Ptr : NativeArgs)
			{
				vs_interop_value_destroy(Ptr);
			}
		};
		for (const auto& Arg : Args)
		{
			vs_interop_value* V = nullptr;
			if (vs_interop_value_create(&V) != VS_INTEROP_STATUS_OK || !WriteEncodedToInterop(Arg, V, OutError))
			{
				if (V)
				{
					vs_interop_value_destroy(V);
				}
				Cleanup();
				return false;
			}
			NativeArgs.push_back(V);
		}

		vs_interop_value* ReturnValue = nullptr;
		vs_interop_value_create(&ReturnValue);
		vs_interop_run_result NativeResult{};
		NativeResult.struct_size = sizeof(NativeResult);

		const vs_interop_status Status = vs_interop_session_call_function(
			Session->Native,
			ToView(Name),
			NativeArgs.data(),
			NativeArgs.size(),
			ReturnValue,
			&NativeResult);
		Cleanup();

		if (OutExitRequested) *OutExitRequested = NativeResult.exit_requested != 0;
		if (OutExitCode) *OutExitCode = NativeResult.exit_code;

		bool Ok = false;
		if (Status != VS_INTEROP_STATUS_OK)
		{
			OutError = ReadSessionError(Session->Native, Status);
		}
		else if (NativeResult.exit_requested)
		{
			OutError = "VeroScript requested exit (code " + std::to_string(NativeResult.exit_code) + ")";
		}
		else
		{
			Ok = ReadInteropToEncoded(ReturnValue, OutResult, OutError);
		}
		if (ReturnValue)
		{
			vs_interop_value_destroy(ReturnValue);
		}
		return Ok;
	}

	bool FMobileBridge::RegisterSyncCallback(uint64_t SessionId, const FCallbackSpec& Spec,
		FSyncCallbackHandler Handler, std::string& OutError)
	{
		auto Session = AcquireSessionOnOwnerThread(SessionId, true, OutError);
		if (!Session)
		{
			return false;
		}
		const FActiveCallGuard Guard(Session);
		auto Binding = std::make_unique<FCallbackBinding>();
		Binding->Session = Session.get();
		Binding->Handler = std::move(Handler);

		std::vector<vs_interop_native_param_desc> Params;
		Params.reserve(Spec.ParameterTypes.size());
		for (size_t Index = 0; Index < Spec.ParameterTypes.size(); ++Index)
		{
			vs_interop_native_param_desc Param{};
			Param.struct_size = sizeof(Param);
			Param.type.struct_size = sizeof(Param.type);
			Param.type.type = ParseNativeType(Spec.ParameterTypes[Index]);
			const bool IsRef = std::find(
				Spec.RefParameterIndices.begin(),
				Spec.RefParameterIndices.end(),
				static_cast<uint32_t>(Index)) != Spec.RefParameterIndices.end();
			if (IsRef)
			{
				Param.flags = VS_INTEROP_PARAM_REF;
			}
			Params.push_back(Param);
		}

		vs_interop_host_function_desc Desc{};
		Desc.struct_size = sizeof(Desc);
		Desc.name = ToView(Spec.Name);
		Desc.return_type.struct_size = sizeof(Desc.return_type);
		Desc.return_type.type = ParseNativeType(Spec.ReturnType);
		Desc.parameters = Params.data();
		Desc.parameter_count = Params.size();
		Desc.user_data = Binding.get();
		Desc.callback = [](vs_interop_call_context* NativeContext, vs_interop_value* ReturnValue, void* UserData) noexcept -> vs_interop_callback_result
		{
			auto* Item = static_cast<FCallbackBinding*>(UserData);
			if (!Item || !Item->Session || Item->Session->OwnerThread != std::this_thread::get_id())
			{
				return VS_INTEROP_CALLBACK_ERROR;
			}
			try
			{
				const uint64_t ArgCount = vs_interop_call_context_argument_count(NativeContext);
				std::vector<FEncodedValue> Args;
				Args.reserve(static_cast<size_t>(ArgCount));
				std::string Error;
				for (uint64_t Index = 0; Index < ArgCount; ++Index)
				{
					const vs_interop_value* NativeArg = nullptr;
					if (vs_interop_call_context_get_argument(NativeContext, Index, &NativeArg) != VS_INTEROP_STATUS_OK)
					{
						return VS_INTEROP_CALLBACK_ERROR;
					}
					FEncodedValue Encoded;
					if (!ReadInteropToEncoded(NativeArg, Encoded, Error))
					{
						return VS_INTEROP_CALLBACK_ERROR;
					}
					Args.push_back(std::move(Encoded));
				}

				bool CallbackActive = true;
				FCallContext Context(NativeContext, &CallbackActive);
				FEncodedValue Result;
				const bool Ok = Item->Handler(Args, Context, Result, Error);
				CallbackActive = false;
				if (!Ok)
				{
					if (!Error.empty())
					{
						vs_interop_call_context_set_error(NativeContext, ToView(Error));
					}
					return VS_INTEROP_CALLBACK_ERROR;
				}
				if (ReturnValue && !WriteEncodedToInterop(Result, ReturnValue, Error))
				{
					vs_interop_call_context_set_error(NativeContext, ToView(Error));
					return VS_INTEROP_CALLBACK_ERROR;
				}
				return VS_INTEROP_CALLBACK_OK;
			}
			catch (...)
			{
				return VS_INTEROP_CALLBACK_ERROR;
			}
		};

		const vs_interop_status Status = vs_interop_session_register_host_function(Session->Native, &Desc);
		if (Status != VS_INTEROP_STATUS_OK)
		{
			OutError = ReadSessionError(Session->Native, Status);
			return false;
		}
		Session->Bindings.push_back(std::move(Binding));
		return true;
	}

	std::vector<std::string> FMobileBridge::DrainOutput(uint64_t SessionId, std::string& OutError)
	{
		auto Session = AcquireSessionOnOwnerThread(SessionId, false, OutError);
		if (!Session)
		{
			return {};
		}
		std::vector<std::string> Lines;
		const std::lock_guard<std::mutex> Lock(Session->OutputMutex);
		Lines.swap(Session->OutputLines);
		return Lines;
	}

	void FMobileBridge::PostAsyncEvent(uint64_t SessionId, std::string Payload)
	{
		std::shared_ptr<FSessionRecord> Session;
		{
			const std::lock_guard<std::mutex> Lock(Mutex);
			const auto It = Sessions.find(SessionId);
			if (It != Sessions.end())
			{
				Session = It->second;
			}
		}
		if (Session)
		{
			const std::lock_guard<std::mutex> EventLock(Session->EventMutex);
			Session->AsyncEvents.push_back(std::move(Payload));
		}
	}

	std::vector<std::string> FMobileBridge::DrainAsyncEvents(uint64_t SessionId, std::string& OutError)
	{
		auto Session = AcquireSessionOnOwnerThread(SessionId, false, OutError);
		if (!Session)
		{
			return {};
		}
		std::vector<std::string> Events;
		const std::lock_guard<std::mutex> Lock(Session->EventMutex);
		Events.swap(Session->AsyncEvents);
		return Events;
	}
}
