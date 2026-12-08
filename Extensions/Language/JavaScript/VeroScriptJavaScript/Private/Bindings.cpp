// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Addon.h"

namespace VeroScript::JavaScript
{
	namespace
	{
		struct FNativeKind
		{
			const char* Name;
			vs_interop_native_type Type;
			const char* ScalarKind;
		};
		constexpr FNativeKind NativeKinds[]{
			{"void", VS_INTEROP_NATIVE_VOID, ""}, {"bool", VS_INTEROP_NATIVE_BOOL, "boolean"},
			{"int", VS_INTEROP_NATIVE_INT32, "int32"}, {"uint", VS_INTEROP_NATIVE_UINT32, "uint32"},
			{"int8", VS_INTEROP_NATIVE_INT8, "int8"}, {"uint8", VS_INTEROP_NATIVE_UINT8, "uint8"},
			{"int16", VS_INTEROP_NATIVE_INT16, "int16"}, {"uint16", VS_INTEROP_NATIVE_UINT16, "uint16"},
			{"int64", VS_INTEROP_NATIVE_INT64, "int64"}, {"uint64", VS_INTEROP_NATIVE_UINT64, "uint64"},
			{"float", VS_INTEROP_NATIVE_FLOAT, "float"}, {"double", VS_INTEROP_NATIVE_DOUBLE, "double"},
			{"string", VS_INTEROP_NATIVE_STRING, "string"}, {"enum", VS_INTEROP_NATIVE_ENUM, ""},
			{"hostObject", VS_INTEROP_NATIVE_HOST_OBJECT, ""}, {"function", VS_INTEROP_NATIVE_FUNCTION, ""},
			{"array", VS_INTEROP_NATIVE_ARRAY, ""}, {"map", VS_INTEROP_NATIVE_MAP, ""},
			{"set", VS_INTEROP_NATIVE_SET, ""}, {"queue", VS_INTEROP_NATIVE_QUEUE, ""},
			{"stack", VS_INTEROP_NATIVE_STACK, ""}, {"orderedMap", VS_INTEROP_NATIVE_ORDERED_MAP, ""},
			{"deque", VS_INTEROP_NATIVE_DEQUE, ""}, {"channel", VS_INTEROP_NATIVE_CHANNEL, ""},
			{"multiMap", VS_INTEROP_NATIVE_MULTI_MAP, ""}, {"orderedMultiMap", VS_INTEROP_NATIVE_ORDERED_MULTI_MAP, ""},
			{"priorityQueue", VS_INTEROP_NATIVE_PRIORITY_QUEUE, ""}, {"multiSet", VS_INTEROP_NATIVE_MULTI_SET, ""},
			{"orderedMultiSet", VS_INTEROP_NATIVE_ORDERED_MULTI_SET, ""}, {"variant", VS_INTEROP_NATIVE_VARIANT, ""}
		};

		struct FNativeType
		{
			vs_interop_native_type_desc Descriptor{};
			std::string Name;
			std::vector<std::unique_ptr<FNativeType>> Owned;
			std::vector<vs_interop_native_type_desc> Arguments;
			std::string_view ScalarKind;

			FNativeType(napi_env Env, napi_value Input, unsigned Depth = 0)
			{
				if (Depth >= 32)
				{
					throw std::range_error("Native type exceeds the descriptor nesting limit");
				}
				const bool Simple = Type(Env, Input) == napi_string;
				const auto Kind = String(Env, Simple ? Input : Get(Env, Input, "kind"));
				const FNativeKind* Spec = nullptr;
				for (const auto& Item : NativeKinds)
				{
					if (Kind == Item.Name)
					{
						Spec = &Item;
						break;
					}
				}
				if (!Spec)
				{
					throw std::invalid_argument("Unknown native type");
				}
				Descriptor.struct_size = sizeof(Descriptor);
				Descriptor.type = Spec->Type;
				ScalarKind = Spec->ScalarKind;
				if (Simple)
				{
					return;
				}
				const auto TypeName = Get(Env, Input, "name");
				if (Type(Env, TypeName) != napi_undefined)
				{
					Name = String(Env, TypeName);
				}
				Descriptor.name = View(Name);
				const auto Children = Get(Env, Input, "typeArguments");
				if (Type(Env, Children) != napi_undefined)
				{
					const auto Count = Length(Env, Children);
					Owned.reserve(Count);
					Arguments.reserve(Count);
					for (uint32_t Index = 0; Index < Count; ++Index)
					{
						const auto& Child = Owned.emplace_back(std::make_unique<FNativeType>(Env, At(Env, Children, Index), Depth + 1));
						Arguments.push_back(Child->Descriptor);
					}
				}
				Descriptor.type_arguments = Arguments.data();
				Descriptor.type_argument_count = Arguments.size();
			}
		};

