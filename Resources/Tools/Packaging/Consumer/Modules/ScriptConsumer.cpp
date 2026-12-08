// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include <VeroScriptCompile.h>
#include <VeroScriptNativeExtensionLoader.h>
#include <VeroScriptVm.h>
#include <VeroScriptVmBackendLoader.h>
#include <VeroScriptPath.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#if TEST_JSON
#include <VeroScriptJsonModule.h>
#endif
#if TEST_NETWORK
#include <VeroScriptNetworkModule.h>
#include <VeroScriptNetworkProviderHost.h>
#endif
#if TEST_HTTP
#include <VeroScriptHttpModule.h>
#endif
#if TEST_WEBSOCKET
#include <VeroScriptWebSocketModule.h>
#endif

#if TEST_BOOST
#include <VeroScriptBoostModule.h>
#endif
#if TEST_CURL
#include <VeroScriptCurlModule.h>
#endif
#if TEST_P2P
#include <VeroScriptP2PModule.h>
#endif
#if TEST_DATACHANNEL
#include <VeroScriptDataChannelModule.h>
#endif
#define RUN_P2P (TEST_P2P && TEST_DATACHANNEL)
#define RUN_NETWORK (TEST_NETWORK && TEST_BOOST)
#define RUN_HTTP (TEST_HTTP && TEST_CURL && TEST_BOOST)
#define RUN_WEBSOCKET (TEST_WEBSOCKET && TEST_BOOST)

