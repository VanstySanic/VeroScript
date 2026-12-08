// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import "Fixtures/reexport.vs";
import "Fixtures/default_mapping.vs";
int main() {
 Leaf::Plain input=Leaf::Plain();
 VS::Json::value encoded=VS::Json::converter<Leaf::Plain>::write(ref input);
 Leaf::Plain decoded=VS::Json::converter<Leaf::Plain>::read(encoded);
 assert(decoded.count==37 && decoded.enabled && decoded.label=="leaf");
 JsonDefault defaults=JsonDefault();assert(defaults.count==19);
 JsonDefault restored=VS::Json::converter<JsonDefault>::read(VS::Json::parse("{}"));assert(restored.count==19);
 VS::Json::schema schema=VS::Json::compile_schema(VS::Json::converter<Leaf::Plain>::schema());
 assert(schema.is_valid(encoded));
 return 0;
}