		struct FCallbackScope
		{
			vs_interop_call_context* Context;
		};
		constexpr napi_type_tag ContextTag{0x453705d463fe4167ULL, 0xa7fcc16d1414e88bULL};
		constexpr napi_type_tag CallableTag{0x06f349cb15b1485eULL, 0xa05eb6f9dfb397fdULL};

		void* Unwrap(napi_env Env, napi_value Object, const napi_type_tag& Tag, const char* Error)
		{
			bool Matches = false;
			if (Type(Env, Object) == napi_object)
			{
				Check(Env, napi_check_object_type_tag(Env, Object, &Tag, &Matches));
			}
			if (!Matches)
			{
				throw std::invalid_argument(Error);
			}
			void* Payload = nullptr;
			Check(Env, napi_unwrap(Env, Object, &Payload));
			return Payload;
		}

		std::string ExceptionMessage(napi_env Env)
		{
			napi_value Thrown{};
			Check(Env, napi_get_and_clear_last_exception(Env, &Thrown));
			if (Type(Env, Thrown) == napi_string)
			{
				return String(Env, Thrown);
			}
			bool Error = false;
			Check(Env, napi_is_error(Env, Thrown, &Error));
			if (Error)
			{
				const auto Message = Get(Env, Thrown, "message");
				if (Type(Env, Message) == napi_string)
				{
					return String(Env, Message);
				}
			}
			return "JavaScript host callback threw an exception";
		}

		void ClearPending(napi_env Env) noexcept
		{
			bool Pending = false;
			napi_value Ignored{};
			if (napi_is_exception_pending(Env, &Pending) == napi_ok && Pending)
			{
				napi_get_and_clear_last_exception(Env, &Ignored);
			}
		}

		struct FHandleScope
		{
			napi_env Env;
			napi_handle_scope Scope{};
			explicit FHandleScope(napi_env Env) : Env(Env) { Check(Env, napi_open_handle_scope(Env, &Scope)); }
			~FHandleScope() { napi_close_handle_scope(Env, Scope); }
		};

		struct FCallbackArguments
		{
			struct FArgument
			{
				FValueSlot* Value{};
				vs_interop_value* Mutable{};
			};
			std::vector<FArgument> Items;

			explicit FCallbackArguments(size_t Size) { Items.reserve(Size); }
			~FCallbackArguments()
			{
				for (const auto& Item : Items)
				{
					Item.Value->Data.reset();
				}
			}

			void WriteBack()
			{
				for (const auto& Item : Items)
					if (Item.Mutable && Item.Value->Written && !Item.Value->Data)
					{
						throw FStatusError(VS_INTEROP_STATUS_EXPIRED, "An updated reference argument was disposed");
					}
				for (const auto& Item : Items)
					if (Item.Mutable && Item.Value->Written)
					{
						Require(vs_interop_value_assign(Item.Mutable, Item.Value->Data.get()), "Write reference argument");
					}
			}
		};

