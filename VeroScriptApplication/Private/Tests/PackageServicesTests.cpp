// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptApplicationPackageInstaller.h"
#include "VeroScriptLocale.h"
#include "VeroScriptPath.h"
#include "VeroScriptProcess.h"
#if defined(VEROSCRIPT_TEST_PACKAGE_BUILD)
#include "VeroScriptBuild.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptVm.h"
#include <sstream>
#endif
#include "json/json.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <stdexcept>
#include <thread>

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
	void TestLockedProvisioning(const fs::path& Work, const fs::path& PackedArchive, const fs::path& VendorSourceDir,
	    const fs::path& BinDir)
	{
		const auto ReleaseProject = Work / "locked-release";
		fs::create_directories(ReleaseProject / "vendor");
		fs::copy_file(PackedArchive, ReleaseProject / "vendor" / "provider.vspkg");
		Write(ReleaseProject / "veroscript-project.json", J{
		    {"format", "veroscript-project"}, {"formatVersion", "0.1.1"},
		    {"name", "locked-release-app"}, {"version", "0.1.1"},
		    {"services", {{"test", {{"backend", "fixture"}}}}}});
		// Install using relative vendor/provider.vspkg to produce a portable exact lock.
		Packages::FRequest InstallReq;
		InstallReq.Environment.Root = PathUtil::ToUtf8(ReleaseProject);
		InstallReq.Environment.WorkingDirectory = PathUtil::ToUtf8(ReleaseProject);
		InstallReq.Environment.CacheDirectory = PathUtil::ToUtf8(Work / "locked-cache");
		InstallReq.Arguments = {"vendor/provider.vspkg"};
		InstallReq.Options.Offline = true;
		Packages::FPackageManager Manager;
		Packages::FResult InstallRes;
		Packages::FDiagnostic PkgDiag;
		Require(Manager.Execute(InstallReq, InstallRes, PkgDiag) && InstallRes.Environment,
		    "install relative vendor archive for locked provisioning: " + PkgDiag.Message);

		// 1. ValidateLockedProvisioning negative checks: store override, credentials, host directory source.
		{
			std::ifstream ProjIn(ReleaseProject / "veroscript-project.json", std::ios::binary);
			const std::string ProjText{std::istreambuf_iterator<char>(ProjIn), std::istreambuf_iterator<char>()};
			std::ifstream LockIn(ReleaseProject / "veroscript.lock", std::ios::binary);
			const std::string LockText{std::istreambuf_iterator<char>(LockIn), std::istreambuf_iterator<char>()};

			Packages::FLockedProvisioningPlan Plan;
			auto BadProj = J::parse(ProjText);
			BadProj["packageManager"] = {{"directory", "custom-store"}};
			Require(!Packages::ValidateLockedProvisioning({BadProj.dump(), LockText, HostApplicationTargetJson(), false}, Plan, PkgDiag) &&
			        PkgDiag.Code == "locked-store-override",
			    "locked provisioning must reject packageManager.directory override");

			auto CredLock = J::parse(LockText);
			CredLock["sources"]["official"] = {{"id", "official"}, {"api", "https://user:pass@example.invalid/api"}};
			Require(!Packages::ValidateLockedProvisioning({ProjText, CredLock.dump(), HostApplicationTargetJson(), false}, Plan, PkgDiag) &&
			        PkgDiag.Code == "locked-credentials",
			    "locked provisioning must reject embedded URL credentials");

			// Host directory source lock must be rejected.
			const auto DirProject = Work / "locked-dir-source";
			Write(DirProject / "veroscript-project.json", J{
			    {"format", "veroscript-project"}, {"formatVersion", "0.1.1"},
			    {"name", "locked-dir-test"}, {"version", "0.1.1"}});
			Packages::FRequest DirReq;
			DirReq.Environment.Root = PathUtil::ToUtf8(DirProject);
			DirReq.Environment.WorkingDirectory = PathUtil::ToUtf8(DirProject);
			DirReq.Environment.CacheDirectory = PathUtil::ToUtf8(Work / "locked-cache");
			DirReq.Arguments = {PathUtil::ToUtf8(VendorSourceDir)};
			DirReq.Options.Offline = true;
			Packages::FResult DirRes;
			Require(Manager.Execute(DirReq, DirRes, PkgDiag), "install directory source: " + PkgDiag.Message);
			std::ifstream DpIn(DirProject / "veroscript-project.json", std::ios::binary);
			const std::string DpText{std::istreambuf_iterator<char>(DpIn), std::istreambuf_iterator<char>()};
			std::ifstream DlIn(DirProject / "veroscript.lock", std::ios::binary);
			const std::string DlText{std::istreambuf_iterator<char>(DlIn), std::istreambuf_iterator<char>()};
			Require(!Packages::ValidateLockedProvisioning({DpText, DlText, HostApplicationTargetJson(), false}, Plan, PkgDiag) &&
			        PkgDiag.Code == "locked-local-directory",
			    "locked provisioning must reject local source directories");
		}

		// 2. Build locked-provisioned .vsapp bundle and test mode switching & reserved path conflict.
		{
			std::ofstream Source(ReleaseProject / "main.vs", std::ios::binary);
			Source << "int main() { return native_fixture_number(); }";
			Require(bool(Source), "write locked app source");
		}
		const J BuildConfig = {
		    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
		    {"defaultTargets", {"locked-bundle"}},
		    {"targets", {
		        {"app", {{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "test.locked-app"},
		                 {"options", {{"version", "1.0.0"}}}, {"output", "app.vsapp"}}},
		        {"locked-bundle", {{"kind", "bundle"}, {"application", {{"target", "app"}, {"output", "main"}}},
		                           {"environment", {{"mode", "external"}, {"provision", "locked"}}},
		                           {"layout", "vsapp"}, {"output", "locked.vsapp"}}},
		        {"plain-rebundle", {{"kind", "bundle"}, {"application", {{"target", "locked-bundle"}, {"output", "main"}}},
		                            {"environment", {{"mode", "external"}}},
		                            {"layout", "vsapp"}, {"output", "plain.vsapp"}}}
		    }}};
		Write(ReleaseProject / "veroscript-build.json", BuildConfig);

		Build::FBuildRequest BuildReq;
		BuildReq.ProjectRoot = PathUtil::ToUtf8(ReleaseProject);
		Build::FServices BuildServices;
		BuildServices.Application = CreateApplicationServices();
		Packages::FCoreEnvironmentOptions CoreOpts;
		CoreOpts.EntryRoot = BuildReq.ProjectRoot;
		Require(InstallRes.Environment->BuildCoreEnvironment(CoreOpts, BuildServices.Compile.ModuleEnvironment, PkgDiag), PkgDiag.Message);
		BuildServices.Identity = InstallRes.Environment->GetFingerprint();
		BuildServices.ValidateLockedDependencies = [](const std::string& ProjectRoot, const std::string& TargetJson,
		                                               bool SourceEntry, Build::FLockedDependencyValidation& Out, Build::FDiagnostic& Error)
		{
			FArtifactData ProjData, LockData;
			std::string ReadErr;
			const auto Root = PathUtil::FromUtf8(ProjectRoot);
			if (!ReadArtifactFile({PathUtil::ToUtf8(Root / "veroscript-project.json"), "generic", {}}, {4ull << 20, {}}, ProjData, ReadErr) ||
			    !ReadArtifactFile({PathUtil::ToUtf8(Root / "veroscript.lock"), "generic", {}}, {256ull << 20, {}}, LockData, ReadErr))
			{
				Error = {"locked-project", ReadErr, {}, ProjectRoot, {}};
				return false;
			}
			Packages::FLockedProvisioningInput Input;
			Input.ProjectJson.assign(ProjData.Bytes.begin(), ProjData.Bytes.end());
			Input.LockJson.assign(LockData.Bytes.begin(), LockData.Bytes.end());
			Input.TargetJson = TargetJson;
			Input.RequireCompileUsage = SourceEntry;
			Packages::FLockedProvisioningPlan Plan;
			Packages::FDiagnostic E;
			if (!Packages::ValidateLockedProvisioning(Input, Plan, E))
			{
				Error = {E.Code, E.Message, {}, E.Field, E.Stage};
				return false;
			}
			Out = {};
			Out.Identity = Plan.LockSha256;
			for (const auto& V : Plan.VendorFiles)
			{
				Out.VendorFiles.push_back({V.RelativePath, V.Sha256, V.OptionalSignature});
			}
			return true;
		};

		std::shared_ptr<const Build::FBuildPlan> Plan;
		Build::FBuildResult BuildResult;
		Build::FDiagnostic BuildErr;
		BuildReq.Targets = {"locked-bundle", "plain-rebundle"};
		Require(Build::FBuilder::Plan(BuildReq, BuildServices, Plan, BuildErr), "plan locked bundle: " + BuildErr.Message);
		Require(Build::FBuilder::Execute(*Plan, BuildResult, BuildErr), "execute locked bundle: " + BuildErr.Message);

		std::string LockedAppPath, PlainAppPath;
		for (const auto& T : BuildResult.Targets)
		{
			if (T.Id == "locked-bundle") LockedAppPath = T.Artifacts.front().Path;
			if (T.Id == "plain-rebundle") PlainAppPath = T.Artifacts.front().Path;
		}
		Require(!LockedAppPath.empty() && !PlainAppPath.empty(), "expected locked and rebundled app outputs");

		// Verify plain-rebundle stripped dependencies/.
		FDiagnostic AppDiag;
		const auto PlainApp = FApplication::Open(PlainAppPath, CreateApplicationServices(), AppDiag);
		Require(bool(PlainApp) && !PlainApp->HasLockedProvisioning(), "rebundled plain external app must not have locked provisioning");
		for (const auto& E : PlainApp->GetEntries())
		{
			Require(E.Path.rfind("dependencies/", 0) != 0, "mode switch must strip old dependencies/ payload");
		}

		// Verify reserved path conflict is rejected.
		{
			std::ofstream Dummy(ReleaseProject / "dummy.txt", std::ios::binary);
			Dummy << "conflict";
		}
		auto ConflictConfig = BuildConfig;
		ConflictConfig["targets"]["locked-bundle"]["files"] = J::array({J{{"from", "dummy.txt"}, {"to", "Dependencies/conflict.txt"}}});
		Write(ReleaseProject / "veroscript-build.json", ConflictConfig);
		BuildReq.Targets = {"locked-bundle"};
		Require(Build::FBuilder::Plan(BuildReq, BuildServices, Plan, BuildErr), "conflict plan");
		Require(!Build::FBuilder::Execute(*Plan, BuildResult, BuildErr) && BuildErr.Code == "reserved-content",
		    "case-folded Dependencies/ file mapping must be rejected");

		// 3. Open locked app, inspect backend options read-only, verify AllowInstall=false, cold launch, warm launch, relocation.
		const auto LockedApp = FApplication::Open(LockedAppPath, CreateApplicationServices(), AppDiag);
		Require(bool(LockedApp) && LockedApp->HasLockedProvisioning(), "open locked application: " + AppDiag.Message);
		bool IsLocked = false;
		std::map<std::string, std::string> LockedAliases;
		std::string Err;
		Require(InspectLockedApplicationBackendOptions(*LockedApp, IsLocked, LockedAliases, Err) &&
		        IsLocked && LockedAliases == std::map<std::string, std::string>{{"select-fixture", "test"}, {"test-backend", "test"}},
		    "read-only locked alias inspection must return declared backend options: " + Err);

		const auto DataRoot = Work / "app-data-root";
		FLockedProvisioningPolicy Policy;
		Policy.DataRoot = PathUtil::ToUtf8(DataRoot);
		Policy.AllowInstall = false;
		Policy.PackageOptions.Offline = true;
		FLockedProvisioningResult ProvRes;
		Require(!ProvisionOrLoadLockedApplicationEnvironment(*LockedApp, Policy, ProvRes, Err) &&
		        Err.find("locked-install-disabled") != std::string::npos && !fs::exists(DataRoot),
		    "AllowInstall=false must fail without writing to data root");

		// L10N-02: Verify real Application presentation translates in non-en-US locales while preserving machine codes and CLI flags.
		{
			Locale::InitializeFromEnvironment();
			(void)Locale::TrySetLanguageFromTag("en-US");
			std::string EnErr;
			Require(!ProvisionOrLoadLockedApplicationEnvironment(*LockedApp, Policy, ProvRes, EnErr) &&
			        EnErr.find("locked-install-disabled: ") == 0,
			    "L10N-02 en-US locked-install-disabled must include machine code prefix");
			for (const char* Culture : {"fr-FR", "ja-JP", "ko-KR", "zh-CN", "zh-TW"})
			{
				Require(Locale::TrySetLanguageFromTag(Culture), std::string("L10N-02 select locale ") + Culture);
				std::string LocErr;
				Require(!ProvisionOrLoadLockedApplicationEnvironment(*LockedApp, Policy, ProvRes, LocErr) &&
				        LocErr.find("locked-install-disabled: ") == 0 &&
				        LocErr != EnErr &&
				        LocErr.find("veroscript install --path <dir> --locked") != std::string::npos,
				    std::string("L10N-02 locked-install-disabled must localize for ") + Culture + ": " + LocErr);
			}
			(void)Locale::TrySetLanguageFromTag("en-US");
		}

		// Cold launch (offline, from bundled vendor/ archive).
		Policy.AllowInstall = true;
		Require(ProvisionOrLoadLockedApplicationEnvironment(*LockedApp, Policy, ProvRes, Err) &&
		        ProvRes.InstalledNow && bool(ProvRes.Environment),
		    "cold offline locked provisioning must succeed: " + Err);
		const auto FirstEnvDir = ProvRes.EnvironmentDirectory;

		// Warm launch (strictly read-only).
		FLockedProvisioningResult WarmRes;
		Require(ProvisionOrLoadLockedApplicationEnvironment(*LockedApp, Policy, WarmRes, Err) &&
		        !WarmRes.InstalledNow && WarmRes.EnvironmentDirectory == FirstEnvDir && bool(WarmRes.Environment),
		    "warm locked load must reuse committed snapshot without reinstalling: " + Err);

		// Execute the locked application using the provisioned environment.
		{
			auto RunServices = CreateApplicationServices();
			ConfigurePackageApplicationServices(RunServices, WarmRes.Environment);
			const auto RunApp = FApplication::Open(LockedAppPath, RunServices, AppDiag);
			Require(bool(RunApp), "re-open locked app with provisioned env: " + AppDiag.Message);
			FPreparedApplication Prepared;
			Require(RunApp->Prepare(Prepared, AppDiag), "prepare locked app: " + AppDiag.Message);
			std::ostringstream Output;
			VeroScriptVm Vm(Output);
			BytecodeVm::Configure(Vm);
			std::string Failure;
			Require(Vm.SetModuleEnvironment(Prepared.Environment, Failure) &&
			        Vm.Execute(*Prepared.Package->Module, ERunMode::Script) && Vm.GetProcessExitCode() == 37,
			    "locked provisioned app execution failed: " + Failure);
		}

		// Relocation: copy .vsapp to a new Unicode path and confirm same environment directory & warm load.
		const auto RelocatedPath = Work / PathUtil::FromUtf8("搬移目录 with spaces") / "relocated.vsapp";
		fs::create_directories(RelocatedPath.parent_path());
		fs::copy_file(PathUtil::FromUtf8(LockedAppPath), RelocatedPath);
		const auto RelocatedApp = FApplication::Open(PathUtil::ToUtf8(RelocatedPath), CreateApplicationServices(), AppDiag);
		Require(bool(RelocatedApp), "open relocated locked app: " + AppDiag.Message);
		FLockedProvisioningResult RelocRes;
		Require(ProvisionOrLoadLockedApplicationEnvironment(*RelocatedApp, Policy, RelocRes, Err) &&
		        !RelocRes.InstalledNow && RelocRes.EnvironmentDirectory == FirstEnvDir,
		    "relocated locked app must reuse the exact same private environment directory");

		// 4. Concurrent cold launch across two threads on a fresh data root.
		{
			const auto ConcurrentRoot = Work / "concurrent-data-root";
			FLockedProvisioningPolicy ConcPolicy = Policy;
			ConcPolicy.DataRoot = PathUtil::ToUtf8(ConcurrentRoot);
			std::atomic<int> InstalledCount{0};
			std::atomic<int> SuccessCount{0};
			std::string Err1, Err2;
			auto Worker = [&](std::string& OutErr)
			{
				FLockedProvisioningResult Res;
				if (ProvisionOrLoadLockedApplicationEnvironment(*LockedApp, ConcPolicy, Res, OutErr) && Res.Environment)
				{
					++SuccessCount;
					if (Res.InstalledNow) ++InstalledCount;
				}
			};
			std::thread T1(Worker, std::ref(Err1));
			std::thread T2(Worker, std::ref(Err2));
			T1.join();
			T2.join();
			Require(SuccessCount == 2 && InstalledCount == 1,
			    "concurrent cold launch must succeed for both and install exactly once (" + Err1 + " / " + Err2 + ")");
		}

		// 5. Interrupt recovery: simulate an uncommitted transaction.json in private env dir and recover cleanly.
		{
			WarmRes = {};
			ProvRes = {};
			RelocRes = {};
			Packages::FEnvironmentInput RecInput;
			RecInput.Root = FirstEnvDir;
			RecInput.WorkingDirectory = FirstEnvDir;
			Packages::FEnvironmentLayout RecLayout;
			Require(Packages::ResolveEnvironment(RecInput, RecLayout, PkgDiag), "resolve env layout: " + PkgDiag.Message);
			const auto JournalPath = PathUtil::FromUtf8(RecLayout.Management) / "transaction.json";
			Write(JournalPath, J{
			    {"format", "veroscript-package-transaction"}, {"formatVersion", "0.2.1"},
			    {"management", RecLayout.Management}, {"phase", "applying"}, {"writes", J::array()}});
			FLockedProvisioningResult RecRes;
			const bool Recovered = ProvisionOrLoadLockedApplicationEnvironment(*LockedApp, Policy, RecRes, Err);
			Require(Recovered && RecRes.InstalledNow && bool(RecRes.Environment),
			    "interrupted transaction recovery must succeed: " + Err);
		}

		// 6. ExportDependencies manual recovery + explicit --path verification (matching & mismatched).
		{
			const auto ExportDir = Work / "exported-deps";
			Require(LockedApp->ExportDependencies(PathUtil::ToUtf8(ExportDir), AppDiag),
			    "ExportDependencies must succeed: " + AppDiag.Message);
			Require(fs::is_regular_file(ExportDir / "veroscript-project.json") &&
			        fs::is_regular_file(ExportDir / "veroscript.lock") &&
			        fs::is_regular_file(ExportDir / "vendor" / "provider.vspkg"),
			    "ExportDependencies must preserve relative layout");
			Packages::FRequest ManualReq;
			ManualReq.Environment.Root = PathUtil::ToUtf8(ExportDir);
			ManualReq.Environment.WorkingDirectory = PathUtil::ToUtf8(ExportDir);
			ManualReq.Environment.CacheDirectory = PathUtil::ToUtf8(Work / "manual-cache");
			ManualReq.Options.Locked = true;
			ManualReq.Options.Offline = true;
			Packages::FResult ManualRes;
			Require(Manager.Execute(ManualReq, ManualRes, PkgDiag) && ManualRes.Environment,
			    "manual locked offline install of exported dependencies must succeed: " + PkgDiag.Message);
			Require(VerifyExternalEnvironmentForLockedApplication(*LockedApp, *ManualRes.Environment, Err),
			    "explicit matching environment must pass VerifyExternalEnvironmentForLockedApplication: " + Err);

			// 7. APP-01: Runtime handoff identity binding + main CLI full lock-contract enforcement.
			#if defined(_WIN32)
			const auto RuntimeExe = BinDir / "veroscript-runtime.exe";
			const auto CliExe = BinDir / "veroscript.exe";
			#else
			const auto RuntimeExe = BinDir / "veroscript-runtime";
			const auto CliExe = BinDir / "veroscript";
			#endif
			const auto RunTool = [&](const fs::path& Exe, std::vector<std::string> ToolArgs, std::string& OutText) -> int
			{
				FProcessRequest Proc;
				Proc.Executable = PathUtil::ToUtf8(Exe);
				Proc.WorkingDirectory = PathUtil::ToUtf8(Work);
				Proc.Arguments = std::move(ToolArgs);
				Proc.InheritEnvironment = true;
				Proc.TimeoutMilliseconds = 30000;
				Proc.Output = [&](std::string_view Chunk, bool)
				{
					OutText.append(Chunk.data(), Chunk.size());
				};
				int ExitCode = -1;
				FDiagnostic ProcDiag;
				Require(RunProcess(Proc, ExitCode, ProcDiag),
				    "failed to run " + Proc.Executable + ": " + ProcDiag.Message);
				return ExitCode;
			};

			// Build an explicit environment that contains the same referenced dependency
			// (PackedArchive) plus an extra package, so referenced deps match while full lock differs.
			const auto ExtraVendor = Work / "extra-vendor";
			fs::copy(VendorSourceDir, ExtraVendor, fs::copy_options::recursive);
			{
				std::ifstream In(ExtraVendor / "veroscript-package.json", std::ios::binary);
				J ExtraManifest = J::parse(In);
				ExtraManifest["name"] = "extra-unused-pkg";
				ExtraManifest["entries"].erase("backends");
				ExtraManifest["entries"].erase("backendOptions");
				ExtraManifest["entries"]["native"][0]["id"] = "extra-native-fixture";
				ExtraManifest["entries"]["native"][0]["roles"] = J::array({"bindings"});
				Write(ExtraVendor / "veroscript-package.json", ExtraManifest);
			}
			Packages::FRequest ExtraPack;
			ExtraPack.Operation = Packages::EOperation::Pack;
			ExtraPack.Environment.Root = PathUtil::ToUtf8(ExtraVendor);
			ExtraPack.OutputPath = PathUtil::ToUtf8(Work / "extra.vspkg");
			Packages::FResult ExtraPacked;
			Require(Manager.Execute(ExtraPack, ExtraPacked, PkgDiag), "pack extra-unused-pkg: " + PkgDiag.Message);

			const auto MismatchedEnvDir = Work / "mismatched-lock-env";
			Write(MismatchedEnvDir / "veroscript-project.json", J{
			    {"format", "veroscript-project"},
			    {"formatVersion", "0.1.1"},
			    {"name", "mismatched-lock-env"},
			    {"version", "0.1.1"},
			    {"services", {{"test", {{"backend", "fixture"}}}}}});
			Packages::FRequest MismatchReq;
			MismatchReq.Environment.Root = PathUtil::ToUtf8(MismatchedEnvDir);
			MismatchReq.Environment.CacheDirectory = PathUtil::ToUtf8(Work / "mismatch-cache");
			MismatchReq.Options.Offline = true;
			MismatchReq.Arguments = {PathUtil::ToUtf8(PackedArchive), PathUtil::ToUtf8(Work / "extra.vspkg")};
			Packages::FResult MismatchRes;
			Require(Manager.Execute(MismatchReq, MismatchRes, PkgDiag) && MismatchRes.Environment,
			    "install mismatched-lock-env: " + PkgDiag.Message);

			if (fs::is_regular_file(RuntimeExe))
			{
				// 7a. Cold --check on Runtime must fail read-only without creating data root.
				const auto ColdCheckData = Work / "cold-check-data";
				std::string ColdOut;
				const int ColdCode = RunTool(RuntimeExe,
				    {"--check", "--offline", "--application-data-root", PathUtil::ToUtf8(ColdCheckData), LockedAppPath},
				    ColdOut);
				Require(ColdCode != 0 && ColdOut.find("locked-check-unprovisioned") != std::string::npos
				    && !fs::exists(ColdCheckData),
				    "APP-01: Runtime cold --check must fail read-only: " + ColdOut);

				// 7b. Delegated handoff with mismatched expected identity must fail.
				std::string BadHandoffOut;
				const int BadHandoffCode = RunTool(RuntimeExe,
				    {"--application-file", LockedAppPath, "--application-delegated",
				     "--application-expected-identity", "0000000000000000000000000000000000000000000000000000000000000000",
				     "--path", PathUtil::ToUtf8(ExportDir), "--check"},
				    BadHandoffOut);
				Require(BadHandoffCode != 0
				    && BadHandoffOut.find("application-identity-changed") != std::string::npos,
				    "APP-01: Runtime delegated handoff must reject identity mismatch: " + BadHandoffOut);

				// 7c. Delegated handoff with matching expected identity and matching --path must succeed (exit 37).
				std::string GoodHandoffOut;
				const int GoodHandoffCode = RunTool(RuntimeExe,
				    {"--application-file", LockedAppPath, "--application-delegated",
				     "--application-expected-identity", LockedApp->GetIdentity(),
				     "--path", PathUtil::ToUtf8(ExportDir)},
				    GoodHandoffOut);
				Require(GoodHandoffCode == 37,
				    "APP-01: Runtime delegated handoff with matching identity must return 37 (got "
				    + std::to_string(GoodHandoffCode) + "): " + GoodHandoffOut);

				// 7d. Runtime run and --check with mismatched full lock must fail.
				std::string RuntimeMismatchOut;
				const int RuntimeMismatchCode = RunTool(RuntimeExe,
				    {"--path", PathUtil::ToUtf8(MismatchedEnvDir), LockedAppPath},
				    RuntimeMismatchOut);
				Require(RuntimeMismatchCode != 0 && RuntimeMismatchCode != 37,
				    "APP-01: Runtime run must reject mismatched full lock: " + RuntimeMismatchOut);
				std::string RuntimeMismatchCheckOut;
				const int RuntimeMismatchCheckCode = RunTool(RuntimeExe,
				    {"--path", PathUtil::ToUtf8(MismatchedEnvDir), "--check", LockedAppPath},
				    RuntimeMismatchCheckOut);
				Require(RuntimeMismatchCheckCode != 0,
				    "APP-01: Runtime --check must reject mismatched full lock: " + RuntimeMismatchCheckOut);
			}

			if (fs::is_regular_file(CliExe))
			{
				// 7e. Main CLI --check without --path must reject locked app and direct to veroscript-runtime.
				std::string CliNoPathOut;
				const int CliNoPathCode = RunTool(CliExe, {"--check", LockedAppPath}, CliNoPathOut);
				Require(CliNoPathCode != 0 && CliNoPathOut.find("veroscript-runtime") != std::string::npos,
				    "APP-01: main CLI without --path must guide to veroscript-runtime: " + CliNoPathOut);

				// 7f. Main CLI run with matching explicit --path must succeed (exit 37).
				std::string CliMatchOut;
				const int CliMatchCode = RunTool(CliExe,
				    {"--path", PathUtil::ToUtf8(ExportDir), LockedAppPath}, CliMatchOut);
				Require(CliMatchCode == 37,
				    "APP-01: main CLI run with matching explicit --path must return 37 (got "
				    + std::to_string(CliMatchCode) + "): " + CliMatchOut);

				// 7g. Main CLI run and --check with mismatched full lock (same referenced dep) must fail!
				std::string CliMismatchOut;
				const int CliMismatchCode = RunTool(CliExe,
				    {"--path", PathUtil::ToUtf8(MismatchedEnvDir), LockedAppPath}, CliMismatchOut);
				Require(CliMismatchCode != 0 && CliMismatchCode != 37,
				    "APP-01: main CLI run must enforce full lock contract: " + CliMismatchOut);
				std::string CliMismatchCheckOut;
				const int CliMismatchCheckCode = RunTool(CliExe,
				    {"--path", PathUtil::ToUtf8(MismatchedEnvDir), "--check", LockedAppPath}, CliMismatchCheckOut);
				Require(CliMismatchCheckCode != 0,
				    "APP-01: main CLI --check must enforce full lock contract: " + CliMismatchCheckOut);
			}
		}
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
		TestLockedProvisioning(Work, Work / "provider.vspkg", Vendor,
		    fs::absolute(PathUtil::FromUtf8(Args[0])).parent_path());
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
