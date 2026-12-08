// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Addon.h"

#include <cmath>
#include <limits>

namespace VeroScript::JavaScript
{
	namespace
	{
		constexpr napi_type_tag ValueTag{0x943b58ae318c441cULL, 0xbc51cc11f6dbea67ULL};

		FValueSlot* Wrapped(napi_env Env, napi_value Item)
		{
			if (Type(Env, Item) != napi_object)
			{
				return nullptr;
			}
			bool Matches = false;
			Check(Env, napi_check_object_type_tag(Env, Item, &ValueTag, &Matches));
			if (!Matches)
			{
				return nullptr;
			}
			void* Raw{};
			Check(Env, napi_unwrap(Env, Item, &Raw));
			return static_cast<FValueSlot*>(Raw);
		}

		template<class T>
		napi_value ReadNumber(napi_env Env, const vs_interop_value* Item,
			vs_interop_status (VS_INTEROP_CALL *Read)(const vs_interop_value*, T*))
		{
			T Data{};
			Require(Read(Item, &Data), "Read numeric value");
			return Number(Env, static_cast<double>(Data));
		}

		struct FKind
		{
			const char* Name;
			vs_interop_value_kind Kind;
		};
		constexpr FKind Kinds[]{
			{"undefined", VS_INTEROP_VALUE_INVALID}, {"null", VS_INTEROP_VALUE_NULL},
			{"boolean", VS_INTEROP_VALUE_BOOL}, {"int8", VS_INTEROP_VALUE_INT8},
			{"uint8", VS_INTEROP_VALUE_UINT8}, {"int16", VS_INTEROP_VALUE_INT16},
			{"uint16", VS_INTEROP_VALUE_UINT16}, {"int32", VS_INTEROP_VALUE_INT32},
			{"uint32", VS_INTEROP_VALUE_UINT32}, {"int64", VS_INTEROP_VALUE_INT64},
			{"uint64", VS_INTEROP_VALUE_UINT64}, {"float", VS_INTEROP_VALUE_FLOAT},
			{"double", VS_INTEROP_VALUE_DOUBLE}, {"string", VS_INTEROP_VALUE_STRING},
			{"wstring", VS_INTEROP_VALUE_WSTRING}, {"enum", VS_INTEROP_VALUE_ENUM},
			{"object", VS_INTEROP_VALUE_OBJECT}, {"hostObject", VS_INTEROP_VALUE_HOST_OBJECT},
			{"function", VS_INTEROP_VALUE_FUNCTION}, {"variant", VS_INTEROP_VALUE_VARIANT},
			{"array", VS_INTEROP_VALUE_ARRAY}, {"nativeArray", VS_INTEROP_VALUE_NATIVE_ARRAY},
			{"queue", VS_INTEROP_VALUE_QUEUE}, {"stack", VS_INTEROP_VALUE_STACK},
			{"deque", VS_INTEROP_VALUE_DEQUE}, {"priorityQueue", VS_INTEROP_VALUE_PRIORITY_QUEUE},
			{"map", VS_INTEROP_VALUE_MAP}, {"orderedMap", VS_INTEROP_VALUE_ORDERED_MAP},
			{"multiMap", VS_INTEROP_VALUE_MULTI_MAP}, {"orderedMultiMap", VS_INTEROP_VALUE_ORDERED_MULTI_MAP},
			{"set", VS_INTEROP_VALUE_SET}, {"multiSet", VS_INTEROP_VALUE_MULTI_SET},
			{"orderedMultiSet", VS_INTEROP_VALUE_ORDERED_MULTI_SET}, {"channel", VS_INTEROP_VALUE_CHANNEL}
		};

		vs_interop_value_kind KindByName(std::string_view Name)
		{
			for (const auto& Kind : Kinds)
			{
				if (Name == Kind.Name)
				{
					return Kind.Kind;
				}
			}
			throw std::invalid_argument("Unknown VeroScript value kind");
		}