		void ExecuteCallback(FBinding& Binding, vs_interop_call_context* Context, vs_interop_value* Out)
		{
			const auto Env = Binding.State.Env;
			const FHandleScope Handles(Env);
			napi_value Callback{};
			Check(Env, napi_get_reference_value(Env, Binding.Callback, &Callback));
			if (!Callback)
			{
				throw std::runtime_error("JavaScript callback is no longer alive");
			}

			const uint64_t Offset = Binding.HasReceiver ? 1 : 0;
			if (vs_interop_call_context_argument_count(Context) != Binding.Flags.size() + Offset)
			{
				throw std::runtime_error("Native callback argument count differs from the registration");
			}
			const auto Receiver = HostObjectId(Env, Binding.State, vs_interop_call_context_host_this(Context));
			if (Binding.HasReceiver && Type(Env, Receiver) == napi_undefined)
			{
				throw std::invalid_argument("The receiver does not belong to this JavaScript Session");
			}
			const auto Size = Binding.Flags.size();
			const auto Arguments = Array(Env, static_cast<size_t>(Size));
			FCallbackArguments Marshalled(static_cast<size_t>(Size));
			for (uint32_t Index = 0; Index < Size; ++Index)
			{
				const vs_interop_value* In{};
				Require(vs_interop_call_context_get_argument(Context, Index + Offset, &In), "Read callback argument");
				auto Copy = NewValue();
				Require(vs_interop_value_assign(Copy.get(), In), "Copy callback argument");
				FValueSlot* Slot{};
				const auto Argument = WrapValue(Env, std::move(Copy), &Slot);
				Marshalled.Items.push_back({Slot, nullptr});
				Slot->ReadOnly = Binding.Flags[Index] == VS_INTEROP_PARAM_CONST_REF;
				if (Binding.Flags[Index] == VS_INTEROP_PARAM_REF)
				{
					Require(vs_interop_call_context_get_mutable_argument(Context, Index + Offset, &Marshalled.Items.back().Mutable),
						"Read reference argument");
				}
				Put(Env, Arguments, Index, Argument);
			}
			const auto ContextObject = Object(Env);
			Check(Env, napi_type_tag_object(Env, ContextObject, &ContextTag));
			auto Scope = std::make_unique<FCallbackScope>();
			Scope->Context = Context;
			Check(Env, napi_wrap(Env, ContextObject, Scope.get(),
				[](napi_env, void* Raw, void*) { delete static_cast<FCallbackScope*>(Raw); }, nullptr, nullptr));
			auto& ActiveScope = *Scope.release();
			struct FExpireContext
			{
				FCallbackScope& Scope;
				~FExpireContext() { Scope.Context = nullptr; }
			} Expire{ActiveScope};

			const napi_value Incoming[]{Arguments, ContextObject, Receiver};
			napi_value Returned{};
			Check(Env, napi_call_function(Env, Undefined(Env), Callback, 3, Incoming, &Returned));
			bool Promise = false;
			Check(Env, napi_is_promise(Env, Returned, &Promise));
			if (Promise)
			{
				throw std::invalid_argument("Native script callbacks must return synchronously");
			}
			if (!Binding.ReturnsVoid)
			{
				if (Type(Env, Returned) == napi_object)
				{
					Assign(Env, Out, Returned);
				}
				else
				{
					Assign(Env, Out, Returned, Binding.ReturnKind);
				}
			}
			Marshalled.WriteBack();
		}

		vs_interop_callback_result VS_INTEROP_CALL NativeCallback(
			vs_interop_call_context* Context, vs_interop_value* Out, void* UserData) noexcept
		{
			auto& Binding = *static_cast<FBinding*>(UserData);
			if (std::this_thread::get_id() != Binding.State.Owner)
			{
				vs_interop_call_context_set_error(Context, View("JavaScript host callbacks require the Session's Node.js thread"));
				return VS_INTEROP_CALLBACK_ERROR;
			}
			if (Binding.State.Finalizing)
			{
				vs_interop_call_context_set_error(Context, View("The JavaScript Session is being finalized"));
				return VS_INTEROP_CALLBACK_ERROR;
			}
			// Interop can enter a destructor callback while releasing a JS Value,
			// outside any Session operation. Keep this binding alive until it returns.
			struct FCallbackActivity
			{
				FSession& State;
				bool WasBusy;
				~FCallbackActivity() { State.Busy = WasBusy; }
			} Activity{Binding.State, Binding.State.Busy};
			Binding.State.Busy = true;
			try
			{
				ExecuteCallback(Binding, Context, Out);
				return VS_INTEROP_CALLBACK_OK;
			}
			catch (const FPendingException&)
			{
				try
				{
					const FHandleScope Scope(Binding.State.Env);
					vs_interop_call_context_set_error(Context, View(ExceptionMessage(Binding.State.Env)));
				}
				catch (...)
				{
					ClearPending(Binding.State.Env);
					vs_interop_call_context_set_error(Context, View("JavaScript host callback threw an exception"));
				}
			}
			catch (const std::exception& Error)
			{
				vs_interop_call_context_set_error(Context, View(Error.what()));
			}
			catch (...)
			{
				vs_interop_call_context_set_error(Context, View("Unexpected JavaScript binding exception"));
			}
			return VS_INTEROP_CALLBACK_ERROR;
		}

		vs_interop_host_member_kind MemberKind(std::string_view Kind)
		{
			if (Kind == "constructor") return VS_INTEROP_HOST_CONSTRUCTOR;
			if (Kind == "method") return VS_INTEROP_HOST_METHOD;
			if (Kind == "staticMethod") return VS_INTEROP_HOST_STATIC_METHOD;
			if (Kind == "getter") return VS_INTEROP_HOST_PROPERTY_GETTER;
			if (Kind == "setter") return VS_INTEROP_HOST_PROPERTY_SETTER;
			throw std::invalid_argument("Unknown host member kind");
		}

