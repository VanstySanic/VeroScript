// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

class CompletionCount
{
public:
	int value = 0;
};

int main()
{
	VS::Network::context context = VS::Network::create_context(false);
	VS::Http::server server = VS::Http::listen(context, "127.0.0.1", 0);
	VS::Http::client client = VS::Http::create_client(context);
	CompletionCount count = CompletionCount();
	VS::Http::operation incoming = server.accept(5000);
	incoming.on_complete([count](VS::Http::operation completed) mutable -> void
	{
		assert(completed.error_code() == 0); completed.exchange().reply(200, "completion", 5000); count.value += 1;
	});
	VS::Http::request request = VS::Http::create_request("GET", "http://127.0.0.1:" + to_string(server.port()) + "/");
	VS::Http::operation outgoing = client.send(request);
	outgoing.on_complete([count](VS::Http::operation completed) mutable -> void
	{
		assert(completed.error_code() == 0); assert(completed.response().status() == 200); assert(completed.response().body() == "completion"); count.value += 1;
	});
	for (int round = 0; round < 10000 && count.value != 2; ++round)
	{
		context.dispatch(64);
		if (count.value != 2)
		{
			std::this_thread::sleep(1);
		}
	}
	assert(count.value == 2);
	server.close();
	context.shutdown();
	return 0;
}
