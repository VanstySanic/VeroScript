// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// The embedding host must load VeroScriptJson before compiling this example.
int main()
{
	VS::Json::value greeting = VS::Json::object();
	greeting.set("message", VS::Json::from_string("Hello, JSON!"));
	VS::Json::value decoded = VS::Json::parse(greeting.write());
	if (decoded.get("message").as_string() != "Hello, JSON!") return 1;
	return 0;
}