		template<bool Member>
		napi_value RegisterFunction(napi_env Env, napi_callback_info Info)
		{
			constexpr size_t NameIndex = Member ? 3 : 1;
			const FCall Call(Env, Info, Member ? 8 : 6);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			const auto Name = String(Env, Call[NameIndex]);
			const FNativeType ReturnType(Env, Call[NameIndex + 1]);
			const auto Count = Length(Env, Call[NameIndex + 2]);
			const auto Callback = Call[NameIndex + 3];
			if (Type(Env, Callback) != napi_function)
			{
				throw std::invalid_argument("Expected a callback function");
			}
			auto Binding = std::make_unique<FBinding>(State);
			Binding->ReturnsVoid = ReturnType.Descriptor.type == VS_INTEROP_NATIVE_VOID;
			Binding->ReturnKind = ReturnType.ScalarKind;
			std::vector<std::unique_ptr<FNativeType>> Types;
			std::vector<vs_interop_native_param_desc> Params;
			std::vector<std::string> Names;
			std::vector<vs_interop_string_view> NameViews;
			Types.reserve(Count);
			Params.reserve(Count);
			Names.reserve(Count);
			Binding->Flags.reserve(Count);
			for (uint32_t Index = 0; Index < Count; ++Index)
			{
				const auto Item = At(Env, Call[NameIndex + 2], Index);
				const auto TypeProperty = Type(Env, Item) == napi_object ? Get(Env, Item, "type") : Undefined(Env);
				const bool HasMode = Type(Env, TypeProperty) != napi_undefined;
				const auto NameProperty = HasMode ? Get(Env, Item, "name") : Undefined(Env);
				Names.push_back(Type(Env, NameProperty) == napi_undefined ? "arg" + std::to_string(Index + 1) :
					String(Env, NameProperty));
				const auto& TypeDesc = Types.emplace_back(std::make_unique<FNativeType>(Env, HasMode ? TypeProperty : Item));
				uint32_t Flags{};
				const auto ModeValue = HasMode ? Get(Env, Item, "mode") : Undefined(Env);
				if (Type(Env, ModeValue) != napi_undefined)
				{
					const auto Mode = String(Env, ModeValue);
					if (Mode == "ref")
					{
						Flags = VS_INTEROP_PARAM_REF;
					}
					else if (Mode == "constRef")
					{
						Flags = VS_INTEROP_PARAM_CONST_REF;
					}
					else if (Mode != "value")
					{
						throw std::invalid_argument("Expected value, ref or constRef parameter mode");
					}
				}
				Params.push_back({sizeof(vs_interop_native_param_desc), TypeDesc->Descriptor, Flags});
				Binding->Flags.push_back(Flags);
			}
			for (const auto& ParamName : Names)
			{
				NameViews.push_back(View(ParamName));
			}
			const auto Options = Call[Member ? 7 : 5];
			const auto Documentation = Get(Env, Options, "documentation");
			const auto Doc = Type(Env, Documentation) == napi_undefined ? std::string{} : String(Env, Documentation);
			Check(Env, napi_create_reference(Env, Callback, 0, &Binding->Callback));
			const auto Register = [&](auto& Descriptor, auto Commit)
			{
				Descriptor.struct_size = sizeof(Descriptor);
				Descriptor.name = View(Name);
				Descriptor.return_type = ReturnType.Descriptor;
				Descriptor.parameters = Params.data();
				Descriptor.parameter_count = Params.size();
				Descriptor.parameter_names = {NameViews.data(), NameViews.size()};
				Descriptor.documentation = View(Doc);
				Descriptor.callback = NativeCallback;
				Descriptor.user_data = Binding.get();
				State.Bindings.push_back(std::move(Binding));
				const auto Status = Commit();
				if (Status != VS_INTEROP_STATUS_OK)
				{
					State.Bindings.pop_back();
				}
				SessionStatus(State.Handle, Status, "Register host callback");
			};
			if constexpr (Member)
			{
				const auto TypeId = static_cast<uint32_t>(UInt(Env, Call[1], UINT32_MAX));
				const auto Const = Get(Env, Options, "const");
				vs_interop_host_member_desc Descriptor{};
				Descriptor.kind = MemberKind(String(Env, Call[2]));
				Binding->HasReceiver = Descriptor.kind == VS_INTEROP_HOST_METHOD ||
					Descriptor.kind == VS_INTEROP_HOST_PROPERTY_GETTER || Descriptor.kind == VS_INTEROP_HOST_PROPERTY_SETTER;
				Descriptor.is_const_method = Type(Env, Const) != napi_undefined && Bool(Env, Const);
				Register(Descriptor, [&] { return vs_interop_session_register_host_member(State.Handle, TypeId, &Descriptor); });
			}
			else
			{
				vs_interop_host_function_desc Descriptor{};
				Register(Descriptor, [&] { return vs_interop_session_register_host_function(State.Handle, &Descriptor); });
			}
			return Undefined(Env);
		}

