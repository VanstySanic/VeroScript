// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

struct Directional
{
	@JsonRequired int amount=7;
	@JsonSerializeOnly int generated=11;
	@JsonDeserializeOnly int supplied=13;
};

int main()
{
	VS::Json::mapping_context context=VS::Json::mapping_context_create();
	context.set_schema_input(true);
	VS::Json::value input=VS::Json::converter<Directional>::schema_nested(context);
	VS::Json::value input_again=VS::Json::converter<Directional>::schema_nested(context);
	assert(input.equals(input_again));

	context.set_schema_input(false);
	VS::Json::value output=VS::Json::converter<Directional>::schema_nested(context);
	VS::Json::value output_again=VS::Json::converter<Directional>::schema_nested(context);
	assert(output.equals(output_again));
	assert(input.get("$ref").as_string()!=output.get("$ref").as_string());

	context.set_schema_input(true);
	assert(input.equals(VS::Json::converter<Directional>::schema_nested(context)));
	VS::Json::value root=VS::Json::parse("{\"type\":\"object\",\"properties\":{},\"required\":[\"input\",\"output\"],\"additionalProperties\":false}");
	VS::Json::value properties=VS::Json::object();
	properties.set("input",input);
	properties.set("output",output);
	root.set("properties",properties);
	VS::Json::schema schema=VS::Json::compile_schema(context.schema_finish(root));

	assert(schema.is_valid(VS::Json::parse("{\"input\":{\"amount\":2,\"supplied\":4},\"output\":{\"amount\":2,\"generated\":11}}")));
	assert(!schema.is_valid(VS::Json::parse("{\"input\":{\"amount\":2,\"generated\":11},\"output\":{\"amount\":2,\"generated\":11}}")));
	assert(!schema.is_valid(VS::Json::parse("{\"input\":{\"amount\":2},\"output\":{\"amount\":2}}")));
	assert(!schema.is_valid(VS::Json::parse("{\"input\":{\"amount\":2},\"output\":{\"amount\":2,\"generated\":11,\"supplied\":4}}")));
	return 0;
}