		void SetWideString(napi_env Env, vs_interop_value* Out, napi_value Item)
		{
			const auto Data = WideString(Env, Item);
			const std::vector<uint16_t> Units(Data.begin(), Data.end());
			Require(vs_interop_value_set_wstring(Out, Units.data(), Units.size()), "Set wide string");
		}

		napi_value ReadWideString(napi_env Env, const vs_interop_value* Item)
		{
			const uint16_t* Units{};
			uint64_t Size = 0;
			Require(vs_interop_value_get_wstring(Item, &Units, &Size), "Read wide string");
			const std::u16string Data = Size ? std::u16string(Units, Units + Size) : std::u16string{};
			napi_value Result{};
			Check(Env, napi_create_string_utf16(Env, Data.data(), Data.size(), &Result));
			return Result;
		}

		// Explicit numeric kinds keep overload selection exact without rounding 64-bit values.
		void AssignScalar(napi_env Env, vs_interop_value* Out, napi_value Item, vs_interop_value_kind Kind)
		{
			vs_interop_status Status{};
			switch (Kind)
			{
			case VS_INTEROP_VALUE_INVALID:
				{
					Status = vs_interop_value_reset(Out);
					break;
				}
			case VS_INTEROP_VALUE_NULL:
				{
					Status = vs_interop_value_set_null(Out);
					break;
				}
			case VS_INTEROP_VALUE_BOOL:
				{
					Status = vs_interop_value_set_bool(Out, Bool(Env, Item));
					break;
				}
			case VS_INTEROP_VALUE_INT8:
				{
					Status = vs_interop_value_set_int8(Out, static_cast<int8_t>(Int(Env, Item, INT8_MIN, INT8_MAX)));
					break;
				}
			case VS_INTEROP_VALUE_UINT8:
				{
					Status = vs_interop_value_set_uint8(Out, static_cast<uint8_t>(UInt(Env, Item, UINT8_MAX)));
					break;
				}
			case VS_INTEROP_VALUE_INT16:
				{
					Status = vs_interop_value_set_int16(Out, static_cast<int16_t>(Int(Env, Item, INT16_MIN, INT16_MAX)));
					break;
				}
			case VS_INTEROP_VALUE_UINT16:
				{
					Status = vs_interop_value_set_uint16(Out, static_cast<uint16_t>(UInt(Env, Item, UINT16_MAX)));
					break;
				}
			case VS_INTEROP_VALUE_INT32:
				{
					Status = vs_interop_value_set_int32(Out, static_cast<int32_t>(Int(Env, Item, INT32_MIN, INT32_MAX)));
					break;
				}
			case VS_INTEROP_VALUE_UINT32:
				{
					Status = vs_interop_value_set_uint32(Out, static_cast<uint32_t>(UInt(Env, Item, UINT32_MAX)));
					break;
				}
			case VS_INTEROP_VALUE_INT64:
				{
					Status = vs_interop_value_set_int64(Out, Int(Env, Item, INT64_MIN, INT64_MAX));
					break;
				}
			case VS_INTEROP_VALUE_UINT64:
				{
					Status = vs_interop_value_set_uint64(Out, UInt(Env, Item));
					break;
				}
			case VS_INTEROP_VALUE_DOUBLE:
				{
					Status = vs_interop_value_set_double(Out, Double(Env, Item));
					break;
				}
			case VS_INTEROP_VALUE_FLOAT:
			{
				const double Data = Double(Env, Item);
				if (std::isfinite(Data) && std::abs(Data) > std::numeric_limits<float>::max())
				{
					throw std::range_error("Number exceeds the float range");
				}
				Status = vs_interop_value_set_float(Out, static_cast<float>(Data));
				break;
			}
			case VS_INTEROP_VALUE_STRING:
				{
					Status = vs_interop_value_set_string(Out, View(String(Env, Item)));
					break;
				}
			case VS_INTEROP_VALUE_WSTRING:
				{
					SetWideString(Env, Out, Item); return;
				}
			default:
				{
					throw std::invalid_argument("Use a VeroScript Value for composite values");
				}
			}
			Require(Status, "Assign value");
		}

		napi_value Create(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 0);
			const auto Kind = Type(Env, Call[1]) == napi_undefined ? std::string{} : String(Env, Call[1]);
			return WrapValue(Env, Box(Env, Call[0], Kind));
		}

