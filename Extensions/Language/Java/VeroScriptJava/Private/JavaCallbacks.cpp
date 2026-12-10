// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

namespace VeroScript::Java
{
	namespace
	{
		thread_local std::vector<std::pair<vs_interop_generic_type_context *, FSession *>> GenericStack;
		constexpr vs_interop_string_view Failure{"Java callback failed", 20};

		template <class F>
		bool Invoke(FCallback &Callback, F &&Body, std::string &Error) noexcept
		{
			try
			{
				FEnv Thread(Callback);
				auto *Env = Thread.Env;
				if (Env->PushLocalFrame(32) < 0)
				{
					Env->ExceptionClear();
					return false;
				}
				bool Success = false;
				try
				{
					Body(Env);
					if (Env->ExceptionCheck())
					{
						Error = TakeException(Env);
					}
					else
					{
						Success = true;
					}
				}
				catch (...)
				{
					if (Env->ExceptionCheck())
					{
						Error = TakeException(Env);
					}
				}
				Env->PopLocalFrame(nullptr);
				return Success;
			}
			catch (...)
			{
				return false;
			}
		}
	} // namespace

	void VS_INTEROP_CALL ReleaseCallback(void *Raw) noexcept
	{
		static_cast<FCallback *>(Raw)->Release();
	}
	FSession &GenericSession(vs_interop_generic_type_context *Context)
	{
		for (auto It = GenericStack.rbegin(); It != GenericStack.rend(); ++It)
		{
			if (It->first == Context) return *It->second;
		}
		throw FError(VS_INTEROP_STATUS_EXPIRED, "Generic callback is inactive");
	}
	vs_interop_callback_result VS_INTEROP_CALL NativeCallback(vs_interop_call_context *Context, vs_interop_value *Output, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		std::string Error;
		jboolean Accepted = JNI_FALSE;
		if (Invoke(Callback, [&](JNIEnv *Env)
				{
					Accepted = Env->CallStaticBooleanMethod(Bridge(), BridgeMethod("function"), Callback.Object, Handle(Context), Handle(Output));
				},
				Error))
		{
			return Accepted ? VS_INTEROP_CALLBACK_OK : VS_INTEROP_CALLBACK_ERROR;
		}
		vs_interop_call_context_set_error(Context, Error.empty() ? Failure : View(Error));
		return VS_INTEROP_CALLBACK_ERROR;
	}
	vs_interop_callback_result VS_INTEROP_CALL GenericCallback(vs_interop_generic_type_context *Context, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		std::string Error;
		bool Success = false;
		const auto PendingStart = Callback.Session->PendingProtocols.size();
		try
		{
			GenericStack.emplace_back(Context, Callback.Session);
			Success = Invoke(Callback, [&](JNIEnv *Env)
				{
					Env->CallStaticVoidMethod(Bridge(), BridgeMethod("generic"), Callback.Object, Handle(Context));
				},
				Error);
			GenericStack.pop_back();
		}
		catch (...)
		{
		}
		if (Success) return VS_INTEROP_CALLBACK_OK;
		Callback.Session->PendingProtocols.resize(PendingStart);
		vs_interop_generic_type_context_set_error(Context, Error.empty() ? Failure : View(Error));
		return VS_INTEROP_CALLBACK_ERROR;
	}
	vs_interop_intercept_result VS_INTEROP_CALL InterceptCallback(vs_interop_intercept_context *Context, vs_interop_value *Output, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		std::string Error;
		jboolean Handled = JNI_FALSE;
		if (Invoke(Callback, [&](JNIEnv *Env)
				{
					Handled = Env->CallStaticBooleanMethod(Bridge(), BridgeMethod("intercept"), Callback.Object, Handle(Context), Handle(Output));
				},
				Error))
		{
			return Handled ? VS_INTEROP_INTERCEPT_HANDLED : VS_INTEROP_INTERCEPT_UNHANDLED;
		}
		vs_interop_intercept_context_set_error(Context, Error.empty() ? Failure : View(Error));
		return VS_INTEROP_INTERCEPT_FAILED;
	}
	void VS_INTEROP_CALL MutationCallback(const vs_interop_mutation_event *Event, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		std::string Error;
		if (!Invoke(Callback, [&](JNIEnv *Env)
				{
					FLocal Type(Env, Text(Env, Event->object_type_name));
					FLocal Field(Env, Text(Env, Event->field_name));
					Env->CallStaticVoidMethod(Bridge(), BridgeMethod("mutation"), Callback.Object, Handle(Event->object),
						Type.Value, Field.Value, static_cast<jlong>(Event->field_index), static_cast<jint>(Event->kind),
						Handle(Event->value), static_cast<jlong>(Event->object_mutation_version));
				},
				Error))
		{
			Callback.Errors->Record(Error);
		}
	}
	vs_interop_callback_result VS_INTEROP_CALL SerializeCallback(vs_interop_external_serialize_context *Context, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		std::string Error;
		if (Invoke(Callback, [&](JNIEnv *Env)
				{
					Env->CallStaticVoidMethod(Bridge(), BridgeMethod("serialize"), Callback.Object, Handle(Context), static_cast<jboolean>(false));
				},
				Error))
		{
			return VS_INTEROP_CALLBACK_OK;
		}
		vs_interop_external_serialize_context_set_error(Context, Error.empty() ? Failure : View(Error));
		return VS_INTEROP_CALLBACK_ERROR;
	}
	vs_interop_callback_result VS_INTEROP_CALL DeserializeCallback(vs_interop_external_deserialize_context *Context, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		std::string Error;
		if (Invoke(Callback, [&](JNIEnv *Env)
				{
					Env->CallStaticVoidMethod(Bridge(), BridgeMethod("serialize"), Callback.Object, Handle(Context), static_cast<jboolean>(true));
				},
				Error))
		{
			return VS_INTEROP_CALLBACK_OK;
		}
		vs_interop_external_deserialize_context_set_error(Context, Error.empty() ? Failure : View(Error));
		return VS_INTEROP_CALLBACK_ERROR;
	}
} // namespace VeroScript::Java