static int RunConsumer(int Argc, char** Argv)
{
	using namespace VeroScript;
	struct FModule
	{
		const char* Provider;
		FNativeExtensionQuery Query;
		const char* Identity;
	};
	const std::vector<FModule> Modules = {
	#if TEST_JSON
	    {"json", Json::QueryModule, Json::GetImplementationIdentity()},
	#endif
	#if TEST_NETWORK
	    {"network", Network::QueryModule, Network::GetImplementationIdentity()},
	#endif
	#if TEST_HTTP
	    {"http", Http::QueryModule, Http::GetImplementationIdentity()},
	#endif
	#if TEST_WEBSOCKET
	    {"websocket", WebSocket::QueryModule, WebSocket::GetImplementationIdentity()},
	#endif
	#if TEST_P2P
	    {"p2p", P2P::QueryModule, P2P::GetImplementationIdentity()},
	#endif
	#if TEST_BOOST
	    {"boost", Boost::QueryModule, Boost::GetImplementationIdentity()},
	#endif
	#if TEST_CURL
	    {"curl", Curl::QueryModule, Curl::GetImplementationIdentity()},
	#endif
	#if TEST_DATACHANNEL
	    {"datachannel", DataChannel::QueryModule, DataChannel::GetImplementationIdentity()},
	#endif
	};
	if (Argc != 2 && Argc != static_cast<int>(Modules.size()) + 2)
	{
		return 1;
	}
	std::string Error;
	auto VmFactory = LoadVmBackend(Argv[1], Error);
	if (!VmFactory)
	{
		std::cerr << Error << '\n';
		return 6;
	}
	FNativeExtensionRegistry Registry;
	#if TEST_NETWORK
	auto BackendCatalog = std::make_shared<Network::FBackendCatalog>();
	#endif
	FModuleEnvironmentDesc Desc;
	Desc.EntryOwnerId = "project";
	Desc.Scopes.push_back({"project", {}});
	for (std::size_t I = 0; I < Modules.size(); ++I)
	{
		const auto& Module = Modules[I];
		FNativeExtensionLoadOptions Load;
		Load.ContentIdentity = Module.Identity;
		auto Extension = Argc == 2
		    ? QueryNativeExtension(Module.Query, {}, Error, Load)
		    : LoadNativeExtension(
		          PathUtil::ToUtf8(std::filesystem::absolute(std::filesystem::u8path(Argv[I + 2]))), Error);
		FNativeExtensionRegistrationOptions Registration;
		Registration.Origin.ProviderId = Module.Provider;
		#if TEST_NETWORK
		if (std::string_view(Module.Provider) != "boost" && std::string_view(Module.Provider) != "curl" &&
		    std::string_view(Module.Provider) != "datachannel")
		{
			Registration.Services.push_back(BackendCatalog->Binding());
		}
		#endif
		if (!Extension || !Registry.Add(Extension, Registration, Error))
		{
			std::cerr << Error << '\n';
			return 2;
		}
		Desc.Scopes[0].DirectDependencies.push_back(Module.Provider);
		Desc.Scopes.push_back({Module.Provider,
		    (std::string(Module.Provider) == "http" || std::string(Module.Provider) == "websocket" ||
		        std::string(Module.Provider) == "p2p")
		        ? std::vector<std::string>{"network"}
		        : std::vector<std::string>{}});
	}
	#if TEST_NETWORK
	BackendCatalog->Update(Registry.GetProviders());
	#endif
	const auto Root = PathUtil::ToUtf8(std::filesystem::current_path());
	Desc.SourceRoots = {{Root, "project"}};
	Desc.Bindings = Registry.GetBindings();
	Desc.CompileProcessing.Registry = Registry.GetProcessors();
	Desc.Owners = Registry.GetOwners();
	Desc.AvailableDependencies = Registry.GetDependencies();
	auto Environment = FModuleEnvironment::Create(std::move(Desc), Error);
	if (!Environment)
	{
		std::cerr << Error << '\n';
		return 3;
	}
	std::string Source;
	#if TEST_JSON
	Source += "struct JsonConsumerRecord { public: int count=17; };\n";
	Source += R"(
@JsonConverter(type="AnimalTable") @JsonFactory(type="AnimalTable")
class Animal {public:virtual int sound()=0;};
class Cat : public Animal {public:int lives=9;int sound() override{return 1;}};
@JsonPolymorphic(base="Animal",variants=(cat="Cat")) class AnimalTable {};
)";
	#endif
	#if RUN_NETWORK
	Source += "class ModuleCompletionCount{public:int value=0;};VS::Network::operation saved_completion=nullptr;\n";
	#endif
	#if RUN_P2P
	std::ifstream PeerSource("p2p-exchange.vs", std::ios::binary);
	if (!PeerSource)
	{
		std::cerr << "Missing P2P script consumer fixture\n";
		return 7;
	}
	std::ostringstream PeerCode;
	PeerCode << PeerSource.rdbuf();
	Source += PeerCode.str();
	#endif
	Source += "int main() {\n";
	#if RUN_P2P
	Source += "if (p2p_round_trip(\"\", \"datachannel\") != 0) return 34;\n";
	#endif
	#if TEST_JSON
	Source += R"(
	VS::Json::value value = VS::Json::parse("{\"count\":9223372036854775807}");
	if (value.get("count").as_int64() != 9223372036854775807i64) return 1;
 JsonConsumerRecord record=JsonConsumerRecord();VS::Json::value mapped=VS::Json::converter<JsonConsumerRecord>::write(ref record);
 if(VS::Json::converter<JsonConsumerRecord>::read(mapped).count!=17 || !VS::Json::compile_schema(VS::Json::converter<JsonConsumerRecord>::schema()).is_valid(mapped))return 11;
 VS::Json::schema annotated=VS::Json::compile_schema(VS::Json::parse("{\"title\":\"Installed SDK\"}"));
 VS::Json::schema_report_options report_options=VS::Json::schema_report_options();
 VS::Json::schema_report annotations=annotated.validate_with_options(VS::Json::from_int(1),report_options);
 if(!annotations.valid() || annotations.annotation_count()!=1 || annotations.annotation(0).get("value").as_string()!="Installed SDK")return 18;
 VS::Json::schema_options format_options=VS::Json::schema_options();format_options.set_assert_formats(true);
 VS::Json::schema checked_format=VS::Json::compile_schema_with_options(VS::Json::parse("{\"format\":\"email\"}"),format_options,VS::Json::object());
 if(checked_format.is_valid(VS::Json::from_string("bad")) || !checked_format.is_valid(VS::Json::from_string("x@example.test")))return 19;
 Animal animal=Cat();VS::Json::value envelope=VS::Json::converter<Animal>::write(ref animal);
 Animal restored=VS::Json::converter<Animal>::read(envelope);
 if(restored.sound()!=1 || envelope.get("value").get("lives").as_int64()!=9 ||
    !VS::Json::compile_schema(VS::Json::converter<Animal>::schema()).is_valid(envelope))return 25;
)";
	#endif
	#if RUN_NETWORK
	Source += R"(
	VS::Network::context context = VS::Network::create_context(false);
	ModuleCompletionCount completion_count=ModuleCompletionCount();
	VS::Network::operation callback_net=VS::Network::resolve(context,"localhost",80,5000);
	callback_net.cancel();
	callback_net.on_complete([completion_count](VS::Network::operation completed) mutable -> void{
		assert(completed.done() && completed.message_id()=="network.cancelled");
		saved_completion=completed;completion_count.value+=1;
	});
	VS::Network::byte_pipe pipe = VS::Network::create_byte_pipe(context, 8);
	if (pipe.writer().write("abc") != 3 || pipe.reader().read(3) != "abc") return 2;
	VS::Network::file_executor files=VS::Network::create_file_executor(context);
	VS::Network::byte_pipe file_pipe=VS::Network::create_byte_pipe(context,64);
	file_pipe.writer().write("file\0bytes");file_pipe.writer().finish();
	VS::Network::file_write_options file_output=VS::Network::make_file_write_options("input.bin",__MODULE_FILE_ROOT__);
	file_output.set_expected_length(10);
	VS::Network::file_operation file_write=files.write(file_output,file_pipe.reader());
	if(file_write.operation().wait(10000)!=0 || file_write.operation().error_code()!=0 ||
		file_write.progress().commit_state()!=2)return 20;
	VS::Network::file_read_options file_input=VS::Network::make_file_read_options("input.bin",__MODULE_FILE_ROOT__);
	file_input.set_timeout(10000);
	VS::Network::file_operation file_read=files.read(file_input);
	VS::Network::readable_stream file_bytes=file_read.body();string file_value="";
	for(int round=0;round<10000 && file_bytes.state()!=2 && file_bytes.state()!=3;++round)
	{file_value+=file_bytes.read(4);if(file_bytes.state()==1)std::this_thread::sleep(1);}
	if(file_bytes.state()!=2 || file_value!="file\0bytes" || file_read.operation().wait(10000)!=0 ||
		file_read.operation().error_code()!=0)return 21;
)";
	#endif
	#if RUN_HTTP
	Source += R"(
	VS::Http::server_options server_options=VS::Http::make_server_options();server_options.set_stream_requests(true);
	VS::Http::server server = VS::Http::listen_with_options(context, "127.0.0.1", 0, server_options);
	VS::Http::client client = VS::Http::create_client(context);
    VS::Network::byte_pipe multipart_pipe=VS::Network::create_byte_pipe(context,8);
    VS::Network::writable_stream multipart_writer=multipart_pipe.writer();
    VS::Http::request multipart_request=VS::Http::create_request("POST","http://127.0.0.1:"+to_string(server.port())+"/");
    multipart_request.begin_multipart();multipart_request.add_field_stream("value",multipart_pipe.reader(),-1);
    VS::Http::operation accept=server.accept(10000);VS::Http::operation sent=client.send(multipart_request);
    if(accept.wait(10000)!=0 || accept.error_code()!=0)return 3;
    VS::Http::exchange exchange=accept.exchange();
    if(!exchange.has_body_stream() || multipart_writer.write("abc")!=3)return 12;multipart_writer.finish();
    VS::Http::multipart_reader multipart=VS::Http::make_multipart_reader(context,exchange.header("content-type",0));
    VS::Network::readable_stream request_body=exchange.body_stream();string pending="";bool ended=false;string field="";
    for(int round=0;round<10000 && multipart.state()!=2 && multipart.state()!=3;++round)
    {
        if(multipart.state()!=1 && pending=="" && !ended)
        {
            pending=request_body.read(1);ended=request_body.state()==2;
            if(pending=="" && !ended){std::this_thread::sleep(1);continue;}
        }
        int64 accepted=multipart.feed(pending,ended);
        if(accepted==len(pending))pending="";else if(accepted!=0)return 15;
        if(multipart.state()==1 && multipart.event().kind()==1)field+=multipart.event().data();
    }
    if(multipart.state()!=2 || field!="abc" || exchange.body_operation().wait(10000)!=0)return 14;
    VS::Network::byte_pipe response_pipe=VS::Network::create_byte_pipe(context,8);
    VS::Network::writable_stream response_writer=response_pipe.writer();
    response_writer.write("ok");response_writer.finish();
    VS::Http::response_builder response=VS::Http::create_response(200,"");response.add_trailer("X-Result","complete");
    VS::Http::response_stream_operation responding=exchange.reply_stream(response,response_pipe.reader(),-1,10000);
    if(responding.operation().wait(10000)!=0 || responding.operation().error_code()!=0 || responding.body_bytes()!=2 || sent.wait(10000)!=0 || sent.response().body()!="ok")return 4;
    VS::Http::transfer_details received_details=sent.response().details();
    int64 received_head_count=received_details.response_count();
    if(received_head_count<1 || received_details.response(received_head_count-1).status()!=200 ||
        received_details.response(received_head_count-1).method()!="POST" || !received_details.statistics().is_final() ||
        received_details.statistics().accepted_body_bytes()!=2 || received_details.statistics().total_time_us()<0 ||
        sent.response().attempt(0).details().response_count()!=received_head_count)return 33;
	VS::Http::request get=VS::Http::create_request("GET","http://127.0.0.1:"+to_string(server.port())+"/file");
	VS::Http::download_options download_options=VS::Http::make_download_options("download.bin",__MODULE_FILE_ROOT__);
	accept=server.accept(10000);
	VS::Http::download_operation download=client.download_file(files,get,download_options);
	if(accept.wait(10000)!=0 || accept.error_code()!=0)return 22;
	exchange=accept.exchange();VS::Http::operation file_reply=exchange.reply(200,"file\0bytes",10000);
	if(file_reply.wait(10000)!=0 || file_reply.error_code()!=0 || download.operation().wait(10000)!=0 ||
		download.operation().error_code()!=0 || download.response().body_bytes()!=10 ||
		download.progress().file().bytes()!=10 || download.progress().file().commit_state()!=2)return 23;
	VS::Http::operation stopped=server.shutdown(1000,10000);
	if(stopped.wait(10000)!=0 || stopped.error_code()!=0 || stopped.shutdown_forced())return 13;
)";
	#endif
	#if RUN_WEBSOCKET
	Source += R"(
	VS::WebSocket::options proxy_options=VS::WebSocket::make_options();
	proxy_options.set_proxy("http://127.0.0.1:8080","");
	VS::WebSocket::options proxy_copy=proxy_options;proxy_options.clear_proxy();
	if(proxy_options.proxy_url()!="" || proxy_copy.proxy_url()!="http://127.0.0.1:8080")return 28;
	VS::WebSocket::reconnect_policy reconnect_policy=VS::WebSocket::make_reconnect_policy();
	if(reconnect_policy.max_attempts()!=1)return 29;
	VS::WebSocket::reconnect_task reconnect_task=VS::WebSocket::connect_with_retry(context,"not-a-websocket-url",VS::WebSocket::make_options(),reconnect_policy);
	if(reconnect_task.operation().wait(10000)!=0 || reconnect_task.operation().error_code()==0)return 30;
	VS::WebSocket::reconnect_snapshot reconnect_snapshot=reconnect_task.snapshot();
	if(!reconnect_snapshot.is_final() || reconnect_snapshot.size()!=1 || !reconnect_snapshot.at(0).complete() ||
		reconnect_snapshot.at(0).connected() || reconnect_snapshot.at(0).error_code()==0)return 31;
	VS::WebSocket::server ws_server = VS::WebSocket::listen(context, "127.0.0.1", 0);
	VS::WebSocket::operation callback_ws=ws_server.accept(5000);
	callback_ws.on_complete([completion_count](VS::WebSocket::operation completed) mutable -> void{
		assert(completed.done());completion_count.value+=1;
	});
	ws_server.close();
)";
	#if RUN_HTTP
	Source += R"(
	VS::Http::server upgrade_server=VS::Http::listen(context,"127.0.0.1",0);
	VS::WebSocket::compression_options compression_options=VS::WebSocket::make_compression_options();
	compression_options.set_client_window_bits(12);compression_options.set_server_window_bits(12);
	compression_options.set_server_no_context_takeover(true);
	VS::WebSocket::options compressed_options=VS::WebSocket::make_options();
	compressed_options.set_compression(VS::WebSocket::compression_supported());
	compressed_options.set_compression_options(compression_options);
	VS::Http::operation upgrade_accept=upgrade_server.accept(10000);
	VS::WebSocket::operation upgrade_connect=VS::WebSocket::connect_with_options(context,"ws://127.0.0.1:"+to_string(upgrade_server.port()),compressed_options);
	if(upgrade_accept.wait(10000)!=0 || upgrade_accept.error_code()!=0)return 24;
	VS::Network::upgrade_source source=upgrade_accept.exchange().prepare_upgrade();
	VS::WebSocket::operation upgrading=VS::WebSocket::accept_upgrade(source,compressed_options);
	if(upgrading.wait(10000)!=0 || upgrading.error_code()!=0 || upgrade_connect.wait(10000)!=0 ||
		upgrade_connect.error_code()!=0 || !source.consumed())return 25;
	VS::WebSocket::connection upgrade_peer=upgrading.connection();VS::WebSocket::connection upgrade_client=upgrade_connect.connection();
	VS::WebSocket::compression_info compression=upgrade_client.compression();
	if(compression.enabled()!=VS::WebSocket::compression_supported() || upgrade_peer.compression().enabled()!=VS::WebSocket::compression_supported() ||
		(VS::WebSocket::compression_supported() && (compression.client_window_bits()!=12 || compression.server_window_bits()!=12 ||
		!compression.server_no_context_takeover())))return 34;
	VS::WebSocket::operation upgrade_read=upgrade_peer.receive(10000);
	VS::WebSocket::operation upgrade_send=upgrade_client.send_text("upgraded",10000);
	if(upgrade_send.wait(10000)!=0 || upgrade_send.error_code()!=0 || upgrade_read.wait(10000)!=0 ||
		upgrade_read.error_code()!=0 || upgrade_read.data()!="upgraded")return 26;
	VS::WebSocket::operation upgrade_close=upgrade_client.close(1000,"done",10000);
	if(upgrade_close.wait(10000)!=0 || !upgrade_close.clean())return 27;
	upgrade_server.close();
)";
	#endif
	#endif
	#if RUN_NETWORK
	Source += "int expected_completions=1;\n";
	#if RUN_HTTP
	Source += R"(
	sent.on_complete([completion_count](VS::Http::operation completed) mutable -> void{
		assert(completed.done() && completed.error_code()==0 && completed.response().status()==200);
		completion_count.value+=1;
	});
	expected_completions+=1;
)";
	#endif
	#if RUN_WEBSOCKET
	Source += "expected_completions+=1;\n";
	#endif
	Source += R"(
	for(int round=0;round<10000 && completion_count.value!=expected_completions;++round)
	{context.dispatch(64);if(completion_count.value!=expected_completions)std::this_thread::sleep(1);}
	if(completion_count.value!=expected_completions || !saved_completion.done())return 35;
)";
	Source += "context.shutdown();\n";
	#endif
	#if RUN_WEBSOCKET
	Source += "if(!reconnect_task.snapshot().is_final())return 32;\n";
	#endif
	Source += "return 0; }";
	#if RUN_NETWORK
	const auto FileRoot =
	    std::filesystem::current_path() /
	    std::filesystem::u8path(
	        "script-文件 " + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	if (!std::filesystem::create_directory(FileRoot))
	{
		return 6;
	}
	std::string Literal = "\"";
	for (const auto Ch : PathUtil::ToUtf8(FileRoot))
	{
		if (Ch == '\\' || Ch == '"')
		{
			Literal.push_back('\\');
		}
		if (Ch == '\n')
		{
			Literal += "\\n";
		}
		else if (Ch == '\r')
		{
			Literal += "\\r";
		}
		else
		{
			Literal.push_back(Ch);
		}
	}
	Literal.push_back('"');
	for (std::size_t Pos = 0; (Pos = Source.find("__MODULE_FILE_ROOT__", Pos)) != std::string::npos;
	    Pos += Literal.size())
	{
		Source.replace(Pos, sizeof("__MODULE_FILE_ROOT__") - 1, Literal);
	}
	#endif
	FCompileOptions Options;
	Options.ModuleEnvironment = Environment;
	Options.ScriptCompileExtensions.VmBackendFactory = VmFactory;
	auto Code = VeroScriptCompile::CompileSource(Source, Root + "/installed-module.vs", Options);
	if (!Code.bSuccess)
	{
		std::cerr << Code.Error.Message << '\n';
		return 4;
	}
	std::ostringstream Output;
	VeroScriptVm Vm(Output);
	Vm.SetExecutionBackend(EExecutionBackend::Vm);
	if (!Vm.SetVmBackendFactory(VmFactory, Error) || !Vm.SetModuleEnvironment(Environment, Error) ||
	    !Vm.Execute(*Code.Module, ERunMode::Script, {}) ||
	    Vm.GetProcessExitCode())
	{
		std::cerr << Error << ' ' << Vm.GetError().Message << " exit=" << Vm.GetProcessExitCode() << ' ' << Output.str()
		          << '\n';
		return 5;
	}
	#if RUN_NETWORK
	std::filesystem::remove_all(FileRoot);
	#endif
	return 0;
}

#ifdef _WIN32
int wmain(int Argc, wchar_t** Argv)
{
	std::vector<std::string> Utf8;
	Utf8.reserve(Argc);
	for (int I = 0; I < Argc; ++I)
	{
		Utf8.push_back(VeroScript::PathUtil::ToUtf8(std::filesystem::path(Argv[I])));
	}
	std::vector<char*> Arguments;
	for (auto& Value : Utf8)
	{
		Arguments.push_back(Value.data());
	}
	return RunConsumer(Argc, Arguments.data());
}
#else
int main(int Argc, char** Argv)
{
	return RunConsumer(Argc, Argv);
}
#endif
