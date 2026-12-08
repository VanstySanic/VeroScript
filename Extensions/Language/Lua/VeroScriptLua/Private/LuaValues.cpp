// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "LuaInternal.h"

#include <cmath>
#include <limits>

namespace VeroScript::Lua::Detail
{
	namespace
	{
		template<class T>
		T Signed(lua_State* L, int Index)
		{
			if (!lua_isinteger(L, Index))
			{
				luaL_argerror(L, Index, "expected an integer");
			}
			const lua_Integer Value = lua_tointeger(L, Index);
			if (Value < std::numeric_limits<T>::min() || Value > std::numeric_limits<T>::max())
			{
				luaL_argerror(L, Index, "signed integer out of range");
			}
			return static_cast<T>(Value);
		}

		template<class T>
		T NarrowUnsigned(lua_State* L, int Index)
		{
			const auto Value = Unsigned(L, Index);
			if (Value > std::numeric_limits<T>::max())
			{
				luaL_argerror(L, Index, "unsigned integer out of range");
			}
			return static_cast<T>(Value);
		}

		double Number(lua_State* L, int Index)
		{
			luaL_checktype(L, Index, LUA_TNUMBER);
			return lua_tonumber(L, Index);
		}

		template<class T, vs_interop_status (VS_INTEROP_CALL *Get)(const vs_interop_value*, T*)>
		void PushSigned(FOperation& Op, const vs_interop_value* Value)
		{
			T Data{};
			Check(Op, Get(Value, &Data));
			lua_pushinteger(Op.Lua, Data);
		}

		template<class T, vs_interop_status (VS_INTEROP_CALL *Get)(const vs_interop_value*, T*)>
		void PushNumber(FOperation& Op, const vs_interop_value* Value)
		{
			T Data{};
			Check(Op, Get(Value, &Data));
			lua_pushnumber(Op.Lua, Data);
		}

