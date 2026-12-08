// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptApplicationPackages.h"
#include "VeroScriptPath.h"
#if defined(VEROSCRIPT_TEST_PACKAGE_BUILD)
#include "VeroScriptBuild.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptVm.h"
#include <sstream>
#endif
#include "json/json.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <stdexcept>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Application;
	namespace fs = std::filesystem;
	using J = nlohmann::json;
	void Require(bool Value, const std::string& Message)
	{
		if (!Value)
		{
			throw std::runtime_error(Message);
		}
	}
	void Write(const fs::path& Path, const J& Value)
	{
		fs::create_directories(Path.parent_path());
		std::ofstream File(Path, std::ios::binary);
		File << Value.dump();
		Require(bool(File), "cannot write package fixture");
	}

	#if defined(VEROSCRIPT_TEST_PACKAGE_BUILD)
	void BuildProviderApplication(const fs::path& Project,
	    const std::shared_ptr<const Packages::FInstalledEnvironment>& Installed)
	{
		const auto Entry = Project / "main.vs";
		{
			std::ofstream Source(Entry, std::ios::binary);
			Source << "import \"provider.vslib\"; int main(){return fixture_value();}";
			Require(bool(Source), "write native provider application");
		}
		{
			std::ofstream Source(Project / "provider.vs", std::ios::binary);
			Source << "export int fixture_value(){return native_fixture_number();}";
			Require(bool(Source), "write native provider library");
		}
		const J Library{{"kind", "library"}, {"entry", "provider.vs"}, {"packageName", "test.provider-library"},
		    {"output", "provider.vslib"}};
		const J Target{{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "test.provider-app"},
		    {"output", "provider.vsapp"}, {"options", {{"version", "0.1.1"}}},
		    {"modules", {{"provider.vslib", {{"target", "lib"}, {"output", "main"}}}}}};
		Write(Project / "veroscript-build.json", {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"},
		    {"platform", "host"}, {"defaultTargets", {"app"}}, {"targets", {{"lib", Library}, {"app", Target}}}});
		Build::FBuildRequest Request;
		Request.ProjectRoot = PathUtil::ToUtf8(Project);
		Build::FServices Services;
		Services.Application = CreateApplicationServices();
		int ProviderLoads = 0;
		ConfigurePackageApplicationServices(Services.Application, Installed, {},
		    [&](auto Providers, auto, auto)
		{
			Require(Providers.size() == 1 && Providers.front().BackendId == "fixture", "loading this image did not publish the installed provider");
			++ProviderLoads;
		});
		Packages::FCoreEnvironmentOptions Options;
		Options.EntryRoot = Request.ProjectRoot;
		Packages::FDiagnostic PackageError;
		Require(Installed->BuildCoreEnvironment(Options, Services.Compile.ModuleEnvironment, PackageError), PackageError.Message);
		Services.Identity = Installed->GetFingerprint();
		Services.WriteModulePackage = [](const auto& Context, Build::FDiagnostic& Diagnostic)
		{
			auto Options = Context.Options;
			Options.HostMetadata["test.provider"] = {3, 7};
			std::vector<std::uint8_t> Image;
			if (!BuildPackage(Context.Module, Options, Image, Diagnostic.Message)) return false;
			std::ofstream File(PathUtil::FromUtf8(Context.OutputPath), std::ios::binary);
			return bool(File.write(reinterpret_cast<const char*>(Image.data()), static_cast<std::streamsize>(Image.size())));
		};
		Services.Application.PreparePackage = [](const FPackageData& Package, std::string& Error)
		{
			if (Package.HostMetadata.count("test.provider")) return true;
			Error = "host-written package metadata was not preserved";
			return false;
		};
		std::shared_ptr<const Build::FBuildPlan> Plan;
		Build::FDiagnostic BuildError;
		const bool Planned = Build::FBuilder::Plan(Request, Services, Plan, BuildError);
		Require(Planned && ProviderLoads == 0, "plan should not activate the provider: " + BuildError.Message);
		Build::FBuildResult Result;
		const bool Built = Build::FBuilder::Execute(*Plan, Result, BuildError);
		Require(Built && ProviderLoads == 1, "build and validate host-written provider application: " + BuildError.Message);
		FDiagnostic Error;
		const auto App = FApplication::Open(Result.Targets.back().Artifacts.front().Path, Services.Application, Error);
		Require(bool(App), "open published provider application: " + Error.Message);
		FPreparedApplication Prepared;
		const bool Loaded = App->Prepare(Prepared, Error);
		Require(Loaded && ProviderLoads == 2, "prepare published provider application: " + Error.Message);
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		BytecodeVm::Configure(Vm);
		std::string Failure;
		Require(Vm.SetModuleEnvironment(Prepared.Environment, Failure) &&
		    Vm.Execute(*Prepared.Package->Module, ERunMode::Script) && Vm.GetProcessExitCode() == 37,
		    "host-written application did not execute its installed native binding: " + Failure);
	}
	#endif
}

