// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptApplication.h"
#include "VeroScriptBuild.h"
#include "VeroScriptCompile.h"
#include "VeroScriptPackageManager.h"
#include "VeroScriptPath.h"
#include "VeroScriptVm.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace
{
	using namespace VeroScript;
	namespace fs = std::filesystem;

	bool BuildIn(const fs::path& Root)
	{
		if (!fs::create_directories(Root)) return false;
		{
			std::ofstream Source(Root / "main.vs", std::ios::binary);
			std::ofstream Config(Root / "veroscript-build.json", std::ios::binary);
			Source << "int main(){return 41;}";
			Config << R"({"format":"veroscript-build","formatVersion":"0.1.1","platform":"portable",
				"defaultTargets":["app"],"targets":{"app":{"kind":"application","entry":"main.vs",
				"packageName":"sdk.consumer","options":{"version":"0.1.1"},"output":"consumer.vsapp"}}})";
			if (!Source || !Config) return false;
		}
		Build::FBuildRequest Request;
		Request.ProjectRoot = PathUtil::ToUtf8(Root);
		Request.AdditionalSourceExtensions = {".vsx"};
		Build::FServices Services;
		Services.Application = Application::CreateApplicationServices();
		Services.WriteModulePackage = [](const auto& Context, Build::FDiagnostic& Error)
		{
			auto Options = Context.Options;
			Options.HostMetadata["sdk.consumer"] = {41};
			std::vector<std::uint8_t> Image;
			if (!BuildPackage(Context.Module, Options, Image, Error.Message)) return false;
			std::ofstream Staged(PathUtil::FromUtf8(Context.OutputPath), std::ios::binary);
			return bool(Staged.write(reinterpret_cast<const char*>(Image.data()), static_cast<std::streamsize>(Image.size())));
		};
		Build::FDiagnostic Error;
		std::shared_ptr<const Build::FBuildPlan> Plan;
		Build::FApplicationInspectionResult Inspection;
		Build::FBuildResult Result;
		if (!Build::FBuilder::Plan(Request, Services, Plan, Error) ||
		    !Build::FBuilder::InspectApplication(*Plan, Inspection, Error) ||
		    !Inspection.Declarations.InputSnapshot ||
		    !Build::FBuilder::CanReuseApplicationInspection(*Plan, Inspection.PlanIdentity, *Inspection.Declarations.InputSnapshot) ||
		    !Build::FBuilder::Execute(*Plan, Result, Error))
		{
			std::cerr << Error.Message << '\n';
			return false;
		}
		Application::FDiagnostic AppError;
		const auto App = Application::FApplication::Open(Result.Targets.front().Artifacts.front().Path, Services.Application, AppError);
		FPackageData Package;
		return App && App->ReadEntryPackage(Package, AppError) && Package.HostMetadata.count("sdk.consumer");
	}
}

int main(int Count, char** Args)
{
	using namespace VeroScript;
	Application::FDiagnostic Error;
	auto Compiled = VeroScriptCompile::CompileSource("int main() { return 41; }");
	if (!Compiled.bSuccess) return 1;
	FPackageBuildOptions Options;
	Options.PackageName = "sdk.application";
	std::vector<Application::FContentFile> Files;
	std::vector<std::uint8_t> Archive;
	if (!Application::BuildApplication(*Compiled.Module, Options, "0.1.1", {}, Files, Error) ||
	    !Application::WriteArchive(Files, Archive, Error))
	{
		return 2;
	}
	auto App = Application::FApplication::Open(std::move(Archive), Application::CreateApplicationServices(), Error);
	Application::FPreparedApplication Prepared;
	if (!App || !App->Prepare(Prepared, Error))
	{
		std::cerr << Error.Message;
		return 3;
	}
	std::ostringstream Output;
	VeroScriptVm Vm(Output);
	VeroScript::BytecodeVm::Configure(Vm);
	std::string Failure;
	if (!Vm.SetModuleEnvironment(Prepared.Environment, Failure) || !Vm.Execute(*Prepared.Package->Module, ERunMode::Script) || Vm.GetProcessExitCode() != 41) return 4;
	// Link the independent services without an installer, solver or HTTP client.
	Packages::FDiagnostic PackageError;
	std::shared_ptr<const Packages::FInstalledEnvironment> Environment;
	if (Packages::FPackageManager().LoadDeployment("", Environment, PackageError) || PackageError.Code.empty()) return 5;
	Build::FDiagnostic BuildError;
	std::shared_ptr<const Build::FBuildPlan> Plan;
	if (Build::FBuilder::Plan({}, {}, Plan, BuildError) || BuildError.Code.empty()) return 6;
	if (Count == 2 && !BuildIn(fs::absolute(PathUtil::FromUtf8(Args[1])))) return 7;
	std::cout << "Installed application/build/package-runtime SDK consumer passed.\n";
	return 0;
}
