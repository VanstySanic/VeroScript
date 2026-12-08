// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "LuaInternal.h"

namespace VeroScript::Lua::Detail
{
	namespace
	{
		void CheckPackageStatus(FOperation& Op, vs_interop_status Status)
		{
			if (Status != VS_INTEROP_STATUS_OK && Op.Buffer)
			{
				PushBytes(Op.Lua, vs_interop_buffer_view(Op.Buffer));
				lua_error(Op.Lua);
			}
			Check(Op, Status);
		}

		int PackageInfo(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			const auto* Package = Pin<vs_interop_package>(Op, 1, PackageType);
			lua_createtable(L, 0, 4);
			PushField(L, "kind", vs_interop_package_get_kind(Package));
			PushField(L, "name", vs_interop_package_get_name(Package));
			PushField(L, "version", vs_interop_package_get_version(Package));
			lua_newtable(L);
			const uint64_t Count = vs_interop_package_metadata_count(Package);
			for (uint64_t I = 0; I < Count; ++I)
			{
				vs_interop_package_metadata Entry{};
				Check(Op, vs_interop_package_get_metadata(Package, I, &Entry));
				PushString(L, Entry.key);
				PushBytes(L, Entry.value);
				lua_rawset(L, -3);
			}
			lua_setfield(L, -2, "metadata");
			return 1;
		}

		template<auto Function>
		int UsePackage(FOperation& Op)
		{
			auto& Host = Activate(Op);
			auto* Package = Pin<vs_interop_package>(Op, 2, PackageType);
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			Check(Op, Function(Host.Native, Package, OptionalString(Op.Lua, 3), &Result), &Host);
			PushResult(Op.Lua, Result);
			return 1;
		}
	}

	int ReadPackage(FOperation& Op)
	{
		const auto Bytes = String(Op.Lua, 1);
		auto* Package = NewUserdata<FHandle<vs_interop_package>>(Op.Lua, PackageType);
		const auto Status = vs_interop_package_read(
			{ reinterpret_cast<const uint8_t*>(Bytes.data), Bytes.size }, &Package->Native, &Op.Buffer);
		CheckPackageStatus(Op, Status);
		return 1;
	}

	int BuildPackage(FOperation& Op)
	{
		auto& Host = Activate(Op);
		lua_State* L = Op.Lua;
		const auto Path = String(L, 2);
		luaL_checktype(L, 3, LUA_TTABLE);
		vs_interop_package_build_options Options{};
		Options.struct_size = sizeof(Options);
		Field(L, 3, "kind");
		const auto Kind = String(L, -1);
		const std::string_view Name(Kind.data, static_cast<size_t>(Kind.size));
		if (Name == "library")
		{
			Options.kind = VS_INTEROP_PACKAGE_LIBRARY;
		}
		else if (Name == "application")
		{
			Options.kind = VS_INTEROP_PACKAGE_APPLICATION;
		}
		else
		{
			return luaL_error(L, "package kind must be application or library");
		}
		lua_pop(L, 1);
		Field(L, 3, "name");
		Options.package_name = Persist(Op, String(L, -1));
		lua_pop(L, 1);
		if (Field(L, 3, "version") != LUA_TNIL)
		{
			Options.package_version = Unsigned(L, -1);
		}
		lua_pop(L, 1);
		if (Field(L, 3, "strip_debug_info") != LUA_TNIL)
		{
			Options.strip_debug_info = Boolean(L, -1);
		}
		lua_pop(L, 1);
		if (Field(L, 3, "metadata") != LUA_TNIL)
		{
			luaL_checktype(L, -1, LUA_TTABLE);
			lua_pushnil(L);
			while (lua_next(L, -2))
			{
				const auto Key = Persist(Op, String(L, -2));
				const auto Binary = Persist(Op, String(L, -1));
				Op.Metadata.push_back({ Key, { reinterpret_cast<const uint8_t*>(Binary.data), Binary.size } });
				lua_pop(L, 1);
			}
		}
		lua_pop(L, 1);
		Options.host_metadata = Op.Metadata.data();
		Options.host_metadata_count = Op.Metadata.size();

		vs_interop_run_result Result{};
		Result.struct_size = sizeof(Result);
		Check(Op, vs_interop_session_build_package_file(Host.Native, Path, &Options, &Op.Buffer, &Result), &Host);
		PushBytes(L, vs_interop_buffer_view(Op.Buffer));
		return 1;
	}

	int LoadPackage(FOperation& Op) { return UsePackage<vs_interop_session_load_package>(Op); }
	int ReloadPackage(FOperation& Op) { return UsePackage<vs_interop_session_reload_package>(Op); }

	int OpenApplicationServices(FOperation& Op)
	{
		const auto Options = OptionalString(Op.Lua, 1);
		auto* Services = NewUserdata<FHandle<vs_interop_application_services>>(Op.Lua, ApplicationServicesType);
		const auto Status = vs_interop_application_services_create(Options, nullptr, &Services->Native, &Op.Buffer);
		CheckPackageStatus(Op, Status);
		return 1;
	}

	int CloseApplicationServices(lua_State* L)
	{
		auto& Services = *CheckUserdata<FHandle<vs_interop_application_services>>(L, 1, ApplicationServicesType);
		if (Services.Pins)
		{
			return luaL_error(L, "cannot close VeroScript application services in use");
		}
		vs_interop_application_services_destroy(std::exchange(Services.Native, nullptr));
		return 0;
	}

	int LoadApplication(FOperation& Op)
	{
		auto& Host = Activate(Op);
		auto* Services = Pin<vs_interop_application_services>(Op, 3, ApplicationServicesType);
		vs_interop_run_result Result{};
		Result.struct_size = sizeof(Result);
		Check(Op, vs_interop_session_load_application(Host.Native, String(Op.Lua, 2), Services, &Result), &Host);
		PushResult(Op.Lua, Result);
		return 1;
	}

	int ReadApplication(FOperation& Op)
	{
		const auto Bytes = String(Op.Lua, 1);
		const auto Signatures = OptionalString(Op.Lua, 2);
		auto* Services = Pin<vs_interop_application_services>(Op, 3, ApplicationServicesType);
		auto* Package = NewUserdata<FHandle<vs_interop_package>>(Op.Lua, PackageType);
		const auto Status = vs_interop_application_read(
			{ reinterpret_cast<const uint8_t*>(Bytes.data), Bytes.size },
			Signatures, Services, &Package->Native, &Op.Buffer);
		CheckPackageStatus(Op, Status);
		return 1;
	}

	int PackageClose(lua_State* L)
	{
		auto& Package = *CheckUserdata<FHandle<vs_interop_package>>(L, 1, PackageType);
		if (Package.Pins)
		{
			return luaL_error(L, "cannot close a VeroScript package in use");
		}
		vs_interop_package_destroy(std::exchange(Package.Native, nullptr));
		return 0;
	}

	const luaL_Reg PackageMethods[] = {
		{ "info", Protect<PackageInfo> }, { "close", PackageClose }, { nullptr, nullptr },
	};
}
