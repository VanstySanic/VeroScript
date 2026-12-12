// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptReactNativeTurboModule.h"

#include <mutex>
#include <stdexcept>

#if defined(__ANDROID__)
#include <jni.h>
#endif

namespace VeroScript::Mobile::Js
{
	namespace
	{
		std::mutex SharedBridgeMutex;
		std::shared_ptr<FMobileBridge> SharedBridgeInstance;
	} // namespace

	std::shared_ptr<FMobileBridge> GetOrCreateSharedBridge()
	{
		const std::lock_guard<std::mutex> Lock(SharedBridgeMutex);
		if (!SharedBridgeInstance)
		{
			SharedBridgeInstance = std::make_shared<FMobileBridge>();
		}
		return SharedBridgeInstance;
	}

	void InvalidateSharedBridge()
	{
		std::shared_ptr<FMobileBridge> Bridge;
		{
			const std::lock_guard<std::mutex> Lock(SharedBridgeMutex);
			Bridge = SharedBridgeInstance;
		}
		if (Bridge)
		{
			Bridge->DestroyAllSessions();
		}
	}

#if VEROSCRIPT_RN_HAS_JSI
	namespace
	{
		using namespace facebook::jsi;

		Value EncodedToJsi(Runtime& Rt, const FEncodedValue& Val)
		{
			Object Obj(Rt);
			switch (Val.Kind)
			{
			case EValueKind::Undefined: Obj.setProperty(Rt, "kind", "undefined"); break;
			case EValueKind::Null: Obj.setProperty(Rt, "kind", "null"); break;
			case EValueKind::Boolean:
				Obj.setProperty(Rt, "kind", "boolean");
				Obj.setProperty(Rt, "booleanValue", Val.BooleanValue);
				break;
			case EValueKind::Int32:
				Obj.setProperty(Rt, "kind", "int32");
				Obj.setProperty(Rt, "numberValue", Val.NumberValue);
				break;
			case EValueKind::Uint32:
				Obj.setProperty(Rt, "kind", "uint32");
				Obj.setProperty(Rt, "numberValue", Val.NumberValue);
				break;
			case EValueKind::Int64:
				Obj.setProperty(Rt, "kind", "int64");
				Obj.setProperty(Rt, "int64Value", String::createFromUtf8(Rt, Val.TextValue));
				break;
			case EValueKind::Uint64:
				Obj.setProperty(Rt, "kind", "uint64");
				Obj.setProperty(Rt, "uint64Value", String::createFromUtf8(Rt, Val.TextValue));
				break;
			case EValueKind::Float:
				Obj.setProperty(Rt, "kind", "float");
				Obj.setProperty(Rt, "numberValue", Val.NumberValue);
				break;
			case EValueKind::Double:
				Obj.setProperty(Rt, "kind", "double");
				Obj.setProperty(Rt, "numberValue", Val.NumberValue);
				break;
			case EValueKind::String:
				Obj.setProperty(Rt, "kind", "string");
				Obj.setProperty(Rt, "stringValue", String::createFromUtf8(Rt, Val.TextValue));
				break;
			case EValueKind::Bytes:
				Obj.setProperty(Rt, "kind", "bytes");
				Obj.setProperty(Rt, "bytesBase64", String::createFromUtf8(Rt, Val.TextValue));
				break;
			}
			return Obj;
		}

		FEncodedValue JsiToEncoded(Runtime& Rt, const Value& Input)
		{
			FEncodedValue Out;
			if (!Input.isObject())
			{
				return Out;
			}
			Object Obj = Input.asObject(Rt);
			const std::string Kind = Obj.getProperty(Rt, "kind").asString(Rt).utf8(Rt);
			if (Kind == "null") Out.Kind = EValueKind::Null;
			else if (Kind == "boolean")
			{
				Out.Kind = EValueKind::Boolean;
				Out.BooleanValue = Obj.getProperty(Rt, "booleanValue").getBool();
			}
			else if (Kind == "int32" || Kind == "int8" || Kind == "int16")
			{
				Out.Kind = EValueKind::Int32;
				Out.NumberValue = Obj.getProperty(Rt, "numberValue").asNumber();
			}
			else if (Kind == "uint32" || Kind == "uint8" || Kind == "uint16")
			{
				Out.Kind = EValueKind::Uint32;
				Out.NumberValue = Obj.getProperty(Rt, "numberValue").asNumber();
			}
			else if (Kind == "int64")
			{
				Out.Kind = EValueKind::Int64;
				Out.TextValue = Obj.getProperty(Rt, "int64Value").asString(Rt).utf8(Rt);
			}
			else if (Kind == "uint64")
			{
				Out.Kind = EValueKind::Uint64;
				Out.TextValue = Obj.getProperty(Rt, "uint64Value").asString(Rt).utf8(Rt);
			}
			else if (Kind == "float")
			{
				Out.Kind = EValueKind::Float;
				Out.NumberValue = Obj.getProperty(Rt, "numberValue").asNumber();
			}
			else if (Kind == "double")
			{
				Out.Kind = EValueKind::Double;
				Out.NumberValue = Obj.getProperty(Rt, "numberValue").asNumber();
			}
			else if (Kind == "string")
			{
				Out.Kind = EValueKind::String;
				Out.TextValue = Obj.getProperty(Rt, "stringValue").asString(Rt).utf8(Rt);
			}
			else if (Kind == "bytes")
			{
				Out.Kind = EValueKind::Bytes;
				Out.TextValue = Obj.getProperty(Rt, "bytesBase64").asString(Rt).utf8(Rt);
			}
			return Out;
		}

