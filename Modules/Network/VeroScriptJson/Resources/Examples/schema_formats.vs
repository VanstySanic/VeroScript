// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Load VeroScriptJson before compiling this example.
int main()
{
	VS::Json::value source = VS::Json::parse("{\"format\":\"email\"}");
	VS::Json::schema annotation_only = VS::Json::compile_schema(source);
	if (!annotation_only.is_valid(VS::Json::from_string("bad"))) return 1;
	VS::Json::schema_options options = VS::Json::schema_options();
	options.set_assert_formats(true);
	VS::Json::schema_options copy = options;
	copy.set_assert_formats(false);
	if (!options.assert_formats() || copy.assert_formats()) return 2;
	VS::Json::schema checked = VS::Json::compile_schema_with_options(source, options, VS::Json::object());
	if (checked.is_valid(VS::Json::from_string("bad"))) return 3;
	if (!checked.is_valid(VS::Json::from_string("x@example.test"))) return 4;
	VS::Json::schema_report report = checked.validate(VS::Json::from_string("bad"));
	if (report.valid() || report.issue(0).get("keyword").as_string() != "format") return 5;
	VS::Json::schema host = VS::Json::compile_schema_with_options(VS::Json::parse("{\"format\":\"idn-hostname\"}"), options, VS::Json::object());
	if (!host.is_valid(VS::Json::from_string("例え.テスト"))) return 6;
	VS::Json::error error = VS::Json::error();
	if (VS::Json::try_compile_schema_with_options(VS::Json::parse("{\"format\":\"unknown\"}"), options, VS::Json::object(), ref checked, ref error)) return 7;
	if (!checked.is_valid(VS::Json::from_string("x@example.test"))) return 8;
	return 0;
}
