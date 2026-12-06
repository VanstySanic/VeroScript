// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptPath.h"
#include "VeroScriptTestEngine.h"
#include "VeroScriptTestVm.h"
#include "VeroScriptLambdaStaticFixture.h"
#include "VeroScriptApplication.h"
#include "VeroScriptNativeExtension.h"
#include "VeroScriptModuleMeta.h"
#include "VeroScriptCompile.h"
#include "VeroScriptHost.h"
#include "VeroScriptSession.h"
#include "VeroScriptEngine.h"
#include "VeroScriptProcess.h"
#include "VeroScriptExecutable.h"
#include "VeroScriptVmModule.h"
#include "VeroScriptVariant.h"
#include "json/json.hpp"

#include <filesystem>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Application;
	using J = nlohmann::json;
	namespace fs = std::filesystem;
	std::size_t Assertions = 0;
	void Expect(bool Value, const std::string& Message)
	{
		++Assertions;
		if (!Value)
		{
			throw std::runtime_error(Message);
		}
	}
	void ExpectOk(bool Value, const FDiagnostic& E, const char* Context)
	{
		Expect(Value, std::string(Context) + ": " + E.Code + " " + E.Message + " " + E.Path);
	}
	std::vector<std::uint8_t> Bytes(std::string_view S)
	{
		return {S.begin(), S.end()};
	}
	void RunPrepared(FPreparedApplication& Prepared, int Expected)
	{
		std::ostringstream Output, Errors;
		FStreamEngineHost Host(Output, Errors);
		VeroScriptSession Session(Host);
		VeroScript::Test::Configure(Session);
		FEngineConfig Config;
		VeroScript::Test::Configure(Config);
		Config.ExecutionBackend = EExecutionBackend::Vm;
		Config.ModuleEnvironment = Prepared.Environment;
		Session.ApplyConfig(Config);
		const auto Load = Prepared.Package ? Session.LoadPackage(*Prepared.Package, Prepared.LogicalPath) : Session.LoadSource(Prepared.Source, Prepared.LogicalPath);
		Expect(Load.bSuccess, "prepared application load: " + Load.Error.Message + Errors.str());
		const auto Run = Session.Run();
		Expect(Run.bSuccess && Run.ExitCode == Expected, "prepared application result: " + Run.Error.Message + Errors.str());
	}
	// Keep this fixture independent of the application archive's native catalog.
	void CheckPreparedInspection(const EExecutionBackend Backend, std::string_view JitPath)
	{
		std::ostringstream Output, Errors;
		FStreamEngineHost Host(Output, Errors);
		FValueRoot GenerationRoot;
		VeroScriptSession Session(Host);
		VeroScript::Test::Configure(Session);
		Session.SetExecutionBackend(Backend);
		Session.SetHotReloadEnabled(true);
		std::string Error;
		const bool bJitReady = JitPath.empty() || Session.SetJitBackendPath(JitPath, Error);
		Expect(bJitReady, "configure JIT for prepared inspection: " + Error);
		const auto Retain = [](const FNativeCallContext& Call, FValue&, std::string& Failure)
		{
			return Call.ScriptInvoker && Call.ScriptInvoker->RetainForGeneration(Call.Args[0],
			    *static_cast<FValueRoot*>(Call.UserData), Failure);
		};
		Expect(Session.RegisterNative("hold_generation", FNativeTypeDesc::Scalar(ENativeType::Void),
		        {{FNativeTypeDesc::Function("fn()->int"), 0}}, Retain, &GenerationRoot), "bind generation root fixture");
		const auto Old = Session.LoadSource(
		    "export int value=18; int main(){int saved=value;hold_generation([saved]()->int{return saved;});"
		    "return value;} int read(){return value;}", "candidate.vs");
		Expect(Old.bSuccess && Session.Run().ExitCode == 18 && GenerationRoot.IsValid(),
		    "retain original native generation root: " + Old.Error.Message + Errors.str());
		const auto Original = Session.GetDebugProgram();

		const auto Candidate = [](const std::string& Defaults)
		{
			const auto Code = VeroScriptCompile::CompileSource(
			    "export int value=100; int marker=33; int ctor=0;"
			    "export class Token{public:int Value=7;}; export Token token=Token();"
			    "class Base{public:int BaseValue=5;default{BaseValue+=4;}};"
			    "class Probe:Base{public:int Own=6;Probe(){ctor++;} default{" + Defaults + "}};"
			    "int read(){return value+marker+ctor;} int main(){return read();}",
			    "candidate.vs", VeroScript::Test::MakeCompileOptions());
			Expect(Code.bSuccess && Code.Module, "compile candidate: " + Code.Error.Message);
			FPackageBuildOptions Options;
			Options.PackageName = "prepared-validation";
			FDiagnostic Failure;
			std::vector<FContentFile> Files;
			std::vector<std::uint8_t> Archive;
			ExpectOk(BuildApplication(*Code.Module, Options, "0.1.2", {}, Files, Failure) &&
			        WriteArchive(Files, Archive, Failure), Failure, "build candidate");
			auto App = FApplication::Open(std::move(Archive), CreateApplicationServices(), Failure);
			ExpectOk(App != nullptr, Failure, "open candidate");
			return App;
		};
		const auto App = Candidate("Own+=7;");
		const auto CheckCandidate = [&](const FPreparedReloadView& View, std::string& Failure)
		{
			Expect(View.GetGeneration() != Original.Generation && &View.GetModule() != Original.Module &&
			        Session.GetLoadedModule() == Original.Module &&
			        !GenerationRoot.IsValid() && !Session.CallFunction("read").bSuccess &&
			        !Session.CommitReload().bSuccess, "prepared view keeps public generation and reentry isolated");
			const auto ReadInt = [&](std::string_view Name, int Expected)
			{
				return View.VisitGlobal(Name, [&](const FValue& Value, std::string& Reason)
				{
					const auto* Integer = std::get_if<std::int32_t>(&Value);
					if (Integer && *Integer == Expected) return true;
					Reason = "unexpected candidate value for " + std::string(Name);
					return false;
				}, Failure);
			};
			return ReadInt("value", 18) && ReadInt("marker", 33) &&
			    View.VisitClassDefaults("Probe", [&](const FScriptObject& Object, std::string& Reason)
			{
				if (!ModuleMeta::TypeNameMatches(Object.GetTypeName(), "Probe") || Object.Fields.size() != 2)
				{
					Reason = "candidate prototype has unexpected type or layout";
					return false;
				}
				const auto* Base = std::get_if<std::int32_t>(&Object.Fields[0]);
				const auto* Own = std::get_if<std::int32_t>(&Object.Fields[1]);
				if (Base && *Base == 9 && Own && *Own == 13) return true;
				Reason = "candidate default values differ from the base and derived defaults";
				return false;
			}, Failure) && ReadInt("ctor", 0);
		};
		const auto Prepare = [&](const auto& Application)
		{
			const auto Result = Session.PrepareReloadApplication(Application);
			Expect(Result.bSuccess, "prepare candidate inspection: " + Result.Error.Message + Errors.str());
		};
		const auto IsOriginal = [&]()
		{
			if (Session.GetLoadedModule() != Original.Module ||
			    !Session.MatchesProgramGeneration(Original.Owner, Original.Generation))
			{
				return false;
			}
			const auto* Root = GenerationRoot.Read();
			const auto* Function = Root ? std::get_if<FFunctionHandle>(Root) : nullptr;
			if (!Function || !*Function) return false;
			const auto Callable = Session.RetainCallable(*Function);
			FValue Captured, Global;
			const auto Invoked = Session.InvokeCallable(Callable, {}, &Captured);
			const bool bReleased = Session.ReleaseCallable(Callable);
			const auto Read = Session.CallFunction("read", {}, &Global);
			const auto* CapturedValue = std::get_if<std::int32_t>(&Captured);
			const auto* GlobalValue = std::get_if<std::int32_t>(&Global);
			return Invoked.bSuccess && bReleased && Read.bSuccess && CapturedValue && *CapturedValue == 18 &&
			    GlobalValue && *GlobalValue == 18;
		};
		Prepare(App);
		const auto Rejected = Session.ValidatePreparedReload([&](const auto& View, std::string& Failure)
		{
			const bool bInspected = CheckCandidate(View, Failure);
			Expect(bInspected, "inspect candidate defaults and migrated values: " + Failure);
			Failure = "host validation rejected the candidate";
			return false;
		});
		Expect(!Rejected.bSuccess && Rejected.Error.MessageId == "diag.hot_reload_candidate_validation_failed" &&
		        Rejected.Error.MessageArgs == std::vector<std::string>{"host validation rejected the candidate"} && IsOriginal(),
		    "candidate rejection restores the original session and generation root: " + Rejected.Error.Message + Errors.str());

		Prepare(Candidate("throw 1;"));
		const auto ScriptFailure = Session.ValidatePreparedReload([](const auto& View, std::string& Failure)
		{
			return View.VisitClassDefaults("Probe", [](const auto&, auto&)
			{
				return true;
			}, Failure);
		});
		Expect(!ScriptFailure.bSuccess && IsOriginal(), "failing candidate defaults restore old state: " + ScriptFailure.Error.Message);
		Prepare(Candidate("exit(0);"));
		bool bVisited = false;
		const auto ScriptExit = Session.ValidatePreparedReload([&](const auto& View, std::string& Failure)
		{
			return View.VisitClassDefaults("Probe", [&](const auto&, auto&)
			{
				bVisited = true;
				return true;
			}, Failure);
		});
		Expect(!ScriptExit.bSuccess && !ScriptExit.bExitRequested && !bVisited && IsOriginal(),
		    "candidate defaults cannot validate a partial prototype after requesting exit");
		Prepare(App);
		const auto Exception = Session.ValidatePreparedReload([](const auto&, std::string&) -> bool
		{
			throw std::runtime_error("validator exception");
		});
		Expect(!Exception.bSuccess && Exception.Error.MessageArgs == std::vector<std::string>{"validator exception"} && IsOriginal(),
		    "validator exception restores the original generation");

		Prepare(Candidate("token=Token();"));
		const auto Borrowed = Session.ValidatePreparedReload([&](const auto& View, std::string& Failure)
		{
			return View.VisitGlobal("token", [&](const auto& Value, std::string& Reason)
			{
				const auto* Token = std::get_if<FObjectHandle>(&Value);
				Expect(Token && *Token, "candidate global holds a script object");
				const std::weak_ptr<FScriptObject> BorrowedObject = *Token;
				Expect(View.VisitGlobal("marker", [](const auto& Marker, auto&)
				{
					const auto* Integer = std::get_if<std::int32_t>(&Marker);
					return Integer && *Integer == 33;
				}, Reason), "nested global inspection remains available");
				bool bNestedVisited = false;
				const bool bNested = View.VisitClassDefaults("Probe", [&](const auto&, auto&)
				{
					bNestedVisited = true;
					return true;
				}, Reason);
				Expect(!bNested && !bNestedVisited && !Reason.empty() && !BorrowedObject.expired(),
				    "nested default evaluation must preserve the borrowed candidate global");
				return true;
			}, Failure);
		});
		Expect(Borrowed.bSuccess && Session.RollbackReload().bSuccess && IsOriginal(),
		    "rejecting nested evaluation keeps candidate validation and rollback available: " + Borrowed.Error.Message);

		Prepare(App);
		const auto Accepted = Session.ValidatePreparedReload(CheckCandidate);
		Expect(Accepted.bSuccess && Session.GetReloadStatus().State == EReloadState::Prepared &&
		        !GenerationRoot.IsValid(), "valid candidate stays prepared: " + Accepted.Error.Message);
		Expect(Session.CommitReload().bSuccess && !GenerationRoot.IsValid() && Session.Run().ExitCode == 51,
		    "commit publishes the validated candidate and retires the old root: " + Errors.str());
	}

	void ExecutableEnvelope(const std::string& Self, const fs::path& Work)
	{
		FDiagnostic E;
		auto Compiled = VeroScriptCompile::CompileSource("int main() { return 31; }");
		Expect(Compiled.bSuccess, "compile executable entry");
		FPackageBuildOptions Options;
		Options.PackageName = "envelope.tests";
		std::vector<FContentFile> Files;
		ExpectOk(BuildApplication(*Compiled.Module, Options, "0.1.1", {}, Files, E), E, "assemble executable entry");
		const auto Output = PathUtil::ToUtf8(Work / "envelope.exe");
		#if defined(__APPLE__)
		// The built-in envelope provider promises PE/ELF; Mach-O uses a host provider.
		Expect(!WriteExecutableApplication(PathUtil::ToUtf8(fs::absolute(PathUtil::FromUtf8(Self))), Files, Output, E) &&
		        E.Code == "executable-platform" && !fs::exists(PathUtil::FromUtf8(Output)),
		    "unsupported Mach-O bootstrap is rejected without publishing output");
		#else
		ExpectOk(WriteExecutableApplication(PathUtil::ToUtf8(fs::absolute(PathUtil::FromUtf8(Self))), Files, Output, E), E, "write executable envelope");
		std::vector<std::uint8_t> Payload;
		ExpectOk(ReadExecutableApplication(Output, Payload, E), E, "read executable envelope");
		auto App = FApplication::Open(std::move(Payload), CreateApplicationServices(), E);
		FPreparedApplication Prepared;
		ExpectOk(App && App->Prepare(Prepared, E), E, "prepare executable entry");
		RunPrepared(Prepared, 31);
		Expect(!WriteExecutableApplication(Output, Files, PathUtil::ToUtf8(Work / "nested.exe"), E) && E.Code == "executable-bootstrap", "reject nested native envelopes");
		std::ofstream(PathUtil::FromUtf8(Output), std::ios::binary | std::ios::app).put('\0');
		Expect(!ReadExecutableApplication(Output, Payload, E), "reject unexpected unsigned executable padding");
		#endif
	}
	#if defined(__APPLE__)
	void DarwinPhysicalPaths(const fs::path& Work)
	{
		const auto Alias = fs::path("/tmp") / ("VeroScriptApplication-" + PathUtil::ToUtf8(Work.filename()));
		struct FCleanup
		{
			fs::path Path;
			~FCleanup()
			{
				std::error_code Error;
				fs::remove_all(Path, Error);
			}
		} Cleanup{Alias};
		FDiagnostic Error;
		std::vector<FContentFile> Content;
		const auto Tree = Alias / "content";
		Expect(WriteContentTree({{"value.txt", Bytes("system alias"), false}}, PathUtil::ToUtf8(Tree), Error) &&
		        ReadContentTree(PathUtil::ToUtf8(Tree), Content, Error) && Content.size() == 1 &&
		        Content.front().Bytes == Bytes("system alias"),
		    "root-owned Darwin temporary alias supports application content: " + Error.Message);
		fs::create_directory_symlink(Tree, Alias / "user-link");
		Expect(!ReadContentTree(PathUtil::ToUtf8(Alias / "user-link"), Content, Error) && Error.Code == "physical-link",
		    "user-created root links below the system alias remain forbidden");
		Expect(!WriteArchive({{"value.txt", {}, false}}, PathUtil::ToUtf8(Alias / "user-link/escape.zip"), Error) &&
		        Error.Code == "physical-link", "user-linked ancestors remain forbidden");
		fs::create_directory_symlink(Work, Tree / "redirect");
		Expect(!ReadContentTree(PathUtil::ToUtf8(Tree), Content, Error), "links inside content trees remain forbidden");
	}
	#endif
	void MemoryLibrary()
	{
		auto Compiled = VeroScriptCompile::CompileSource(
		    std::string(VeroScript::Test::LambdaStaticDefinitions) +
		        "namespace LibraryFunctions { export T identity<T>(T value){return value;} }"
		        "export int value() { checkLambdaStaticSupport(); return 27; }"
		        "export int readonly_value(){fn()->const int& get=[value=7]()->const int&{return value;};"
		        "const int& result=get();return result;}",
		    "<memory-library>");
		Expect(Compiled.bSuccess, "compile memory library: " + Compiled.Error.Message);
		FPackageBuildOptions Library;
		Library.Kind = EPackageKind::Library;
		Library.PackageName = "memory.library";
		auto Data = std::make_shared<std::vector<std::uint8_t>>();
		std::string Error;
		Expect(BuildPackage(*Compiled.Module, Library, *Data, Error), "build memory library: " + Error);
		FModuleEnvironmentDesc D;
		D.EntryOwnerId = "entry";
		D.Scopes.push_back({"entry", {}, false});
		FResolvedModule M;
		M.Name = "memory.vslib";
		M.Id = "memory.library";
		M.Path = "veroscript-module:/memory/library.vslib";
		M.OwnerId = "entry";
		M.ContentIdentity = ContentSha256(*Data);
		M.Binary = Data;
		D.Modules.push_back(M);
		auto Environment = FModuleEnvironment::Create(std::move(D), Error);
		Expect(bool(Environment), "create memory environment: " + Error);
		FCompileOptions Options;
		VeroScript::Test::Configure(Options);
		Options.ModuleEnvironment = Environment;
		auto Main = VeroScriptCompile::CompileSource(
		    "import \"memory.vslib\"; int main() {"
		    "auto read=[call=LibraryFunctions::identity<int>]()->int{return call(27);};"
		    "assert(read()==27&&readonly_value()==7);return value();}",
		    "<memory-entry>", Options);
		Expect(Main.bSuccess, "import memory library: " + Main.Error.Message);
		FPackageBuildOptions App;
		App.PackageName = "memory.app";
		std::vector<std::uint8_t> Image;
		Expect(BuildPackage(*Main.Module, App, Image, Error), "build linked image: " + Error);
		FPreparedApplication Prepared;
		Prepared.Environment = Environment;
		Prepared.Package = std::make_unique<FPackageData>();
		Expect(ReadPackage(FByteView(Image), *Prepared.Package, Error), "read linked image: " + Error);
		Prepared.LogicalPath = "<memory-image>";
		RunPrepared(Prepared, 27);
		// LoadPackage transfers its module to the Session. Read the same image
		// again so the next Session owns fresh static storage and capture cells.
		Expect(ReadPackage(FByteView(Image), *Prepared.Package, Error), "reread linked image: " + Error);
		RunPrepared(Prepared, 27);
	}
	void BakedImages(const fs::path& Work)
	{
		auto Compiled = VeroScriptCompile::CompileSource(
		    "int next(){static int count=20;return ++count;}"
		    "int main(){auto answer=[base=next()]()->int{return base+2;};return answer();}");
		Expect(Compiled.bSuccess, "compile baked application image");
		FPackageBuildOptions Options;
		Options.PackageName = "baked.image";
		Options.PackageVersion = (1ull << 40) + 7;
		Options.HostMetadata["baked.resources"] = {1, 2, 3};
		const std::string Requirement = std::string(ApplicationPreparationMetadataPrefix) + "baked-host";
		Options.HostMetadata[Requirement] = {
		    ApplicationPreparationContractVersion.begin(), ApplicationPreparationContractVersion.end()};
		std::vector<std::uint8_t> Image;
		std::string Failure;
		Expect(BuildPackage(*Compiled.Module, Options, Image, Failure), "bake application image: " + Failure);
		const auto Original = Image;
		std::vector<FContentFile> Files;
		FDiagnostic Error;
		Expect(BuildApplication(std::move(Image), "0.1.1", {}, Files, Error), "wrap baked image: " + Error.Message);
		std::vector<std::uint8_t> Container;
		Expect(WriteArchive(Files, Container, Error), "write baked application container");
		bool EnvironmentReady = false;
		int Preparations = 0;
		const auto Stdlib = Work / "baked-stdlib";
		fs::create_directories(Stdlib);
		FModuleEnvironmentDesc Description;
		Description.EntryOwnerId = "host.stdlib";
		Description.Scopes.push_back({"host.stdlib", {}, true});
		Description.SourceRoots.push_back({PathUtil::ToUtf8(Stdlib), "host.stdlib"});
		Description.StdlibSearchPaths.push_back(PathUtil::ToUtf8(Stdlib));
		struct FPreparationState
		{
			int Prepared = 0;
			int Destroyed = 0;
			const IApplicationPackagePreparation* PreparedHandle = nullptr;
		};
		class FPreparation final : public IApplicationPackagePreparation
		{
		public:
			explicit FPreparation(FPreparationState& InState) : State(InState) {}
			~FPreparation() override { ++State.Destroyed; }
			bool Prepare(const FPackageData& Package, std::string&) override
			{
				if (Package.HostMetadata.at("baked.resources") != std::vector<std::uint8_t>{1, 2, 3})
					return false;
				++State.Prepared;
				State.PreparedHandle = this;
				return true;
			}
		private:
			FPreparationState& State;
		};
		auto Preparation = std::make_shared<FPreparationState>();
		FNativeServiceProviderDesc Provider;
		Provider.Owner = Preparation;
		Provider.ServiceId = ApplicationPreparationServiceId;
		Provider.BackendId = "baked-host";
		Provider.ContractId = ApplicationPreparationContractId;
		Provider.ContractVersion = ApplicationPreparationContractVersion;
		Provider.UserData = Preparation.get();
		Provider.Create = [](const FNativeServiceCreateContext& Context, void* User, std::string&) -> void*
		{
			if (!Context.Environment) return nullptr;
			return static_cast<IApplicationPackagePreparation*>(new FPreparation(*static_cast<FPreparationState*>(User)));
		};
		Provider.Destroy = [](void* Instance, void*)
		{
			delete static_cast<IApplicationPackagePreparation*>(Instance);
		};
		Description.ServiceProviders.push_back(std::move(Provider));
		auto Environment = FModuleEnvironment::Create(std::move(Description), Failure);
		Expect(bool(Environment), "prepare the host standard library environment: " + Failure);
		auto Services = CreateApplicationServices();
		Services.StandardLibraryPaths = {PathUtil::ToUtf8(Stdlib / "..") + "/baked-stdlib"};
		Services.LoadExternalEnvironment = [&](bool, const auto&, auto& Out, auto&)
		{
			EnvironmentReady = true;
			Out = Environment;
			return true;
		};
		Services.PreparePackage = [&](const auto& Package, auto&)
		{
			Expect(EnvironmentReady, "compiled host preparation follows environment loading");
			Expect(Package.PackageVersion == Options.PackageVersion && Package.HostMetadata == Options.HostMetadata,
			    "baked version and host metadata survive the application container");
			++Preparations;
			return true;
		};
		auto App = FApplication::Open(Container, Services, Error);
		Expect(bool(App), "open baked application container: " + Error.Message);
		FArtifactData Stored;
		Expect(App->Read("program/entry.bin", Stored, Error) && Stored.Bytes == Original, "baked image remains byte-identical");
		FPackageData Inspected;
		Expect(App->ReadEntryPackage(Inspected, Error) && Preparations == 0 && Preparation->Prepared == 0,
		    "image inspection does not invoke either host preparation callback");
		FPreparedApplication Prepared;
		Expect(App->Prepare(Prepared, Error) && Preparations == 1 && Preparation->Prepared == 1 &&
		        Preparation->Destroyed == 0, "compiled host preparation runs once and retains the service");
		Expect(Prepared.Environment->GetDescription().StdlibSearchPaths.size() == 1,
		    "the same standard library root is not republished under a different path spelling");
		FNativeServiceCreateContext Context;
		Context.Environment = Prepared.Environment;
		auto PreparedService = CreateNativeService(Prepared.Environment->GetDescription().ServiceProviders,
		    ApplicationPreparationServiceId, "baked-host", ApplicationPreparationContractId,
		    ApplicationPreparationContractVersion, Context, Failure);
		Expect(PreparedService && PreparedService->Get() == Preparation->PreparedHandle,
		    "the execution environment exposes this application's prepared service");
		RunPrepared(Prepared, 23);
		Context.Environment.reset();
		Prepared = {};
		Expect(Preparation->Destroyed == 0, "a retained service keeps the original preparation alive");
		PreparedService.reset();
		Expect(Preparation->Destroyed == 1, "the preparation service follows the prepared environment lifetime");
		auto Analysis = Services;
		Analysis.AnalysisOnly = true;
		Analysis.PreparePackage = {};
		App = FApplication::Open(Container, Analysis, Error);
		Expect(App && App->Prepare(Prepared, Error) && Preparation->Prepared == 1,
		    "analysis does not instantiate a package preparation provider");
		Prepared = {};
		auto Missing = Services;
		Missing.LoadExternalEnvironment = {};
		App = FApplication::Open(Container, Missing, Error);
		Expect(App && !App->Prepare(Prepared, Error) && Error.Code == "application-preparation" &&
		        !Prepared.Environment, "missing application preparation fails before publishing an environment");
		Services.PreparePackage = [](const auto&, std::string& Error)
		{
			Error = "host cannot prepare this application";
			return false;
		};
		App = FApplication::Open(Container, Services, Error);
		Expect(App && !App->Prepare(Prepared, Error) && !Prepared.Package && !Prepared.Environment &&
		        Error.Code == "application-package",
		    "host preparation failure returns no partially prepared application");
		Expect(!BuildApplication(Bytes("not an image"), "0.1.1", {}, Files, Error) && Files.empty(),
		    "invalid baked images are not wrapped as applications");
	}
	void Containers(const fs::path& Work)
	{
		FDiagnostic Error;
		const std::vector<FContentFile> WithEmpty{
			{"empty.bin", {}, false}, {"payload.bin", {0, 7, 0, 9}, true}};
		std::vector<std::uint8_t> EmptyImage;
		ExpectOk(WriteArchive(WithEmpty, EmptyImage, Error), Error, "write archive with empty member to memory");
		const auto EmptyPath = PathUtil::ToUtf8(Work / "empty-member.zip");
		ExpectOk(WriteArchive(WithEmpty, EmptyPath, Error), Error, "write archive with empty member to file");
		auto MemoryArchive = FArchive::Open(EmptyImage, Error);
		auto FileArchive = FArchive::Open(EmptyPath, Error);
		Expect(MemoryArchive && FileArchive, "open memory and file archives with empty members");
		for (const auto& View : {MemoryArchive, FileArchive})
		{
			std::vector<std::uint8_t> Payload{42};
			ExpectOk(View->Read("empty.bin", Payload, Error), Error, "read empty archive member");
			Expect(Payload.empty(), "empty member replaces previous output bytes");
			ExpectOk(View->Read("payload.bin", Payload, Error), Error, "read nonempty archive member");
			Expect(Payload == WithEmpty[1].Bytes, "empty I/O preserves adjacent member bytes");
		}
		std::string FileDigest;
		ExpectOk(FileSha256(EmptyPath, FileDigest, Error), Error, "hash archive with empty member");
		Expect(FileDigest == ContentSha256(EmptyImage), "memory and file archive bytes are identical");
		auto Compiled = VeroScriptCompile::CompileSource("int main() { return 17; }", "<application>");
		Expect(Compiled.bSuccess, "compile application: " + Compiled.Error.Message);
		FPackageBuildOptions Package;
		Package.PackageName = "application.tests";
		std::vector<FContentFile> Files;
		Expect(BuildApplication(*Compiled.Module, Package, "0.1.1", {{"resources/test.txt", Bytes("hello"), false}},
		           Files, Error),
		    "assemble application: " + Error.Message);
		const auto Archive = PathUtil::ToUtf8(Work / "应用 with spaces.vsapp");
		Expect(WriteArchive(Files, Archive, Error), "write application: " + Error.Message);
		auto App = FApplication::Open(Archive, {}, Error);
		Expect(bool(App), "open application: " + Error.Message);
		#if defined(_WIN32)
		const auto RuntimeRoot = PathUtil::ToUtf8(Work / "runtime inventory");
		const auto Notice = "licenses/" + std::string(126, 'a') + "/" + std::string(126, 'b') + "/NOTICE.txt";
		const auto ExecutableBytes = Bytes("runtime fixture");
		const auto NoticeBytes = Bytes("runtime notice");
		const auto InventoryEntry = [](const std::string& Name, const auto& Contents, const char* Mode)
		{
			return J{{"path", Name}, {"bytes", std::to_string(Contents.size())}, {"sha256", ContentSha256(Contents)}, {"mode", Mode}};
		};
		const J RuntimeDescriptor{{"format", "veroscript-runtime"}, {"formatVersion", "0.1.1"},
		    {"applicationProtocol", "0.1.1"}, {"target", J::parse(HostApplicationTargetJson())},
		    {"executable", "runtime.exe"}, {"stdlib", J::array()}, {"files", J::array({
		        InventoryEntry("runtime.exe", ExecutableBytes, "0755"), InventoryEntry(Notice, NoticeBytes, "0644")})}};
		ExpectOk(WriteContentTree({{"runtime.exe", ExecutableBytes, true}, {Notice, NoticeBytes, false},
		        {"veroscript-runtime.json", Bytes(RuntimeDescriptor.dump()), false}}, RuntimeRoot, Error),
		    Error, "write a Runtime inventory with a long nested member");
		std::shared_ptr<const void> RuntimeLease;
		std::string RuntimeExecutable;
		ExpectOk(App->ResolveRuntime(RuntimeRoot, RuntimeExecutable, RuntimeLease, Error), Error,
		    "validate a Runtime inventory with a long nested member");
		Expect(PathUtil::Equal(RuntimeExecutable, RuntimeRoot + "/runtime.exe"), "resolved Runtime executable");
		#endif
		FArtifactData Data;
		Expect(App->Read("resources/test.txt", Data, Error) && Data.Bytes == Bytes("hello"), "read resource");
		Expect(!App->Read("../external", Data, Error), "reject undeclared resource");
		FPreparedApplication Prepared;
		Expect(App->Prepare(Prepared, Error), "prepare application: " + Error.Message);
		RunPrepared(Prepared, 17);
		std::ostringstream HostOut, HostErrors;
		const auto EngineResult = VeroScript::Test::FEngine::RunFile(Archive, HostOut, HostErrors);
		Expect(EngineResult.bSuccess && EngineResult.ExitCode == 17, "high-level engine loads application container: " + EngineResult.Error.Message);
		const auto Directory = PathUtil::ToUtf8(Work / "directory");
		Expect(WriteContentTree(Files, Directory, Error), "write directory: " + Error.Message);
		auto Tree = FApplication::Open(Directory, {}, Error);
		Expect(bool(Tree) && Tree->Prepare(Prepared, Error), "directory application: " + Error.Message);
		RunPrepared(Prepared, 17);
		Expect(!AcquireApplicationDirectoryLease(Directory, true, Error), "directory publisher cannot replace active application");
		#if defined(_WIN32)
		const auto ExtendedDirectory = PathUtil::ToUtf8(fs::path(L"\\\\?\\" + PathUtil::FromUtf8(Directory).make_preferred().native()));
		Expect(!AcquireApplicationDirectoryLease(ExtendedDirectory, true, Error), "native path spelling cannot bypass directory leases");
		#endif
		std::vector<std::uint8_t> ModeZip;
		Expect(WriteArchive({{"bin/tool", Bytes("executable"), true}}, ModeZip, Error), "write executable ZIP member");
		auto ModeArchive = FArchive::Open(ModeZip, Error);
		Expect(ModeArchive && ModeArchive->GetEntries().front().Executable, "ZIP preserves executable permissions");
		auto CacheServices = CreateApplicationServices();
		CacheServices.CacheRoot = PathUtil::ToUtf8(Work / "cache");
		auto CachedApp = FApplication::Open(Archive, CacheServices, Error);
		std::string Materialized;
		std::shared_ptr<const void> Lease;
		ExpectOk(CachedApp && CachedApp->Materialize("resources", Materialized, Lease, Error), Error, "materialize resource snapshot");
		Lease.reset();
		std::ofstream(PathUtil::FromUtf8(Materialized) / "test.txt", std::ios::binary) << "corrupt";
		ExpectOk(CachedApp->Materialize("resources", Materialized, Lease, Error), Error, "repair owned corrupt materialization");
		std::ifstream Resource(PathUtil::FromUtf8(Materialized) / "test.txt");
		std::string Repaired;
		Resource >> Repaired;
		Expect(Repaired == "hello", "materialization repair restores authenticated stored bytes");
		std::vector<FContentFile> Exported;
		Expect(App->Export(Exported, Error), "export stored application");
		const auto Copy = PathUtil::ToUtf8(Work / "copy.vsapp");
		Expect(WriteArchive(Exported, Copy, Error), "repack application");
		std::string First, Second;
		Expect(FileSha256(Archive, First, Error) && FileSha256(Copy, Second, Error) && First == Second,
		    "deterministic application container");
		std::ofstream(PathUtil::FromUtf8(Directory) / "resources/test.txt", std::ios::binary) << "changed";
		Expect(!Tree->Read("resources/test.txt", Data, Error), "reject changed directory content");
		for (const auto& Path : {"../evil", "/evil", "a/../b", "a\\b", "C:/evil", "CON.txt", "a./b", "a//b"})
		{
			std::string Failure;
			Expect(!ValidateContentPath(Path, Failure), "reject path: " + std::string(Path));
		}
		Expect(!WriteArchive({{"A.txt", {}, false}, {"a.txt", {}, false}}, PathUtil::ToUtf8(Work / "duplicate.zip"), Error),
		    "reject case-ambiguous archive");
		Expect(!WriteArchive({{"a", {}, false}, {"a/b", {}, false}}, PathUtil::ToUtf8(Work / "prefix.zip"), Error),
		    "reject file/directory prefix conflict");
		#if defined(_WIN32)
		Expect(!WriteContentTree({{"Å/one", Bytes("one"), false}, {"å/two", Bytes("two"), false}},
		           PathUtil::ToUtf8(Work / "directory-alias"), Error) &&
		        Error.Code == "content-collision",
		    "distinct logical content directories must not merge on the staging filesystem");
		std::vector<FContentFile> Aliased;
		Expect(BuildApplication(*Compiled.Module, Package, "0.1.1",
		           {{"resources/Å/one", Bytes("one"), false}, {"resources/å/two", Bytes("two"), false}}, Aliased, Error),
		    "assemble logical content with filesystem aliases");
		std::vector<std::uint8_t> AliasedBytes;
		Expect(WriteArchive(Aliased, AliasedBytes, Error), "store distinct logical paths in an archive");
		const auto AliasedApp = FApplication::Open(std::move(AliasedBytes), CacheServices, Error);
		std::string AliasedRoot;
		std::shared_ptr<const void> AliasedLease;
		Expect(AliasedApp && !AliasedApp->Materialize("resources", AliasedRoot, AliasedLease, Error) &&
		        Error.Code == "content-collision" && AliasedRoot.empty() && !AliasedLease,
		    "materialization rejects directory aliases without retrying a corrupt snapshot");
		#endif
		const auto LongName = std::string(120, 'a') + "/" + std::string(120, 'b') + "/value.txt";
		const auto LongRoot = PathUtil::ToUtf8(Work / "long-content");
		Expect(WriteContentTree({{LongName, Bytes("long path"), false}}, LongRoot, Error), "write long content paths: " + Error.Message);
		std::vector<FContentFile> LongContent;
		Expect(ReadContentTree(LongRoot, LongContent, Error) && LongContent.size() == 1 &&
		        LongContent.front().Path == LongName && LongContent.front().Bytes == Bytes("long path"),
		    "long content paths retain their identity and bytes");
		auto Descriptor = J::parse(App->GetDescriptorJson());
		Descriptor["entry"] = {{"kind", "source"}, {"path", "program/main.vs"}};
		Files.clear();
		Expect(AssembleApplication(Descriptor.dump(), {{"program/main.vs", Bytes("import \"helper.vs\"; int main() { return helper(); }"), false}, {"program/helper.vs", Bytes("export int helper() { return 38; }"), false}}, Files, Error), "assemble source application");
		const auto Source = PathUtil::ToUtf8(Work / "source.vsapp");
		Expect(WriteArchive(Files, Source, Error), "write source application");
		auto SourceApp = FApplication::Open(Source, {}, Error);
		Expect(bool(SourceApp) && SourceApp->Prepare(Prepared, Error), "prepare source application: " + Error.Message);
		RunPrepared(Prepared, 38);
		FArtifactData Protected;
		Protected.Bytes = Bytes("VSAEbad");
		std::string Failure;
		Expect(!DecodeArtifact({"memory", "library", {}}, {}, Protected, Failure), "missing decoder rejects encryption");
	}
	void Processes(const std::string& Self)
	{
		FProcessRequest Q;
		Q.Executable = PathUtil::ToUtf8(fs::absolute(PathUtil::FromUtf8(Self)));
		Q.WorkingDirectory = PathUtil::ToUtf8(fs::absolute(PathUtil::FromUtf8(Self)).parent_path());
		Q.Arguments = {"--process-child", "with space and \"quotes\"\\"};
		std::string Captured;
		Q.Output = [&](std::string_view Text, bool)
		{
			Captured.append(Text);
		};
		int Code = -1;
		FDiagnostic E;
		Expect(RunProcess(Q, Code, E) && Code == 7 && Captured.find(Q.Arguments[1]) != std::string::npos,
		    "process output, argument quoting and exit code: " + E.Message);
		Q.MaxOutputBytes = 8;
		Expect(!RunProcess(Q, Code, E) && E.Code == "process-output", "process output budget terminates child");
		Q.MaxOutputBytes = 4096;
		Q.Arguments = {"--process-child", "loop"};
		Q.TimeoutMilliseconds = 40;
		Expect(!RunProcess(Q, Code, E) && E.Code == "process-timeout", "process deadline terminates child");
	}
	void Reloading(const fs::path& Work)
	{
		FDiagnostic E;
		const auto Make = [&](const std::string& Source, std::shared_ptr<const FModuleEnvironment> Environment = {})
		{
			FCompileOptions Options;
			Options.ModuleEnvironment = Environment;
			if (Environment)
			{
				Options.Bindings = Environment->GetDescription().Bindings.get();
			}
			auto C = VeroScriptCompile::CompileSource(Source, "<source>", Options);
			Expect(C.bSuccess, "compile reload image: " + C.Error.Message);
			FPackageBuildOptions O;
			O.PackageName = "reload.app";
			std::vector<FContentFile> Files;
			std::vector<std::uint8_t> Bytes;
			Expect(BuildApplication(*C.Module, O, "0.1.1", {}, Files, E) && WriteArchive(Files, Bytes, E), "build reload image");
			auto Services = CreateApplicationServices();
			Services.Environment = std::move(Environment);
			return FApplication::Open(std::move(Bytes), std::move(Services), E);
		};
		std::ostringstream Out, Error;
		FStreamEngineHost Host(Out, Error);
		VeroScriptSession S(Host);
		VeroScript::Test::Configure(S);
		S.SetHotReloadEnabled(true);
		Expect(S.LoadApplication(Make("int counter = 1; int main() { counter += 1; return counter; }")).bSuccess, "load initial application");
		Expect(S.Run().ExitCode == 2, "initial persistent state");
		const auto OldEnvironment = S.GetModuleEnvironment();
		FValueRoot Root;
		std::string RootError;
		Expect(S.RetainMigratableValue(FValue{std::int32_t{27}}, Root, RootError), "retain explicit application root");
		Expect(S.ReloadApplication(Make("int counter = 100; int main() { counter += 2; return counter; }")).bSuccess, "stage application reload");
		Expect(!Root.Read(), "application root is suspended during staging");
		Expect(S.Run().ExitCode == 4, "application reload preserves state");
		Expect(Root.Read() && std::get<std::int32_t>(*Root.Read()) == 27, "application root survives reload");
		const auto CurrentEnvironment = S.GetModuleEnvironment();
		Expect(OldEnvironment != CurrentEnvironment, "successful reload publishes new content environment");
		Expect(S.ReloadApplication(Make("int zero() { return 0; } int counter = 100; int broken = 1 / zero(); int main() { return counter; }")).bSuccess, "stage failing initializer");
		Expect(!S.Run().bSuccess && S.GetModuleEnvironment() == CurrentEnvironment, "failed reload restores original environment");
		Expect(S.Run().ExitCode == 6, "old application remains usable after rollback");
		const auto Committed = S.GetDebugProgram();
		const auto PreparedSource =
		    "int counter = 100; int calls = 0; int bump() { calls++; return counter + 30; } "
		    "int initialized = bump(); int main() { return counter + initialized + calls; }";
		const std::string DiscardedSource = std::string(PreparedSource) +
		    " class Candidate { public: ~Candidate() { counter = 900; } } Candidate temporary = Candidate();";
		Expect(S.PrepareReloadApplication(Make(DiscardedSource)).bSuccess, "prepare candidate without main");
		const auto Prepared = S.GetReloadStatus();
		Expect(Prepared.State == EReloadState::Prepared && Prepared.CandidateGeneration != Committed.Generation &&
		    Prepared.CurrentGeneration == Committed.Generation && !Root.Read(), "prepared candidate is not yet published");
		Expect(S.GetLoadedModule() == Committed.Module && S.GetModuleEnvironment() == CurrentEnvironment &&
		    S.GetDebugProgram().Module == Committed.Module && !S.Run().bSuccess &&
		    !S.LoadSource("void main() {}", "rejected.vs").bSuccess, "prepared session blocks ordinary execution and replacement");
		Expect(S.RollbackReload().bSuccess && Root.Read() &&
		    S.GetReloadStatus().State == EReloadState::RolledBack, "explicit rollback resumes the external root");
		Expect(S.Run().ExitCode == 8 && S.GetModuleEnvironment() == CurrentEnvironment,
		    "candidate cleanup cannot overwrite restored globals");
		Expect(S.PrepareReloadApplication(Make(PreparedSource)).bSuccess && S.CommitReload().bSuccess &&
		    S.GetReloadStatus().State == EReloadState::Applied, "explicit commit publishes the prepared candidate");
		const auto Published = S.Run();
		Expect(Published.bSuccess && Published.ExitCode == 47 && Root.Read(),
		    "committed initializer runs exactly once: exit=" + std::to_string(Published.ExitCode) +
		    ", root=" + std::to_string(static_cast<bool>(Root.Read())) + ", " + Published.Error.Message + Error.str());
		Expect(!S.CommitReload().bSuccess && !S.RollbackReload().bSuccess, "settlement is single use");
		const auto NoOutput = Out.str();
		Expect(!S.PrepareReloadApplication(Make(
		    "int counter = 100; int effect() { print(99); return 1; } int blocked = effect(); int main() { return 0; }")).bSuccess &&
		    Out.str() == NoOutput && S.Run().ExitCode == 47, "side effects are rejected before prepared publication");
		const auto* BeforeCleanupFailure = S.GetLoadedModule();
		const auto BoundedCleanup = S.PrepareReloadApplication(Make(std::string(PreparedSource) +
		    " class Candidate { public: ~Candidate() { while (true) {} } } "
		    "Candidate temporary = Candidate();"));
		Expect(BoundedCleanup.bSuccess, "prepare candidate with delayed cleanup: " + BoundedCleanup.Error.Message);
		Expect(!S.RollbackReload().bSuccess && S.RequiresReset() &&
		    S.GetReloadStatus().State == EReloadState::ResetRequired &&
		    S.GetLoadedModule() == BeforeCleanupFailure,
		    "explicit rollback exhausts its own cleanup reserve and prevents session reuse");
		Expect(!S.Run().bSuccess, "a session with interrupted cleanup cannot run business code");
		Root.Reset();
		S.Clear();
		Expect(!S.RequiresReset() && !S.GetLoadedModule() &&
		    S.LoadApplication(Make("int main() { return 42; }")).bSuccess && S.Run().ExitCode == 42,
		    "clearing the session releases the restored program and permits a new load");
		S.Clear();
		const std::string OriginalGraph =
		    "class Owner { public: int Count = 3; array<int> Items = {4}; map<int,int> Entries; "
		    "Owner() { Entries[6] = 9; } } Owner retained = Owner(); ";
		const std::string ReadGraph =
		    "int main() { return retained.Count + retained.Items[0] + retained.Entries[6]; }";
		Expect(S.LoadApplication(Make(OriginalGraph + ReadGraph)).bSuccess && S.Run().ExitCode == 16,
		    "load the original value graph");
		FValue Owner;
		Expect(S.GetGlobal("retained", Owner).bSuccess, "read the retained graph identity");
		const auto Identity = std::get<FObjectHandle>(Owner).get();
		const auto Version = Identity->MutationVersion;
		Expect(S.RetainMigratableValue(Owner, Root, RootError), "retain the graph as a host root");
		Owner = std::int32_t{0};
		const auto ReorderedGraph =
		    "class Owner { public: map<int,int> Entries; int Count = 300; array<int> Items = {400}; "
		    "Owner() { Entries[6] = 900; } } Owner retained = Owner(); ";
		const auto CleanupGraph =
		    "class Candidate { public: ~Candidate() { retained.Count = 110; "
		    "retained.Items[0] = 120; retained.Entries[6] = 130; } } "
		    "Candidate temporary = Candidate(); ";
		const auto PreparedGraph = S.PrepareReloadApplication(Make(std::string(ReorderedGraph) + CleanupGraph + ReadGraph));
		Expect(PreparedGraph.bSuccess && S.RollbackReload().bSuccess,
		    "retire candidate layouts before restoring the old graph: " + PreparedGraph.Error.Message);
		Expect(Root.Read() && std::get<FObjectHandle>(*Root.Read()).get() == Identity &&
		    Identity->MutationVersion == Version && S.Run().ExitCode == 16,
		    "rollback preserves object identity, mutation version, nested array and map entries");
		const auto* OriginalGraphModule = S.GetLoadedModule();
		const auto FailedGraph = S.PrepareReloadApplication(Make(std::string(ReorderedGraph) +
		    "class Candidate { public: ~Candidate() { retained.Count = 44; while (true) {} } } "
		    "Candidate abandoned = Candidate(); int zero() { return 0; } int broken = 1 / zero(); " + ReadGraph));
		Expect(!FailedGraph.bSuccess && FailedGraph.Error.MessageId == "diag.division_by_zero" &&
		    S.RequiresReset() && S.GetLoadedModule() == OriginalGraphModule && Root.Read() &&
		    Identity->MutationVersion == Version && std::get<std::int32_t>(Identity->Fields[0]) == 3,
		    "failed initialization preserves the first error and restores values after cleanup exhaustion: " +
		    FailedGraph.Error.MessageId + " " + FailedGraph.Error.Message);
		Root.Reset();
		S.Clear();
		const std::string KeyGraph =
		    "int released = 0; class Key { public: int field = 5; ~Key() { released++; } } "
		    "ordered_map<Key,int> entries = ordered_map<Key,int>(); set<Key> keys = set<Key>(); "
		    "void add(int value) { Key key = Key(); entries[key] = value; keys.add(key); } "
		    "int initialized = setup(); int setup() { add(11); return 1; } "
		    "int main() { Key key = entries.keys()[0]; return entries[key] + key.field + released; } ";
		Expect(S.LoadApplication(Make(KeyGraph)).bSuccess && S.Run().ExitCode == 16,
		    "initialize objects owned only as map or set keys");
		const auto KeyCandidate = S.PrepareReloadApplication(Make(KeyGraph +
		    "int changed = revise(); int revise() { Key key = entries.keys()[0]; "
		    "key.field = 70; entries.clear(); keys.clear(); add(90); return 0; }"));
		Expect(KeyCandidate.bSuccess && S.RollbackReload().bSuccess && S.Run().ExitCode == 16,
		    "explicit rollback restores key identities and discards the candidate's cleanup writes");
		S.Clear();
		const std::string ClosureGraph =
		    "int depth = 0; fn()->int make_saved() { fn()->int self = []()->int { return 0; }; "
		    "self = [&self]()->int { if (depth > 5) return self(); return 7; }; return self; } "
		    "fn()->int saved = make_saved(); int main() { return saved(); }";
		Expect(S.LoadApplication(Make(ClosureGraph)).bSuccess && S.Run().ExitCode == 7,
		    "load a retained callable with a cyclic reference capture");
		FValue Saved;
		Expect(S.GetGlobal("saved", Saved).bSuccess && S.RetainMigratableValue(Saved, Root, RootError),
		    "retain cyclic callable");
		const auto Closure = std::get<FFunctionHandle>(Saved);
		Saved = std::int32_t{0};
		Expect(S.PrepareReloadApplication(Make(ClosureGraph)).bSuccess && S.CommitReload().bSuccess &&
		    S.Run().ExitCode == 7, "compatible closure cycles migrate without recursive re-entry");
		const std::string NewClosureGraph =
		    "int depth = 0; int replacement() { return 19; } fn()->int saved = replacement; "
		    "int main() { return replacement(); } int call_saved() { return saved(); }";
		const auto PreparedClosure = S.PrepareReloadApplication(Make(NewClosureGraph));
		Expect(PreparedClosure.bSuccess && S.RollbackReload().bSuccess &&
		    Root.Read() && std::get<FFunctionHandle>(*Root.Read()) == Closure && S.Run().ExitCode == 7,
		    "rollback restores a callable removed by the prepared program: " + PreparedClosure.Error.Message);
		Expect(S.PrepareReloadApplication(Make(NewClosureGraph)).bSuccess && S.CommitReload().bSuccess &&
		    Root.Read() && std::get<FFunctionHandle>(*Root.Read()) == Closure && S.Run().ExitCode == 19 &&
		    !S.CallFunction("call_saved", {}).bSuccess && !S.RequiresReset(),
		    "published replacement invalidates only the incompatible callable");
		Root.Reset();
		S.Clear();

		const std::string ObservedFields = "struct Payload { array<int> Items = {5}; }; ";
		const std::string ObservedOperations =
		    "Owner observed = Owner(); array<int> alias = observed.Value.Items; "
		    "int main() { alias[0] += 1; return alias[0]; }";
		const std::string OriginalObserved =
		    ObservedFields + "class Owner { public: Payload Value; int Padding = 0; } " + ObservedOperations;
		const std::string ReorderedObserved =
		    ObservedFields + "class Owner { public: int Padding = 0; Payload Value; } " + ObservedOperations;
		Expect(S.LoadApplication(Make(OriginalObserved)).bSuccess && S.Run().ExitCode == 6,
		    "load an alias of a nested field container");
		Expect(S.GetGlobal("observed", Owner).bSuccess, "read the container's parent");
		const auto Outer = std::get<FObjectHandle>(Owner);
		const auto Inner = std::get<FObjectHandle>(Outer->Fields[0]);
		Expect(S.ObserveContainerField(Inner, "Items", RootError), "observe the nested container: " + RootError);
		std::vector<std::string> ObservedNames;
		S.SetMutationCallback([&](const FMutationEvent& Event)
		{
			ObservedNames.emplace_back(Event.FieldName);
		});
		Expect(S.PrepareReloadApplication(Make(ReorderedObserved)).bSuccess && S.RollbackReload().bSuccess &&
		    S.Run().ExitCode == 7 && ObservedNames == std::vector<std::string>{"Items", "Value"},
		    "rollback preserves both container and enclosing field origins");
		ObservedNames.clear();
		Expect(S.PrepareReloadApplication(Make(ReorderedObserved)).bSuccess && S.CommitReload().bSuccess &&
		    S.Run().ExitCode == 8 && ObservedNames == std::vector<std::string>{"Items", "Value"},
		    "commit remaps a nested alias's enclosing field after a layout reorder");
		S.SetMutationCallback({});
		S.Clear();

		const std::string LegacyLayout = R"VS(
class Dropped { public: ~Dropped() { print("retired {}", keep.saved); keep.saved = 999; } }
class Legacy { public: int before = 4; Dropped drop = Dropped(); int saved = 7; }
Legacy keep = Legacy();
array<Legacy> aliases = {keep};
variant boxed = keep;
int tally() { static int count = 30; count++; return count; }
fn()->int callback = tally;
int main() { return callback() + keep.saved; }
)VS";
		const std::string NewLayout = R"VS(
