// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import "model.vs";
int main() {
 ImportedRecord source=ImportedRecord();
 VS::Json::value data=VS::Json::converter<ImportedRecord>::write(ref source);
 ImportedRecord copy=VS::Json::converter<ImportedRecord>::read(data);
 assert(copy.id==17);
 VS::Json::schema schema=VS::Json::compile_schema(VS::Json::converter<ImportedRecord>::schema());assert(schema.is_valid(data));
 return 0;
}