		Value RunResultToJsi(Runtime& Rt, const FRunResult& Res)
		{
			Object Obj(Rt);
			Obj.setProperty(Rt, "success", Res.Success);
			Obj.setProperty(Rt, "exitRequested", Res.ExitRequested);
			Obj.setProperty(Rt, "exitCode", static_cast<double>(Res.ExitCode));
			Array Diags(Rt, Res.Diagnostics.size());
			for (size_t I = 0; I < Res.Diagnostics.size(); ++I)
			{
				Object D(Rt);
				D.setProperty(Rt, "message", String::createFromUtf8(Rt, Res.Diagnostics[I].Message));
				D.setProperty(Rt, "messageId", String::createFromUtf8(Rt, Res.Diagnostics[I].MessageId));
				D.setProperty(Rt, "fileLabel", String::createFromUtf8(Rt, Res.Diagnostics[I].FileLabel));
				D.setProperty(Rt, "line", static_cast<double>(Res.Diagnostics[I].Line));
				D.setProperty(Rt, "column", static_cast<double>(Res.Diagnostics[I].Column));
				D.setProperty(Rt, "severity", static_cast<double>(Res.Diagnostics[I].Severity));
				Diags.setValueAtIndex(Rt, I, std::move(D));
			}
			Obj.setProperty(Rt, "diagnostics", std::move(Diags));
			return Obj;
		}
	} // namespace