		napi_value Dispose(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto* Slot = Wrapped(Env, Call[0]);
			if (!Slot)
			{
				throw std::invalid_argument("Expected a VeroScript Value");
			}
			Slot->Data.reset();
			return Undefined(Env);
		}

		napi_value Read(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			return Unbox(Env, Value(Env, Call[0]).get());
		}

		napi_value Bytes(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			const auto Item = Value(Env, Call[0]);
			vs_interop_string_view Data{};
			Require(vs_interop_value_get_string(Item.get(), &Data), "Read string bytes");
			napi_value Out{};
			Check(Env, napi_create_buffer_copy(Env, static_cast<size_t>(Data.size), Data.data, nullptr, &Out));
			return Out;
		}

		napi_value FromBytes(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			bool IsBuffer = false;
			Check(Env, napi_is_buffer(Env, Call[0], &IsBuffer));
			if (!IsBuffer)
			{
				throw std::invalid_argument("Expected a Node.js Buffer");
			}
			void* Data{};
			size_t Size{};
			Check(Env, napi_get_buffer_info(Env, Call[0], &Data, &Size));
			auto Item = NewValue();
			Require(vs_interop_value_set_string(Item.get(), {static_cast<const char*>(Data), Size}), "Create string bytes");
			return WrapValue(Env, std::move(Item));
		}

