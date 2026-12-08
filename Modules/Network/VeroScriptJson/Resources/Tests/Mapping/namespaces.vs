// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

namespace ModelSpace {
using Count=int64;
struct Child { public: Count count=9; };
@JsonFactory(type="LocalFactory") class Record { public: Child child; Record(int unused){} };
class LocalFactory { public: static Record create(VS::Json::value input,VS::Json::mapping_context context) { return Record(0); } };
}
int main() {
 ModelSpace::Record record=VS::Json::converter<ModelSpace::Record>::read(VS::Json::parse("{\"child\":{\"count\":27}}"));
 assert(record.child.count==27);
 VS::Json::value data=VS::Json::converter<ModelSpace::Record>::write(ref record);
 assert(data.get("child").get("count").as_int64()==27);
 VS::Json::schema schema=VS::Json::compile_schema(VS::Json::converter<ModelSpace::Record>::schema());assert(schema.is_valid(data));
 return 0;
}