	void InstallTurboModuleJsi(facebook::jsi::Runtime& Rt, std::shared_ptr<FMobileBridge> Bridge)
	{
		using namespace facebook::jsi;
		if (!Bridge)
		{
			Bridge = GetOrCreateSharedBridge();
		}
		auto ModuleObj = std::make_shared<Object>(Rt);

		auto Bind = [&](const char* Name, unsigned ParamCount, HostFunctionType Fn)
		{
			ModuleObj->setProperty(Rt, Name,
				Function::createFromHostFunction(Rt, PropNameID::forAscii(Rt, Name), ParamCount, std::move(Fn)));
		};

		Bind("runtimeInfo", 0, [](Runtime& R, const Value&, const Value*, size_t) -> Value
		{
			const auto Info = FMobileBridge::GetRuntimeInfo();
			Object Out(R);
			Out.setProperty(R, "version", String::createFromUtf8(R, Info.Version));
			Out.setProperty(R, "platform", String::createFromUtf8(R, Info.Platform));
			Out.setProperty(R, "abiVersion", static_cast<double>(Info.AbiVersion));
			Out.setProperty(R, "capabilities", String::createFromUtf8(R, FMobileBridge::FormatUint64(Info.Capabilities)));
			Out.setProperty(R, "executionBackend", String::createFromAscii(R, "vm"));
			return Out;
		});
		Bind("getLanguage", 0, [](Runtime& R, const Value&, const Value*, size_t) -> Value
		{
			return String::createFromUtf8(R, FMobileBridge::GetLanguage());
		});
		Bind("setLanguage", 1, [](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			std::string Err;
			if (Count < 1 || !FMobileBridge::SetLanguage(Args[0].asString(R).utf8(R), Err))
			{
				throw JSError(R, Err.empty() ? "Invalid language tag" : Err);
			}
			return Value::undefined();
		});
		Bind("loadCatalogs", 1, [](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			std::string Err;
			if (Count < 1 || !FMobileBridge::LoadCatalogs(Args[0].asString(R).utf8(R), Err))
			{
				throw JSError(R, Err.empty() ? "Failed to load catalogs" : Err);
			}
			return Value::undefined();
		});
		Bind("createSession", 1, [Bridge](Runtime& R, const Value&, const Value*, size_t) -> Value
		{
			FSessionConfig Cfg;
			std::string Err;
			const uint64_t Id = Bridge->CreateSession(Cfg, Err);
			if (Id == 0)
			{
				throw JSError(R, Err);
			}
			return Value(static_cast<double>(Id));
		});
		Bind("destroySession", 1, [Bridge](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			std::string Err;
			if (Count < 1 || !Bridge->DestroySession(static_cast<uint64_t>(Args[0].asNumber()), Err))
			{
				throw JSError(R, Err.empty() ? "Failed to destroy session" : Err);
			}
			return Value::undefined();
		});
		Bind("destroyAllSessions", 0, [Bridge](Runtime&, const Value&, const Value*, size_t) -> Value
		{
			Bridge->DestroyAllSessions();
			return Value::undefined();
		});
		Bind("loadSource", 3, [Bridge](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			if (Count < 3) throw JSError(R, "loadSource requires 3 arguments");
			FRunResult Res;
			std::string Err;
			if (!Bridge->LoadSource(static_cast<uint64_t>(Args[0].asNumber()),
					Args[1].asString(R).utf8(R), Args[2].asString(R).utf8(R), Res, Err))
			{
				throw JSError(R, Err);
			}
			return RunResultToJsi(R, Res);
		});
		Bind("run", 2, [Bridge](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			if (Count < 2) throw JSError(R, "run requires 2 arguments");
			FRunResult Res;
			std::string Err;
			if (!Bridge->Run(static_cast<uint64_t>(Args[0].asNumber()), Args[1].asString(R).utf8(R), Res, Err))
			{
				throw JSError(R, Err);
			}
			return RunResultToJsi(R, Res);
		});
		Bind("callFunction", 3, [Bridge](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			if (Count < 3) throw JSError(R, "callFunction requires 3 arguments");
			Array JsArgs = Args[2].asObject(R).asArray(R);
			const size_t N = JsArgs.size(R);
			std::vector<FEncodedValue> NativeArgs;
			NativeArgs.reserve(N);
			for (size_t I = 0; I < N; ++I)
			{
				NativeArgs.push_back(JsiToEncoded(R, JsArgs.getValueAtIndex(R, I)));
			}
			FEncodedValue Out;
			std::string Err;
			if (!Bridge->CallFunction(static_cast<uint64_t>(Args[0].asNumber()),
					Args[1].asString(R).utf8(R), NativeArgs, Out, nullptr, nullptr, Err))
			{
				throw JSError(R, Err);
			}
			return EncodedToJsi(R, Out);
		});
		Bind("drainOutput", 1, [Bridge](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			if (Count < 1) throw JSError(R, "drainOutput requires sessionId");
			std::string Err;
			const auto Lines = Bridge->DrainOutput(static_cast<uint64_t>(Args[0].asNumber()), Err);
			if (!Err.empty()) throw JSError(R, Err);
			Array Out(R, Lines.size());
			for (size_t I = 0; I < Lines.size(); ++I) Out.setValueAtIndex(R, I, String::createFromUtf8(R, Lines[I]));
			return Out;
		});
		Bind("drainAsyncEvents", 1, [Bridge](Runtime& R, const Value&, const Value* Args, size_t Count) -> Value
		{
			if (Count < 1) throw JSError(R, "drainAsyncEvents requires sessionId");
			std::string Err;
			const auto Events = Bridge->DrainAsyncEvents(static_cast<uint64_t>(Args[0].asNumber()), Err);
			if (!Err.empty()) throw JSError(R, Err);
			Array Out(R, Events.size());
			for (size_t I = 0; I < Events.size(); ++I) Out.setValueAtIndex(R, I, String::createFromUtf8(R, Events[I]));
			return Out;
		});

		auto Global = Rt.global();
		auto ExistingProxy = Global.getProperty(Rt, "__turboModuleProxy");
		auto PrevProxy = ExistingProxy.isObject() && ExistingProxy.asObject(Rt).isFunction(Rt)
			? std::make_shared<Function>(ExistingProxy.asObject(Rt).asFunction(Rt))
			: nullptr;
		Global.setProperty(Rt, "__turboModuleProxy",
			Function::createFromHostFunction(Rt, PropNameID::forAscii(Rt, "__turboModuleProxy"), 1,
				[ModuleObj, PrevProxy](Runtime& R, const Value& ThisVal, const Value* Args, size_t Count) -> Value
				{
					if (Count >= 1 && Args[0].isString() && Args[0].asString(R).utf8(R) == TurboModuleName)
					{
						return Value(R, *ModuleObj);
					}
					if (PrevProxy)
					{
						return PrevProxy->callWithThis(R, ThisVal.isObject() ? ThisVal.asObject(R) : R.global(), Args, Count);
					}
					return Value::null();
				}));
	}
#endif
} // namespace VeroScript::Mobile::Js

#if defined(__ANDROID__)
extern "C" JNIEXPORT void JNICALL
Java_com_vanstysanic_veroscript_reactnative_VeroScriptReactNativePackage_nativeInvalidate(
	JNIEnv*, jclass)
{
	VeroScript::Mobile::Js::InvalidateSharedBridge();
}

#if VEROSCRIPT_RN_HAS_JSI
extern "C" JNIEXPORT void JNICALL
Java_com_vanstysanic_veroscript_reactnative_VeroScriptReactNativePackage_nativeInstallJsi(
	JNIEnv*, jclass, jlong jsiRuntimePtr)
{
	if (jsiRuntimePtr != 0)
	{
		auto* Runtime = reinterpret_cast<facebook::jsi::Runtime*>(static_cast<intptr_t>(jsiRuntimePtr));
		VeroScript::Mobile::Js::InstallTurboModuleJsi(*Runtime);
	}
}
#endif
#endif