		bool PushScalar(FOperation& Op, const vs_interop_value* Value, bool UnboxWideInteger)
		{
			lua_State* L = Op.Lua;
			switch (vs_interop_value_get_kind(Value))
			{
			case VS_INTEROP_VALUE_NULL:
				{
					lua_pushnil(L);
					return true;
				}
			case VS_INTEROP_VALUE_INT8:
				{
					PushSigned<int8_t, vs_interop_value_get_int8>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_UINT8:
				{
					PushSigned<uint8_t, vs_interop_value_get_uint8>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_INT16:
				{
					PushSigned<int16_t, vs_interop_value_get_int16>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_UINT16:
				{
					PushSigned<uint16_t, vs_interop_value_get_uint16>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_INT32:
				{
					PushSigned<int32_t, vs_interop_value_get_int32>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_UINT32:
				{
					PushSigned<uint32_t, vs_interop_value_get_uint32>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_INT64:
				{
					PushSigned<int64_t, vs_interop_value_get_int64>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_DOUBLE:
				{
					PushNumber<double, vs_interop_value_get_double>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_FLOAT:
				{
					PushNumber<float, vs_interop_value_get_float>(Op, Value);
					return true;
				}
			case VS_INTEROP_VALUE_UINT64:
			{
				uint64_t Data = 0;
				Check(Op, vs_interop_value_get_uint64(Value, &Data));
				if (Data > static_cast<uint64_t>(LUA_MAXINTEGER) && !UnboxWideInteger)
				{
					return false;
				}
				PushInteger(L, Data);
				return true;
			}
			case VS_INTEROP_VALUE_BOOL:
			{
				uint8_t Data = 0;
				Check(Op, vs_interop_value_get_bool(Value, &Data));
				lua_pushboolean(L, Data);
				return true;
			}
			case VS_INTEROP_VALUE_STRING:
			{
				vs_interop_string_view Data{};
				Check(Op, vs_interop_value_get_string(Value, &Data));
				PushString(L, Data);
				return true;
			}
			default: return false;
			}
		}

		int ValueGet(FOperation& Op)
		{
			const auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			if (!PushScalar(Op, Value, true))
			{
				return luaL_error(Op.Lua, "value has no scalar Lua representation");
			}
			return 1;
		}

		vs_interop_native_type ExplicitScalar(lua_State* L, int Index)
		{
			if (lua_isnoneornil(L, Index))
			{
				return UINT32_MAX;
			}
			const auto Type = ScalarType(String(L, Index));
			if (Type == UINT32_MAX)
			{
				luaL_argerror(L, Index, "unknown scalar type");
			}
			return Type;
		}

		int ValueSet(FOperation& Op)
		{
			auto& Value = Handle<vs_interop_value>(Op.Lua, 1, ValueType);
			if (Value.Pins)
			{
				return luaL_error(Op.Lua, "cannot change a VeroScript value in use");
			}
			SetValue(Op, Pin<vs_interop_value>(Op, 1, ValueType), 2, ExplicitScalar(Op.Lua, 3));
			return 0;
		}

		int ValueNew(FOperation& Op)
		{
			const auto Type = ExplicitScalar(Op.Lua, 2);
			lua_settop(Op.Lua, 2);
			auto* Value = NewValue(Op);
			SetValue(Op, Value, 1, Type);
			return 1;
		}

		int ValueClone(FOperation& Op)
		{
			auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			auto* Output = NewUserdata<FHandle<vs_interop_value>>(Op.Lua, ValueType);
			Check(Op, vs_interop_value_clone(Value, &Output->Native));
			return 1;
		}

		int ValueKind(FOperation& Op)
		{
			lua_pushinteger(Op.Lua, vs_interop_value_get_kind(Pin<vs_interop_value>(Op, 1, ValueType)));
			return 1;
		}

		int TypeName(FOperation& Op)
		{
			vs_interop_string_view Name{};
			Check(Op, vs_interop_value_get_type_name(Pin<vs_interop_value>(Op, 1, ValueType), &Name));
			PushString(Op.Lua, Name);
			return 1;
		}

		int EnumNew(FOperation& Op)
		{
			const auto Name = String(Op.Lua, 1);
			const auto Number = Signed<int64_t>(Op.Lua, 2);
			Check(Op, vs_interop_value_set_enum(NewValue(Op), Name, Number));
			return 1;
		}

		int EnumGet(FOperation& Op)
		{
			vs_interop_string_view Name{};
			int64_t Data = 0;
			Check(Op, vs_interop_value_get_enum(Pin<vs_interop_value>(Op, 1, ValueType), &Name, &Data));
			PushString(Op.Lua, Name);
			lua_pushinteger(Op.Lua, Data);
			return 2;
		}

		vs_interop_value* TypedInput(FOperation& Op, int Index, vs_interop_native_type Type)
		{
			if (luaL_testudata(Op.Lua, Index, ValueType))
			{
				auto* Copy = NewTemporary(Op);
				Check(Op, vs_interop_value_assign(Copy, Handle<vs_interop_value>(Op.Lua, Index, ValueType).Native));
				return Copy;
			}
			auto* Value = NewTemporary(Op);
			SetValue(Op, Value, Index, Type);
			return Value;
		}

		template<vs_interop_value_kind Kind>
		int SequenceNew(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			const auto Type = String(L, 1);
			const auto Length = ListLength(L, 2);
			const auto Scalar = ScalarType(Type);
			Op.Elements.reserve(Length);
			for (size_t I = 0; I < Length; ++I)
			{
				lua_rawgeti(L, 2, static_cast<lua_Integer>(I + 1));
				Op.Elements.push_back(TypedInput(Op, -1, Scalar));
				lua_pop(L, 1);
			}
			auto* Output = NewValue(Op);
			constexpr bool IsSet = Kind == VS_INTEROP_VALUE_SET || Kind == VS_INTEROP_VALUE_MULTI_SET ||
				Kind == VS_INTEROP_VALUE_ORDERED_MULTI_SET;
			if constexpr (IsSet)
			{
				Check(Op, vs_interop_value_create_set_kind(Output, Kind, Type, Op.Elements.data(), Length));
			}
			else
			{
				Check(Op, vs_interop_value_create_sequence(Output, Kind, Type, Op.Elements.data(), Length));
			}
			return 1;
		}

		template<vs_interop_value_kind Kind>
		int MapNew(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			const auto KeyType = String(L, 1);
			const auto ValueTypeName = String(L, 2);
			const auto Length = ListLength(L, 3);
			const auto KeyScalar = ScalarType(KeyType);
			const auto ValueScalar = ScalarType(ValueTypeName);
			Op.Elements.reserve(Length);
			Op.Keys.reserve(Length);
			for (size_t I = 0; I < Length; ++I)
			{
				lua_rawgeti(L, 3, static_cast<lua_Integer>(I + 1));
				if (ListLength(L, -1) != 2)
				{
					return luaL_error(L, "map entries must be { key, value } pairs");
				}
				lua_rawgeti(L, -1, 1);
				Op.Keys.push_back(TypedInput(Op, -1, KeyScalar));
				lua_rawgeti(L, -2, 2);
				Op.Elements.push_back(TypedInput(Op, -1, ValueScalar));
				lua_pop(L, 3);
			}
			auto* Output = NewValue(Op);
			Check(Op, vs_interop_value_create_map_kind(Output, Kind, KeyType, ValueTypeName,
				Op.Keys.data(), Op.Elements.data(), Length));
			return 1;
		}

		int Count(FOperation& Op)
		{
			const auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			uint64_t Size = 0;
			vs_interop_status Status;
			switch (vs_interop_value_get_kind(Value))
			{
			case VS_INTEROP_VALUE_MAP:
			case VS_INTEROP_VALUE_ORDERED_MAP:
			case VS_INTEROP_VALUE_MULTI_MAP:
			case VS_INTEROP_VALUE_ORDERED_MULTI_MAP:
				{
					Status = vs_interop_value_map_count(Value, &Size);
					break;
				}
			case VS_INTEROP_VALUE_SET:
			case VS_INTEROP_VALUE_MULTI_SET:
			case VS_INTEROP_VALUE_ORDERED_MULTI_SET:
				{
					Status = vs_interop_value_set_count(Value, &Size);
					break;
				}
			default:
				{
					Status = vs_interop_value_sequence_count(Value, &Size);
					break;
				}
			}
			Check(Op, Status);
			PushInteger(Op.Lua, Size);
			return 1;
		}

		int SequenceGet(FOperation& Op)
		{
			const auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			const auto Index = Unsigned(Op.Lua, 2);
			if (!Index)
			{
				return luaL_argerror(Op.Lua, 2, "sequence indices start at 1");
			}
			auto* Result = NewTemporary(Op);
			Check(Op, vs_interop_value_sequence_get(Value, Index - 1, Result));
			PushValue(Op, Result);
			return 1;
		}

		vs_interop_value* ContainerKey(FOperation& Op, const vs_interop_value* Container)
		{
			constexpr int KeyIndex = 2;
			if (luaL_testudata(Op.Lua, KeyIndex, ValueType))
			{
				return Pin<vs_interop_value>(Op, KeyIndex, ValueType);
			}
			vs_interop_string_view Type{};
			Check(Op, vs_interop_value_get_type_name(Container, &Type));
			const std::string_view Declared(Type.data, static_cast<size_t>(Type.size));
			const auto Open = Declared.find('<');
			if (Open == std::string_view::npos)
			{
				return InputValue(Op, KeyIndex);
			}
			const auto Key = Declared.substr(Open + 1);
			const auto End = Key.find_first_of(",>");
			const auto Name = Key.substr(0, End);
			return TypedInput(Op, KeyIndex, ScalarType({ Name.data(), Name.size() }));
		}

		int MapGet(FOperation& Op)
		{
			auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			auto* Key = ContainerKey(Op, Value);
			auto* Result = NewTemporary(Op);
			uint8_t Found = 0;
			Check(Op, vs_interop_value_map_get(Value, Key, Result, &Found));
			if (Found)
			{
				PushValue(Op, Result);
			}
			else
			{
				lua_pushnil(Op.Lua);
			}
			lua_pushboolean(Op.Lua, Found);
			return 2;
		}

		int SetContains(FOperation& Op)
		{
			const auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			uint8_t Contains = 0;
			Check(Op, vs_interop_value_set_contains(Value, ContainerKey(Op, Value), &Contains));
			lua_pushboolean(Op.Lua, Contains);
			return 1;
		}

		struct FVisitor
		{
			FOperation& Op;
			vs_interop_status Status = VS_INTEROP_STATUS_OK;
		};

		vs_interop_callback_result VisitValue(const vs_interop_value* Value, FVisitor& Visit) noexcept
		{
			try
			{
				auto& Owned = Visit.Op.Temporaries.emplace_back(nullptr);
				Visit.Status = vs_interop_value_clone(Value, &Owned);
			}
			catch (const std::bad_alloc&)
			{
				Visit.Status = VS_INTEROP_STATUS_OUT_OF_MEMORY;
			}
			catch (...)
			{
				Visit.Status = VS_INTEROP_STATUS_INTERNAL_ERROR;
			}
			return Visit.Status == VS_INTEROP_STATUS_OK ? VS_INTEROP_CALLBACK_OK : VS_INTEROP_CALLBACK_ERROR;
		}

		vs_interop_callback_result VS_INTEROP_CALL CollectMapEntry(const vs_interop_value* Key,
			const vs_interop_value* Value, void* Data) noexcept
		{
			auto& Visit = *static_cast<FVisitor*>(Data);
			const auto Status = VisitValue(Key, Visit);
			return Status == VS_INTEROP_CALLBACK_OK ? VisitValue(Value, Visit) : Status;
		}

		vs_interop_callback_result VS_INTEROP_CALL CollectSetElement(const vs_interop_value* Element, void* Data) noexcept
		{
			return VisitValue(Element, *static_cast<FVisitor*>(Data));
		}

		int MapEntries(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			const auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			FVisitor Visit{ Op };
			const auto Status = vs_interop_value_map_enumerate(Value, CollectMapEntry, &Visit);
			Check(Op, Visit.Status);
			Check(Op, Status);
			lua_newtable(L);
			for (size_t I = 0; I < Op.Temporaries.size(); I += 2)
			{
				lua_createtable(L, 2, 0);
				PushValue(Op, Op.Temporaries[I]);
				lua_rawseti(L, -2, 1);
				PushValue(Op, Op.Temporaries[I + 1]);
				lua_rawseti(L, -2, 2);
				lua_rawseti(L, -2, static_cast<lua_Integer>(I / 2 + 1));
			}
			return 1;
		}

		int SetElements(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			const auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			FVisitor Visit{ Op };
			const auto Status = vs_interop_value_set_enumerate(Value, CollectSetElement, &Visit);
			Check(Op, Visit.Status);
			Check(Op, Status);
			lua_newtable(L);
			for (size_t I = 0; I < Op.Temporaries.size(); ++I)
			{
				PushValue(Op, Op.Temporaries[I]);
				lua_rawseti(L, -2, static_cast<lua_Integer>(I + 1));
			}
			return 1;
		}

		int EmptyVariant(FOperation& Op)
		{
			Check(Op, vs_interop_value_set_variant_empty(NewValue(Op)));
			return 1;
		}

		int VariantGet(FOperation& Op)
		{
			const auto* Value = Pin<vs_interop_value>(Op, 1, ValueType);
			uint8_t HasValue = 0;
			Check(Op, vs_interop_variant_has_value(Value, &HasValue));
			if (!HasValue)
			{
				lua_pushnil(Op.Lua);
				return 1;
			}
			vs_interop_string_view Type{};
			Check(Op, vs_interop_variant_get_type_name(Value, &Type));
			auto* Output = NewTemporary(Op);
			Check(Op, vs_interop_variant_get(Value, Output));
			PushString(Op.Lua, Type);
			PushValue(Op, Output);
			return 2;
		}
	}

	vs_interop_native_type ScalarType(vs_interop_string_view Name)
	{
		if (!Name.size)
		{
			return UINT32_MAX;
		}
		std::string_view Type(Name.data, static_cast<size_t>(Name.size));
		constexpr std::string_view Whitespace = " \t\r\n\f\v";
		const auto First = Type.find_first_not_of(Whitespace);
		if (First == std::string_view::npos)
		{
			return UINT32_MAX;
		}
		Type = Type.substr(First, Type.find_last_not_of(Whitespace) - First + 1);
		if (Type == "void") return VS_INTEROP_NATIVE_VOID;
		if (Type == "int" || Type == "int32") return VS_INTEROP_NATIVE_INT32;
		if (Type == "int64" || Type == "long") return VS_INTEROP_NATIVE_INT64;
		if (Type == "uint" || Type == "uint32" || Type == "unsigned" || Type == "unsigned int") return VS_INTEROP_NATIVE_UINT32;
		if (Type == "uint64" || Type == "unsigned long") return VS_INTEROP_NATIVE_UINT64;
		if (Type == "int8" || Type == "char") return VS_INTEROP_NATIVE_INT8;
		if (Type == "uint8" || Type == "unsigned char") return VS_INTEROP_NATIVE_UINT8;
		if (Type == "int16" || Type == "short") return VS_INTEROP_NATIVE_INT16;
		if (Type == "uint16" || Type == "unsigned short") return VS_INTEROP_NATIVE_UINT16;
		if (Type == "float") return VS_INTEROP_NATIVE_FLOAT;
		if (Type == "double") return VS_INTEROP_NATIVE_DOUBLE;
		if (Type == "bool") return VS_INTEROP_NATIVE_BOOL;
		if (Type == "string") return VS_INTEROP_NATIVE_STRING;
		if (Type == "variant" || Type == "std::variant" || Type == "std.variant") return VS_INTEROP_NATIVE_VARIANT;
		return UINT32_MAX;
	}

	vs_interop_value* NewTemporary(FOperation& Op)
	{
		auto& Value = Op.Temporaries.emplace_back(nullptr);
		Check(Op, vs_interop_value_create(&Value));
		return Value;
	}

	vs_interop_value* NewValue(FOperation& Op)
	{
		auto* Value = NewUserdata<FHandle<vs_interop_value>>(Op.Lua, ValueType);
		Check(Op, vs_interop_value_create(&Value->Native));
		return Value->Native;
	}

	int ValueClose(lua_State* L)
	{
		auto& Value = *CheckUserdata<FHandle<vs_interop_value>>(L, 1, ValueType);
		if (Value.Pins)
		{
			return luaL_error(L, "cannot close a VeroScript value in use");
		}
		vs_interop_value_destroy(std::exchange(Value.Native, nullptr));
		return 0;
	}

	void SetValue(FOperation& Op, vs_interop_value* Value, int Index, vs_interop_native_type Type)
	{
		lua_State* L = Op.Lua;
		if (auto* Handle = static_cast<FHandle<vs_interop_value>*>(luaL_testudata(L, Index, ValueType)))
		{
			if (!Handle->Native)
			{
				luaL_argerror(L, Index, "closed value");
			}
			if (Type == UINT32_MAX)
			{
				Check(Op, vs_interop_value_assign(Value, Handle->Native));
				return;
			}
			luaL_argerror(L, Index, "explicit scalar conversion expects a Lua primitive");
		}
		if (Type == UINT32_MAX)
		{
			switch (lua_type(L, Index))
			{
			case LUA_TNONE:
			case LUA_TNIL:
				{
					Check(Op, vs_interop_value_set_null(Value));
					return;
				}
			case LUA_TBOOLEAN:
				{
					Type = VS_INTEROP_NATIVE_BOOL;
					break;
				}
			case LUA_TSTRING:
				{
					Type = VS_INTEROP_NATIVE_STRING;
					break;
				}
			case LUA_TNUMBER:
				{
					if (lua_isinteger(L, Index))
					{
						const auto Integer = lua_tointeger(L, Index);
						Type = Integer >= INT32_MIN && Integer <= INT32_MAX
							? VS_INTEROP_NATIVE_INT32 : VS_INTEROP_NATIVE_INT64;
					}
					else
					{
						Type = VS_INTEROP_NATIVE_DOUBLE;
					}
					break;
				}
			default:
				{
					luaL_argerror(L, Index, "expected nil, a boolean, number, string or VeroScript value");
				}
			}
		}
		switch (Type)
		{
		case VS_INTEROP_NATIVE_INT32:
			{
				Check(Op, vs_interop_value_set_int32(Value, Signed<int32_t>(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_INT64:
			{
				Check(Op, vs_interop_value_set_int64(Value, Signed<int64_t>(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_INT8:
			{
				Check(Op, vs_interop_value_set_int8(Value, Signed<int8_t>(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_INT16:
			{
				Check(Op, vs_interop_value_set_int16(Value, Signed<int16_t>(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_UINT8:
			{
				Check(Op, vs_interop_value_set_uint8(Value, NarrowUnsigned<uint8_t>(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_UINT16:
			{
				Check(Op, vs_interop_value_set_uint16(Value, NarrowUnsigned<uint16_t>(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_UINT32:
			{
				Check(Op, vs_interop_value_set_uint32(Value, NarrowUnsigned<uint32_t>(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_UINT64:
			{
				Check(Op, vs_interop_value_set_uint64(Value, Unsigned(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_DOUBLE:
			{
				Check(Op, vs_interop_value_set_double(Value, Number(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_FLOAT:
		{
			const double NumberValue = Number(L, Index);
			if (std::isfinite(NumberValue) && std::abs(NumberValue) > std::numeric_limits<float>::max())
			{
				luaL_argerror(L, Index, "float out of range");
			}
			Check(Op, vs_interop_value_set_float(Value, static_cast<float>(NumberValue)));
			break;
		}
		case VS_INTEROP_NATIVE_BOOL:
			{
				Check(Op, vs_interop_value_set_bool(Value, Boolean(L, Index)));
				break;
			}
		case VS_INTEROP_NATIVE_STRING:
			{
				Check(Op, vs_interop_value_set_string(Value, String(L, Index)));
				break;
			}
		default:
			{
				luaL_argerror(L, Index, "unsupported scalar type");
			}
		}
	}

	vs_interop_value* InputValue(FOperation& Op, int Index)
	{
		if (luaL_testudata(Op.Lua, Index, ValueType))
		{
			return Pin<vs_interop_value>(Op, Index, ValueType);
		}
		auto* Value = NewTemporary(Op);
		SetValue(Op, Value, Index);
		return Value;
	}

	void PushValue(FOperation& Op, const vs_interop_value* Value)
	{
		if (vs_interop_value_get_kind(Value) == VS_INTEROP_VALUE_INVALID)
		{
			lua_pushnil(Op.Lua);
			return;
		}
		if (PushScalar(Op, Value, false))
		{
			return;
		}
		auto* Output = NewUserdata<FHandle<vs_interop_value>>(Op.Lua, ValueType);
		Check(Op, vs_interop_value_clone(Value, &Output->Native));
	}

	void ReadArguments(FOperation& Op, int Start)
	{
		const int Top = lua_gettop(Op.Lua);
		if (Start <= Top)
		{
			Op.Arguments.reserve(static_cast<size_t>(Top - Start + 1));
		}
		for (int Index = Start; Index <= Top; ++Index)
		{
			Op.Arguments.push_back(InputValue(Op, Index));
		}
	}

	const luaL_Reg ValueMethods[] = {
		{ "close", ValueClose }, { "clone", Protect<ValueClone> },
		{ "get", Protect<ValueGet> }, { "set", Protect<ValueSet> },
		{ "kind", Protect<ValueKind> }, { "type_name", Protect<TypeName> },
		{ "enum_value", Protect<EnumGet> }, { "count", Protect<Count> },
		{ "at", Protect<SequenceGet> }, { "lookup", Protect<MapGet> },
		{ "entries", Protect<MapEntries> }, { "contains", Protect<SetContains> },
		{ "elements", Protect<SetElements> }, { "variant_value", Protect<VariantGet> },
		{ nullptr, nullptr },
	};

	const luaL_Reg ValueFunctions[] = {
		{ "value", Protect<ValueNew> }, { "enum", Protect<EnumNew> },
		{ "array", Protect<SequenceNew<VS_INTEROP_VALUE_ARRAY>> },
		{ "queue", Protect<SequenceNew<VS_INTEROP_VALUE_QUEUE>> },
		{ "stack", Protect<SequenceNew<VS_INTEROP_VALUE_STACK>> },
		{ "deque", Protect<SequenceNew<VS_INTEROP_VALUE_DEQUE>> },
		{ "priority_queue", Protect<SequenceNew<VS_INTEROP_VALUE_PRIORITY_QUEUE>> },
		{ "set", Protect<SequenceNew<VS_INTEROP_VALUE_SET>> },
		{ "multi_set", Protect<SequenceNew<VS_INTEROP_VALUE_MULTI_SET>> },
		{ "ordered_multi_set", Protect<SequenceNew<VS_INTEROP_VALUE_ORDERED_MULTI_SET>> },
		{ "map", Protect<MapNew<VS_INTEROP_VALUE_MAP>> },
		{ "ordered_map", Protect<MapNew<VS_INTEROP_VALUE_ORDERED_MAP>> },
		{ "multi_map", Protect<MapNew<VS_INTEROP_VALUE_MULTI_MAP>> },
		{ "ordered_multi_map", Protect<MapNew<VS_INTEROP_VALUE_ORDERED_MULTI_MAP>> },
		{ "empty_variant", Protect<EmptyVariant> }, { nullptr, nullptr },
	};
}