class Updated { public: int saved = 700; int more = 11; }
Updated retained = Updated();
array<Updated> aliases = {};
variant boxed = variant();
int next() { static int count = 30; count++; return count; }
fn()->int callback = next;
int main() {
	assert(aliases[0] == retained && cast<Updated>(boxed) == retained);
	return callback() + retained.saved + retained.more;
}
)VS";
		Expect(S.LoadApplication(Make(LegacyLayout)).bSuccess && S.Run().ExitCode == 38,
		    "initialize a script value graph with a retained callback and local static");
		Expect(S.GetGlobal("keep", Owner).bSuccess && S.RetainMigratableValue(Owner, Root, RootError),
		    "retain the instance crossing the renamed layout");
		const auto OldInstance = std::get<FObjectHandle>(Owner);
		const auto OldName = OldInstance->GetTypeName();
		Owner = std::int32_t{0};
		const auto NewCompiled = VeroScriptCompile::CompileSource(NewLayout);
		Expect(NewCompiled.bSuccess, "compile the candidate's linkage metadata");
		std::uint16_t Updated = 0, Tally = 0, Next = 0;
		Expect(ModuleMeta::FindTypeIndex(*NewCompiled.Module, "Updated", Updated) &&
		    ModuleMeta::TryResolveFreeFunction(*S.GetLoadedModule(), "tally", 0, Tally) == EMethodResolveStatus::Found &&
		    ModuleMeta::TryResolveFreeFunction(*NewCompiled.Module, "next", 0, Next) == EMethodResolveStatus::Found,
		    "resolve canonical migration identities");
		const auto NewName = NewCompiled.Module->Types[Updated].Name;
		const auto FindGlobal = [](const FBytecodeModule& Module, const std::string_view Name) -> std::string
		{
			for (const auto& Slot : Module.GlobalNames)
			{
				if (ModuleMeta::TypeNameMatches(Slot, Name)) return Slot;
			}
			return {};
		};
		FReloadMigration Migration;
		Migration.Types.emplace(OldName, NewName);
		Migration.Globals.emplace(FindGlobal(*S.GetLoadedModule(), "keep"), FindGlobal(*NewCompiled.Module, "retained"));
		Migration.Functions.emplace(S.GetLoadedModule()->Functions[Tally].Name, NewCompiled.Module->Functions[Next].Name);
		FValueRoot RenamedRetirement;
		Expect(S.RetainMigratableValue(OldInstance, RenamedRetirement, RootError),
		    "select one of two roots owning the same migrated instance");
		const auto PreparedRename = S.PrepareReloadApplication(Make(NewLayout), Migration, {RenamedRetirement});
		Expect(PreparedRename.bSuccess && !RenamedRetirement.Read() && S.RollbackReload().bSuccess &&
		    RenamedRetirement.Read() && std::get<FObjectHandle>(*RenamedRetirement.Read()) == OldInstance &&
		    Root.Read() && std::get<FObjectHandle>(*Root.Read()) == OldInstance &&
		    OldInstance->GetTypeName() == OldName && S.Run().ExitCode == 39,
		    "rollback restores renamed globals, instances, variants and local statics: " + PreparedRename.Error.Message);
		const auto PreparedCommit = S.PrepareReloadApplication(Make(NewLayout), Migration, {RenamedRetirement});
		Expect(PreparedCommit.bSuccess && S.CommitReload().bSuccess && !RenamedRetirement.Read() &&
		    Root.Read() && std::get<FObjectHandle>(*Root.Read()) == OldInstance &&
		    OldInstance->GetTypeName() == NewName && S.Run().ExitCode == 51,
		    "commit preserves identity, retained values and callable state: " + PreparedCommit.Error.Message);
		const auto Transcript = Out.str();
		const auto Retirement = Transcript.find("retired 7");
		Expect(Retirement != std::string::npos && Transcript.find("retired ", Retirement + 1) == std::string::npos,
		    "the removed field is destroyed once against the old layout");
		Root.Reset();
		S.Clear();

		const std::string PlainVariant =
		    "struct Plain { int value = 7; }; variant boxed = Plain(); int main() { return 0; }";
		const std::string CustomVariant =
		    "int copies = 0; struct Custom { int value = 99; Custom() = default; "
		    "Custom(const ref Custom other) { value = other.value; copies++; } }; "
		    "variant boxed = variant(); int main() { Custom value = cast<Custom>(boxed); "
		    "assert(copies > 0); return value.value; }";
		FValue Box, Payload;
		Expect(S.LoadApplication(Make(PlainVariant)).bSuccess && S.Run().bSuccess &&
		    S.GetGlobal("boxed", Box).bSuccess && Variant::Snapshot(Box, Payload, RootError),
		    "a boxed plain struct supports a context-free snapshot");
		const auto CustomProgram = VeroScriptCompile::CompileSource(CustomVariant);
		std::uint16_t PlainType = 0, CustomType = 0;
		Expect(CustomProgram.bSuccess && ModuleMeta::FindTypeIndex(*S.GetLoadedModule(), "Plain", PlainType) &&
		    ModuleMeta::FindTypeIndex(*CustomProgram.Module, "Custom", CustomType),
		    "resolve the layouts for renaming a boxed value");
		FReloadMigration BoxRename;
		BoxRename.Types.emplace(S.GetLoadedModule()->Types[PlainType].Name, CustomProgram.Module->Types[CustomType].Name);
		const auto BoxPrepared = S.PrepareReloadApplication(Make(CustomVariant), BoxRename);
		Expect(BoxPrepared.bSuccess && S.CommitReload().bSuccess && S.GetGlobal("boxed", Box).bSuccess &&
		    !Variant::Snapshot(Box, Payload, RootError) && RootError.find("requires its owning VM") != std::string::npos &&
		    S.Run().ExitCode == 7, "renamed boxed structs use the replacement copy protocol: " + BoxPrepared.Error.Message);
		Box = std::int32_t{0};
		Payload = std::int32_t{0};
		S.Clear();

		const std::string RetiredNode =
		    "class Node { public: Node Child; int Tag = 1; ~Node() { print(\"old node {}\", Tag); } } "
		    "array<Node> kept = {Node()}; int main() { return 9; }";
		const std::string OrphanNode =
		    "class Node { public: Node Child; int Tag = 1; ~Node() { print(\"new node {}\", Tag); } } "
		    "array<Node> kept = {}; int grow() { kept[0].Child = Node(); kept[0].Child.Tag = 3; "
		    "kept[0].Child.Child = kept[0].Child; kept.clear(); return 10; } "
		    "int result = grow(); int main() { return result; }";
		Out.str({});
		Expect(S.LoadApplication(Make(RetiredNode)).bSuccess && S.Run().ExitCode == 9 &&
		    S.GetGlobal("kept", Owner).bSuccess && std::get<FDynamicArrayHandle>(Owner)->Elements.size() == 1,
		    "initialize a node that candidate initialization will replace");
		const std::weak_ptr<FScriptObject> RetiredNodeLifetime =
		    std::get<FObjectHandle>(std::get<FDynamicArrayHandle>(Owner)->Elements.front());
		Owner = std::int32_t{0};
		const auto PreparedOrphan = S.PrepareReloadApplication(Make(OrphanNode));
		Expect(PreparedOrphan.bSuccess && Out.str().empty(),
		    "candidate initialization keeps discarded graph nodes alive until settlement: " + PreparedOrphan.Error.Message);
		const auto CommittedOrphan = S.CommitReload();
		const auto RunOrphan = S.Run();
		Expect(CommittedOrphan.bSuccess && RunOrphan.bSuccess && RunOrphan.ExitCode == 10 &&
		    RetiredNodeLifetime.expired() && Out.str() == "new node 3\nold node 1\n",
		    "candidate orphans and retired nodes each use their defining destructor: " +
		        CommittedOrphan.Error.Message + " " + RunOrphan.Error.Message + " exit=" +
		        std::to_string(RunOrphan.ExitCode) + " retired=" + std::to_string(RetiredNodeLifetime.expired()) + " " + Out.str());
		S.Clear();

		const std::string PublishDuringCleanup = R"VS(