int main(int Count, char** Args)
{
	try
	{
		Require(Count == 3, "expected the native fixture and a test directory");
		const auto Work = fs::weakly_canonical(fs::absolute(PathUtil::FromUtf8(Args[2]))) /
		    ("providers-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		Require(fs::create_directories(Work), "expected a fresh test directory");
		const auto Vendor = Work / "vendor", Project = Work / "project";
		fs::create_directories(Vendor / "native");
		const auto Binary = fs::absolute(PathUtil::FromUtf8(Args[1]));
		fs::copy_file(Binary, Vendor / "native" / Binary.filename());
		const auto Target = Packages::HostTargetContext();
		Write(Vendor / "veroscript-package.json", J{{"format", "veroscript-package"}, {"formatVersion", Packages::PackageManifestFormatVersion}, {"name", "application-provider-fixture"}, {"version", "0.1.1"}, {"target", {{"os", Target.Os}, {"arch", Target.Architecture}, {"environment", Target.Environment}, {"coreBuild", Target.CoreBuild}, {"abis", {{"native-extension", Target.Abis.at("native-extension")}}}}}, {"entries", {{"backendOptions", {{"select-fixture", "test"}}}, {"native", J::array({J{{"id", "native-fixture"}, {"componentVersion", "0.1.1"}, {"path", PathUtil::ToUtf8(fs::path("native") / Binary.filename())}, {"linkage", "dynamic"}, {"roles", J::array({"bindings", "compiler", "provider"})}}})}, {"backends", J::array({J{{"service", "test"}, {"id", "fixture"}, {"module", "native-fixture"}}})}}}});
		Write(Project / "veroscript-project.json", J{{"format", "veroscript-project"}, {"formatVersion", "0.1.1"}, {"name", "application-provider-test"}, {"version", "0.1.1"}, {"services", {{"test", {{"backend", "fixture"}}}}}});
		Packages::FRequest Request;
		Request.Environment.Root = PathUtil::ToUtf8(Project);
		Request.Environment.CacheDirectory = PathUtil::ToUtf8(Work / "cache");
		Request.Arguments = {PathUtil::ToUtf8(Vendor)};
		Request.Options.Offline = true;
		Packages::FPackageManager Manager;
		Packages::FResult Installed;
		Packages::FDiagnostic Diagnostic;
		auto Pack = Request;
		Pack.Operation = Packages::EOperation::Pack;
		Pack.Environment.Root = PathUtil::ToUtf8(Vendor);
		Pack.OutputPath = PathUtil::ToUtf8(Work / "provider.vspkg");
		Packages::FResult Packed;
		const bool WrotePackage = Manager.Execute(Pack, Packed, Diagnostic);
		Require(WrotePackage, "pack native provider fixture: " + Diagnostic.Message);
		Request.Arguments = {Pack.OutputPath};
		const auto Executed = Manager.Execute(Request, Installed, Diagnostic);
		Require(Executed && Installed.Environment,
		    "install native provider fixture: " + Diagnostic.Message);
		std::map<std::string, std::string> BackendOptions;
		Require(Installed.Environment->GetBackendOptions(BackendOptions, Diagnostic) &&
		        BackendOptions == std::map<std::string, std::string>{{"select-fixture", "test"}, {"test-backend", "test"}},
		    "the installed environment must expose native service options before provider registration");
		#if defined(VEROSCRIPT_TEST_PACKAGE_BUILD)
		BuildProviderApplication(Project, Installed.Environment);
		#endif
		const auto Check = [&](bool Bundled, Packages::FCoreEnvironmentOptions Options,
		                       const std::string& ServicesJson, const std::string& Expected)
		{
			auto Services = CreateApplicationServices();
			FApplicationBackendSelector Select;
			std::shared_ptr<const FModuleEnvironment> Environment;
			ConfigurePackageApplicationServices(Services, Bundled ? nullptr : Installed.Environment, std::move(Options),
			    [&](auto Providers, auto Published, auto SelectBackend)
			{
				Require(Providers.size() == 1 && Providers.front().BackendId == "fixture",
				    "the selected environment did not publish its native provider");
				Require(bool(Published), "the provider environment is absent");
				Select = std::move(SelectBackend);
			});
			std::string Error;
			const auto Loaded = Bundled
			    ? Services.LoadEnvironment(PathUtil::ToUtf8(Work / "deployed"), false, ServicesJson, Environment, Error)
			    : Services.LoadExternalEnvironment(false, ServicesJson, Environment, Error);
			Require(Loaded, "prepare provider environment: " + Error);
			Require(Select && Select("test") == Expected, "effective application backend choice was lost");
			Require(Select("unknown") == AutomaticBackend, "an unselected role must use automatic policy");
			Environment.reset();
			Services = {};
			Require(Select("test") == Expected, "backend choices did not retain their installed snapshot");
		};
		Check(false, {}, "{}", "fixture");
		Check(false, {}, "{\"test\":\"\"}", "none");
		Check(false, {}, "{\"test\":\"auto\"}", "auto");
		Packages::FCoreEnvironmentOptions Host;
		Host.SelectedBackends["test"] = "";
		Check(false, Host, "{\"test\":\"fixture\"}", "none");
		Host.SelectedBackends["test"] = "fixture";
		Check(false, Host, "{\"test\":\"\"}", "fixture");
		std::string Deployment;
		const auto Deployed = Installed.Environment->Deploy(PathUtil::ToUtf8(Work / "deployed"), {"runtime", "compile"}, {}, Deployment, Diagnostic);
		Require(Deployed, "deploy provider environment: " + Diagnostic.Code + ": " + Diagnostic.Message);
		const auto ReadManifest = [&](const std::string& Relative, std::string& Text, std::string& Error)
		{
			auto File = std::ifstream(Work / "deployed" / PathUtil::FromUtf8(Relative), std::ios::binary);
			if (!File)
			{
				Error = "cannot read deployed manifest";
				return false;
			}
			Text.assign(std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>());
			return true;
		};
		std::map<std::string, std::string> DeployedOptions;
		Require(Manager.ReadDeploymentBackendOptions(Deployment, ReadManifest, true, DeployedOptions, Diagnostic) &&
		        DeployedOptions == BackendOptions, "deployment alias inspection must match installed metadata");
		auto CompileOnly = J::parse(Deployment);
		CompileOnly.at("packages").front()["usage"] = J::array({"compile"});
		const auto NoRead = [](const std::string&, std::string&, std::string&) -> bool
		{
			throw std::runtime_error("runtime alias inspection read a compile-only manifest");
		};
		Require(Manager.ReadDeploymentBackendOptions(CompileOnly.dump(), NoRead, true, DeployedOptions, Diagnostic) &&
		        DeployedOptions.empty(), "compile-only packages do not declare runtime options");
		const auto ChangedManifest = [&](const std::string& Relative, std::string& Text, std::string& Error)
		{
			if (!ReadManifest(Relative, Text, Error)) return false;
			Text.push_back(' ');
			return true;
		};
		Require(!Manager.ReadDeploymentBackendOptions(Deployment, ChangedManifest, true, DeployedOptions, Diagnostic) &&
		        DeployedOptions.empty() && Diagnostic.Code == "deployment-identity",
		    "deployment alias inspection must verify the manifest digest");
		Check(true, {}, "{}", "fixture");
		Check(true, {}, "{\"test\":\"\"}", "none");
		const auto Stdlib = Work / "stdlib", ExtraStdlib = Work / "extra-stdlib";
		fs::create_directories(Stdlib);
		fs::create_directories(ExtraStdlib);
		Packages::FCoreEnvironmentOptions Search;
		Search.StdlibSearchPaths = {PathUtil::ToUtf8(Stdlib), PathUtil::ToUtf8(Stdlib),
		    PathUtil::ToUtf8(Stdlib / ".." / "stdlib"), PathUtil::ToUtf8(ExtraStdlib),
		    PathUtil::ToUtf8(ExtraStdlib / ".")};
		#if defined(_WIN32)
		Search.StdlibSearchPaths.push_back(PathUtil::ToUtf8(Work / "STDLIB"));
		#endif
		for (const bool Bundled : {false, true})
		{
			for (const bool Compile : {false, true})
			{
				auto Services = CreateApplicationServices();
				std::shared_ptr<const FModuleEnvironment> Environment;
				ConfigurePackageApplicationServices(Services, Bundled ? nullptr : Installed.Environment, Search);
				std::string Error;
				const auto Loaded = Bundled
				    ? Services.LoadEnvironment(PathUtil::ToUtf8(Work / "deployed"), Compile, "{}", Environment, Error)
				    : Services.LoadExternalEnvironment(Compile, "{}", Environment, Error);
				Require(Loaded, "prepare application with repeated standard library roots: " + Error);
				const auto& Description = Environment->GetDescription();
				Require(Description.StdlibSearchPaths.size() == 2 &&
				    PathUtil::Equal(Description.StdlibSearchPaths[0], PathUtil::ToUtf8(Stdlib)) &&
				    PathUtil::Equal(Description.StdlibSearchPaths[1], PathUtil::ToUtf8(ExtraStdlib)),
				    "standard library roots must retain their first-seen search order without aliases");
				std::size_t SourceRootCount = 0;
				for (const auto& Root : Description.SourceRoots)
				{
					SourceRootCount += Root.OwnerId == "package.stdlib";
				}
				Require(SourceRootCount == 2, "standard library aliases created duplicate source ownership");
			}
		}
		Search.StdlibSearchPaths = {PathUtil::ToUtf8(Project)};
		auto Conflicting = CreateApplicationServices();
		ConfigurePackageApplicationServices(Conflicting, Installed.Environment, Search);
		std::shared_ptr<const FModuleEnvironment> Environment;
		std::string Error;
		Require(!Conflicting.LoadExternalEnvironment(false, "{}", Environment, Error) &&
		    Error.find("invalid or duplicate source root") != std::string::npos,
		    "a standard library root must not override the project owner");
		std::cout << "Application providers retain host/application/project backend precedence and bundled defaults\n";
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
