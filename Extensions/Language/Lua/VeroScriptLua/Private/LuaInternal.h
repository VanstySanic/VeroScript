// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptInterop.h"
#include <lua.hpp>

#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <unordered_set>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace VeroScript::Lua::Detail
{
	static_assert(LUA_VERSION_NUM == 504, "VeroScriptLua requires Lua 5.4");
	static_assert(std::is_signed_v<lua_Integer> && sizeof(lua_Integer) == sizeof(int64_t) &&
		std::is_same_v<lua_Number, double>,
		"VeroScriptLua requires signed 64-bit Lua integers and double-precision Lua numbers");

	inline constexpr char SessionType[] = "veroscript.Session";
	inline constexpr char ValueType[] = "veroscript.Value";
	inline constexpr char ContextType[] = "veroscript.CallContext";
	inline constexpr char CallableType[] = "veroscript.Callable";
	inline constexpr char PackageType[] = "veroscript.Package";
	inline constexpr char ApplicationServicesType[] = "veroscript.ApplicationServices";

	struct FBinding;
	struct FOperation;
	struct FCallbackFrame;
	struct FSession;
	struct FHostClass
	{
		FSession* Owner;
		uint32_t Id = 0;
		std::string Name;
	};

	struct FHostObjects;
	struct FHostInstance
	{
		std::weak_ptr<FHostObjects> Store;
		const FHostClass* Class;
		lua_Integer Key;
		FHostInstance* Next = nullptr;
	};

	struct FHostObjects
	{
		~FHostObjects();
		std::mutex Mutex;
		std::unordered_set<FHostInstance*> Live;
		FHostInstance* Retired = nullptr;
		lua_Integer LastKey = 0;
	};

	inline constexpr char ClassType[] = "veroscript.HostClass";

	struct FSession
	{
		vs_interop_session* Native = nullptr;
		const std::thread::id Owner = std::this_thread::get_id();
		std::vector<std::unique_ptr<FBinding>> Bindings;
		std::vector<std::unique_ptr<FHostClass>> Classes;
		std::shared_ptr<FHostObjects> Objects;
		std::string DefaultStdlib;
		FOperation* Active = nullptr;
		FCallbackFrame* Callback = nullptr;
		uint64_t NextCallbackId = 0;
		std::mutex OutputMutex;
		std::string Output;
		bool OutputTruncated = false;
	};

	struct FBinding
	{
		FSession* Session;
		lua_Integer Key;
		vs_interop_native_type ReturnType;
		const FHostClass* Class = nullptr;
		vs_interop_host_member_kind MemberKind = UINT32_MAX;
		std::vector<vs_interop_native_type> ParameterTypes;
	};

	struct FCallbackFrame
	{
		vs_interop_call_context* Native;
		FBinding& Binding;
		FCallbackFrame* Previous;
		uint64_t Id;
		vs_interop_value* ReturnValue;
	};

	struct FContext
	{
		FSession* Session;
		uint64_t Id;
	};

	struct FOperation
	{
		explicit FOperation(lua_State* State) noexcept : Lua(State) {}
		~FOperation();

		lua_State* Lua;
		FSession* Session = nullptr;
		int SessionRef = LUA_NOREF;
		FCallbackFrame* Frame = nullptr;
		vs_interop_buffer* Buffer = nullptr;
		std::vector<vs_interop_value*> Temporaries;
		std::vector<size_t*> Pins;
		std::vector<vs_interop_value*> Arguments;
		std::vector<const vs_interop_value*> Elements;
		std::vector<const vs_interop_value*> Keys;
		std::vector<vs_interop_native_param_desc> Parameters;
		std::vector<std::vector<vs_interop_native_type_desc>> SignatureArguments;
		std::vector<std::unique_ptr<char[]>> Strings;
		std::vector<vs_interop_package_metadata> Metadata;
		std::vector<vs_interop_compile_extension_root> CompileRoots;
		std::vector<vs_interop_compile_configuration> CompileConfig;
		std::unique_ptr<FBinding> PendingBinding;
		std::unique_ptr<FHostClass> PendingClass;
		std::unique_ptr<FHostInstance> PendingInstance;
		std::unique_ptr<FSession> ClosedSession;
		std::vector<vs_interop_source_overlay> Overlays;
		std::vector<std::vector<vs_interop_string_view>> Lists;
		std::string Text;
	};

	template<class T>
	T* NewUserdata(lua_State* L, const char* Type, int UserValues = 0)
	{
		static_assert(std::is_trivial_v<T>);
		auto* Result = ::new (lua_newuserdatauv(L, sizeof(T), UserValues)) T{};
		luaL_setmetatable(L, Type);
		return Result;
	}

	template<class T>
	T* CheckUserdata(lua_State* L, int Index, const char* Type)
	{
		return static_cast<T*>(luaL_checkudata(L, Index, Type));
	}

	template<class T>
	T* CheckHandle(lua_State* L, int Index, const char* Type)
	{
		T* Handle = *CheckUserdata<T*>(L, Index, Type);
		if (!Handle)
		{
			luaL_argerror(L, Index, "closed handle");
		}
		return Handle;
	}

	template<class T>
	struct FHandle
	{
		T* Native;
		size_t Pins;
	};

	template<class T>
	FHandle<T>& Handle(lua_State* L, int Index, const char* Type)
	{
		auto& Result = *CheckUserdata<FHandle<T>>(L, Index, Type);
		if (!Result.Native)
		{
			luaL_argerror(L, Index, "closed handle");
		}
		return Result;
	}

	template<class T>
	T* Pin(FOperation& Op, int Index, const char* Type)
	{
		auto& Result = Handle<T>(Op.Lua, Index, Type);
		Op.Pins.push_back(&Result.Pins);
		++Result.Pins;
		return Result.Native;
	}

	template<int (*Function)(FOperation&)>
	int Execute(lua_State* L)
	{
		auto& Operation = *static_cast<FOperation*>(lua_touserdata(L, -1));
		lua_pop(L, 1);
		const char* Error;
		try
		{
			return Function(Operation);
		}
		catch (const std::bad_alloc&)
		{
			Error = "VeroScript Lua allocation failed";
		}
		catch (...)
		{
			Error = "unexpected VeroScript Lua adapter error";
		}
		lua_pushstring(L, Error);
		return lua_error(L);
	}

	// Lua's C implementation can longjmp. Keep native ownership outside each
	// protected Lua frame, including the frame used to marshal callback results.
	template<int (*Function)(FOperation&)>
	int Protect(lua_State* L)
	{
		const int ArgumentCount = lua_gettop(L);
		luaL_checkstack(L, ArgumentCount + 2, nullptr);
		int Status;
		{
			FOperation Operation(L);
			lua_pushcfunction(L, Execute<Function>);
			for (int Index = 1; Index <= ArgumentCount; ++Index)
			{
				lua_pushvalue(L, Index);
			}
			lua_pushlightuserdata(L, &Operation);
			Status = lua_pcall(L, ArgumentCount + 1, LUA_MULTRET, 0);
		}
		if (Status != LUA_OK)
		{
			return lua_error(L);
		}
		return lua_gettop(L) - ArgumentCount;
	}

	vs_interop_string_view String(lua_State*, int);
	vs_interop_string_view OptionalString(lua_State*, int);
	vs_interop_string_view Persist(FOperation&, vs_interop_string_view);
	void PushString(lua_State*, vs_interop_string_view);
	void PushBytes(lua_State*, vs_interop_byte_view);
	void PushInteger(lua_State*, uint64_t);
	uint64_t Unsigned(lua_State*, int);
	bool Boolean(lua_State*, int);
	int Field(lua_State*, int, const char*);
	size_t ListLength(lua_State*, int);
	const char* StatusName(vs_interop_status);
	void Check(FOperation&, vs_interop_status, FSession* = nullptr);
	void CheckCallResult(FOperation&, FSession&, vs_interop_status, const vs_interop_run_result&);
	vs_interop_value* NewTemporary(FOperation&);
	vs_interop_value* NewValue(FOperation&);
	void SetValue(FOperation&, vs_interop_value*, int, vs_interop_native_type = UINT32_MAX);
	vs_interop_value* InputValue(FOperation&, int);
	vs_interop_native_type ScalarType(vs_interop_string_view Name);
	void PushValue(FOperation&, const vs_interop_value*);
	void ReadArguments(FOperation&, int);
	FSession& Session(lua_State*, int Index = 1);
	FSession& Activate(FOperation&, int Index = 1);
	void PushResult(lua_State*, const vs_interop_run_result&);

	extern const luaL_Reg ValueMethods[];
	extern const luaL_Reg SessionMethods[];
	extern const luaL_Reg ServiceMethods[];
	extern const luaL_Reg CallableMethods[];
	extern const luaL_Reg PackageMethods[];
	extern const luaL_Reg ContextMethods[];
	extern const luaL_Reg ValueFunctions[];
	extern const luaL_Reg SessionFunctions[];

	int ValueClose(lua_State*);
	int SessionClose(lua_State*);
	int SessionCollect(lua_State*);
	int CallableClose(lua_State*);
	int PackageClose(lua_State*);
	int RegisterFunction(FOperation&);
	int RegisterClass(FOperation&);
	extern const luaL_Reg ClassMethods[];
	vs_interop_native_type_desc ReadType(FOperation&, int, unsigned Depth = 0);
	void ReadParameters(FOperation&, int);
	void PrepareBinding(FOperation&, FSession&, int, int, vs_interop_native_type);
	void CommitBinding(FOperation&, FSession&, int, vs_interop_status);
	vs_interop_callback_result VS_INTEROP_CALL OnCall(vs_interop_call_context*, vs_interop_value*, void*) noexcept;
	void SetHostInstance(FOperation&, const FHostClass&, int SessionIndex, int Index, vs_interop_value*);
	void PushHostInstance(FOperation&, const FHostClass&, int SessionIndex, void*);
	void DrainHostInstances(lua_State*, FSession&, int SessionIndex);
	void VS_INTEROP_CALL DestroyHostInstance(void*) noexcept;
	FHostClass& HostClass(lua_State*, int);
	void PushField(lua_State*, const char*, uint64_t);
	void PushField(lua_State*, const char*, vs_interop_string_view);
	int RetainCallable(FOperation&);
	int LoadPackage(FOperation&);
	int ReloadPackage(FOperation&);
	int BuildPackage(FOperation&);
	int ReadPackage(FOperation&);
	int OpenApplicationServices(FOperation&);
	int LoadApplication(FOperation&);
	int ReadApplication(FOperation&);
	int CloseApplicationServices(lua_State*);
}