		template<bool Callable>
		napi_value InvokeInContext(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 3);
			auto* Scope = static_cast<FCallbackScope*>(Unwrap(Env, Call[0], ContextTag, "Expected a VeroScript call context"));
			if (!Scope->Context)
			{
				throw FStatusError(VS_INTEROP_STATUS_EXPIRED, "The callback has returned");
			}
			const FArguments Arguments(Env, Call[2], true);
			auto Out = NewValue();
			vs_interop_nested_result Result{};
			Result.struct_size = sizeof(Result);
			const auto Status = Callable ?
				vs_interop_call_context_invoke_callable(Scope->Context, Value(Env, Call[1]).get(),
					Arguments.Data(), Arguments.Size(), Out.get(), &Result) :
				vs_interop_call_context_invoke_function(Scope->Context, View(String(Env, Call[1])),
					Arguments.Data(), Arguments.Size(), Out.get(), &Result);
			Require(Status, "Invoke script from host callback");
			if (Result.outcome == VS_INTEROP_NESTED_EXITED)
			{
				throw FStatusError::ScriptExit(Result.exit_code);
			}
			if (Result.outcome != VS_INTEROP_NESTED_RETURNED)
			{
				throw FStatusError(VS_INTEROP_STATUS_INTERNAL_ERROR, "Invalid nested script call outcome");
			}
			Arguments.MarkWritten();
			return WrapValue(Env, std::move(Out));
		}

		using FCallable = std::shared_ptr<vs_interop_callable>;

		napi_value RetainCallable(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 3);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			vs_interop_callable* Raw{};
			SessionStatus(State.Handle, vs_interop_session_retain_callable(State.Handle, Value(Env, Call[1]).get(),
				1, Bool(Env, Call[2]), &Raw), "Retain callable");
			auto Callable = std::make_unique<FCallable>(FCallable(Raw, vs_interop_callable_destroy));
			auto Handle = Object(Env);
			Check(Env, napi_type_tag_object(Env, Handle, &CallableTag));
			Check(Env, napi_wrap(Env, Handle, Callable.get(),
				[](napi_env, void* Raw, void*) { delete static_cast<FCallable*>(Raw); }, nullptr, nullptr));
			Callable.release();
			return Handle;
		}

		enum class ECallable { Invoke, Valid, Dispose };
		template<ECallable Action>
		napi_value UseCallable(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, Action == ECallable::Invoke ? 3 : 1);
			auto& Slot = *static_cast<FCallable*>(Unwrap(Env, Call[0], CallableTag, "Expected a VeroScript callable"));
			if constexpr (Action == ECallable::Valid)
			{
				return Boolean(Env, Slot && vs_interop_callable_is_valid(Slot.get()) != 0);
			}
			if constexpr (Action == ECallable::Dispose)
			{
				Slot.reset();
				return Undefined(Env);
			}
			if (!Slot)
			{
				throw FStatusError(VS_INTEROP_STATUS_EXPIRED, "The VeroScript callable is disposed");
			}
			const auto Callable = Slot;
			auto& State = Session(Env, Call[1]);
			const FSessionOperation Operation(State);
			const FArguments Args(Env, Call[2]);
			auto Out = NewValue();
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			CheckValueCallResult(State.Handle, vs_interop_callable_invoke(Callable.get(), Args.Data(), Args.Size(),
				Out.get(), &Result), Result, "Invoke retained callable");
			return WrapValue(Env, std::move(Out));
		}
	}

	FBinding::~FBinding()
	{
		if (Callback)
		{
			napi_delete_reference(State.Env, Callback);
		}
	}

	void AddBindings(napi_env Env, napi_value Exports)
	{
		const napi_property_descriptor Functions[]{
			VS_JS_FUNCTION("sessionRegisterFunction", RegisterFunction<false>),
			VS_JS_FUNCTION("sessionRegisterMember", RegisterFunction<true>),
			VS_JS_FUNCTION("contextCall", InvokeInContext<false>),
			VS_JS_FUNCTION("contextInvoke", InvokeInContext<true>),
			VS_JS_FUNCTION("sessionRetainCallable", RetainCallable),
			VS_JS_FUNCTION("callableInvoke", UseCallable<ECallable::Invoke>),
			VS_JS_FUNCTION("callableValid", UseCallable<ECallable::Valid>),
			VS_JS_FUNCTION("callableDispose", UseCallable<ECallable::Dispose>)
		};
		Check(Env, napi_define_properties(Env, Exports, sizeof(Functions) / sizeof(*Functions), Functions));
	}
}
