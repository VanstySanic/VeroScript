// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

enum class Role : uint8 { @JsonName(value="reader") Read=1u, Write=255u };
struct Base { public: int id=8; };
struct Profile : Base { public: Role role=Role::Read; @JsonDeserializeOnly int password=0; @JsonSerializeOnly int output=7; };
class Property { private: int stored=3; public: @JsonProperty(name="count",setter="set") int get() const { return stored; } void set(int n) { stored=n; } };
@JsonConverter(type="TokenAdapter") class Token { public: string text; Token(string n) { text=n; } };
class TokenAdapter { public:
 static bool encode(const Token& input,VS::Json::value& output,VS::Json::mapping_context context) { return context.write_string(input.text,ref output); }
 static bool decode(VS::Json::value input,Token& output,VS::Json::mapping_context context) { string text="";if(!context.read_string(input,ref text))return false;output=Token(text);return true; }
 static VS::Json::value schema(VS::Json::mapping_context context) { return VS::Json::parse("{\"type\":\"string\"}"); }
};
@JsonFactory(type="Factory") class Needs { public: int n; Needs(int value){n=value;} };
class Factory { public: static Needs create(VS::Json::value input,VS::Json::mapping_context context) { return Needs(2); } };
int main() {
 Profile p=Profile(); VS::Json::value encoded=VS::Json::converter<Profile>::write(ref p);
 assert(encoded.get("id").as_int64()==8 && encoded.get("role").as_string()=="reader" && !encoded.contains("password"));
 VS::Json::error error=VS::Json::error();
 assert(!VS::Json::converter<Profile>::try_read(encoded,ref p,ref error));assert(error.instance_pointer()=="/output");
 encoded.erase("output");
 Profile copy=VS::Json::converter<Profile>::read(encoded);assert(copy.role==Role::Read && copy.id==8);
 VS::Json::mapping_options options=VS::Json::mapping_options(); options.set_numeric_enums(true);
 encoded=VS::Json::converter<Profile>::write_with_options(ref p,options);assert(encoded.get("role").as_int64()==1);
 VS::Json::schema input_schema=VS::Json::compile_schema(VS::Json::converter<Profile>::schema());
 assert(input_schema.is_valid(VS::Json::parse("{\"role\":\"reader\",\"password\":9}")));
 assert(!input_schema.is_valid(VS::Json::parse("{\"output\":1}")));
 VS::Json::schema output_schema=VS::Json::compile_schema(VS::Json::converter<Profile>::schema_with_options(VS::Json::mapping_options(),false));
 Profile q=Profile();assert(output_schema.is_valid(VS::Json::converter<Profile>::write(ref q)));
 Property property=VS::Json::converter<Property>::read(VS::Json::parse("{\"count\":11}"));assert(property.get()==11);
 assert(VS::Json::converter<Property>::write(ref property).get("count").as_int64()==11);
 Token token=VS::Json::converter<Token>::read(VS::Json::from_string("token"));assert(token.text=="token");
 assert(VS::Json::converter<Token>::write(ref token).as_string()=="token");
 Needs needs=VS::Json::converter<Needs>::read(VS::Json::parse("{\"n\":5}"));assert(needs.n==5);
 bool found=true; VS::Json::value value=VS::Json::from_int(77);encoded=VS::Json::object();
 assert(encoded.try_get("missing",ref found,ref value,ref error) && !found && value.as_int64()==77);
 assert(!encoded.try_at(0,ref value,ref error) && value.as_int64()==77 && error.code()!=0);
 assert(encoded.try_set("key",VS::Json::from_bool(true),ref error) && error.code()==0);
 assert(encoded.try_get("key",ref found,ref value,ref error) && found && value.as_bool());
 return 0;
}
