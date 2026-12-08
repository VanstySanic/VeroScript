// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import "Fixtures/value_template_model.vs";

int main()
{
	JsonGuard guard=JsonGuard::Ready;
	assert(VS::Json::converter<JsonGuard>::write(ref guard).as_string()=="Ready");
	assert(VS::Json::converter<JsonGuard>::read(VS::Json::from_string("Ready"))==guard);
	VS::Json::schema guard_schema=VS::Json::compile_schema(VS::Json::converter<JsonGuard>::schema());
	assert(guard_schema.is_valid(VS::Json::from_string("Ready")));
	ValueModel::Record<string,9,true> source=ValueModel::Record<string,9,true>();
	source.payload="value-template";
	source.inherited="base";
	VS::Json::value data=VS::Json::converter<ValueModel::Record<string,9,true>>::write(ref source);
	assert(data.get("count").as_int64()==9 && data.get("enabled").as_bool());
	assert(data.get("payload").as_string()=="value-template" && !data.contains("limit"));
	assert(data.get("inherited").as_string()=="base");

	ValueModel::Record<string,9,true> copy=VS::Json::converter<ValueModel::Record<string,9,true>>::read(data);
	assert(copy.count==9 && copy.enabled && copy.payload==source.payload && copy.inherited==source.inherited);
	ValueModel::Record<int,3,false> other=VS::Json::converter<ValueModel::Record<int,3,false>>::read(VS::Json::parse("{}"));
	assert(other.count==3 && !other.enabled);
	VS::Json::schema schema=VS::Json::compile_schema(VS::Json::converter<ValueModel::Record<string,9,true>>::schema());
	assert(schema.is_valid(data));

	ValueModel::Base<> defaults=VS::Json::converter<ValueModel::Base<>>::read(VS::Json::parse("{}"));
	assert(defaults.count==7);
	ValueModel::Tagged<ValueModel::Mode::Last> tagged=ValueModel::Tagged<ValueModel::Mode::Last>();
	data=VS::Json::converter<ValueModel::Tagged<ValueModel::Mode::Last>>::write(ref tagged);
	assert(data.get("selected").as_string()=="Last");
	ValueModel::Tagged<ValueModel::Mode::Last> tagged_copy=VS::Json::converter<ValueModel::Tagged<ValueModel::Mode::Last>>::read(data);
	assert(tagged_copy.selected==ValueModel::Mode::Last);

	ValueModel::Wide<18446744073709551615u64> wide=ValueModel::Wide<18446744073709551615u64>();
	data=VS::Json::converter<ValueModel::Wide<18446744073709551615u64>>::write(ref wide);
	assert(data.get("value").as_uint64()==18446744073709551615u64);
	ValueModel::Wide<18446744073709551615u64> wide_copy=VS::Json::converter<ValueModel::Wide<18446744073709551615u64>>::read(data);
	assert(wide_copy.value==wide.value);

	ValueModel::Colliding<int,41,2,true> colliding=ValueModel::Colliding<int,41,2,true>();
	colliding.payload=31;
	data=VS::Json::converter<ValueModel::Colliding<int,41,2,true>>::write(ref colliding);
	assert(data.get("payload").as_int64()==31 && data.get("total").as_int64()==43 && data.get("enabled").as_bool());
	assert(data.get("fixed").get("value").as_int64()==23);
	ValueModel::Colliding<int,41,2,true> collision_copy=VS::Json::converter<ValueModel::Colliding<int,41,2,true>>::read(data);
	assert(collision_copy.payload==31 && collision_copy.fixed.value==23);
	schema=VS::Json::compile_schema(VS::Json::converter<ValueModel::Colliding<int,41,2,true>>::schema());
	assert(schema.is_valid(data));

	ValueModel::DefaultDerived default_base=VS::Json::converter<ValueModel::DefaultDerived>::read(VS::Json::parse("{}"));
	assert(default_base.count==7);
	data=VS::Json::converter<ValueModel::DefaultDerived>::write(ref default_base);
	schema=VS::Json::compile_schema(VS::Json::converter<ValueModel::DefaultDerived>::schema());
	assert(schema.is_valid(data));
	ValueModel::Shifted<18,string> shifted=ValueModel::Shifted<18,string>();
	shifted.inherited="shift";
	data=VS::Json::converter<ValueModel::Shifted<18,string>>::write(ref shifted);
	assert(data.get("count").as_int64()==9);
	schema=VS::Json::compile_schema(VS::Json::converter<ValueModel::Shifted<18,string>>::schema());
	assert(schema.is_valid(data));
	ValueModel::Quoted<3,string> quoted=ValueModel::Quoted<3,string>();
	quoted.inherited="quoted";
	data=VS::Json::converter<ValueModel::Quoted<3,string>>::write(ref quoted);
	assert(data.get("count").as_int64()==62 && data.get("marker").as_int64()==3);
	schema=VS::Json::compile_schema(VS::Json::converter<ValueModel::Quoted<3,string>>::schema());
	assert(schema.is_valid(data));

	ValueModel::PropertyDerived<3> property=VS::Json::converter<ValueModel::PropertyDerived<3>>::read(VS::Json::parse("{\"child\":{\"count\":25}}"));
	assert(property.get().count==25);
	data=VS::Json::converter<ValueModel::PropertyDerived<3>>::write(ref property);
	schema=VS::Json::compile_schema(VS::Json::converter<ValueModel::PropertyDerived<3>>::schema());
	assert(schema.is_valid(data));
	ValueModel::ChosenProperty<-1,4,7> chosen=VS::Json::converter<ValueModel::ChosenProperty<-1,4,7>>::read(VS::Json::parse("{\"child\":{\"count\":33}}"));
	assert(chosen.get().count==33);

	ValueModel::TraitRecord<int> trait=VS::Json::converter<ValueModel::TraitRecord<int>>::read(VS::Json::parse("{\"payload\":37}"));
	assert(trait.payload==37);
	data=VS::Json::converter<ValueModel::TraitRecord<int>>::write(ref trait);
	schema=VS::Json::compile_schema(VS::Json::converter<ValueModel::TraitRecord<int>>::schema());
	assert(schema.is_valid(data));

	VS::Json::mapping_context context=VS::Json::mapping_context_create();
	VS::Json::value first=VS::Json::converter<ValueModel::Record<int,3,true>>::schema_nested(context);
	VS::Json::value second=VS::Json::converter<ValueModel::Record<int,9,true>>::schema_nested(context);
	VS::Json::value third=VS::Json::converter<ValueModel::Record<int,3,false>>::schema_nested(context);
	VS::Json::value repeated=VS::Json::converter<ValueModel::Record<int,3,true>>::schema_nested(context);
	assert(first.get("$ref").as_string()!=second.get("$ref").as_string());
	assert(first.get("$ref").as_string()!=third.get("$ref").as_string());
	assert(first.equals(repeated));
	return 0;
}
