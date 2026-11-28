// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCppHost.h"
#include "VeroScriptHost.h"
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace VeroScript;

namespace
{
	class FHost final : public IEngineHost
	{
	public:
		//~ Begin IEngineHost Interface
		void OnPrintLine(std::string_view) override
		{
		}

		void OnDiagnosticLine(std::string_view Line) override
		{
			std::cerr << Line << '\n';
		}
		//~ End IEngineHost Interface
	};

	void Require(const bool Value, const std::string& Details)
	{
		if (!Value)
		{
			throw std::runtime_error(Details);
		}
	}
}

int main(int Argc, char** Argv)
{
	try
	{
		Require(Argc == 2, "expected the independent provider path");
		FHost Host;
		Require(!veroscript_cpp_host_create_session("unmatched SDK", &Host), "shared host accepted a different ABI");
		const auto Release = [](ICppHostSession* Session)
		{
			Session->Release();
		};
		std::unique_ptr<ICppHostSession, decltype(Release)> Session(CreateCppHostSession(Host), Release);
		Require(Session != nullptr, "link or matched host creation failed");

		FCppHostExtension Extension;
		Extension.Path = Argv[1];
		Extension.Load.ExpectedId = "cpp-shared-test";
		Extension.Load.ExpectedVersion = "0.1.2";
		Extension.Registration.Origin.ProviderId = "host-provider";
		FModuleEnvironmentDesc Desc;
		Desc.EntryOwnerId = "project";
		Desc.Scopes = {{"project", {"host-provider"}}, {"host-provider", {}}};
		const auto Directory = std::filesystem::current_path();
		const auto Utf8Root = Directory.u8string();
		const auto Utf8Source = (Directory / "shared-host.vs").u8string();
		Desc.SourceRoots = {{std::string(Utf8Root.begin(), Utf8Root.end()), "project"}};
		std::string Error;
		auto Environment = Session->CreateEnvironment(std::move(Desc), {Extension}, Error);
		Require(Environment != nullptr, Error);
		FNativeServiceCreateContext Context;
		Context.Environment = Environment;
		auto Provider = Session->CreateService(Context, "test", "shared", "test.value", "0.1.2", Error);
		Require(Provider && *static_cast<const int*>(Provider->Get()) == 42, Error);
		FEngineConfig Config;
		Config.ModuleEnvironment = std::move(Environment);
		Config.ExecutionBackend = EExecutionBackend::Vm;
		Require(Session->Configure(Config, Error), Error);
		const auto Load = Session->LoadSource("int main(){return shared_answer();}",
		    std::string(Utf8Source.begin(), Utf8Source.end()));
		Require(Load.bSuccess, Load.Error.Message);
		const auto Run = Session->Run();
		Require(Run.bSuccess && Run.ExitCode == 42, Run.Error.Message);
		Context.Environment.reset();
		Config.ModuleEnvironment.reset();
		Session.reset();
		Require(*static_cast<const int*>(Provider->Get()) == 42, "provider lifetime failed on session release");
	}
	catch (const std::exception& Exception)
	{
		std::cerr << Exception.what() << '\n';
		return 1;
	}
	return 0;
}
