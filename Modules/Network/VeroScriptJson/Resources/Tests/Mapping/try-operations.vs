// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

int main() {
 VS::Json::error error=VS::Json::error();VS::Json::builder builder=VS::Json::object_builder();VS::Json::value output=VS::Json::from_int(99);
 assert(!builder.try_push(VS::Json::from_int(1),ref error) && error.code()!=0);
 assert(!builder.try_reserve(-1,ref error) && error.code()!=0);
 assert(builder.try_set("key",VS::Json::from_bool(true),ref error) && error.code()==0);
 int64 count=77;assert(builder.try_size(ref count,ref error) && count==1);
 assert(builder.try_capacity(ref count,ref error) && count>=1);
 assert(builder.try_finish(ref output,ref error) && output.get("key").as_bool());
 VS::Json::value saved=output;assert(!builder.try_finish(ref output,ref error) && output.equals(saved));
 assert(builder.try_reset_array(ref error) && builder.try_push(VS::Json::from_int(3),ref error));
 assert(builder.try_finish(ref output,ref error) && output.at(0).as_int64()==3);
 bool contains=true;assert(saved.try_contains("absent",ref contains,ref error) && !contains && error.code()==0);
 assert(!output.try_contains("key",ref contains,ref error) && !contains && error.code()!=0);
 VS::Json::value keys=VS::Json::from_int(5);assert(saved.try_keys(ref keys,ref error) && keys.at(0).as_string()=="key");
 saved=keys;assert(!VS::Json::from_int(2).try_keys(ref keys,ref error) && keys.equals(saved));

 VS::Json::schema schema=VS::Json::schema();VS::Json::schema_options options=VS::Json::schema_options();
 VS::Json::value resources=VS::Json::object();resources.set("urn:record",VS::Json::parse("{\"type\":\"integer\"}"));
 assert(VS::Json::try_compile_schema_with_options(VS::Json::parse("{\"$ref\":\"urn:record\"}"),options,resources,ref schema,ref error));
 assert(schema.is_valid(VS::Json::from_int(7)));
 assert(!VS::Json::try_compile_schema_with_options(VS::Json::from_bool(true),options,VS::Json::array(),ref schema,ref error));
 assert(!schema.is_valid(VS::Json::from_string("bad")) && error.code()!=0);
 VS::Json::schema_report report=schema.validate(VS::Json::from_int(1));VS::Json::limits limits=VS::Json::limits();
 assert(VS::Json::try_validate_schema_with_limits(schema,VS::Json::from_string("bad"),2,limits,ref report,ref error) && !report.valid());
 assert(!VS::Json::try_validate_schema_with_limits(schema,VS::Json::from_int(1),0,limits,ref report,ref error) && !report.valid() && error.code()!=0);

 VS::Json::document document=VS::Json::document();document.set(VS::Json::parse("{\"x\":17}"));
 VS::Json::pointer pointer=VS::Json::pointer();assert(VS::Json::try_compile_pointer("/x",false,ref pointer,ref error));
 assert(!VS::Json::try_compile_pointer("/bad~",false,ref pointer,ref error) && error.code()!=0);
 assert(pointer.try_resolve(document,ref output,ref error) && output.as_int64()==17);
 VS::Json::limits shallow=VS::Json::limits();shallow.set_depth(0);
 assert(!VS::Json::try_compile_pointer_with_limits("/x",false,ref pointer,ref error,shallow));
 assert(pointer.try_resolve_with_limits(document,ref output,ref error,limits) && output.as_int64()==17);
 document=VS::Json::patch(document,VS::Json::parse("[{\"op\":\"remove\",\"path\":\"\"}]"));
 assert(!document.try_get(ref output,ref error) && output.as_int64()==17);
 uint64 unsigned_number=0u64;assert(VS::Json::try_as_uint64(VS::Json::from_number("18446744073709551615"),ref unsigned_number,ref error) && unsigned_number==18446744073709551615u64);
 assert(VS::Json::try_from_string("text",ref output,ref error) && output.as_string()=="text");
 assert(VS::Json::try_from_double(0.5,ref output,ref error) && output.as_double()==0.5);
 return 0;
}