class Node {
public:
	Node Child;
	int Tag = 1;
	~Node() {
		if (Tag == 3) {
			Child.Child = nullptr;
			saved = Child;
		}
	}
}
array<Node> kept = {};
Node saved = nullptr;
int grow() {
	Node parent = kept[0];
	parent.Tag = 7;
	parent.Child = Node();
	parent.Child.Tag = 3;
	parent.Child.Child = parent;
	kept.clear();
	return 10;
}
int result = grow();
int main() { return saved.Tag + result; }
)VS";
		Out.str({});
		Expect(S.LoadApplication(Make(RetiredNode)).bSuccess && S.Run().ExitCode == 9,
		    "initialize the graph for a root retained by candidate cleanup");
		const auto PreparedPublish = S.PrepareReloadApplication(Make(PublishDuringCleanup));
		Expect(PreparedPublish.bSuccess, "prepare a candidate whose orphan retains an old instance: " + PreparedPublish.Error.Message);
		const auto CommittedPublish = S.CommitReload();
		const auto RunPublished = S.Run();
		Expect(CommittedPublish.bSuccess && RunPublished.bSuccess && RunPublished.ExitCode == 17 && Out.str().empty(),
		    "an instance published by candidate cleanup keeps its live layout: " +
		        CommittedPublish.Error.Message + " " + RunPublished.Error.Message + " " + Out.str());
		S.Clear();

		auto PublishDestroyedChild = PublishDuringCleanup;
		constexpr std::string_view ClearChild = "Child.Child = nullptr;";
		PublishDestroyedChild.erase(PublishDestroyedChild.find(ClearChild), ClearChild.size());
		Expect(S.LoadApplication(Make(RetiredNode)).bSuccess && S.Run().ExitCode == 9 &&
		    S.PrepareReloadApplication(Make(PublishDestroyedChild)).bSuccess,
		    "prepare cleanup that attempts to keep a reference to the destroyed child");
		const auto RejectedPublishedGraph = S.CommitReload();
		Expect(!RejectedPublishedGraph.bSuccess && S.RequiresReset() && !S.Run().bSuccess,
		    "a published graph with a destroyed receiver requires reset");
		S.Clear();
		Expect(!S.RequiresReset() && !S.IsLoaded(), "clear releases the rejected candidate graph");

		const std::string OldClosure =
		    "class Captured { public: int value = 6; ~Captured() { print(\"retired capture {}\", value); } } "
		    "fn()->int build() { Captured object = Captured(); return [object]()->int { return object.value; }; } "
		    "fn()->int callback = build(); int read() { return callback(); } int main() { return read(); }";
		const std::string RemovedClosure =
		    "int substitute() { return 99; } fn()->int callback = substitute; "
		    "int read() { return callback(); } int main() { return 10; }";
		Out.str({});
		Expect(S.LoadApplication(Make(OldClosure)).bSuccess && S.Run().ExitCode == 6,
		    "initialize a retained closure with a deleted-on-reload capture type");
		const auto ClosureRollback = S.PrepareReloadApplication(Make(RemovedClosure));
		Expect(ClosureRollback.bSuccess && S.RollbackReload().bSuccess &&
		    Out.str().empty() && S.Run().ExitCode == 6,
		    "rollback restores the closure and its capture lifetime: " + ClosureRollback.Error.Message);
		const auto ClosureCommit = S.PrepareReloadApplication(Make(RemovedClosure));
		Expect(ClosureCommit.bSuccess && S.CommitReload().bSuccess &&
		    Out.str() == "retired capture 6\n" && !S.CallFunction("read").bSuccess && S.Run().ExitCode == 10,
		    "commit invalidates the closure and retires its old captures: " + ClosureCommit.Error.Message);
		S.Clear();

		Expect(S.LoadApplication(Make(
		    "class Retired { public: ~Retired() { while (true) {} } } "
		    "Retired retired = Retired(); int main() { return 6; }")).bSuccess &&
		    S.Run().ExitCode == 6 &&
		    S.PrepareReloadApplication(Make("int main() { return 10; }")).bSuccess,
		    "prepare a replacement with a retired destructor requiring a cleanup limit");
		const auto CleanupLimit = S.CommitReload();
		Expect(!CleanupLimit.bSuccess && S.RequiresReset() && !S.Run().bSuccess &&
		    S.GetReloadStatus().State == EReloadState::ResetRequired,
		    "commit cleanup exhaustion requires reset without re-executing application code");
		S.Clear();
		Expect(!S.RequiresReset() && !S.IsLoaded(), "clear can retire a published reload after bounded cleanup");

		Out.str({});
		Expect(S.LoadApplication(Make("int obsolete = 7; int main() { return obsolete; }")).bSuccess &&
		    S.Run().ExitCode == 7, "initialize a program with only a removed global");
		const auto Unisolated = S.PrepareReloadApplication(Make(
		    "int initialize() { print(\"escaped candidate output\"); return 8; } "
		    "int candidate = initialize(); int main() { return candidate; }"));
		Expect(!Unisolated.bSuccess && Out.str().empty() && !S.RequiresReset() && S.Run().ExitCode == 7,
		    "candidate initialization with no retained slots still isolates effects and rolls back");
		S.Clear();

		const auto MakeCatalog = [&](FHostTypeId& KeyId, std::int32_t& Number, const bool bIncompatible = false)
		{
			auto Catalog = std::make_shared<FHostBindingRegistry>();
			std::string Failure;
			if (bIncompatible)
			{
				Expect(Catalog->RegisterType("Extra", EHostTypeKind::Class, KeyId, Failure),
				    "register a different type first in the incompatible catalog");
			}
			Expect(Catalog->RegisterType("NativeKey", EHostTypeKind::Class, KeyId, Failure),
			    "register a native key in a replacement catalog");
			Expect(Catalog->RegisterNative("make_key", FNativeTypeDesc::Host("NativeKey"), {},
			    +[](const FNativeCallContext& Context, FValue& Output, std::string&)
			    {
				    const auto TypeId = *static_cast<const FHostTypeId*>(Context.UserData);
				    Output = MakeHostObject(TypeId.Value, "NativeKey", nullptr, nullptr);
				    return true;
			    }, &KeyId, Failure), "register the native key factory");
			Expect(Catalog->RegisterNative("read_number", ENativeType::Int, {},
			    +[](const FNativeCallContext& Context, FValue& Output, std::string&)
			    {
				    Output = *static_cast<const std::int32_t*>(Context.UserData);
				    return true;
			    }, &Number, Failure), "register the catalog-specific native function");
			FModuleEnvironmentDesc Description;
			Description.EntryOwnerId = "host";
			Description.Scopes.push_back({"host", {}, true});
			Description.Bindings = std::move(Catalog);
			auto Environment = FModuleEnvironment::Create(std::move(Description), Failure);
			Expect(bool(Environment), "create the host catalog environment: " + Failure);
			return Environment;
		};
		FHostTypeId OldKeyId, NewKeyId, IncompatibleKeyId;
		std::int32_t OldNumber = 7, NewNumber = 13;
		const auto OldCatalog = MakeCatalog(OldKeyId, OldNumber);
		const auto NewCatalog = MakeCatalog(NewKeyId, NewNumber);
		const auto IncompatibleCatalog = MakeCatalog(IncompatibleKeyId, NewNumber, true);
		const std::string KeyScript =
		    "map<NativeKey,int> items = map<NativeKey,int>(); "
		    "ordered_map<NativeKey,int> ordered = ordered_map<NativeKey,int>(); "
		    "set<NativeKey> members = set<NativeKey>(); "
		    "NativeKey create_key() { NativeKey key = make_key(); items[key] = 20; "
		    "ordered[key] = 1; members.add(key); return key; } "
		    "int read(NativeKey key) { if (!items.has(key) || !members.has(key)) return -1; "
		    "return items[key] + ordered[key] + read_number(); } "
		    "int main() { return read_number(); }";
		Expect(S.LoadApplication(Make(KeyScript, OldCatalog)).bSuccess && S.Run().ExitCode == 7,
		    "load the original native catalog");
		FValue Key, ExistingKey, Number;
		Expect(S.CallFunction("create_key", {}, &Key).bSuccess && S.CallFunction("create_key", {}, &ExistingKey).bSuccess,
		    "insert keys retained only by containers in the script graph");
		const FValue Replacement = MakeHostObject(NewKeyId.Value, "NativeKey", nullptr, nullptr);
		const auto ReadKey = [&](const FValue& Argument, const std::int32_t Expected)
		{
			return S.CallFunction("read", {Argument}, &Number).bSuccess && std::get<std::int32_t>(Number) == Expected;
		};
		FReloadMigration Rekey;
		Rekey.HostKeys.push_back({std::get<FHostObjectHandle>(Key), std::get<FHostObjectHandle>(Replacement)});
		const auto PreparedCatalog = S.PrepareReloadApplication(Make(KeyScript, NewCatalog), Rekey);
		Expect(PreparedCatalog.bSuccess && S.RollbackReload().bSuccess && ReadKey(Key, 28) && ReadKey(Replacement, -1),
		    "rollback restores the original binding catalog and its key index: " + PreparedCatalog.Error.Message);
		const auto RejectedCatalog = S.PrepareReloadApplication(Make(KeyScript, IncompatibleCatalog));
		Expect(!RejectedCatalog.bSuccess && RejectedCatalog.Error.Message.find("incompatible binding") != std::string::npos && ReadKey(Key, 28),
		    "reject a replacement that changes the retained key type identity: " + RejectedCatalog.Error.Message);
		FReloadMigration Collision = Rekey;
		Collision.HostKeys.front().Replacement = std::get<FHostObjectHandle>(ExistingKey);
		const auto ConflictingKey = S.PrepareReloadApplication(Make(KeyScript, NewCatalog), Collision);
		Expect(!ConflictingKey.bSuccess && ConflictingKey.Error.Message.find("host key remapping conflicts") != std::string::npos &&
		    !S.RequiresReset() && ReadKey(Key, 28) && ReadKey(ExistingKey, 28),
		    "reject a collision before publishing any of the replacement indexes: " + ConflictingKey.Error.Message);
		const auto CommittedCatalog = S.PrepareReloadApplication(Make(KeyScript, NewCatalog), Rekey);
		Expect(CommittedCatalog.bSuccess && S.CommitReload().bSuccess && ReadKey(Key, -1) &&
		    ReadKey(Replacement, 34) && ReadKey(ExistingKey, 34),
		    "commit the replacement catalog and key indexes together: " + CommittedCatalog.Error.Message);
		S.Clear();

		const std::string Shallow =
		    "class Node { public: Node Next; } Node head = Node(); int main() { return 7; } ";
		const auto DeepApplication = Make(Shallow +
		    "int grow() { Node tail = head; for (int i = 0; i < 300; i++) "
		    "{ tail.Next = Node(); tail = tail.Next; } tail.Next = head; return 0; } int added = grow();");
		for (const bool bRetainHead : {true, false})
		{
			Expect(S.LoadApplication(Make(Shallow)).bSuccess && S.Run().ExitCode == 7 &&
			    S.GetGlobal("head", Owner).bSuccess, "load a shallow graph");
			FValueRoot HeadRoot;
			if (bRetainHead)
			{
				Expect(S.RetainMigratableValue(Owner, HeadRoot, RootError), "retain the head of the shallow graph");
			}
			const std::weak_ptr<FScriptObject> HeadLifetime = std::get<FObjectHandle>(Owner);
			Owner = std::int32_t{0};
			const auto Deep = S.PrepareReloadApplication(DeepApplication);
			Expect(Deep.bSuccess, "prepare the deeper value graph: " + Deep.Error.Message);
			const auto CommitDeep = S.CommitReload();
			Expect(!CommitDeep.bSuccess && S.RequiresReset() &&
			    S.GetReloadStatus().State == EReloadState::ResetRequired,
			    "a failed root settlement requires a reset");
			if (bRetainHead)
			{
				S.Clear();
				Expect(S.IsLoaded() && S.RequiresReset() && HeadRoot.IsRegistered(),
				    "clear refuses to retire a live external root");
				HeadRoot.Reset();
			}
			S.Clear();
			Expect(!S.IsLoaded() && !S.RequiresReset(), "clear resets an unsettled reload: " + Error.str());
			Expect(HeadLifetime.expired(), "clear releases the cyclic graph of an unsettled reload");
			const auto Reloaded = S.LoadApplication(Make("int main() { return 11; }"));
			Expect(Reloaded.bSuccess && S.Run().ExitCode == 11,
			    "the reset session can load a new program: " + Reloaded.Error.Message);
			const auto NextReload = S.PrepareReloadApplication(Make("int main() { return 12; }"));
			Expect(NextReload.bSuccess && S.CommitReload().bSuccess && S.Run().ExitCode == 12,
			    "the reset session can prepare and commit another reload: " + NextReload.Error.Message);
			S.Clear();
		}
		(void)Work;
	}
	std::vector<std::uint8_t> Hex(std::string_view S)
	{
		std::vector<std::uint8_t> Out;
		for (std::size_t I = 0; I < S.size(); I += 2)
		{
			Out.push_back(static_cast<std::uint8_t>(std::stoul(std::string(S.substr(I, 2)), nullptr, 16)));
		}
		return Out;
	}
	class FTestKeys final : public IProtectionKeys
	{
	public:
		std::string GetIdentity() const override
		{
			return "test.keys.0.1.1";
		}
		bool Get(const std::string& Id, const std::string& Version, const std::string& Purpose, FProtectionKey& Out, std::string& Error) const override
		{
			Out = {};
			Out.Id = Id;
			Out.Version = Version;
			if (Version != "1")
			{
				Error = "unknown key version";
				return false;
			}
			if (Id == "content" && (Purpose == "encrypt" || Purpose == "decrypt"))
			{
				Out.Secret.assign(32, 0x15);
				return true;
			}
			if ((Id == "signing" || Id == "alias") && (Purpose == "sign" || Purpose == "verify"))
			{
				// RFC 8032 test key; never a production credential.
				Out.Public = Hex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
				if (Purpose == "sign")
				{
					Out.Secret = Hex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60");
					Out.Secret.insert(Out.Secret.end(), Out.Public.begin(), Out.Public.end());
				}
				return true;
			}
			Error = "unknown key or purpose";
			return false;
		}
	};
	void Protection(const std::string& Library, const fs::path& Work)
	{
		FDiagnostic E;
		auto Crypto = LoadSodiumCrypto(Library, E);
		Expect(bool(Crypto), "load sodium: " + E.Message);
		auto Keys = std::make_shared<FTestKeys>();
		auto Writer = std::make_shared<FProtection>(Crypto, Keys);
		const auto Plain = Bytes("private payload");
		std::vector<std::uint8_t> Encrypted, Other;
		Expect(Writer->Encrypt(Plain, "resource", "content", "1", Encrypted, E), "encrypt: " + E.Message);
		Expect(Writer->Encrypt(Plain, "resource", "content", "1", Other, E) && Other != Encrypted, "fresh nonce per encryption");
		FArtifactData D;
		D.Bytes = Encrypted;
		std::string Error;
		Expect(Writer->Decode({"value", "resource", {}}, {}, D, Error) && D.Bytes == Plain, "authenticated decrypt: " + Error);
		D.Bytes = Encrypted;
		D.Bytes.back() ^= 1;
		Expect(!Writer->Decode({"value", "resource", {}}, {}, D, Error), "reject altered AEAD tag");
		D.Bytes = Encrypted;
		D.Bytes.push_back(0);
		Expect(!Writer->Decode({"value", "resource", {}}, {}, D, Error), "reject trailing envelope data");
		D.Bytes = Encrypted;
		Expect(!Writer->Decode({"value", "library", {}}, {}, D, Error), "reject envelope kind mismatch");
		std::string Signatures;
		Expect(Writer->Sign(Encrypted, "resource", "signing", "1", Signatures, E), "sign artifact");
		FTrustPolicy Policy;
		Policy.RequireSignature = true;
		auto Reader = std::make_shared<FProtection>(Crypto, Keys, Policy);
		Expect(Reader->Verify(Encrypted, "resource", Signatures, E), "trusted signature verification: " + E.Message);
		Expect(!Reader->Verify(Encrypted, "library", Signatures, E), "reject signature kind mismatch");
		Other = Encrypted;
		Other.back() ^= 1;
		Expect(!Reader->Verify(Other, "resource", Signatures, E), "reject signed byte changes");
		std::string Alias;
		Expect(Writer->Sign(Encrypted, "resource", "alias", "1", Alias, E), "sign key alias");
		auto Records = J::parse(Signatures);
		Records.push_back(J::parse(Alias).at(0));
		Policy.MinimumSignatures = 2;
		FProtection Threshold(Crypto, Keys, Policy);
		Expect(!Threshold.Verify(Encrypted, "resource", Records.dump(), E), "aliases of one public key cannot meet a two-key threshold");
		auto LibraryCode = VeroScriptCompile::CompileSource("export T identity<T>(T value) { return value; }");
		Expect(LibraryCode.bSuccess, "compile generic library");
		FPackageBuildOptions LibraryOptions;
		LibraryOptions.Kind = EPackageKind::Library;
		LibraryOptions.PackageName = "protected.library";
		std::vector<std::uint8_t> PlainLibrary, CipherLibrary;
		std::string Failure, LibrarySignature;
		Expect(BuildPackage(*LibraryCode.Module, LibraryOptions, PlainLibrary, Failure) && Writer->Encrypt(PlainLibrary, "library", "content", "1", CipherLibrary, E) &&
		        Writer->Sign(CipherLibrary, "library", "signing", "1", LibrarySignature, E),
		    "encrypt and sign generic library");
		class FLibraryReader final : public IArtifactReader
		{
		public:
			std::vector<std::uint8_t> Bytes;
			std::string Signature;
			std::string GetIdentity() const override
			{
				return ContentSha256(Bytes) + ContentSha256(Signature);
			}
			bool Read(const FArtifactRequest&, const FArtifactWork&, FArtifactData& D, std::string&) const override
			{
				D = {};
				D.Bytes = Bytes;
				D.SignatureRecords = Signature;
				return true;
			}
		};
		auto LibraryReader = std::make_shared<FLibraryReader>();
		LibraryReader->Bytes = CipherLibrary;
		LibraryReader->Signature = LibrarySignature;
		FModuleEnvironmentDesc Description;
		Description.EntryOwnerId = "entry";
		Description.Scopes.push_back({"entry", {}, false});
		FResolvedModule Mapping;
		Mapping.Name = "protected.vslib";
		Mapping.Id = "protected.library";
		Mapping.Path = "veroscript-module:/protected/library.vslib";
		Mapping.OwnerId = "entry";
		Mapping.ContentIdentity = ContentSha256(CipherLibrary);
		Description.Modules.push_back(Mapping);
		Description.ArtifactReader = LibraryReader;
		Description.ArtifactDecoder = Reader;
		auto LibraryEnvironment = FModuleEnvironment::Create(std::move(Description), Failure);
		Expect(bool(LibraryEnvironment), "protected module environment: " + Failure);
		FCompileOptions CompileOptions;
		VeroScript::Test::Configure(CompileOptions);
		CompileOptions.ModuleEnvironment = LibraryEnvironment;
		auto Linked = VeroScriptCompile::CompileSource("import \"protected.vslib\"; int main() { return identity<int>(39); }", "<protected-main>", CompileOptions);
		Expect(Linked.bSuccess, "protected generic library import: " + Linked.Error.Message);
		FPreparedApplication LinkedProgram;
		LinkedProgram.Environment = LibraryEnvironment;
		LinkedProgram.Package = std::make_unique<FPackageData>();
		LinkedProgram.Package->Module = std::move(Linked.Module);
		RunPrepared(LinkedProgram, 39);
		auto Compiled = VeroScriptCompile::CompileSource("int main() { return 51; }");
		Expect(Compiled.bSuccess, "compile protected app");
		FPackageBuildOptions Options;
		Options.PackageName = "protected.app";
		FProtectionOptions Protect;
		Protect.EncryptionKey = "content";
		Protect.EncryptionVersion = "1";
		Protect.SigningKey = "signing";
		Protect.SigningVersion = "1";
		std::vector<FContentFile> Files;
		Expect(BuildApplication(*Compiled.Module, Options, "0.1.1", {{"resources/value", Encrypted, false}, {"resources/value.sig.json", Bytes(Signatures), false}}, Files, E, {}, Protect, Writer.get()), "assemble protected app: " + E.Message);
		std::vector<std::uint8_t> Archive;
		Expect(WriteArchive(Files, Archive, E), "write protected app in memory");
		auto Services = CreateApplicationServices();
		Services.Protection = Reader;
		auto App = FApplication::Open(Archive, Services, E);
		Expect(bool(App), "verify protected container: " + E.Message);
		FArtifactData Resource;
		Expect(App->Read("resources/value", Resource, E) && Resource.Bytes == Plain, "protected resource verifies its independent signature and decrypts");
		FPreparedApplication Prepared;
		Expect(App->Prepare(Prepared, E), "prepare protected app: " + E.Message);
		RunPrepared(Prepared, 51);
		Expect(!FApplication::Open(Archive, {}, E), "signed app without trust service is rejected");
		const auto Broken = Work / "broken-keyring.json";
		std::ofstream(Broken) << "{\"secret\":\"never-print-this-key\", invalid}";
		Expect(!LoadProtectionKeys(PathUtil::ToUtf8(Broken), E) && E.Message.find("never-print") == std::string::npos, "keyring diagnostics redact key text");
	}
}
int main(int Argc, char** Argv)
{
	try
	{
		if (Argc == 3 && std::string(Argv[1]) == "--process-child")
		{
			if (std::string(Argv[2]) == "loop")
			{
				for (;;)
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(10));
				}
			}
			std::cout << Argv[2] << '\n';
			std::cerr << "child stderr\n";
			return 7;
		}
		if (Argc == 2 && std::string_view(Argv[1]) == "--prepared-inspection")
		{
			CheckPreparedInspection(EExecutionBackend::Vm, {});
			std::cout << Assertions << " prepared inspection assertions passed\n";
			return 0;
		}
		if (Argc == 3 && std::string_view(Argv[1]) == "--prepared-inspection")
		{
			CheckPreparedInspection(EExecutionBackend::Mixed, Argv[2]);
			CheckPreparedInspection(EExecutionBackend::Jit, Argv[2]);
			std::cout << Assertions << " prepared inspection assertions passed\n";
			return 0;
		}
		if (Argc != 2 && Argc != 3)
		{
			throw std::runtime_error("expected a fresh absolute test directory");
		}
		const auto Root = std::filesystem::weakly_canonical(std::filesystem::absolute(PathUtil::FromUtf8(Argv[1]))) /
		    ("run-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		if (std::filesystem::exists(Root))
		{
			throw std::runtime_error("test directory already exists");
		}
		std::filesystem::create_directories(Root);
		#if defined(__APPLE__)
		DarwinPhysicalPaths(Root);
		#endif
		Expect(J::parse(HostApplicationTargetJson()).at("abis").at("vm") == BuildVmModuleAbi(),
		    "application targets include the independent VM ABI used by package deployments");
		MemoryLibrary();
		BakedImages(Root);
		Containers(Root);
		const auto Executable = PathUtil::ToUtf8(std::filesystem::canonical(PathUtil::FromUtf8(Argv[0])));
		ExecutableEnvelope(Executable, Root);
		Processes(Executable);
		Reloading(Root);
		if (Argc == 3)
		{
			Protection(Argv[2], Root);
		}
		std::cout << Assertions << " application assertions passed\n";
		return 0;
	}
	catch (const std::exception& E)
	{
		std::cerr << "application tests: " << E.what() << '\n';
		return 1;
	}
}
