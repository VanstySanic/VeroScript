// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Addon.h"

#include <unordered_set>

namespace VeroScript::JavaScript
{
	namespace
	{
		struct FHostPayload
		{
			std::shared_ptr<FHostStore> Store;
			uint64_t Id{};
			FHostPayload* Next{};
		};

		void DeleteRetired(FHostPayload* Head) noexcept
		{
			while (Head)
			{
				auto* Next = Head->Next;
				delete Head;
				Head = Next;
			}
		}
	}

	struct FHostStore
	{
		std::mutex Mutex;
		std::unordered_set<const void*> Live;
		FHostPayload* Retired{};
		~FHostStore() { DeleteRetired(Retired); }
	};

	namespace
	{
		void VS_INTEROP_CALL ReleaseHostObject(void* Raw) noexcept
		{
			auto* Payload = static_cast<FHostPayload*>(Raw);
			// Core can release payloads on VM threads or after the Session is closed.
			// Only the owning Node environment drains the JS registry.
			auto Store = std::move(Payload->Store);
			std::lock_guard Lock(Store->Mutex);
			Store->Live.erase(Payload);
			Payload->Next = Store->Retired;
			Store->Retired = Payload;
		}

		napi_value RegisterClass(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 3);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			const auto Name = String(Env, Call[1]);
			const auto Documentation = String(Env, Call[2]);
			vs_interop_host_type_desc TypeDesc{};
			TypeDesc.struct_size = sizeof(TypeDesc);
			TypeDesc.name = View(Name);
			TypeDesc.kind = VS_INTEROP_HOST_CLASS;
			TypeDesc.documentation = View(Documentation);
			uint32_t Id{};
			SessionStatus(State.Handle, vs_interop_session_register_host_type(State.Handle, &TypeDesc, &Id), "Register host class");
			return Number(Env, Id);
		}

		napi_value CreateHostObject(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 4);
			auto& State = Session(Env, Call[0]);
			if (State.Finalizing)
			{
				throw FStatusError(VS_INTEROP_STATUS_EXPIRED, "The VeroScript session is being finalized");
			}
			const auto Id = static_cast<uint32_t>(UInt(Env, Call[1], UINT32_MAX));
			const auto Name = String(Env, Call[2]);
			const auto Key = UInt(Env, Call[3]);
			if (!State.HostStore)
			{
				State.HostStore = std::make_shared<FHostStore>();
			}
			auto Out = NewValue();
			auto Payload = std::make_unique<FHostPayload>();
			Payload->Store = State.HostStore;
			Payload->Id = Key;
			{
				std::lock_guard Lock(State.HostStore->Mutex);
				State.HostStore->Live.insert(Payload.get());
			}
			const auto Status = vs_interop_value_set_host_object(Out.get(), Id, View(Name), Payload.get(), ReleaseHostObject);
			if (Status != VS_INTEROP_STATUS_OK)
			{
				std::lock_guard Lock(State.HostStore->Mutex);
				State.HostStore->Live.erase(Payload.get());
			}
			Require(Status, "Create host object");
			Payload.release();
			return WrapValue(Env, std::move(Out));
		}

		napi_value ReadHostObject(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 2);
			auto& State = Session(Env, Call[0]);
			const auto Item = Value(Env, Call[1]);
			void* Payload{};
			uint32_t Id{};
			vs_interop_string_view Name{};
			Require(vs_interop_value_get_host_object(Item.get(), &Id, &Name, &Payload), "Read host object");
			const auto Key = HostObjectId(Env, State, Payload);
			if (Type(Env, Key) == napi_undefined)
			{
				throw std::invalid_argument("The host object does not belong to this JavaScript Session");
			}
			return Key;
		}

		napi_value RetiredHostObjects(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto& State = Session(Env, Call[0], true);
			if (!State.HostStore)
			{
				return Array(Env, 0);
			}
			const auto Store = State.HostStore;
			FHostPayload* Raw{};
			{
				std::lock_guard Lock(Store->Mutex);
				std::swap(Raw, Store->Retired);
			}
			std::unique_ptr<FHostPayload, decltype(&DeleteRetired)> Retired(Raw, DeleteRetired);
			try
			{
				size_t Count{};
				for (auto* Item = Raw; Item; Item = Item->Next)
				{
					++Count;
				}
				auto Out = Array(Env, Count);
				uint32_t Index = 0;
				for (auto* Item = Raw; Item; Item = Item->Next)
				{
					Put(Env, Out, Index++, Unsigned(Env, Item->Id));
				}
				return Out;
			}
			catch (...)
			{
				if (Raw)
				{
					auto* Tail = Raw;
					while (Tail->Next)
					{
						Tail = Tail->Next;
					}
					std::lock_guard Lock(Store->Mutex);
					Tail->Next = Store->Retired;
					Store->Retired = Retired.release();
				}
				throw;
			}
		}
	}

	napi_value HostObjectId(napi_env Env, FSession& State, const void* Payload)
	{
		if (!Payload || !State.HostStore)
		{
			return Undefined(Env);
		}
		uint64_t Key = 0;
		{
			std::lock_guard Lock(State.HostStore->Mutex);
			if (State.HostStore->Live.find(Payload) != State.HostStore->Live.end())
			{
				Key = static_cast<const FHostPayload*>(Payload)->Id;
			}
		}
		return Key ? Unsigned(Env, Key) : Undefined(Env);
	}

	void AddHostTypes(napi_env Env, napi_value Exports)
	{
		const napi_property_descriptor Functions[]{
			VS_JS_FUNCTION("sessionRegisterClass", RegisterClass),
			VS_JS_FUNCTION("sessionCreateHostObject", CreateHostObject),
			VS_JS_FUNCTION("sessionReadHostObject", ReadHostObject),
			VS_JS_FUNCTION("sessionRetiredHostObjects", RetiredHostObjects)
		};
		Check(Env, napi_define_properties(Env, Exports, sizeof(Functions) / sizeof(*Functions), Functions));
	}
}
