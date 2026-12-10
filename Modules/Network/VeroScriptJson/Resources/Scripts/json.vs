// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Embedded declarations retain their normal compiler phase.
// @json-declaration:members
namespace VS::Json::Internal
{
	template<JsonGuard = int>
	bool mapping_encode(const VS::Json::value & input, VS::Json::value & output, VS::Json::mapping_context context, JsonGuard guard = 0)
	{
		output = input;
		return context.visit();
	}
}
// @json-declaration:members
namespace VS::Json::Internal
{
	template<JsonGuard = int>
	bool mapping_decode(VS::Json::value input, VS::Json::value & output, VS::Json::mapping_context context, JsonGuard guard = 0)
	{
		output = input;
		return context.visit();
	}
}
// @json-declaration:types
namespace VS::Json
{
	class converter<T>
	{
	public:
		static bool encode(const T const& input, VS::Json::value & output, VS::Json::mapping_context context)
		{
			VS::Json::value candidate = VS::Json::value();
			bool success = context.callback_result(VS::Json::Internal::mapping_encode<int>(ref input, ref candidate, context));
			if (success)
			{
				output = candidate;
			}
			return success;
		}
		static bool decode(VS::Json::value input, T & output, VS::Json::mapping_context context)
		{
			return context.callback_result(VS::Json::Internal::mapping_decode<int>(input, ref output, context));
		}
		static VS::Json::value schema_nested(VS::Json::mapping_context context)
		{
			return VS::Json::Internal::mapping_schema<int>(type<T>(), context);
		}
		static bool try_write_with_options(const T const& input, VS::Json::value & output, VS::Json::error & error, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			VS::Json::value candidate = VS::Json::value();
			bool success = context.callback_result(VS::Json::Internal::mapping_encode<int>(ref input, ref candidate, context));
			error = context.error();
			if (success)
			{
				output = candidate;
			}
			return success;
		}
		static bool try_write(const T const& input, VS::Json::value & output, VS::Json::error & error)
		{
			return VS::Json::converter<T>::try_write_with_options(ref input, ref output, ref error, VS::Json::mapping_options());
		}
		static VS::Json::value write_with_options(const T const& input, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			VS::Json::value output = VS::Json::value();
			context.require(VS::Json::Internal::mapping_encode<int>(ref input, ref output, context));
			return output;
		}
		static VS::Json::value write(const T const& input)
		{
			return VS::Json::converter<T>::write_with_options(ref input, VS::Json::mapping_options());
		}
		static bool try_read_with_options(VS::Json::value input, T & output, VS::Json::error & error, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			bool success = context.callback_result(VS::Json::Internal::mapping_decode<int>(input, ref output, context));
			error = context.error();
			return success;
		}
		static bool try_read(VS::Json::value input, T & output, VS::Json::error & error)
		{
			return VS::Json::converter<T>::try_read_with_options(input, ref output, ref error, VS::Json::mapping_options());
		}
		static T read_with_options(VS::Json::value input, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			context.require(VS::Json::Internal::mapping_validate<int>(type<T>(), input, context));
			T result = VS::Json::Internal::mapping_initial<int>(type<T>(), input, context);
			context.use_fresh(type<T>().qualified_name);
			context.require(VS::Json::Internal::mapping_decode<int>(input, ref result, context));
			return result;
		}
		static T read(VS::Json::value input)
		{
			return VS::Json::converter<T>::read_with_options(input, VS::Json::mapping_options());
		}
		static VS::Json::value schema_with_options(VS::Json::mapping_options options, bool input)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			context.set_schema_input(input);
			return context.schema_finish(VS::Json::Internal::mapping_schema<int>(type<T>(), context));
		}
		static VS::Json::value schema()
		{
			return VS::Json::converter<T>::schema_with_options(VS::Json::mapping_options(), true);
		}
	};
}
// @json-declaration:types
namespace VS::Json
{
	class custom_converter<T, Adapter>
	{
	private:
		function(Adapter) -> void converter_signature;
	public:
		static bool encode(const T const& input, VS::Json::value & output, VS::Json::mapping_context context)
		{
			VS::Json::value candidate = VS::Json::value();
			const T adapter_input = input;
			bool success = context.callback_result(Adapter::encode(ref adapter_input, ref candidate, context));
			if (success)
			{
				output = candidate;
			}
			return success;
		}
		static bool decode(VS::Json::value input, T & output, VS::Json::mapping_context context)
		{
			T candidate = Adapter::create(input, context);
			bool success = context.callback_result(Adapter::decode(input, ref candidate, context));
			if (success)
			{
				output = candidate;
			}
			return success;
		}
		static VS::Json::value schema_nested(VS::Json::mapping_context context)
		{
			return Adapter::schema(context);
		}
		static bool try_write_with_options(const T const& input, VS::Json::value & output, VS::Json::error & error, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			VS::Json::value candidate = VS::Json::value();
			const T adapter_input = input;
			bool success = context.callback_result(Adapter::encode(ref adapter_input, ref candidate, context));
			error = context.error();
			if (success)
			{
				output = candidate;
			}
			return success;
		}
		static bool try_write(const T const& input, VS::Json::value & output, VS::Json::error & error)
		{
			return VS::Json::custom_converter<T, Adapter>::try_write_with_options(ref input, ref output, ref error, VS::Json::mapping_options());
		}
		static VS::Json::value write_with_options(const T const& input, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			VS::Json::value output = VS::Json::value();
			const T adapter_input = input;
			context.require(Adapter::encode(ref adapter_input, ref output, context));
			return output;
		}
		static VS::Json::value write(const T const& input)
		{
			return VS::Json::custom_converter<T, Adapter>::write_with_options(ref input, VS::Json::mapping_options());
		}
		static bool try_read_with_options(VS::Json::value input, T & output, VS::Json::error & error, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			T candidate = Adapter::create(input, context);
			bool success = context.callback_result(Adapter::decode(input, ref candidate, context));
			error = context.error();
			if (success)
			{
				output = candidate;
			}
			return success;
		}
		static bool try_read(VS::Json::value input, T & output, VS::Json::error & error)
		{
			return VS::Json::custom_converter<T, Adapter>::try_read_with_options(input, ref output, ref error, VS::Json::mapping_options());
		}
		static T read_with_options(VS::Json::value input, VS::Json::mapping_options options)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			T holder = Adapter::create(input, context);
			context.require(Adapter::decode(input, ref holder, context));
			return holder;
		}
		static T read(VS::Json::value input)
		{
			return VS::Json::custom_converter<T, Adapter>::read_with_options(input, VS::Json::mapping_options());
		}
		static VS::Json::value schema_with_options(VS::Json::mapping_options options, bool input)
		{
			VS::Json::mapping_context context = VS::Json::mapping_context_create_with_options(options);
			context.set_schema_input(input);
			return context.schema_finish(Adapter::schema(context));
		}
		static VS::Json::value schema()
		{
			return VS::Json::custom_converter<T, Adapter>::schema_with_options(VS::Json::mapping_options(), true);
		}
	};
}
// @json-declaration:members
namespace VS::Json::Internal
{
	template<JsonGuard = int, T = int>
	bool mapping_encode(const array<T>& input, VS::Json::value & output, VS::Json::mapping_context context, JsonGuard guard = 0)
	{
		if (!context.visit()) return false;
		VS::Json::builder builder = VS::Json::array_builder();
		int64 index = 0;
		for (T item : input)
		{
			if (!context.push(to_string(index))) return false;
			VS::Json::value value = VS::Json::value();
			bool success = VS::Json::Internal::mapping_encode<int>(ref item, ref value, context);
			context.pop();
			if (!success) return false;
			builder.push(value);
			index++;
		}
		output = builder.finish();
		return true;
	}
}
// @json-declaration:members
namespace VS::Json::Internal
{
	template<JsonGuard = int, T = int>
	bool mapping_decode(VS::Json::value input, array<T>& output, VS::Json::mapping_context context, JsonGuard guard = 0)
	{
		if (input.kind() != 4) return context.fail("Expected a JSON array");
		if (!context.visit()) return false;
		array<T> result = array<T>();
		for (int64 index = 0; index < input.size(); index++)
		{
			if (!context.push(to_string(index))) return false;
			if (!VS::Json::Internal::mapping_validate<int>(type<T>(), input.at(index), context))
			{
				context.pop();
				return false;
			}
			T holder = VS::Json::Internal::mapping_initial<int>(type<T>(), input.at(index), context);
			context.use_fresh(type<T>().qualified_name);
			bool success = VS::Json::Internal::mapping_decode<int>(input.at(index), ref holder, context);
			context.pop();
			if (!success) return false;
			result.push(holder);
		}
		output = result;
		return true;
	}
}
// @json-declaration:members
namespace VS::Json::Internal
{
	template<JsonGuard = int>
	VS::Json::value mapping_schema(type<VS::Json::value> tag, VS::Json::mapping_context context, JsonGuard guard = 0)
	{
		return VS::Json::object();
	}
}
// @json-declaration:members
namespace VS::Json::Internal
{
	template<JsonGuard = int, T = int>
	VS::Json::value mapping_schema(type<array<T>> tag, VS::Json::mapping_context context, JsonGuard guard = 0)
	{
		VS::Json::value schema = VS::Json::object();
		schema.set("type", VS::Json::from_string("array"));
		schema.set("items", VS::Json::Internal::mapping_schema<int>(type<T>(), context));
		return schema;
	}
}