		napi_value Write(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 2);
			const auto Kind = Type(Env, Call[2]) == napi_undefined ? std::string{} : String(Env, Call[2]);
			const auto Destination = Value(Env, Call[0]);
			auto& Slot = *Wrapped(Env, Call[0]);
			if (Slot.ReadOnly)
			{
				throw FStatusError(VS_INTEROP_STATUS_READ_ONLY, "The VeroScript value is read-only");
			}
			if (Destination.use_count() > 2)
			{
				throw FStatusError(VS_INTEROP_STATUS_BUSY, "The VeroScript value is in use");
			}
			Assign(Env, Destination.get(), Call[1], Kind);
			Slot.Written = true;
			return Undefined(Env);
		}

		napi_value Inspect(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			const auto Owner = Value(Env, Call[0]);
			const auto* Item = Owner.get();
			const auto Kind = vs_interop_value_get_kind(Item);
			vs_interop_string_view TypeName{};
			uint8_t IsNull = 0;
			if (Kind != VS_INTEROP_VALUE_INVALID)
			{
				const auto Status = vs_interop_value_get_type_name(Item, &TypeName);
				if (Status != VS_INTEROP_STATUS_TYPE_MISMATCH)
				{
					Require(Status, "Read value type");
				}
				Require(vs_interop_value_is_null(Item, &IsNull), "Read null state");
			}
			auto Result = Object(Env);
			for (const auto& Candidate : Kinds)
			{
				if (Candidate.Kind == Kind)
				{
					Put(Env, Result, "kind", Text(Env, Candidate.Name));
					break;
				}
			}
			Put(Env, Result, "typeName", Text(Env, TypeName));
			Put(Env, Result, "isNull", Boolean(Env, IsNull != 0));
			return Result;
		}

		napi_value Enumeration(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 2);
			auto Item = NewValue();
			Require(vs_interop_value_set_enum(Item.get(), View(String(Env, Call[0])),
				Int(Env, Call[1], INT64_MIN, INT64_MAX)), "Create enum");
			return WrapValue(Env, std::move(Item));
		}

		napi_value Container(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 4);
			const auto Kind = KindByName(String(Env, Call[0]));
			const auto Element = String(Env, Call[1]);
			FArguments Values(Env, Call[2]);
			const std::vector<const vs_interop_value*> Items(Values.Items.begin(), Values.Items.end());
			auto Item = NewValue();
			vs_interop_status Status{};
			switch (Kind)
			{
			case VS_INTEROP_VALUE_ARRAY:
			case VS_INTEROP_VALUE_QUEUE:
			case VS_INTEROP_VALUE_STACK:
			case VS_INTEROP_VALUE_DEQUE:
			case VS_INTEROP_VALUE_PRIORITY_QUEUE:
				{
					Status = vs_interop_value_create_sequence(Item.get(), Kind, View(Element), Items.data(), Items.size());
					break;
				}
			case VS_INTEROP_VALUE_SET:
			case VS_INTEROP_VALUE_MULTI_SET:
			case VS_INTEROP_VALUE_ORDERED_MULTI_SET:
				{
					Status = vs_interop_value_create_set_kind(Item.get(), Kind, View(Element), Items.data(), Items.size());
					break;
				}
			case VS_INTEROP_VALUE_MAP:
			case VS_INTEROP_VALUE_ORDERED_MAP:
			case VS_INTEROP_VALUE_MULTI_MAP:
			case VS_INTEROP_VALUE_ORDERED_MULTI_MAP:
			{
				FArguments Mapped(Env, Call[4]);
				if (Mapped.Size() != Values.Size())
				{
					throw std::invalid_argument("Mismatched key and value counts");
				}
				const std::vector<const vs_interop_value*> Entries(Mapped.Items.begin(), Mapped.Items.end());
				Status = vs_interop_value_create_map_kind(Item.get(), Kind, View(Element),
					View(String(Env, Call[3])), Items.data(), Entries.data(), Items.size());
				break;
			}
			default:
				{
					throw std::invalid_argument("Invalid container kind");
				}
			}
			Require(Status, "Create container");
			return WrapValue(Env, std::move(Item));
		}

		napi_value Count(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 2);
			const auto Owner = Value(Env, Call[0]);
			const auto* Item = Owner.get();
			const auto Category = String(Env, Call[1]);
			uint64_t Size = 0;
			vs_interop_status Status{};
			if (Category == "map")
			{
				Status = vs_interop_value_map_count(Item, &Size);
			}
			else if (Category == "set")
			{
				Status = vs_interop_value_set_count(Item, &Size);
			}
			else
			{
				Status = vs_interop_value_sequence_count(Item, &Size);
			}
			Require(Status, "Read container size");
			return Unsigned(Env, Size);
		}

		napi_value ItemAt(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 2);
			auto Item = NewValue();
			Require(vs_interop_value_sequence_get(Value(Env, Call[0]).get(), UInt(Env, Call[1]), Item.get()), "Read sequence element");
			return WrapValue(Env, std::move(Item));
		}

		napi_value Lookup(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 3);
			const auto Owner = Value(Env, Call[0]);
			const auto* Container = Owner.get();
			auto Key = Box(Env, Call[1]);
			uint8_t Found = 0;
			if (Bool(Env, Call[2]))
			{
				Require(vs_interop_value_set_contains(Container, Key.get(), &Found), "Search set");
				return Boolean(Env, Found != 0);
			}
			auto Item = NewValue();
			Require(vs_interop_value_map_get(Container, Key.get(), Item.get(), &Found), "Look up map key");
			return Found ? WrapValue(Env, std::move(Item)) : Undefined(Env);
		}

		napi_value UnpackVariant(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			const auto Owner = Value(Env, Call[0]);
			const auto* Variant = Owner.get();
			uint8_t HasValue{};
			Require(vs_interop_variant_has_value(Variant, &HasValue), "Read variant state");
			if (!HasValue)
			{
				return Undefined(Env);
			}
			auto Item = NewValue();
			vs_interop_string_view TypeName{};
			Require(vs_interop_variant_get_type_name(Variant, &TypeName), "Read variant type");
			Require(vs_interop_variant_get(Variant, Item.get()), "Extract variant");
			auto Result = Object(Env);
			Put(Env, Result, "typeName", Text(Env, TypeName));
			Put(Env, Result, "value", WrapValue(Env, std::move(Item)));
			return Result;
		}
	}

	FValue NewValue()
	{
		vs_interop_value* Item{};
		Require(vs_interop_value_create(&Item), "Create value");
		return FValue(Item, FValueDeleter{});
	}

	napi_value WrapValue(napi_env Env, FValue Item, FValueSlot** OutSlot)
	{
		auto Object = JavaScript::Object(Env);
		Check(Env, napi_type_tag_object(Env, Object, &ValueTag));
		auto Slot = std::make_unique<FValueSlot>();
		Slot->Data = std::move(Item);
		Check(Env, napi_wrap(Env, Object, Slot.get(),
			[](napi_env, void* Raw, void*) { delete static_cast<FValueSlot*>(Raw); }, nullptr, nullptr));
		if (OutSlot)
		{
			*OutSlot = Slot.get();
		}
		Slot.release();
		return Object;
	}

	FValue Value(napi_env Env, napi_value Object)
	{
		const auto* Slot = Wrapped(Env, Object);
		if (!Slot)
		{
			throw std::invalid_argument("Expected a VeroScript Value");
		}
		if (!Slot->Data)
		{
			throw FStatusError(VS_INTEROP_STATUS_EXPIRED, "The VeroScript value is disposed");
		}
		return Slot->Data;
	}

	napi_value Unbox(napi_env Env, const vs_interop_value* Item)
	{
		switch (vs_interop_value_get_kind(Item))
		{
		case VS_INTEROP_VALUE_INVALID: return Undefined(Env);
		case VS_INTEROP_VALUE_NULL: return Null(Env);
		case VS_INTEROP_VALUE_INT8: return ReadNumber(Env, Item, vs_interop_value_get_int8);
		case VS_INTEROP_VALUE_UINT8: return ReadNumber(Env, Item, vs_interop_value_get_uint8);
		case VS_INTEROP_VALUE_INT16: return ReadNumber(Env, Item, vs_interop_value_get_int16);
		case VS_INTEROP_VALUE_UINT16: return ReadNumber(Env, Item, vs_interop_value_get_uint16);
		case VS_INTEROP_VALUE_INT32: return ReadNumber(Env, Item, vs_interop_value_get_int32);
		case VS_INTEROP_VALUE_UINT32: return ReadNumber(Env, Item, vs_interop_value_get_uint32);
		case VS_INTEROP_VALUE_FLOAT: return ReadNumber(Env, Item, vs_interop_value_get_float);
		case VS_INTEROP_VALUE_DOUBLE: return ReadNumber(Env, Item, vs_interop_value_get_double);
		case VS_INTEROP_VALUE_INT64:
		{
			int64_t Data{};
			Require(vs_interop_value_get_int64(Item, &Data), "Read int64");
			return Signed(Env, Data);
		}
		case VS_INTEROP_VALUE_UINT64:
		{
			uint64_t Data{};
			Require(vs_interop_value_get_uint64(Item, &Data), "Read uint64");
			return Unsigned(Env, Data);
		}
		case VS_INTEROP_VALUE_BOOL:
		{
			uint8_t Data{};
			Require(vs_interop_value_get_bool(Item, &Data), "Read bool");
			return Boolean(Env, Data != 0);
		}
		case VS_INTEROP_VALUE_STRING:
		{
			vs_interop_string_view Data{};
			Require(vs_interop_value_get_string(Item, &Data), "Read string");
			return Text(Env, Data);
		}
		case VS_INTEROP_VALUE_WSTRING: return ReadWideString(Env, Item);
		case VS_INTEROP_VALUE_ENUM:
		{
			vs_interop_string_view Name{};
			int64_t Data{};
			Require(vs_interop_value_get_enum(Item, &Name, &Data), "Read enum");
			return Signed(Env, Data);
		}
		default:
			{
				throw std::invalid_argument("This value requires the VeroScript container, callable or session API");
			}
		}
	}

	void Assign(napi_env Env, vs_interop_value* Out, napi_value Item, std::string_view Kind)
	{
		if (!Kind.empty())
		{
			AssignScalar(Env, Out, Item, KindByName(Kind));
			return;
		}
		if (auto* Slot = Wrapped(Env, Item))
		{
			if (!Slot->Data)
			{
				throw FStatusError(VS_INTEROP_STATUS_EXPIRED, "The VeroScript value is disposed");
			}
			const auto Status = vs_interop_value_assign(Out, Slot->Data.get());
			if (Status == VS_INTEROP_STATUS_INVALID_ARGUMENT &&
				vs_interop_value_get_kind(Slot->Data.get()) == VS_INTEROP_VALUE_INVALID)
			{
				Require(vs_interop_value_reset(Out), "Copy empty value");
			}
			else
			{
				Require(Status, "Copy value");
			}
			return;
		}
		switch (Type(Env, Item))
		{
		case napi_undefined:
			{
				AssignScalar(Env, Out, Item, VS_INTEROP_VALUE_INVALID); return;
			}
		case napi_null:
			{
				AssignScalar(Env, Out, Item, VS_INTEROP_VALUE_NULL); return;
			}
		case napi_boolean:
			{
				AssignScalar(Env, Out, Item, VS_INTEROP_VALUE_BOOL); return;
			}
		case napi_string:
			{
				AssignScalar(Env, Out, Item, VS_INTEROP_VALUE_STRING); return;
			}
		case napi_bigint:
			{
				AssignScalar(Env, Out, Item, VS_INTEROP_VALUE_INT64); return;
			}
		case napi_number:
		{
			const auto Number = Double(Env, Item);
			if (std::isfinite(Number) && std::trunc(Number) == Number)
			{
				if (std::abs(Number) > 9007199254740991.0)
				{
					throw std::range_error("Unsafe JavaScript integer; use bigint or an explicit double");
				}
				if (Number >= INT32_MIN && Number <= INT32_MAX && !(Number == 0 && std::signbit(Number)))
				{
					AssignScalar(Env, Out, Item, VS_INTEROP_VALUE_INT32);
					return;
				}
			}
			AssignScalar(Env, Out, Item, VS_INTEROP_VALUE_DOUBLE);
			return;
		}
		default:
			{
				throw std::invalid_argument("Expected a scalar or a VeroScript Value");
			}
		}
	}

	FValue Box(napi_env Env, napi_value Item, std::string_view Kind)
	{
		auto Value = NewValue();
		Assign(Env, Value.get(), Item, Kind);
		return Value;
	}

	FArguments::FArguments(napi_env Env, napi_value Arguments, bool DeferWriteBack)
	{
		const auto Count = Length(Env, Arguments);
		Owned.reserve(Count);
		Items.reserve(Count);
		for (uint32_t Index = 0; Index < Count; ++Index)
		{
			const auto Item = At(Env, Arguments, Index);
			if (auto* Slot = Wrapped(Env, Item); Slot && !Slot->ReadOnly)
			{
				Items.push_back(Owned.emplace_back(Value(Env, Item)).get());
				if (DeferWriteBack)
				{
					PendingWrites.push_back(Slot);
				}
				else
				{
					Slot->Written = true;
				}
			}
			else
			{
				Items.push_back(Owned.emplace_back(Box(Env, Item)).get());
			}
		}
	}

	void FArguments::MarkWritten() const noexcept
	{
		for (auto* Slot : PendingWrites)
		{
			Slot->Written = true;
		}
	}

	void AddValues(napi_env Env, napi_value Exports)
	{
		const napi_property_descriptor Functions[]{
			VS_JS_FUNCTION("valueCreate", Create), VS_JS_FUNCTION("valueDispose", Dispose),
			VS_JS_FUNCTION("valueRead", Read), VS_JS_FUNCTION("valueWrite", Write),
			VS_JS_FUNCTION("valueBytes", Bytes), VS_JS_FUNCTION("valueFromBytes", FromBytes),
			VS_JS_FUNCTION("valueInspect", Inspect), VS_JS_FUNCTION("valueEnum", Enumeration),
			VS_JS_FUNCTION("valueContainer", Container), VS_JS_FUNCTION("valueCount", Count),
			VS_JS_FUNCTION("valueAt", ItemAt), VS_JS_FUNCTION("valueLookup", Lookup),
			VS_JS_FUNCTION("valueUnpackVariant", UnpackVariant)
		};
		Check(Env, napi_define_properties(Env, Exports, sizeof(Functions) / sizeof(*Functions), Functions));
	}
}
