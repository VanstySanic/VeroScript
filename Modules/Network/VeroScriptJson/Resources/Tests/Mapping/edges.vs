// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

class TextAdapter { public: static VS::Json::value create(VS::Json::value input,VS::Json::mapping_context context){return VS::Json::value();}
 static bool encode(const VS::Json::value& input,VS::Json::value& output,VS::Json::mapping_context context) { return context.write_string(input.write(),ref output); }
 static bool decode(VS::Json::value input,VS::Json::value& output,VS::Json::mapping_context context) { string text="";if(!context.read_string(input,ref text))return false;VS::Json::error error=VS::Json::error();if(!VS::Json::try_parse(text,ref output,ref error))return context.adopt(error);return true; }
 static VS::Json::value schema(VS::Json::mapping_context context) { return VS::Json::parse("{\"type\":\"string\"}"); }
};
enum class Alias {First=1,Second=1,Last=2};
int constructed=0;
@JsonFactory(type="StructFactory") struct Required {public: int n;Required(int value){constructed++;n=value;} };
class StructFactory {public: static Required create(VS::Json::value input,VS::Json::mapping_context context) {return Required(7);} };
struct GenericBase<T> { public: T payload; };
struct Child: GenericBase<int> { public: int own=3; };
int main() {
 VS::Json::value source=VS::Json::parse("{\"n\":2}");
 VS::Json::value encoded=VS::Json::custom_converter<VS::Json::value,TextAdapter>::write(ref source);
 assert(encoded.as_string()=="{\"n\":2}");
 VS::Json::value copy=VS::Json::custom_converter<VS::Json::value,TextAdapter>::read(encoded);assert(copy.equals(source));
 Required required=VS::Json::converter<Required>::read(source);assert(required.n==2 && constructed==1);
 array<Required> records=VS::Json::converter<array<Required>>::read(VS::Json::parse("[{\"n\":3},{\"n\":4}]"));assert(len(records)==2 && records[1].n==4 && constructed==3);
 Child child=Child();child.payload=11;
 encoded=VS::Json::converter<Child>::write(ref child);assert(encoded.get("payload").as_int64()==11);
 Child restored=VS::Json::converter<Child>::read(encoded);assert(restored.payload==11 && restored.own==3);
 VS::Json::schema schema=VS::Json::compile_schema(VS::Json::converter<Child>::schema());assert(schema.is_valid(encoded));

 VS::Json::mapping_options numeric=VS::Json::mapping_options();numeric.set_numeric_enums(true);
 VS::Json::schema enum_schema=VS::Json::compile_schema(VS::Json::converter<Alias>::schema_with_options(numeric,true));assert(enum_schema.is_valid(VS::Json::from_int(1)));
 VS::Json::schema alias_input=VS::Json::compile_schema(VS::Json::converter<Alias>::schema());assert(alias_input.is_valid(VS::Json::from_string("Second")));
 VS::Json::schema alias_output=VS::Json::compile_schema(VS::Json::converter<Alias>::schema_with_options(VS::Json::mapping_options(),false));assert(!alias_output.is_valid(VS::Json::from_string("Second")));
 return 0;
}
