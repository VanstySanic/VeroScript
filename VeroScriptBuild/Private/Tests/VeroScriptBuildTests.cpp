// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptPath.h"
#include "VeroScriptBuild.h"
#include "../BuildInternal.h"
#include "VeroScriptSession.h"
#include "VeroScriptHost.h"
#include "VeroScriptExecutable.h"
#include "VeroScriptJitBuild.h"
#include "VeroScriptVersion.h"
#include "VeroScriptTestVm.h"
#include "VeroScriptLambdaStaticFixture.h"
#include "json/json.hpp"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <iostream>
#include <iterator>
#include <sstream>

namespace
{
	using namespace VeroScript;
	namespace B = VeroScript::Build;
	namespace A = VeroScript::Application;
	namespace fs = std::filesystem;
	using J = nlohmann::json;
	void Check(bool V, const std::string& Message)
	{
		if (!V)
		{
			throw std::runtime_error(Message);
		}
	}
	void CheckBuild(bool V, const B::FDiagnostic& E, const char* Context)
	{
		if (!V)
		{
			throw std::runtime_error(std::string(Context) + ": " + E.Code + " " + E.Message + " " + E.Path);
		}
	}
	void Write(const fs::path& P, const std::string& Text)
	{
		fs::create_directories(P.parent_path());
		std::ofstream O(P, std::ios::binary | std::ios::trunc);
		O << Text;
	}
	std::string Read(const fs::path& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		Check(bool(File), "could not read test file");
		return {std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>()};
	}
	class FGenerator final : public B::IBuildStepProvider
	{
	public:
		mutable int Runs = 0;
		std::string GetIdentity() const override
		{
			return "test.generator";
		}
		std::string GetVersion() const override
		{
			return "0.1.1";
		}
		bool IsDeterministic() const noexcept override
		{
			return true;
		}
		bool Plan(const std::string&, const std::string&, B::FDiagnostic&) const override
		{
			return true;
		}
		bool Execute(const B::FStepContext& C, B::FDiagnostic&) const override
		{
			++Runs;
			const auto Root = PathUtil::FromUtf8(C.Outputs.at("sources").Path);
			Write(Root / "main.vs", "import \"helper.vs\"; int main() { return helper(); }");
			Write(Root / "helper.vs", "export int helper() { return 38; }");
			return true;
		}
	};
	class FMutatingProvider final : public B::IBuildStepProvider
	{
	public:
		std::string GetIdentity() const override
		{
			return "test.input-mutation";
		}
		std::string GetVersion() const override
		{
			return "0.1.1";
		}
		bool Plan(const std::string&, const std::string&, B::FDiagnostic&) const override
		{
			return true;
		}
		bool Execute(const B::FStepContext& C, B::FDiagnostic&) const override
		{
			const auto Input = C.Inputs.at("template").Path;
			Write(PathUtil::FromUtf8(Input), "changed during execution");
			C.TrackInput(Input);
			Write(PathUtil::FromUtf8(C.Outputs.at("main").Path), "must not be published");
			return true;
		}
	};
	J Config();
	void ProviderBoundaries(const fs::path& Root)
	{
		auto C = Config();
		C["defaultTargets"] = {"generate"};
		C["targets"]["generate"]["options"] = {{"target", "vulkan"}, {"output", "shader.spv"},
		    {"nested", {{"target", "provider-data"}, {"output", "unrelated"}}}};
		Write(Root / "veroscript-build.json", C.dump());
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		S.Providers.emplace("generator", std::make_shared<FGenerator>());
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "provider options are opaque to the artifact graph");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "execute opaque provider options");
		Result = {};
		C = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "portable"}, {"defaultTargets", {"mutation"}},
		    {"targets", {{"mutation", {{"kind", "custom"}, {"provider", "mutation"}, {"options", J::object()}, {"inputs", {{"template", "template.txt"}}}, {"outputs", {{"main", {{"path", "result.txt"}, {"type", "file"}, {"kind", "generic"}}}}}}}}}};
		Write(Root / "veroscript-build.json", C.dump());
		Write(Root / "template.txt", "frozen input");
		S.Providers.emplace("mutation", std::make_shared<FMutatingProvider>());
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "input mutation plan");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "plan-stale", "retracking a changed input replaced its frozen identity");
		Check(!fs::exists(Root / "dist/release/portable/mutation/result.txt"), "changed inputs published an output");
	}
	J Config()
	{
		return {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "portable"},
		    {"defaultTargets", {"all"}}, {"targets", {{"generate", {{"kind", "custom"}, {"provider", "generator"}, {"cache", true}, {"options", J::object()}, {"outputs", {{"sources", {{"path", "source"}, {"type", "directory"}, {"kind", "source-tree"}}}}}}}, {"library", {{"kind", "library"}, {"entry", "src/library.vs"}, {"packageName", "sample.library"}, {"output", "sample.vslib"}}}, {"app", {{"kind", "application"}, {"entry", "src/main.vs"}, {"packageName", "sample.app"}, {"options", {{"version", "0.1.1"}}}, {"modules", {{"linked.vs", {{"target", "library"}, {"output", "main"}}}}}, {"output", "sample.vsapp"}}}, {"generated", {{"kind", "application"}, {"mode", "source"}, {"entry", {{"target", "generate"}, {"output", "sources"}, {"path", "main.vs"}}}, {"packageName", "sample.generated"}, {"options", {{"version", "0.1.1"}}}, {"output", "generated.vsapp"}}}, {"directory", {{"kind", "bundle"}, {"application", {{"target", "app"}, {"output", "main"}}}, {"layout", "directory"}, {"output", "SampleApp"}}}, {"zip", {{"kind", "bundle"}, {"application", {{"target", "app"}, {"output", "main"}}}, {"layout", "zip"}, {"output", "SampleApp.zip"}}}, {"all", {{"kind", "group"}, {"dependsOn", {"directory", "zip", "generated"}}}}}}};
	}
	void Run(const B::FBuildResult& Result, const std::string& Target, int Code)
	{
		std::string Path;
		for (const auto& R : Result.Targets)
		{
			if (R.Id == Target)
			{
				for (const auto& O : R.Artifacts)
				{
					if (O.Output == "main")
					{
						Path = O.Path;
					}
				}
			}
		}
		Check(!Path.empty(), "missing built application");
		std::ostringstream Out, Error;
		FStreamEngineHost Host(Out, Error);
		VeroScriptSession S(Host);
		Test::Configure(S);
		const auto Loaded = S.LoadApplication(Path, A::CreateApplicationServices());
		Check(Loaded.bSuccess, "load built app: " + Loaded.Error.Message);
		const auto R = S.Run();
		Check(R.bSuccess && R.ExitCode == Code, "run built app: " + R.Error.Message + Error.str());
	}
	void Exercise(const fs::path& Root)
	{
		Write(Root / "src/library.vs", "export int answer() { return 42; }");
		Write(Root / "src/main.vs", "import \"linked.vs\"; int main() { return answer(); }");
		auto C = Config();
		Write(Root / "veroscript-build.json", C.dump());
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		S.Application = A::CreateApplicationServices();
		auto Generator = std::make_shared<FGenerator>();
		S.Providers.emplace("generator", Generator);
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		Check(B::FBuilder::Plan(Q, S, Plan, E), "plan: " + E.Code + " " + E.Message);
		Check(Generator->Runs == 0 && !fs::exists(Root / "dist"), "planning caused side effects");
		B::FBuildResult Result;
		Check(B::FBuilder::Execute(*Plan, Result, E), "execute: " + E.Code + " " + E.Message + " " + E.Path);
		Run(Result, "app", 42);
		Run(Result, "generated", 38);
		Run(Result, "directory", 42);
		for (const auto& Target : Result.Targets)
		{
			if (Target.Id == "directory")
			{
				A::FDiagnostic ModeError;
				auto App = A::FApplication::Open(Target.Artifacts.front().Path, A::CreateApplicationServices(), ModeError);
				Check(bool(App), "inspect bundled modes");
				for (const auto& File : App->GetEntries())
				{
					if (File.Path == "program/entry.bin")
					{
						Check(!File.Executable, "bundling changed the entry image executable mode");
					}
				}
			}
		}
		Check(Generator->Runs == 1, "shared generator ran more than once");
		Result = {};
		Check(B::FBuilder::Execute(*Plan, Result, E), "cached execute: " + E.Code + " " + E.Message);
		Check(Generator->Runs == 1, "deterministic generator cache was ignored");
		for (const auto& R : Result.Targets)
		{
			if (R.Id != "all")
			{
				Check(R.Cached, "pure target was not cached: " + R.Id);
			}
		}
		Result = {};
		Write(Root / "src/library.vs", "export int answer() { return 43; }");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "plan-stale", "stale plan was accepted");
		Check(B::FBuilder::Plan(Q, S, Plan, E), "updated plan: " + E.Message);
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "updated execute");
		Run(Result, "app", 43);
		std::string AppPath;
		for (const auto& R : Result.Targets)
		{
			if (R.Id == "app")
			{
				AppPath = R.Artifacts.front().Path;
			}
		}
		Result = {};
		Write(PathUtil::FromUtf8(AppPath), "foreign change");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "output-modified", "modified owned output was overwritten");
		C["targets"]["all"]["dependsOn"].push_back("all");
		Write(Root / "veroscript-build.json", C.dump());
		Check(!B::FBuilder::Plan(Q, S, Plan, E) && E.Code == "build-cycle", "cycle was accepted");
		Write(Root / "veroscript-build.json", "{\"format\":1,\"format\":2}");
		Check(!B::FBuilder::Plan(Q, S, Plan, E) && E.Code == "json-key", "duplicate JSON key was accepted");
	}
	void ScriptSteps(const fs::path& Root)
	{
		Write(Root / "tools/generate.vs", std::string(VeroScript::Test::LambdaStaticDefinitions) + "int main() { checkLambdaStaticSupport(); string code = build_read_text(\"source\", \"\"); build_write_text(\"sources\", \"main.vs\", code); return 0; }");
		Write(Root / "template.txt", "int main() { return 42; }");
		J C = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "portable"}, {"defaultTargets", {"application"}},
		    {"targets", {{"generator", {{"kind", "custom"}, {"provider", "script"}, {"options", {{"entry", "tools/generate.vs"}}}, {"inputs", {{"source", "template.txt"}}}, {"outputs", {{"sources", {{"path", "source"}, {"type", "directory"}, {"kind", "source-tree"}}}}}}}, {"application", {{"kind", "application"}, {"mode", "source"}, {"packageName", "script.generated"}, {"output", "script.vsapp"}, {"options", {{"version", "0.1.1"}}}, {"entry", {{"target", "generator"}, {"output", "sources"}, {"path", "main.vs"}}}}}}}};
		Write(Root / "veroscript-build.json", C.dump());
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult Result;
		Check(!B::FBuilder::Plan(Q, S, Plan, E) && E.Code == "step-permission", "script custom step requires explicit permission");
		S.AllowScript = true;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "script without VM plan");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "script-vm", "script step must require an explicit VM");
		// The known build artifact may be reached through a junction or symlink.
		S.Compile.ScriptCompileExtensions.VmBackendPath = PathUtil::ToUtf8(fs::canonical(PathUtil::FromUtf8(VEROSCRIPT_TEST_VM_LIBRARY)));
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "script plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "script execute");
		Run(Result, "application", 42);
		Result = {};
		Write(Root / "template.txt", "int main() { return 43; }");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "plan-stale", "script declared input changes invalidate plan");
		Write(Root / "outside.vs", "export int value() { return 1; }");
		Write(Root / "tools/generate.vs", "import \"../outside.vs\"; int main() { return value(); }");
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "restricted script plan");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "script-compile", "script generator cannot import outside declared source roots");
	}
}
namespace
{
	void SourceCompilation(const fs::path& Root)
	{
		Write(Root / "main.vs", "#if ANSWER == 42\nint main() { return HOST(ANSWER); }\n#else\n#error Missing application compile defaults\n#endif\n");
		J C = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "portable"}, {"defaultTargets", {"source"}},
		    {"targets", {{"source", {{"kind", "application"}, {"mode", "source"}, {"entry", "main.vs"}, {"packageName", "source.options"}, {"options", {{"version", "0.1.1"}}}, {"compile", {{"defines", {"ANSWER=42"}}}}, {"output", "source.vsapp"}}}}}};
		Write(Root / "veroscript-build.json", C.dump());
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		S.Application = A::CreateApplicationServices();
		S.Compile.PredefinedMacros.push_back({"HOST", {"value"}, false, "value", "<build-test>"});
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "source options plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "source options execute");
		Run(Result, "source", 42);
		Q.BuildFile = PathUtil::ToUtf8(Root / "veroscript-build.json");
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "explicit configuration plan");
		Result = {};
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "explicit configuration preserves output ownership");
		Write(Root / "helper.vs", "export int helper() { return 1; }");
		Write(Root / "main.vs", "import \"helper.vs\"; int main() { return helper(); }");
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "unshipped source plan");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "source-compile", "unshipped relative import was accepted");
		C["targets"]["source"]["files"] = J::array({{{"from", "helper.vs"}, {"to", "program/helper.vs"}}});
		Write(Root / "veroscript-build.json", C.dump());
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "shipped source plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "shipped source execute");
		Run(Result, "source", 1);
		Write(Root / "implicit.vs", "export int implicit_value() { return 29; }");
		Write(Root / "main.vs", "int main() { return implicit_value(); }");
		const auto Implicit = PathUtil::ToUtf8(Root / "implicit.vs");
		S.Compile.ImplicitImportPaths.emplace_back(Implicit);
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "implicit source plan");
		Result = {};
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "implicit source execute");
		Run(Result, "source", 29);
		auto Library = VeroScriptCompile::CompileSource("export int implicit_value() { return 30; }");
		Check(Library.bSuccess, "compile implicit library");
		FPackageBuildOptions Package;
		Package.Kind = EPackageKind::Library;
		Package.PackageName = "implicit.library";
		std::vector<std::uint8_t> Image;
		std::string Failure;
		Check(BuildPackage(*Library.Module, Package, Image, Failure), "build implicit library: " + Failure);
		const auto ImplicitLibrary = PathUtil::ToUtf8(Root / "implicit.vslib");
		Write(PathUtil::FromUtf8(ImplicitLibrary), {Image.begin(), Image.end()});
		S.Compile.ImplicitImportPaths.clear();
		S.Compile.ImplicitImportPaths.emplace_back(ImplicitLibrary);
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "implicit library plan");
		Result = {};
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "implicit library execute");
		Run(Result, "source", 30);
	}
	void HostImportPaths(const fs::path& Root)
	{
		const auto Project = Root / "project", Modules = Root / "modules";
		Write(Project / "main.vs", "import \"library.vs\"; int main() { return library_value(); }");
		Write(Modules / "library.vs", "export int library_value() { return 63; }");
		const J C = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "portable"}, {"defaultTargets", {"application"}},
		    {"targets", {{"application", {{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "host.imports"}, {"options", {{"version", "0.1.1"}}}, {"output", "imports.vsapp"}}}}}};
		Write(Project / "veroscript-build.json", C.dump());
		const auto ImportRoot = PathUtil::ToUtf8(Modules);
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Project);
		B::FServices S;
		S.Compile.ImportPaths.emplace_back(ImportRoot);
		S.Application = A::CreateApplicationServices();
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "host import root plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "host import root execution");
		Run(Result, "application", 63);
	}

	J ApplicationConfig(const std::string& Entry)
	{
		J Target{{"kind", "application"}, {"entry", Entry}, {"packageName", "test.application"},
		    {"options", {{"version", "0.1.1"}}}, {"output", "test.vsapp"}};
		return {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "portable"},
		    {"defaultTargets", {"application"}}, {"targets", {{"application", Target}}}};
	}

	void PublicationCancellation(const fs::path& Root)
	{
		const auto Entry = Root / "main.vs";
		const auto BuildFile = Root / "veroscript-build.json";
		auto Config = ApplicationConfig("main.vs");
		Write(Entry, "int main(){return 13;}\n");
		Write(BuildFile, Config.dump());
		B::FBuildRequest Request;
		Request.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices Services;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FDiagnostic Error;
		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Plan(Request, Services, Plan, Error), Error, "plan initial publication");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "initial publication");
		const auto Artifact = PathUtil::FromUtf8(Result.Targets.front().Artifacts.front().Path);
		auto Previous = Read(Artifact);
		int LatePolls = 0;
		Request.CheckCancelled = [&]()
		{
			if (fs::exists(Artifact) && Read(Artifact) != Previous)
			{
				++LatePolls;
				throw std::runtime_error("cancelled after publication became visible");
			}
		};
		Write(Entry, "int main(){return 19;}\n");
		CheckBuild(B::FBuilder::Plan(Request, Services, Plan, Error), Error, "plan replacement publication");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "replacement publication must report success once committed");
		Check(LatePolls == 0 && Result.Diagnostics.empty() && Read(Artifact) != Previous,
		    "replacement publication was cancelled or left an incomplete result");
		Run(Result, "application", 19);

		Previous = Read(Artifact);
		Config["defaultTargets"] = {"all"};
		Config["targets"]["all"] = {{"kind", "group"}, {"dependsOn", {"application"}}};
		Write(BuildFile, Config.dump());
		Write(Entry, "int main(){return 23;}\n");
		CheckBuild(B::FBuilder::Plan(Request, Services, Plan, Error), Error, "plan successive targets");
		Check(!B::FBuilder::Execute(*Plan, Result, Error) && Error.Target == "all" && LatePolls == 1 &&
		        Result.Targets.size() == 1 && Result.Targets.front().Id == "application",
		    "cancelling the next target lost or misattributed the committed application");
		Run(Result, "application", 23);
	}

	void ApplicationInspection(const fs::path& Root)
	{
		const auto Area = PathUtil::FromUtf8("扫描区");
		const auto Entry = Root / Area / "main.vsx", Near = Root / Area / "dep.vsx";
		const auto Far = Root / "fallback/dep.vsx";
		const auto ConfigPath = Root / "veroscript-build.json";
		const std::string Source =
		    "import \"dep.vsx\";\n"
		    "template<typename T> T Pick(T value){return value;}\n"
		    "int Answer(int n=2){return Dep()+n;}\n"
		    "int main(){return Pick<int>(Answer());}\n";
		Write(Entry, Source);
		Write(Far, "export int Dep(){return 21;}\n");
		Write(Root / Area / "unused.vs", "");
		auto Config = ApplicationConfig(PathUtil::ToUtf8(Area / "../" / Area / "main.vsx"));
		Config["targets"]["application"]["compile"]["importPaths"] = {"fallback"};
		Write(ConfigPath, Config.dump());
		B::FBuildRequest Request;
		Request.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices Services;
		Services.Application = A::CreateApplicationServices();
		B::FDiagnostic Error;
		std::shared_ptr<const B::FBuildPlan> Plan;
		const auto Replan = [&]()
		{
			CheckBuild(B::FBuilder::Plan(Request, Services, Plan, Error), Error, "plan direct application");
		};
		Replan();
		const auto DefaultIdentity = Plan->GetIdentity();
		const auto DefaultInputs = J::parse(Plan->ToJson()).at("inputFiles").get<unsigned>();
		Write(Root / ".git/ignored.vs", "unexpected input");
		fs::create_directory(Root / ".vs");
		const auto PreviousCwd = fs::current_path();
		fs::current_path(Root);
		const bool PlannedInProject = B::FBuilder::Plan(Request, Services, Plan, Error);
		fs::current_path(PreviousCwd);
		CheckBuild(PlannedInProject, Error, "plan without ambient scan identity");
		Check(Plan->GetIdentity() == DefaultIdentity, "scanning changed when the working directory contains a matching leaf");
		Request.SourceScanExcludedDirectories = {PathUtil::ToUtf8(Area)};
		Replan();
		const auto ExcludedIdentity = Plan->GetIdentity();
		Check(J::parse(Plan->ToJson()).at("inputFiles") == DefaultInputs - 1,
		    "scan exclusion skipped an explicit entry or kept the unused file");
		B::FApplicationInspectionResult Inspection;
		CheckBuild(B::FBuilder::InspectApplication(*Plan, Inspection, Error), Error, "inspect additional extension");
		Check(Inspection.Declarations.InputSnapshot && !Inspection.Declarations.InputSnapshot->bCacheable,
		    "an imported physical file outside the source scan was reusable");

		Request.AdditionalSourceExtensions = {"vsx", ".vsx"};
		Replan();
		Check(Plan->GetIdentity() != ExcludedIdentity, "extra extension is absent from plan identity");
		const auto Identity = Plan->GetIdentity();
		Request.AdditionalSourceExtensions = {".vsx"};
		Replan();
		Check(Plan->GetIdentity() == Identity, "equivalent scan options have different identities");
		CheckBuild(B::FBuilder::InspectApplication(*Plan, Inspection, Error), Error, "inspect direct application");
		Check(Inspection.Route == B::EApplicationInspectionRoute::Declarations && Inspection.Build.Targets.empty() &&
		    Inspection.Declarations.PreparedProgram && !fs::exists(Root / "dist"), "declaration inspection published an artifact");
		const auto Snapshot = *Inspection.Declarations.InputSnapshot;
		Check(Snapshot.Files.size() == 2 && Snapshot.bCacheable &&
		    B::FBuilder::CanReuseApplicationInspection(*Plan, Inspection.PlanIdentity, Snapshot),
		    "explicit entry and imported file did not produce reusable physical proof");
		Check(fs::remove(Far) && !B::FBuilder::CanReuseApplicationInspection(*Plan, Inspection.PlanIdentity, Snapshot),
		    "inspection reused an input that no longer exists");
		Write(Far, "export int Dep(){return 21;}\n");
		const auto ImportRoot = PathUtil::ToUtf8(Far.parent_path());
		FCompileOptions Options;
		Options.ImportPaths = {ImportRoot};
		const auto Full = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(Entry), Options);
		Check(Full.bSuccess && Full.PreparedProgram, "full compile of declaration comparison source: " + Full.Error.Message);
		const auto& Declarations = Inspection.Declarations.PreparedProgram->GetDeclarations();
		const auto& OtherDeclarations = Full.PreparedProgram->GetDeclarations();
		const auto IsAnswer = [](const auto& Decl)
		{
			return Decl.Name == "Answer";
		};
		const auto Answer = std::find_if(Declarations.begin(), Declarations.end(), IsAnswer);
		const auto FullAnswer = std::find_if(OtherDeclarations.begin(), OtherDeclarations.end(), IsAnswer);
		Check(Answer != Declarations.end() && Answer->Parameters.size() == 1 &&
		    FullAnswer != OtherDeclarations.end() && FullAnswer->Parameters.size() == 1 &&
		    Answer->CanonicalTypeName == FullAnswer->CanonicalTypeName &&
		    Answer->Parameters.front().CanonicalTypeName == FullAnswer->Parameters.front().CanonicalTypeName &&
		    Answer->Parameters.front().DefaultValueSource == "2" &&
		    Answer->Parameters.front().DefaultValueSource == FullAnswer->Parameters.front().DefaultValueSource,
		    "inspection and full compilation disagree on the declaration or default argument");
		Check(std::any_of(Declarations.begin(), Declarations.end(), [](const auto& Decl)
		{
			return Decl.Name == "Pick" && Decl.TemplateParameters.size() == 1;
		}), "inspection lost the generic declaration");

		Request.SourceScanExcludedDirectories = {"../invalid"};
		Check(!B::FBuilder::Plan(Request, Services, Plan, Error) && Error.Code == "source-scan-directory",
		    "scan accepted an exclusion path");
		Request.SourceScanExcludedDirectories = {PathUtil::ToUtf8(Area)};
		Request.AdditionalSourceExtensions = {".multi.part"};
		Check(!B::FBuilder::Plan(Request, Services, Plan, Error) && Error.Code == "source-scan-extension",
		    "scan accepted a compound extension that cannot match");
		Request.AdditionalSourceExtensions = {".vsx"};
		Services.Compile.Defines = {"INSPECTION_CONFIGURATION=1"};
		Replan();
		Check(!B::FBuilder::CanReuseApplicationInspection(*Plan, Inspection.PlanIdentity, Snapshot),
		    "checked declarations were reused under changed macros");
		Services.Compile.Defines.clear();
		Replan();

		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "publish compiled application");
		Run(Result, "application", 23);
		const auto Output = PathUtil::FromUtf8(Result.Targets.front().Artifacts.front().Path);
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "reuse persisted input snapshot");
		Check(Result.Targets.front().Cached && Result.Targets.front().InputSnapshot &&
		    Result.Targets.front().InputSnapshot->AreInputsCurrent(), "unchanged build missed its physical input receipt");
		Write(Near, "export int Dep(){return 30;}\n");
		Replan();
		Check(Plan->GetIdentity() == Identity && !B::FBuilder::CanReuseApplicationInspection(*Plan, Identity, Snapshot),
		    "a new higher-priority candidate inside an excluded directory did not invalidate inspection");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "rebuild after import shadowing");
		Check(!Result.Targets.front().Cached && !Result.Targets.front().InputSnapshot->bCacheable,
		    "receipt reused an older import or ignored the new file outside scanning");
		Run(Result, "application", 32);
		Check(fs::remove(Near), "could not remove the shadowing source");
		Replan();

		Services.Compile.SourceOverlays = {{PathUtil::ToUtf8(Entry), "int main(){return 11;}"}};
		Replan();
		CheckBuild(B::FBuilder::InspectApplication(*Plan, Inspection, Error), Error, "inspect edited source overlay");
		Check(Inspection.Declarations.InputSnapshot && !Inspection.Declarations.InputSnapshot->bCacheable,
		    "unsaved source received persistent reuse eligibility");
		Services.Compile.SourceOverlays.clear();
		Write(Entry, "int main(){return missing_value;}\n");
		Replan();
		CheckBuild(B::FBuilder::InspectApplication(*Plan, Inspection, Error), Error, "inspect declarations with invalid body");
		Check(!B::FBuilder::Execute(*Plan, Result, Error) && Error.Code == "compile" && fs::exists(Output),
		    "ordinary compilation skipped a body error or lost the published output");

		Write(Entry, Source);
		Config["targets"]["application"]["protection"]["signature"] =
		    {{"algorithm", "ed25519"}, {"keyRef", "fixture"}, {"keyVersion", "1"}};
		Write(ConfigPath, Config.dump());
		Services.Protection = std::make_shared<A::FProtection>(nullptr, nullptr);
		Replan();
		Check(!B::FBuilder::InspectApplication(*Plan, Inspection, Error) &&
		    Inspection.Route == B::EApplicationInspectionRoute::StandardBuild && !Inspection.Declarations.PreparedProgram,
		    "a protected application bypassed the standard build path");
		Services.Protection.reset();
		Config["targets"]["application"].erase("protection");
		Config["targets"]["all"] = {{"kind", "group"}, {"dependsOn", {"application"}}};
		Config["defaultTargets"] = {"all"};
		Write(ConfigPath, Config.dump());
		Replan();
		CheckBuild(B::FBuilder::InspectApplication(*Plan, Inspection, Error), Error, "inspection fallback for multiple targets");
		Check(Inspection.Route == B::EApplicationInspectionRoute::StandardBuild && !Inspection.Declarations.PreparedProgram,
		    "unsupported graph was declared inspected without building it");
		Run(Inspection.Build, "application", 23);
	}

	struct FInspectionGenerator final : ICompileProcessor
	{
		void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
		{
			Output.AddDeclaration({Context.ModuleId, {}, {}, Context.Snapshot}, "struct Generated { int value=14; };");
		}
	};

	void InspectionProcessing(const fs::path& Root)
	{
		const auto Entry = Root / "main.vs";
		Write(Entry, "int main(){Generated item=Generated(); return item.value;}\n");
		Write(Root / "veroscript-build.json", ApplicationConfig("main.vs").dump());
		B::FBuildRequest Request;
		Request.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices Services;
		Services.Application = A::CreateApplicationServices();
		auto Processors = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Generator;
		Generator.ProcessorId = "test.inspection-generator";
		Generator.Version = "1";
		Generator.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
		Generator.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
		Generator.Subscriptions.push_back({ECompileProcessingEvent::Module});
		Generator.Factory = []()
		{
			return std::make_unique<FInspectionGenerator>();
		};
		std::string Message;
		Check(Processors->Register(std::move(Generator), Message), "register inspection processor: " + Message);
		Processors->Freeze();
		Services.Compile.CompileProcessing.Registry = Processors;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FDiagnostic Error;
		B::FApplicationInspectionResult Inspection;
		CheckBuild(B::FBuilder::Plan(Request, Services, Plan, Error), Error, "plan generated declarations");
		CheckBuild(B::FBuilder::InspectApplication(*Plan, Inspection, Error), Error, "inspect generated declarations");
		const auto& Declarations = Inspection.Declarations.PreparedProgram->GetDeclarations();
		Check(std::any_of(Declarations.begin(), Declarations.end(), [](const auto& D)
		{
			return D.Name == "Generated" && D.bGenerated;
		}), "inspection did not include the processor's generated type");
		Check(!Inspection.Declarations.InputSnapshot->bCacheable, "dynamic processor unexpectedly received physical reuse");
		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "build with generated declarations");
		Run(Result, "application", 14);
		const auto Path = PathUtil::FromUtf8(Result.Targets.front().Artifacts.front().Path);
		const auto Published = Read(Path);
		Services.Compile.CompileProcessing.PrepareSource = [&](std::string_view, std::string&)
		{
			Write(Entry, "int main(){return 9;}\n");
			return std::vector<FSourceRange>{};
		};
		CheckBuild(B::FBuilder::Plan(Request, Services, Plan, Error), Error, "plan before physical input mutation");
		Check(!B::FBuilder::Execute(*Plan, Result, Error) && (Error.Code == "compile" || Error.Code == "plan-stale") &&
		    Read(Path) == Published, "mid-compilation physical source change published a stale application");
	}

	void ModulePackageWriter(const fs::path& Root)
	{
		const auto Metadata = Root / "provider.txt";
		Write(Metadata, "provider-1");
		Write(Root / "main.vs", "int main(){return 27;}\n");
		Write(Root / "veroscript-build.json", ApplicationConfig("main.vs").dump());
		B::FBuildRequest Request;
		Request.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices Services;
		Services.Application = A::CreateApplicationServices();
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FDiagnostic Error;
		B::FBuildResult Result;
		const auto Replan = [&]()
		{
			CheckBuild(B::FBuilder::Plan(Request, Services, Plan, Error), Error, "plan writer fixture");
		};
		Replan();
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "standard module writer");
		Run(Result, "application", 27);
		const auto Path = PathUtil::FromUtf8(Result.Targets.front().Artifacts.front().Path);
		struct FWriterState
		{
			int Mode = 0, Calls = 0, Prepared = 0;
			bool Cancel = false;
			fs::path StagingRoot;
		};
		auto State = std::make_shared<FWriterState>();
		const std::weak_ptr<FWriterState> Weak = State;
		Services.Owners = {State};
		Services.Identity = "test.module-writer/1";
		Services.bModulePackageWriterDeterministic = true;
		Request.CheckCancelled = [Weak]()
		{
			if (const auto Context = Weak.lock(); Context && Context->Cancel)
			{
				throw std::runtime_error("writer cancelled");
			}
		};
		Services.WriteModulePackage = [Weak, Metadata, Path](const auto& Context, B::FDiagnostic& Diagnostic)
		{
			const auto State = Weak.lock();
			Check(bool(State), "writer lost state after planning");
			++State->Calls;
			const auto StagedPath = PathUtil::FromUtf8(Context.OutputPath);
			State->StagingRoot = StagedPath.parent_path();
			Check(Context.Target == "application" && Path.parent_path() != StagedPath.parent_path(), "writer received a published path");
			Context.CheckCancelled();
			Context.TrackInput(PathUtil::ToUtf8(Metadata));
			if (State->Mode >= 1 && State->Mode <= 3)
			{
				Write(StagedPath, "partially written");
				if (State->Mode == 2)
				{
					throw std::runtime_error("writer exception");
				}
				if (State->Mode == 3)
				{
					State->Cancel = true;
				}
				Diagnostic = {"writer-fixture-failure", "partial module image", {}, {}};
				return false;
			}
			auto Options = Context.Options;
			const auto Text = Read(Metadata);
			Options.HostMetadata["test.provider"] = {Text.begin(), Text.end()};
			if (State->Mode == 4)
			{
				Options.PackageName = "wrong.application";
			}
			std::vector<std::uint8_t> Image;
			Check(BuildPackage(Context.Module, Options, Image, Diagnostic.Message), "host writer could not make a Core image");
			Write(StagedPath, std::string(Image.begin(), Image.end()));
			return true;
		};
		Services.Application.PreparePackage = [Weak](const FPackageData& Package, std::string& Failure)
		{
			const auto State = Weak.lock();
			Check(bool(State), "package provider lost state after planning");
			++State->Prepared;
			if (State->Mode == 5 || !Package.HostMetadata.count("test.provider"))
			{
				Failure = "provider declined the package";
				return false;
			}
			return true;
		};
		Replan();
		Services.Owners.clear();
		State.reset();
		Check(!Weak.expired(), "plan did not retain the writer and provider owner");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "publish host-written package");
		State = Weak.lock();
		Check(State->Calls == 1 && State->Prepared == 1, "writer or provider did not validate the staged application");
		Services.Owners = {State};
		Run(Result, "application", 27);
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "reuse deterministic writer image");
		Check(State->Calls == 1 && Result.Targets.front().Cached, "unchanged deterministic writer missed the build cache");
		Write(Metadata, "provider-2");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, Error), Error, "rebuild when writer input changes");
		Check(State->Calls == 2 && !Result.Targets.front().Cached, "writer's tracked input did not invalidate the build");
		const auto Published = Read(Path);
		A::FDiagnostic AppError;
		const auto App = A::FApplication::Open(PathUtil::ToUtf8(Path), Services.Application, AppError);
		A::FPreparedApplication Prepared;
		Check(App && App->Prepare(Prepared, AppError), "could not load published provider image: " + AppError.Message);
		const auto& HostMetadata = Prepared.Package->HostMetadata.at("test.provider");
		Check(std::string(HostMetadata.begin(), HostMetadata.end()) == "provider-2", "provider metadata was not preserved");
		Services.bModulePackageWriterDeterministic = false;
		Replan();
		for (const auto* Code : {"writer-fixture-failure", "module-package-writer", "module-package-writer",
		         "module-package-identity", "application-package"})
		{
			++State->Mode;
			const bool Succeeded = B::FBuilder::Execute(*Plan, Result, Error);
			State->Cancel = false;
			Check(!Succeeded && Error.Code == Code && Read(Path) == Published && !fs::exists(State->StagingRoot),
			    "writer failure, exception, cancellation or provider rejection did not preserve publication: " + Error.Code);
		}
	}
	std::string MinimalPeBinary(std::uint16_t Machine, std::string_view Tag)
	{
		std::string Bytes(256, '\0');
		Bytes[0] = 'M';
		Bytes[1] = 'Z';
		const std::uint32_t PeOffset = 64;
		Bytes[60] = static_cast<char>(PeOffset & 0xffu);
		Bytes[64] = 'P';
		Bytes[65] = 'E';
		Bytes[68] = static_cast<char>(Machine & 0xffu);
		Bytes[69] = static_cast<char>((Machine >> 8) & 0xffu);
		const std::uint16_t OptionalSize = 152;
		Bytes[84] = static_cast<char>(OptionalSize & 0xffu);
		Bytes[85] = static_cast<char>((OptionalSize >> 8) & 0xffu);
		const bool Wide = (Machine == 0x8664 || Machine == 0xaa64);
		const std::uint16_t Magic = Wide ? 0x20bu : 0x10bu;
		Bytes[88] = static_cast<char>(Magic & 0xffu);
		Bytes[89] = static_cast<char>((Magic >> 8) & 0xffu);
		const std::size_t DirOffset = 88 + (Wide ? 112 : 96);
		Bytes[DirOffset - 4] = 16; // NumberOfRvaAndSizes
		for (std::size_t I = 0; I < Tag.size() && 240 + I < Bytes.size(); ++I)
		{
			Bytes[240 + I] = Tag[I];
		}
		return Bytes;
	}
	std::string MinimalElfBinary(bool Wide, std::uint16_t Machine, std::string_view Tag)
	{
		std::string Bytes(192, '\0');
		Bytes[0] = 0x7f;
		Bytes[1] = 'E';
		Bytes[2] = 'L';
		Bytes[3] = 'F';
		Bytes[4] = Wide ? 2 : 1; // ELFCLASS
		Bytes[5] = 1;            // ELFDATA2LSB
		Bytes[6] = 1;            // EV_CURRENT
		Bytes[16] = 3;           // ET_DYN
		Bytes[18] = static_cast<char>(Machine & 0xffu);
		Bytes[19] = static_cast<char>((Machine >> 8) & 0xffu);
		Bytes[20] = 1; // EV_CURRENT
		if (Wide)
		{
			Bytes[32] = 64; // e_phoff
			Bytes[52] = 64; // e_ehsize
			Bytes[54] = 56; // e_phentsize
			Bytes[56] = 1;  // e_phnum
		}
		else
		{
			Bytes[28] = 52; // e_phoff
			Bytes[40] = 52; // e_ehsize
			Bytes[42] = 32; // e_phentsize
			Bytes[44] = 1;  // e_phnum
		}
		for (std::size_t I = 0; I < Tag.size() && 160 + I < Bytes.size(); ++I)
		{
			Bytes[160 + I] = Tag[I];
		}
		return Bytes;
	}
	std::string MinimalMachOBinary(std::uint32_t CpuType, std::string_view Tag)
	{
		std::string Bytes(128, '\0');
		const std::uint32_t Magic = 0xfeedfacfu;
		for (unsigned I = 0; I < 4; ++I)
		{
			Bytes[I] = static_cast<char>((Magic >> (I * 8)) & 0xffu);
			Bytes[4 + I] = static_cast<char>((CpuType >> (I * 8)) & 0xffu);
		}
		for (std::size_t I = 0; I < Tag.size() && 64 + I < Bytes.size(); ++I)
		{
			Bytes[64 + I] = Tag[I];
		}
		return Bytes;
	}
	std::string HostMinimalLauncher(std::string_view Tag)
	{
		const auto Host = J::parse(A::HostApplicationTargetJson());
		const auto Os = Host.at("os").get<std::string>();
		const auto Arch = Host.at("arch").get<std::string>();
		if (Os == "windows")
		{
			const std::uint16_t Machine = Arch == "arm64" ? 0xaa64u : Arch == "x86" ? 0x014cu : 0x8664u;
			return MinimalPeBinary(Machine, Tag);
		}
		if (Os == "linux")
		{
			const bool Wide = Arch != "x86" && Arch != "arm";
			const std::uint16_t Machine = Arch == "arm64" ? 183u : Arch == "x86" ? 3u : Arch == "riscv64" ? 243u : 62u;
			return MinimalElfBinary(Wide, Machine, Tag);
		}
		const std::uint32_t Cpu = Arch == "arm64" ? 0x0100000cu : 0x01000007u;
		return MinimalMachOBinary(Cpu, Tag);
	}
	void LauncherInputs(const fs::path& Root)
	{
		Write(Root / "main.vs", "int main() { return 0; }");
		const auto First = HostMinimalLauncher("first");
		const auto Second = HostMinimalLauncher("second");
		const auto Changed = HostMinimalLauncher("changed");
		Write(Root / "templates/first.bin", First);
		Write(Root / "templates/second.bin", Second);
		const J C = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"}, {"defaultTargets", {"bundle"}},
		    {"targets", {{"application", {{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "launcher.inputs"}, {"options", {{"version", "0.1.1"}}}, {"output", "app.vsapp"}}}, {"bundle", {{"kind", "bundle"}, {"application", {{"target", "application"}, {"output", "main"}}}, {"layout", "directory"}, {"launcher", {{"mode", "generated"}, {"output", "entry.bin"}}}, {"output", "app"}}}}}};
		Write(Root / "veroscript-build.json", C.dump());
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		S.Application = A::CreateApplicationServices();
		S.LauncherTemplate = PathUtil::ToUtf8(Root / "templates/first.bin");
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "first launcher plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "first launcher execution");
		Result = {};
		S.LauncherTemplate = PathUtil::ToUtf8(Root / "templates/second.bin");
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "replacement launcher plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "replacement launcher execution");
		bool Rebuilt = false;
		for (const auto& T : Result.Targets)
		{
			if (T.Id == "bundle")
			{
				Rebuilt = !T.Cached;
				std::ifstream I(PathUtil::FromUtf8(T.Artifacts.front().Path) / "entry.bin", std::ios::binary);
				const std::string Bytes{std::istreambuf_iterator<char>(I), std::istreambuf_iterator<char>()};
				Check(Bytes == Second, "changing launcher template reused a stale application bundle");
			}
		}
		Check(Rebuilt, "replacement launcher must invalidate bundle cache");
		Result = {};
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "frozen launcher plan");
		Write(Root / "templates/second.bin", Changed);
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "plan-stale", "launcher changes must invalidate a frozen plan");
	}
	void CrossTargetApplications(const fs::path& Root)
	{
		Write(Root / "main.vs", "int main() { return 47; }");
		auto Platform = J::parse(A::HostApplicationTargetJson());
		Platform["os"] = Platform.at("os") == "windows" ? "linux" : "windows";
		const J C = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", Platform},
		    {"defaultTargets", {"compiled-bundle", "source-bundle"}}, {"targets", {{"compiled", {{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "cross.compiled"}, {"options", {{"version", "0.1.1"}}}, {"output", "compiled.vsapp"}}}, {"source", {{"kind", "application"}, {"mode", "source"}, {"entry", "main.vs"}, {"packageName", "cross.source"}, {"options", {{"version", "0.1.1"}}}, {"output", "source.vsapp"}}}, {"compiled-bundle", {{"kind", "bundle"}, {"application", {{"target", "compiled"}, {"output", "main"}}}, {"output", "compiled.vsapp"}}}, {"source-bundle", {{"kind", "bundle"}, {"application", {{"target", "source"}, {"output", "main"}}}, {"output", "source.vsapp"}}}}}};
		Write(Root / "veroscript-build.json", C.dump());
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		S.Application = A::CreateApplicationServices();
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult Result;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "cross target application plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "cross target application packaging");
		auto Inspection = A::CreateApplicationServices();
		Inspection.ValidateTarget = [&](const std::string& Json, std::string&)
		{
			return J::parse(Json) == Platform;
		};
		std::string CompiledPath;
		for (const auto& T : Result.Targets)
		{
			for (const auto& Artifact : T.Artifacts)
			{
				if (T.Id == "compiled")
				{
					CompiledPath = Artifact.Path;
				}
				A::FDiagnostic Error;
				Check(!A::FApplication::Open(Artifact.Path, A::CreateApplicationServices(), Error) && Error.Code == "application-target",
				    "target packaging must not relax runtime host validation");
				const auto App = A::FApplication::Open(Artifact.Path, Inspection, Error);
				Check(App && J::parse(App->GetDescriptorJson()).at("platform") == Platform, "cross target application retains its declared platform");
			}
		}
		Result = {};
		auto Mismatch = C;
		Mismatch["platform"]["arch"] = "different-architecture";
		Mismatch["defaultTargets"] = {"compiled-bundle"};
		Mismatch["targets"]["compiled-bundle"]["application"] = CompiledPath;
		Write(Root / "veroscript-build.json", Mismatch.dump());
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "mismatched application plan");
		Check(!B::FBuilder::Execute(*Plan, Result, E) && E.Code == "application-target", "bundling must reject an application for a different target");
		auto Portable = C;
		Portable["platform"] = "portable";
		Portable["defaultTargets"] = {"compiled"};
		Write(Root / "veroscript-build.json", Portable.dump());
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "portable application plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "portable application packaging");
		CompiledPath = Result.Targets.front().Artifacts.front().Path;
		Result = {};
		auto Targeted = C;
		Targeted["defaultTargets"] = {"compiled-bundle"};
		Targeted["targets"]["compiled-bundle"]["application"] = CompiledPath;
		Write(Root / "veroscript-build.json", Targeted.dump());
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "targeted portable bundle plan");
		CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, "targeted portable bundle packaging");
		A::FDiagnostic Error;
		const auto App = A::FApplication::Open(Result.Targets.front().Artifacts.front().Path, Inspection, Error);
		Check(App && J::parse(App->GetDescriptorJson()).at("platform") == Platform, "targeted bundle must not retain a portable platform declaration");
	}
	void CrossTargetLayoutsAndMacOsApp(const fs::path& Root)
	{
		Write(Root / "main.vs", "int main() { return 0; }");
		Write(Root / "templates/linux-x86_64", MinimalElfBinary(true, 62, "lin64"));
		Write(Root / "templates/windows-x86_64.exe", MinimalPeBinary(0x8664, "win64"));
		Write(Root / "templates/macos-arm64", MinimalMachOBinary(0x0100000cu, "macarm"));
		Write(Root / "templates/macos-x86_64", MinimalMachOBinary(0x01000007u, "macx64"));

		auto LinuxTarget = J::parse(A::HostApplicationTargetJson());
		LinuxTarget["os"] = "linux";
		LinuxTarget["arch"] = "x86_64";
		LinuxTarget["environment"] = "gnu";

		auto WinTarget = LinuxTarget;
		WinTarget["os"] = "windows";
		WinTarget["arch"] = "x86_64";
		WinTarget["environment"] = "msvc";

		auto MacTarget = LinuxTarget;
		MacTarget["os"] = "macos";
		MacTarget["arch"] = "arm64";
		MacTarget["environment"] = "darwin";
		MacTarget["minimumVersions"] = {{"macos", "13.0"}};

		B::FServices S;
		S.Application = A::CreateApplicationServices();
		S.LauncherTemplates["linux-x86_64"] = PathUtil::ToUtf8(Root / "templates/linux-x86_64");
		S.LauncherTemplates["windows-x86_64"] = PathUtil::ToUtf8(Root / "templates/windows-x86_64.exe");
		S.LauncherTemplates["macos-arm64"] = PathUtil::ToUtf8(Root / "templates/macos-arm64");

		const auto RunForTarget = [&](const J& Platform, const std::string& Layout, const std::string& Output)
		{
			const J Config = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", Platform},
			    {"defaultTargets", {"bundle"}},
			    {"targets", {
			        {"app", {{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "cross.layout"}, {"options", {{"version", "1.2.3"}}}, {"output", "app.vsapp"}}},
			        {"bundle", {{"kind", "bundle"}, {"application", {{"target", "app"}, {"output", "main"}}}, {"layout", Layout}, {"launcher", {{"mode", "generated"}}}, {"output", Output}}}
			    }}};
			Write(Root / "veroscript-build.json", Config.dump());
			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Root);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FBuildResult Result;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, ("cross layout plan " + Layout).c_str());
			CheckBuild(B::FBuilder::Execute(*Plan, Result, E), E, ("cross layout execute " + Layout).c_str());
			return Result;
		};

		// 1. Linux directory & single-file: target-derived output dir prefix "linux-x86_64-..." and no ".exe" default launcher extension.
		{
			const auto Res = RunForTarget(LinuxTarget, "directory", "LinuxApp");
			const auto Dir = PathUtil::FromUtf8(Res.Targets.back().Artifacts.front().Path);
			Check(PathUtil::ToUtf8(Dir).find("linux-x86_64-") != std::string::npos, "output directory must use target-derived platform id");
			Check(fs::is_regular_file(Dir / "cross.layout"), "Linux default launcher must not have .exe suffix");
			Check(!fs::exists(Dir / "cross.layout.exe"), "Linux default launcher must not emit .exe");
		}
		{
			const auto Res = RunForTarget(LinuxTarget, "single-file", "LinuxSingle");
			const auto Exe = PathUtil::FromUtf8(Res.Targets.back().Artifacts.front().Path);
			std::vector<std::uint8_t> Payload;
			A::FDiagnostic E;
			Check(A::ReadExecutableApplication(PathUtil::ToUtf8(Exe), Payload, E), "ELF single-file payload must read back cleanly");
		}

		// 2. Windows directory: target-derived ".exe" default launcher extension.
		{
			const auto Res = RunForTarget(WinTarget, "directory", "WinApp");
			const auto Dir = PathUtil::FromUtf8(Res.Targets.back().Artifacts.front().Path);
			Check(PathUtil::ToUtf8(Dir).find("windows-x86_64-") != std::string::npos, "Windows output dir must use windows-x86_64 prefix");
			Check(fs::is_regular_file(Dir / "cross.layout.exe"), "Windows default launcher must have .exe suffix");
		}

		// 3. macOS .app layout: Contents/Info.plist, Contents/MacOS/<id>, Contents/Resources/VeroScriptApp/.
		{
			const auto Res = RunForTarget(MacTarget, "macos-app", "CrossApp.app");
			const auto AppDir = PathUtil::FromUtf8(Res.Targets.back().Artifacts.front().Path);
			Check(PathUtil::ToUtf8(AppDir).find("macos-arm64-") != std::string::npos, "macOS output dir must use macos-arm64 prefix");
			Check(fs::is_regular_file(AppDir / "Contents/Info.plist"), "macos-app must generate Contents/Info.plist");
			Check(fs::is_regular_file(AppDir / "Contents/MacOS/cross.layout"), "macos-app must place launcher in Contents/MacOS/");
			const auto InnerApp = AppDir / "Contents/Resources/VeroScriptApp";
			Check(fs::is_regular_file(InnerApp / "veroscript-app.json"), "macos-app must place inner payload in Contents/Resources/VeroScriptApp/");
			auto MacServices = A::CreateApplicationServices();
			MacServices.ValidateTarget = [&](const std::string& Json, std::string&)
			{
				return J::parse(Json) == MacTarget;
			};
			A::FDiagnostic E;
			const auto Opened = A::FApplication::Open(PathUtil::ToUtf8(InnerApp), MacServices, E);
			Check(bool(Opened), "macos-app inner payload must open and verify inventory");
			std::ifstream Plist(AppDir / "Contents/Info.plist");
			const std::string PlistText{std::istreambuf_iterator<char>(Plist), std::istreambuf_iterator<char>()};
			Check(PlistText.find("<string>cross.layout</string>") != std::string::npos &&
			          PlistText.find("<string>13.0</string>") != std::string::npos,
			    "Info.plist must contain bundle executable and minimum macOS version");
		}

		// 4. Negative checks: wrong arch template, macOS single-file, portable + native launcher.
		{
			auto BadServices = S;
			BadServices.LauncherTemplates["macos-arm64"] = PathUtil::ToUtf8(Root / "templates/macos-x86_64");
			const J Config = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", MacTarget},
			    {"defaultTargets", {"bundle"}},
			    {"targets", {
			        {"app", {{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "cross.layout"}, {"options", {{"version", "1.2.3"}}}, {"output", "app.vsapp"}}},
			        {"bundle", {{"kind", "bundle"}, {"application", {{"target", "app"}, {"output", "main"}}}, {"layout", "macos-app"}, {"launcher", {{"mode", "generated"}}}, {"output", "Bad.app"}}}
			    }}};
			Write(Root / "veroscript-build.json", Config.dump());
			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Root);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;
			Check(!B::FBuilder::Plan(Q, BadServices, Plan, E) && E.Code == "launcher-target", "wrong architecture Mach-O template must be rejected");
		}
		{
			const J Config = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", MacTarget},
			    {"defaultTargets", {"bundle"}},
			    {"targets", {
			        {"app", {{"kind", "application"}, {"entry", "main.vs"}, {"packageName", "cross.layout"}, {"options", {{"version", "1.2.3"}}}, {"output", "app.vsapp"}}},
			        {"bundle", {{"kind", "bundle"}, {"application", {{"target", "app"}, {"output", "main"}}}, {"layout", "single-file"}, {"launcher", {{"mode", "generated"}}}, {"output", "MacSingle"}}}
			    }}};
			Write(Root / "veroscript-build.json", Config.dump());
			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Root);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;
			Check(!B::FBuilder::Plan(Q, S, Plan, E) && E.Code == "executable-platform", "macOS single-file layout must be rejected");
		}
	}
	void ArchiveOnlyResourceRefresh(const fs::path& Root)
	{
		Write(Root / "shared.vs", "export int shared_value() { return 41; }\n");
		Write(Root / "main.vs", "import \"shared.vs\";\nint main() { return shared_value() + 1; }\n");
		const std::string PngV1 = "\x89PNG\r\n\x1a\nV1-IMAGE-BYTES";
		const std::string PngV2 = "\x89PNG\r\n\x1a\nV2-UPDATED-IMAGE-BYTES";
		Write(Root / "assets/hero.png", PngV1);

		const J Config = {
		    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
		    {"defaultTargets", {"app"}},
		    {"targets", {{"app", {
		        {"kind", "application"},
		        {"entry", "main.vs"},
		        {"packageName", "w14.resource.refresh"},
		        {"options", {{"version", "1.0.0"}}},
		        {"files", J::array({
		            J{{"from", "assets/hero.png"}, {"to", "resources/hero.png"}},
		            J{{"from", "shared.vs"}, {"to", "resources/shared.vs"}}
		        })},
		        {"output", "app.vsapp"}
		    }}}}};
		Write(Root / "veroscript-build.json", Config.dump());

		std::atomic<int> EmitCalls{0};
		B::FServices S;
		S.Application = A::CreateApplicationServices();
		S.Identity = "w14-deterministic-writer";
		S.bModulePackageWriterDeterministic = true;
		S.WriteModulePackage = [&](const B::FModulePackageWriteContext& Ctx, B::FDiagnostic& Diag)
		{
			++EmitCalls;
			std::vector<std::uint8_t> Bytes;
			if (!BuildPackage(Ctx.Module, Ctx.Options, Bytes, Diag.Message)) return false;
			std::ofstream Out(PathUtil::FromUtf8(Ctx.OutputPath), std::ios::binary | std::ios::trunc);
			return bool(Out.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size())));
		};

		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult ColdRes;
		const auto T0 = std::chrono::steady_clock::now();
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "w14 cold plan");
		CheckBuild(B::FBuilder::Execute(*Plan, ColdRes, E), E, "w14 cold execute");
		const auto ColdMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - T0).count();
		const auto& ColdTarget = ColdRes.Targets.front();
		Check(EmitCalls.load() == 1 && ColdTarget.ProgramEmitCount == 1 && !ColdTarget.ReusedProgramEntry &&
		          !ColdTarget.ProgramEntrySha256.empty(),
		    "cold build must emit program/entry.bin once");
		const std::string ColdEntrySha = ColdTarget.ProgramEntrySha256;
		ColdRes = {};

		// 1. Archive-only image byte change: must reuse program/entry.bin with 0 re-emits and updated resource bytes.
		Write(Root / "assets/hero.png", PngV2);
		B::FBuildResult IncRes;
		const auto T1 = std::chrono::steady_clock::now();
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "w14 resource-only plan");
		CheckBuild(B::FBuilder::Execute(*Plan, IncRes, E), E, "w14 resource-only execute");
		const auto IncMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - T1).count();
		const auto& IncTarget = IncRes.Targets.front();
		Check(EmitCalls.load() == 1 && IncTarget.ProgramEmitCount == 0 && IncTarget.ReusedProgramEntry &&
		          IncTarget.ProgramEntrySha256 == ColdEntrySha,
		    "files-only image change must reuse program/entry.bin with zero re-emits and identical digest");
		const std::string IncEntrySha = IncTarget.ProgramEntrySha256;
		const std::string IncAppPath = IncTarget.Artifacts.front().Path;

		// Independently open the incremental candidate and verify new image bytes + identical entry.bin vs clean build.
		A::FDiagnostic AppErr;
		{
			const auto IncApp = A::FApplication::Open(IncAppPath, A::CreateApplicationServices(), AppErr);
			Check(bool(IncApp), "incremental candidate must open and verify inventory");
			FArtifactData HeroData, EntryData;
			Check(IncApp->Read("resources/hero.png", HeroData, AppErr) &&
			          std::string(HeroData.Bytes.begin(), HeroData.Bytes.end()) == PngV2,
			    "independent candidate load must read updated hero.png bytes");
			Check(IncApp->Read("program/entry.bin", EntryData, AppErr) &&
			          A::ContentSha256(EntryData.Bytes) == ColdEntrySha,
			    "reused program/entry.bin digest must match original");
		}
		IncRes = {};

		// Paired clean build with V2 image into a separate output directory must produce identical program/entry.bin digest.
		B::FBuildRequest CleanQ = Q;
		CleanQ.OutputDirectory = PathUtil::ToUtf8(Root / "clean-dist");
		B::FBuildResult CleanRes;
		CheckBuild(B::FBuilder::Plan(CleanQ, S, Plan, E), E, "w14 paired clean plan");
		CheckBuild(B::FBuilder::Execute(*Plan, CleanRes, E), E, "w14 paired clean execute");
		Check(CleanRes.Targets.front().ProgramEntrySha256 == IncEntrySha,
		    "incremental candidate program/entry.bin digest must match paired clean build");
		Check(EmitCalls.load() == 2, "paired clean build emits once");
		CleanRes = {};

		// 2. Dual-purpose file change (shared.vs is both imported by compile AND in archive files): must trigger full re-emit.
		Write(Root / "shared.vs", "export int shared_value() { return 99; }\n");
		B::FBuildResult DualRes;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "w14 dual-purpose plan");
		CheckBuild(B::FBuilder::Execute(*Plan, DualRes, E), E, "w14 dual-purpose execute");
		const auto& DualTarget = DualRes.Targets.front();
		Check(EmitCalls.load() == 3 && DualTarget.ProgramEmitCount == 1 && !DualTarget.ReusedProgramEntry &&
		          DualTarget.ProgramEntrySha256 != ColdEntrySha,
		    "dual-purpose file change must invalidate program/entry.bin reuse and re-emit");
		const auto DualApp = A::FApplication::Open(DualTarget.Artifacts.front().Path, A::CreateApplicationServices(), AppErr);
		FArtifactData SharedData;
		Check(DualApp && DualApp->Read("resources/shared.vs", SharedData, AppErr) &&
		          std::string(SharedData.Bytes.begin(), SharedData.Bytes.end()).find("99") != std::string::npos,
		    "dual-purpose update must update both compiled program and archive file");

		std::cout << "W14 archive-only resource refresh: cold=" << ColdMs << "ms, incremental=" << IncMs
		          << "ms, entrySha256=" << IncEntrySha.substr(0, 16) << "\n";
	}
	void CompileReuseSessionSharing(const fs::path& Root)
	{
		Write(Root / "helper.vs", "export int helper_value() { return 21; }\n");
		Write(Root / "main.vs", "import \"helper.vs\";\nint main() { return helper_value() * 2; }\n");
		const J Config = {
		    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
		    {"defaultTargets", {"app"}},
		    {"targets", {{"app", {
		        {"kind", "application"},
		        {"entry", "main.vs"},
		        {"packageName", "w10.session.share"},
		        {"options", {{"version", "1.0.0"}}},
		        {"output", "app.vsapp"}
		    }}}}};
		Write(Root / "veroscript-build.json", Config.dump());

		auto Session = std::make_shared<FCompileReuseSession>();
		B::FServices S;
		S.Application = A::CreateApplicationServices();
		S.ReuseSession = Session;

		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "w10 inspect plan");

		// 1. InspectApplication populates the shared ReuseSession.
		B::FApplicationInspectionResult Inspected;
		CheckBuild(B::FBuilder::InspectApplication(*Plan, Inspected, E), E, "w10 inspect");
		Check(Inspected.Route == B::EApplicationInspectionRoute::Declarations &&
		          Inspected.Declarations.ReuseStatistics.PreparedPrograms == 1,
		    "InspectApplication must populate the shared compile reuse session");

		// 2. Final Execute with same bindings reuses PreparedProgram AND parsed modules from InspectApplication!
		B::FBuildResult Built;
		CheckBuild(B::FBuilder::Execute(*Plan, Built, E), E, "w10 execute reusing inspection");
		const auto& TargetRes = Built.Targets.front();
		Check(TargetRes.ReuseStatistics.ReusedPreparedPrograms == 1 &&
		          TargetRes.ReuseStatistics.PreparedPrograms == 0 &&
		          TargetRes.ReuseStatistics.ReusedParsedModules >= 2,
		    "final build must reuse prepared program and parsed modules from InspectApplication");

		// 3. Register a new host binding after inspection -> PreparedProgram safely re-prepares while parsed modules still reuse!
		FHostBindingRegistry HostBindings;
		std::string BindErr;
		Check(HostBindings.RegisterNative("host_ping", ENativeType::Int, {ENativeType::Int},
		          [](const FNativeCallContext&, FValue& OutReturn, std::string&) -> bool
		{
			OutReturn = std::int32_t(1);
			return true;
		}, nullptr, BindErr),
		    "register host binding for W10 test");
		auto S2 = S;
		S2.Compile.Bindings = &HostBindings;
		S2.Identity = "w10-with-host-bindings";
		B::FBuildRequest Q2 = Q;
		Q2.OutputDirectory = PathUtil::ToUtf8(Root / "dist-bound");
		CheckBuild(B::FBuilder::Plan(Q2, S2, Plan, E), E, "w10 bound plan");
		B::FBuildResult Built2;
		CheckBuild(B::FBuilder::Execute(*Plan, Built2, E), E, "w10 bound execute");
		const auto& TargetRes2 = Built2.Targets.front();
		Check(TargetRes2.ReuseStatistics.PreparedPrograms == 1 &&
		          TargetRes2.ReuseStatistics.ReusedPreparedPrograms == 0 &&
		          TargetRes2.ReuseStatistics.ReusedParsedModules >= 2,
		    "binding change must re-prepare declarations while still reusing parsed modules");
	}
	void ProgramEntryReuseCacheabilityAndProof(const fs::path& Root)
	{
		// BUILD-01: non-cacheable Types processor (direct & environment-registered),
		// legacy receipt invalidation, and deterministic processor generation-phase proof.
		struct FDynamicTypesProcessor final : ICompileProcessor
		{
			std::shared_ptr<std::atomic<int>> OutputValue;
			std::shared_ptr<std::atomic<int>> Calls;
			void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
			{
				if (Context.Phase != ECompileProcessingPhase::Types || Context.Event != ECompileProcessingEvent::Module)
				{
					return;
				}
				Calls->fetch_add(1);
				Output.AddDeclaration({Context.ModuleId, {}, {}, Context.Snapshot},
				    "struct Generated { static int value = " + std::to_string(OutputValue->load()) + "; };\n");
			}
		};

		const auto RunAppExitCode = [](const std::string& AppPath) -> int
		{
			A::FDiagnostic AppErr;
			const auto App = A::FApplication::Open(AppPath, A::CreateApplicationServices(), AppErr);
			Check(bool(App), "open built application: " + AppErr.Message);
			FArtifactData EntryBytes;
			Check(App->Read("program/entry.bin", EntryBytes, AppErr, {}, "application-image"),
			    "read program/entry.bin: " + AppErr.Message);
			FPackageData Package;
			std::string PkgErr;
			Check(ReadPackage(FByteView(EntryBytes.Bytes), Package, PkgErr), "decode package: " + PkgErr);
			std::ostringstream Out, Err;
			VeroScriptVm Vm(Out, std::cin, Err);
			std::string VmErr;
			Check(Vm.SetVmBackendFactory(VeroScript::Test::VmFactory(), VmErr), "attach test VM: " + VmErr);
			Check(Vm.Execute(*Package.Module, ERunMode::Script, {}, nullptr), "execute built app: " + Err.str());
			return Vm.GetProcessExitCode();
		};

		// 1. Direct non-cacheable Types processor: changing output 13 -> 28 and an archive resource
		// must NOT reuse stale program/entry.bin; both incremental and clean builds return 30.
		{
			const auto Dir = Root / "noncacheable-direct";
			Write(Dir / "main.vs", "int main() { return Generated::value + 2; }\n");
			Write(Dir / "assets/info.txt", "v1");
			const J Config = {
			    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
			    {"defaultTargets", {"app"}},
			    {"targets", {{"app", {
			        {"kind", "application"},
			        {"entry", "main.vs"},
			        {"packageName", "build01.noncacheable.direct"},
			        {"options", {{"version", "1.0.0"}}},
			        {"output", "app.vsapp"},
			        {"files", {{{"from", "assets"}, {"to", "resources/assets"}}}}
			    }}}}};
			Write(Dir / "veroscript-build.json", Config.dump());

			auto OutputValue = std::make_shared<std::atomic<int>>(13);
			auto Calls = std::make_shared<std::atomic<int>>(0);
			auto Registry = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Desc;
			Desc.ProcessorId = "build01.dynamic.types";
			Desc.Version = "1.0.0";
			Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
			Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
			Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, std::nullopt,
			    CompilePhaseMask(ECompileProcessingPhase::Types)});
			Desc.Cacheable = false;
			Desc.Factory = [OutputValue, Calls]()
			{
				auto P = std::make_unique<FDynamicTypesProcessor>();
				P->OutputValue = OutputValue;
				P->Calls = Calls;
				return P;
			};
			std::string RegErr;
			Check(Registry->Register(std::move(Desc), RegErr), "register non-cacheable processor: " + RegErr);
			Registry->Freeze();

			B::FServices S;
			S.Application = A::CreateApplicationServices();
			S.Compile.CompileProcessing.Registry = Registry;

			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Dir);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FBuildResult First;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "build01 direct plan 1");
			CheckBuild(B::FBuilder::Execute(*Plan, First, E), E, "build01 direct exec 1");
			const auto& T1 = First.Targets.front();
			Check(!T1.ReusedProgramEntry && Calls->load() >= 1, "first build must invoke non-cacheable processor");
			Check(RunAppExitCode(T1.Artifacts.front().Path) == 15, "first build must execute with value 13+2=15");
			const int CallsAfterFirst = Calls->load();
			const std::string FirstSha = T1.ProgramEntrySha256;
			First = {};

			// Change independent archive resource AND processor output 13 -> 28.
			Write(Dir / "assets/info.txt", "v2");
			OutputValue->store(28);
			B::FBuildResult Second;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "build01 direct plan 2");
			CheckBuild(B::FBuilder::Execute(*Plan, Second, E), E, "build01 direct exec 2");
			const auto& T2 = Second.Targets.front();
			Check(!T2.ReusedProgramEntry && Calls->load() > CallsAfterFirst && T2.ProgramEntrySha256 != FirstSha,
			    "non-cacheable processor must not reuse stale program/entry.bin");
			Check(RunAppExitCode(T2.Artifacts.front().Path) == 30, "incremental build must execute with updated value 28+2=30");
			const std::string SecondSha = T2.ProgramEntrySha256;
			Second = {};

			// Clean build in a separate output dir must match digest and exit code 30.
			B::FBuildRequest CleanQ = Q;
			CleanQ.OutputDirectory = PathUtil::ToUtf8(Dir / "clean-out");
			B::FBuildResult Clean;
			CheckBuild(B::FBuilder::Plan(CleanQ, S, Plan, E), E, "build01 direct clean plan");
			CheckBuild(B::FBuilder::Execute(*Plan, Clean, E), E, "build01 direct clean exec");
			Check(Clean.Targets.front().ProgramEntrySha256 == SecondSha &&
			          RunAppExitCode(Clean.Targets.front().Artifacts.front().Path) == 30,
			    "incremental build must match clean build for non-cacheable processor");
		}

		// 2. Environment-registered non-cacheable processor must also prevent program/entry.bin reuse.
		{
			const auto Dir = Root / "noncacheable-env";
			Write(Dir / "main.vs", "int main() { return Generated::value + 2; }\n");
			Write(Dir / "assets/info.txt", "v1");
			const J Config = {
			    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
			    {"defaultTargets", {"app"}},
			    {"targets", {{"app", {
			        {"kind", "application"},
			        {"entry", "main.vs"},
			        {"packageName", "build01.noncacheable.env"},
			        {"options", {{"version", "1.0.0"}}},
			        {"output", "app.vsapp"},
			        {"files", {{{"from", "assets"}, {"to", "resources/assets"}}}}
			    }}}}};
			Write(Dir / "veroscript-build.json", Config.dump());

			auto OutputValue = std::make_shared<std::atomic<int>>(13);
			auto Calls = std::make_shared<std::atomic<int>>(0);
			auto Registry = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Desc;
			Desc.ProcessorId = "build01.env.dynamic.types";
			Desc.Version = "1.0.0";
			Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
			Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
			Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, std::nullopt,
			    CompilePhaseMask(ECompileProcessingPhase::Types)});
			Desc.Cacheable = false;
			Desc.Factory = [OutputValue, Calls]()
			{
				auto P = std::make_unique<FDynamicTypesProcessor>();
				P->OutputValue = OutputValue;
				P->Calls = Calls;
				return P;
			};
			std::string RegErr;
			Check(Registry->Register(std::move(Desc), RegErr), "register env non-cacheable processor: " + RegErr);
			Registry->Freeze();

			FModuleEnvironmentDesc EnvDesc;
			EnvDesc.EntryOwnerId = "build01.env";
			EnvDesc.Scopes.push_back({EnvDesc.EntryOwnerId, {}, false});
			EnvDesc.CompileProcessing.Registry = Registry;
			std::string EnvErr;
			auto Env = FModuleEnvironment::Create(std::move(EnvDesc), EnvErr);
			Check(bool(Env), "create env for build01: " + EnvErr);

			B::FServices S;
			S.Application = A::CreateApplicationServices();
			S.Compile.ModuleEnvironment = Env;

			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Dir);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FBuildResult First;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "build01 env plan 1");
			CheckBuild(B::FBuilder::Execute(*Plan, First, E), E, "build01 env exec 1");
			Check(RunAppExitCode(First.Targets.front().Artifacts.front().Path) == 15, "env first build returns 15");
			First = {};

			Write(Dir / "assets/info.txt", "v2");
			OutputValue->store(28);
			B::FBuildResult Second;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "build01 env plan 2");
			CheckBuild(B::FBuilder::Execute(*Plan, Second, E), E, "build01 env exec 2");
			Check(!Second.Targets.front().ReusedProgramEntry &&
			          RunAppExitCode(Second.Targets.front().Artifacts.front().Path) == 30,
			    "env-registered non-cacheable processor must not reuse stale program/entry.bin");
		}

		// 3. Legacy receipt lacking full generation-phase proof (v1 format) must be invalidated,
		// while valid v2 receipts continue reusing program/entry.bin on pure-archive resource edits.
		{
			const auto Dir = Root / "legacy-receipt";
			Write(Dir / "main.vs", "int main() { return 42; }\n");
			Write(Dir / "assets/data.txt", "one");
			const J Config = {
			    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
			    {"defaultTargets", {"app"}},
			    {"targets", {{"app", {
			        {"kind", "application"},
			        {"entry", "main.vs"},
			        {"packageName", "build01.legacy.receipt"},
			        {"options", {{"version", "1.0.0"}}},
			        {"output", "app.vsapp"},
			        {"files", {{{"from", "assets"}, {"to", "resources/assets"}}}}
			    }}}}};
			Write(Dir / "veroscript-build.json", Config.dump());

			B::FServices S;
			S.Application = A::CreateApplicationServices();
			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Dir);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FBuildResult First;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "build01 legacy plan 1");
			CheckBuild(B::FBuilder::Execute(*Plan, First, E), E, "build01 legacy exec 1");
			const auto ReceiptPath = PathUtil::FromUtf8(First.Targets.front().Artifacts.front().Path).parent_path() / ".veroscript-build.json";
			Check(fs::exists(ReceiptPath), "receipt must exist");
			First = {};

			// Mutate receipt into legacy pre-0.6.1 format (strip proofVersion/includesGenerationPhases/programCacheable).
			J Legacy = J::parse(Read(ReceiptPath));
			Legacy.erase("programCacheable");
			Legacy["compileInputs"].erase("proofVersion");
			Legacy["compileInputs"].erase("includesGenerationPhases");
			Legacy["compileInputs"].erase("programCacheable");
			Legacy["compileInputs"].erase("cacheable");
			Legacy["compileInputs"].erase("complete");
			for (auto& FileEntry : Legacy["compileInputs"]["files"])
			{
				if (FileEntry.is_array() && FileEntry.size() > 3)
				{
					FileEntry.erase(3);
				}
			}
			Write(ReceiptPath, Legacy.dump());

			Write(Dir / "assets/data.txt", "two");
			B::FBuildResult AfterLegacy;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "build01 legacy plan 2");
			CheckBuild(B::FBuilder::Execute(*Plan, AfterLegacy, E), E, "build01 legacy exec 2");
			Check(!AfterLegacy.Targets.front().ReusedProgramEntry,
			    "legacy receipt lacking generation-phase proof must be invalidated");
			const std::string AfterLegacySha = AfterLegacy.Targets.front().ProgramEntrySha256;
			AfterLegacy = {};

			// Next pure-archive resource change must reuse program/entry.bin cleanly.
			Write(Dir / "assets/data.txt", "three");
			B::FBuildResult Reused;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "build01 legacy plan 3");
			CheckBuild(B::FBuilder::Execute(*Plan, Reused, E), E, "build01 legacy exec 3");
			Check(Reused.Targets.front().ReusedProgramEntry &&
			          Reused.Targets.front().ProgramEntrySha256 == AfterLegacySha,
			    "fresh v3 receipt must reuse program/entry.bin on pure-archive resource update");
			const J ReusedReceipt = J::parse(Read(ReceiptPath));
			Check(ReusedReceipt.at("compileInputs").value("proofVersion", std::uint32_t{0}) == CompileInputProofVersion &&
			          CompileInputProofVersion == 3u,
			    "fresh build receipt must record CompileInputProofVersion == 3");
		}
	}
	void BuildKeyCommonFieldsAndInvalidation(const fs::path& Root)
	{
		// U4: Verify common key field extraction produces byte-for-byte identical JSON and SHA-256 digests
		// compared to the pre-refactor inline key construction for identical inputs and cacheRevision.
		const J HostCompile = {
		    {"macros", J::array()},
		    {"overlays", J::array()},
		    {"processors", "proc-fp-1"},
		    {"processorConfiguration", "cfg-fp-1"},
		    {"constantLimits", {1000, 32, 64, 1024, 2048}},
		    {"processingOptions", {64, 4096, 4096, 128, 32, 0, J::array(), true}},
		    {"annotationLimits", {64, 4096, 8}},
		    {"modes", {true, false, true}},
		    {"annotations", J::array()},
		    {"scriptExtensions", J::object()},
		    {"scriptBindings", ""},
		    {"vmBackendPath", ""},
		    {"scriptRoots", J::array()}};
		const J Platform = {{"os", "windows"}, {"arch", "x64"}};
		const J CompilePaths = {J::array({"inc"}), J::array({"std"}), J::array({"DEF=1"}), J::array()};
		const J Config = {{"format", "veroscript-build"}, {"formatVersion", "0.1.1"}};
		const J Roots = {"/proj", "/proj/veroscript-build.json", "/proj/dist"};
		const J Order = {"app"};
		const J SourceScan = {J::array({".git", ".veroscript"}), J::array({".vs", ".vslib"})};
		const J Inputs = {{"/proj/main.vs", "abcd"}};
		const J Providers = J::object();
		const J Versions = J::object();

		for (const int Rev : {6, 7})
		{
			const J LegacyCompileKey = {{"cacheRevision", Rev}, {"profile", "release"}, {"platform", Platform},
			    {"packageWriter", {false, false}}, {"environment", "u4-env"}, {"core", VEROSCRIPT_CORE_IMPLEMENTATION_ID},
			    {"compilePaths", CompilePaths}, {"moduleEnvironment", "mod-fp-1"},
			    {"circular", false}, {"projectAccess", false}, {"hostCompile", HostCompile}};
			const J LegacyPlanIdentity = {{"cacheRevision", Rev}, {"config", Config}, {"profile", "release"}, {"platform", Platform},
			    {"roots", Roots}, {"order", Order}, {"sourceScan", SourceScan},
			    {"packageWriter", {false, false}}, {"applicationEnvironment", "app-fp-1"},
			    {"environment", "u4-env"}, {"core", VEROSCRIPT_CORE_IMPLEMENTATION_ID}, {"inputs", Inputs},
			    {"compilePaths", CompilePaths}, {"moduleEnvironment", "mod-fp-1"},
			    {"circular", false}, {"projectAccess", false}, {"hostCompile", HostCompile},
			    {"providers", Providers}, {"versions", Versions}, {"protection", ""}};

			J Common = {{"cacheRevision", Rev}, {"profile", "release"}, {"platform", Platform},
			    {"packageWriter", {false, false}}, {"environment", "u4-env"}, {"core", VEROSCRIPT_CORE_IMPLEMENTATION_ID},
			    {"compilePaths", CompilePaths}, {"moduleEnvironment", "mod-fp-1"},
			    {"circular", false}, {"projectAccess", false}, {"hostCompile", HostCompile}};
			const std::string RefactoredCompileBytes = Common.dump();
			J PlanFromCommon = Common;
			PlanFromCommon["config"] = Config;
			PlanFromCommon["roots"] = Roots;
			PlanFromCommon["order"] = Order;
			PlanFromCommon["sourceScan"] = SourceScan;
			PlanFromCommon["applicationEnvironment"] = "app-fp-1";
			PlanFromCommon["inputs"] = Inputs;
			PlanFromCommon["providers"] = Providers;
			PlanFromCommon["versions"] = Versions;
			PlanFromCommon["protection"] = "";
			const std::string RefactoredPlanBytes = PlanFromCommon.dump();

			Check(RefactoredCompileBytes == LegacyCompileKey.dump() &&
			          A::ContentSha256(RefactoredCompileBytes) == A::ContentSha256(LegacyCompileKey.dump()),
			    "U4 CompileEnvironmentKey serialized bytes and SHA-256 must match byte-for-byte");
			Check(RefactoredPlanBytes == LegacyPlanIdentity.dump() &&
			          A::ContentSha256(RefactoredPlanBytes) == A::ContentSha256(LegacyPlanIdentity.dump()),
			    "U4 Plan Identity serialized bytes and SHA-256 must match byte-for-byte");
		}

		// Verify live plan identity vs programCompileKey separation on archive-only vs compile-env changes.
		const auto Dir = Root / "live-keys";
		Write(Dir / "main.vs", "int main() { return 5; }\n");
		Write(Dir / "assets/tag.txt", "v1");
		const J BuildCfg = {
		    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
		    {"defaultTargets", {"app"}},
		    {"targets", {{"app", {
		        {"kind", "application"},
		        {"entry", "main.vs"},
		        {"packageName", "u4.keys"},
		        {"options", {{"version", "1.0.0"}}},
		        {"files", J::array({J{{"from", "assets/tag.txt"}, {"to", "resources/tag.txt"}}})},
		        {"output", "app.vsapp"}
		    }}}}};
		Write(Dir / "veroscript-build.json", BuildCfg.dump());
		B::FServices S;
		S.Application = A::CreateApplicationServices();
		S.Identity = "u4-live-1";
		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Dir);
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan1, Plan2, Plan3;
		B::FBuildResult Res1, Res2, Res3;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan1, E), E, "u4 plan 1");
		CheckBuild(B::FBuilder::Execute(*Plan1, Res1, E), E, "u4 exec 1");
		const auto ReceiptPath = PathUtil::FromUtf8(Res1.Targets.front().Artifacts.front().Path).parent_path() / ".veroscript-build.json";
		const std::string CompileKey1 = J::parse(Read(ReceiptPath)).at("programCompileKey").get<std::string>();
		const std::string PlanId1 = Plan1->GetIdentity();
		Res1 = {};

		// Archive-only change: Plan Identity changes, programCompileKey stays identical, program/entry.bin reuses.
		Write(Dir / "assets/tag.txt", "v2");
		CheckBuild(B::FBuilder::Plan(Q, S, Plan2, E), E, "u4 plan 2");
		CheckBuild(B::FBuilder::Execute(*Plan2, Res2, E), E, "u4 exec 2");
		const std::string CompileKey2 = J::parse(Read(ReceiptPath)).at("programCompileKey").get<std::string>();
		Check(Plan2->GetIdentity() != PlanId1 && CompileKey2 == CompileKey1 &&
		          Res2.Targets.front().ReusedProgramEntry && Res2.Targets.front().ProgramEmitCount == 0,
		    "U4 archive-only edit must change Plan Identity while keeping programCompileKey and reusing entry");
		Res2 = {};

		// Compile-environment change: both Plan Identity and programCompileKey change, forcing re-emit.
		S.Identity = "u4-live-2";
		CheckBuild(B::FBuilder::Plan(Q, S, Plan3, E), E, "u4 plan 3");
		CheckBuild(B::FBuilder::Execute(*Plan3, Res3, E), E, "u4 exec 3");
		const std::string CompileKey3 = J::parse(Read(ReceiptPath)).at("programCompileKey").get<std::string>();
		Check(Plan3->GetIdentity() != Plan2->GetIdentity() && CompileKey3 != CompileKey2 &&
		          !Res3.Targets.front().ReusedProgramEntry && Res3.Targets.front().ProgramEmitCount == 1,
		    "U4 compile-environment change must change both keys and invalidate program/entry.bin");
		std::cout << "[PASS] U4 common build key fields equivalence and invalidation\n";
	}
	void ExternalCssHotReloadReuse(const fs::path& Root)
	{
		const auto RunAppExitCode = [](const std::string& AppPath) -> int
		{
			std::ostringstream Out, Err;
			FStreamEngineHost Host(Out, Err);
			VeroScriptSession Session(Host);
			Test::Configure(Session);
			const auto Loaded = Session.LoadApplication(AppPath, A::CreateApplicationServices());
			Check(Loaded.bSuccess, "Y2 load built app: " + Loaded.Error.Message);
			const auto RunRes = Session.Run();
			Check(RunRes.bSuccess, "Y2 run built app: " + RunRes.Error.Message + Err.str());
			return RunRes.ExitCode;
		};

		// Y2 Part A (Pure Resource): Direct archive-packaged .vswcss (NOT read by any compile processor)
		// reuses program/entry.bin byte-for-byte with ProgramEmitCount == 0 while archive carries updated CSS.
		{
			const auto Dir = Root / "pure-resource";
			const auto CssPath = Dir / "styles/theme.vswcss";
			Write(Dir / "main.vs", "int main() { return 7; }\n");
			Write(CssPath, ".card { gap: 8px; }\n");
			const J Config = {
			    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
			    {"defaultTargets", {"app"}},
			    {"targets", {{"app", {
			        {"kind", "application"},
			        {"entry", "main.vs"},
			        {"packageName", "y2.pure.resource"},
			        {"options", {{"version", "1.0.0"}}},
			        {"files", J::array({J{{"from", "styles/theme.vswcss"}, {"to", "resources/theme.vswcss"}}})},
			        {"output", "app.vsapp"}
			    }}}}};
			Write(Dir / "veroscript-build.json", Config.dump());

			B::FServices S;
			S.Application = A::CreateApplicationServices();
			S.Identity = "y2-pure-resource";
			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Dir);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FBuildResult ColdRes;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 pure cold plan");
			CheckBuild(B::FBuilder::Execute(*Plan, ColdRes, E), E, "y2 pure cold exec");
			const std::string ColdSha = ColdRes.Targets.front().ProgramEntrySha256;
			const std::string ColdAppPath = ColdRes.Targets.front().Artifacts.front().Path;
			const auto ReceiptPath = PathUtil::FromUtf8(ColdAppPath).parent_path() / ".veroscript-build.json";
			A::FDiagnostic AppErr;
			std::vector<std::uint8_t> ColdEntryBytes;
			{
				const auto ColdApp = A::FApplication::Open(ColdAppPath, A::CreateApplicationServices(), AppErr);
				FArtifactData EntryData;
				Check(bool(ColdApp) && ColdApp->Read("program/entry.bin", EntryData, AppErr), "read pure cold entry.bin");
				ColdEntryBytes = EntryData.Bytes;
			}
			Check(RunAppExitCode(ColdAppPath) == 7, "Y2 pure cold app returns 7");
			ColdRes = {};

			Write(CssPath, ".card { gap: 24px; }\n");
			B::FBuildResult HotRes;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 pure hot plan");
			CheckBuild(B::FBuilder::Execute(*Plan, HotRes, E), E, "y2 pure hot exec");
			Check(HotRes.Targets.front().ReusedProgramEntry &&
			          HotRes.Targets.front().ProgramEmitCount == 0 &&
			          HotRes.Targets.front().ProgramEntrySha256 == ColdSha,
			    "Y2 pure resource edit must skip script recompile and reuse program/entry.bin");
			{
				const auto HotApp = A::FApplication::Open(HotRes.Targets.front().Artifacts.front().Path,
				    A::CreateApplicationServices(), AppErr);
				FArtifactData HotEntryBytes, HotCssBytes;
				Check(bool(HotApp) && HotApp->Read("program/entry.bin", HotEntryBytes, AppErr) &&
				          HotEntryBytes.Bytes == ColdEntryBytes,
				    "Y2 pure resource program/entry.bin bytes must remain byte-for-byte identical");
				Check(HotApp->Read("resources/theme.vswcss", HotCssBytes, AppErr) &&
				          std::string(HotCssBytes.Bytes.begin(), HotCssBytes.Bytes.end()).find("24px") != std::string::npos,
				    "Y2 pure resource archive must carry updated .vswcss content");
			}
			Check(RunAppExitCode(HotRes.Targets.front().Artifacts.front().Path) == 7, "Y2 pure hot app still returns 7");
			HotRes = {};

			// Also verify explicit RuntimeResourceReference proof updates BOTH Sha256 and Size (20 -> 21) on reuse,
			// whereas combining RuntimeResourceReference with ProcessorDependency invalidates reuse (compile dep wins).
			{
				Check(!IsPureRuntimeResourcePurposeMask(CompileInputPurposeMask(ECompileInputPurpose::Resource)),
				    "general Resource purpose must not be treated as pure runtime reference");
				Check(IsPureRuntimeResourcePurposeMask(CompileInputPurposeMask(ECompileInputPurpose::RuntimeResourceReference)),
				    "RuntimeResourceReference alone is a pure runtime reference");
				Check(!IsPureRuntimeResourcePurposeMask(
				          CompileInputPurposeMask(ECompileInputPurpose::RuntimeResourceReference) |
				          CompileInputPurposeMask(ECompileInputPurpose::ProcessorDependency)),
				    "merged RuntimeResourceReference | ProcessorDependency must prioritize compile dependency");

				Write(CssPath, ".card { gap: 8px; }\n");
				const std::string CssCanon = PathUtil::ToUtf8(fs::canonical(CssPath));
				const std::string CssSha20 = A::ContentSha256(Read(CssPath));
				J Receipt = J::parse(Read(ReceiptPath));
				Receipt["inputs"][CssCanon] = CssSha20;
				Receipt["compileInputs"]["files"].push_back(
				    {CssCanon, CssSha20, 20, CompileInputPurposeMask(ECompileInputPurpose::RuntimeResourceReference)});
				Receipt["compileInputs"]["resolutions"].push_back({CssCanon, CssCanon});
				Write(ReceiptPath, Receipt.dump());

				Write(CssPath, ".card { gap: 24px; }\n");
				const std::string CssSha21 = A::ContentSha256(Read(CssPath));
				B::FBuildResult RuntimeRefRes;
				CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 runtime ref plan");
				CheckBuild(B::FBuilder::Execute(*Plan, RuntimeRefRes, E), E, "y2 runtime ref exec");
				Check(RuntimeRefRes.Targets.front().ReusedProgramEntry &&
				          RuntimeRefRes.Targets.front().ProgramEmitCount == 0,
				    "RuntimeResourceReference edit must reuse program/entry.bin");
				Check(RuntimeRefRes.Targets.front().InputSnapshot.has_value(), "runtime ref snapshot present");
				bool FoundUpdated = false;
				for (const auto& F : RuntimeRefRes.Targets.front().InputSnapshot->Files)
				{
					if (PathUtil::Equal(F.PhysicalPath, CssCanon))
					{
						FoundUpdated = (F.Size == 21 && F.Sha256 == CssSha21 &&
						    F.PurposeMask == CompileInputPurposeMask(ECompileInputPurpose::RuntimeResourceReference));
					}
				}
				Check(FoundUpdated, "RuntimeResourceReference reuse must update both Sha256 and Size (20 -> 21)");
			}
			std::cout << "[PASS] Y2 pure resource hot reload skips script recompile\n";
		}

		// Y2 Part B (Processor-Generated, from CssProof.cpp): Cacheable Members processor reads .vswcss via
		// Context.ReadResource and generates int generated_resource(). Cold/incremental/clean must return 8, 24, 24,
		// record size 20 -> 21, handle equal-length edits, unchanged rebuilds, dual-purpose reads, deletion/error
		// preserving prior valid app, recovery, and 0.7.1 proofVersion=2 receipt invalidation.
		{
			struct FStyleFileProvider final : IResourceProvider
			{
				fs::path RootDir;
				bool Read(const FResourceRequest& Req, const FResourceWork&, FResourceData& Out, std::string& Err) const override
				{
					const auto Full = RootDir / PathUtil::FromUtf8(Req.Path);
					if (!fs::exists(Full))
					{
						Out.bExists = false;
						Err = "not found";
						return false;
					}
					std::ifstream In(Full, std::ios::binary);
					std::string Str((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
					Out.Bytes.assign(Str.begin(), Str.end());
					Out.PhysicalPath = PathUtil::ToUtf8(Full);
					Out.ContentIdentity = A::ContentSha256(Out.Bytes);
					Out.bExists = true;
					Err.clear();
					return true;
				}
			};

			struct FStyleResourceProcessor final : ICompileProcessor
			{
				std::string StylePath;
				std::shared_ptr<std::atomic<bool>> AlsoReadAsDependency;
				void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& O) override
				{
					if (Context.Phase != ECompileProcessingPhase::Members || Context.Event != ECompileProcessingEvent::Module)
					{
						return;
					}
					FResourceRequest Req;
					Req.ProviderId = "gui27.styles";
					Req.ModuleId = "app";
					Req.Group = "styles";
					Req.Path = StylePath;
					FResourceData Data;
					Check(Context.ReadResource && Context.ReadResource(Req, Data), "read style resource");
					if (AlsoReadAsDependency && AlsoReadAsDependency->load() && Context.ReadDependency)
					{
						std::string Content;
						Context.ReadDependency(Data.PhysicalPath, Content);
					}
					const std::string Text(Data.Bytes.begin(), Data.Bytes.end());
					if (Text.find("INVALID") != std::string::npos)
					{
						O.AddDeclaration({Context.ModuleId, "", "", Context.Snapshot}, "int generated_resource(){ return ???; }");
						return;
					}
					const auto GapPos = Text.find("gap:");
					const auto PxPos = GapPos == std::string::npos ? std::string::npos : Text.find("px", GapPos);
					std::string Value = "8";
					if (GapPos != std::string::npos && PxPos != std::string::npos)
					{
						Value = Text.substr(GapPos + 4, PxPos - (GapPos + 4));
						Value.erase(0, Value.find_first_not_of(" \t"));
						if (!Value.empty())
						{
							Value.erase(Value.find_last_not_of(" \t") + 1);
						}
					}
					O.AddDeclaration({Context.ModuleId, "", "", Context.Snapshot},
					    "int generated_resource(){return " + Value + ";}");
				}
			};

			const auto Dir = Root / "processor-generated";
			const auto CssPath = Dir / "styles/theme.vswcss";
			Write(Dir / "main.vs", "int main() { return generated_resource(); }\n");
			Write(CssPath, ".card { gap: 8px; }\n");

			const J Config = {
			    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
			    {"defaultTargets", {"app"}},
			    {"targets", {{"app", {
			        {"kind", "application"},
			        {"entry", "main.vs"},
			        {"packageName", "y2.processor.generated"},
			        {"options", {{"version", "1.0.0"}}},
			        {"files", J::array({J{{"from", "styles/theme.vswcss"}, {"to", "resources/theme.vswcss"}}})},
			        {"output", "app.vsapp"}
			    }}}}};
			Write(Dir / "veroscript-build.json", Config.dump());

			auto AlsoReadDep = std::make_shared<std::atomic<bool>>(false);
			auto Registry = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Desc;
			Desc.ProcessorId = "gui27.style.reader";
			Desc.Version = "1.0.0";
			Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
			Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
			Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, std::nullopt,
			    CompilePhaseMask(ECompileProcessingPhase::Members)});
			Desc.Cacheable = true;
			const std::string CssPathStr = "styles/theme.vswcss";
			Desc.Factory = [CssPathStr, AlsoReadDep]()
			{
				auto P = std::make_unique<FStyleResourceProcessor>();
				P->StylePath = CssPathStr;
				P->AlsoReadAsDependency = AlsoReadDep;
				return P;
			};
			std::string RegErr;
			Check(Registry->Register(std::move(Desc), RegErr), "register y2 style processor: " + RegErr);
			Registry->Freeze();

			auto Provider = std::make_shared<FStyleFileProvider>();
			Provider->RootDir = Dir;
			FModuleEnvironmentDesc EnvDesc;
			EnvDesc.EntryOwnerId = "gui27.app";
			EnvDesc.bStrictSources = false;
			EnvDesc.bAllowAmbientSearch = true;
			EnvDesc.Scopes.push_back({"gui27.styles", {}, false});
			EnvDesc.Scopes.push_back({"gui27.app", {"gui27.styles"}, false});
			FResourceProviderBinding Binding;
			Binding.Owner = Provider;
			Binding.Provider = Provider;
			Binding.Id = "gui27.styles";
			Binding.OwnerId = "gui27.styles";
			Binding.ContractIdentity = "gui27.styles/1.0";
			Binding.ModuleIds = {"app"};
			EnvDesc.Resources.push_back(std::move(Binding));
			std::string EnvErr;
			auto Env = FModuleEnvironment::Create(std::move(EnvDesc), EnvErr);
			Check(bool(Env), "create y2 module env: " + EnvErr);

			B::FServices S;
			S.Application = A::CreateApplicationServices();
			S.Identity = "y2-css-generated";
			S.Compile.ModuleEnvironment = Env;
			S.Compile.CompileProcessing.Registry = Registry;

			B::FBuildRequest Q;
			Q.ProjectRoot = PathUtil::ToUtf8(Dir);
			B::FDiagnostic E;
			std::shared_ptr<const B::FBuildPlan> Plan;

			const auto FindCssInput = [&](const B::FTargetResult& Target) -> const FCompileFileInput*
			{
				if (!Target.InputSnapshot) return nullptr;
				const std::string Canon = PathUtil::ToUtf8(fs::canonical(CssPath));
				for (const auto& F : Target.InputSnapshot->Files)
				{
					if (PathUtil::Equal(F.PhysicalPath, Canon))
					{
						return &F;
					}
				}
				return nullptr;
			};

			// 1. Cold build (8px, 20 bytes) -> VM returns 8.
			B::FBuildResult ColdRes;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen cold plan");
			CheckBuild(B::FBuilder::Execute(*Plan, ColdRes, E), E, "y2 gen cold exec");
			const auto& ColdT = ColdRes.Targets.front();
			const std::string ColdSha = ColdT.ProgramEntrySha256;
			const std::string AppPath = ColdT.Artifacts.front().Path;
			const auto ReceiptPath = PathUtil::FromUtf8(AppPath).parent_path() / ".veroscript-build.json";
			const auto* ColdCss = FindCssInput(ColdT);
			Check(ColdCss != nullptr && ColdCss->Size == 20 && ColdCss->Sha256 == A::ContentSha256(Read(CssPath)) &&
			          (ColdCss->PurposeMask & CompileInputPurposeMask(ECompileInputPurpose::Resource)) != 0 &&
			          (ColdCss->PurposeMask & CompileInputPurposeMask(ECompileInputPurpose::ProcessorDependency)) != 0 &&
			          !IsPureRuntimeResourcePurposeMask(ColdCss->PurposeMask),
			    "Y2 cold snapshot must record 20-byte CSS with Resource | ProcessorDependency purpose");
			Check(RunAppExitCode(AppPath) == 8, "Y2 cold generated app must return 8");
			ColdRes = {};

			// 2. Incremental build (24px, 21 bytes) -> MUST recompile, VM returns 24, size 20 -> 21.
			Write(CssPath, ".card { gap: 24px; }\n");
			B::FBuildResult HotRes;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen hot plan");
			CheckBuild(B::FBuilder::Execute(*Plan, HotRes, E), E, "y2 gen hot exec");
			const auto& HotT = HotRes.Targets.front();
			const auto* HotCss = FindCssInput(HotT);
			Check(!HotT.ReusedProgramEntry && HotT.ProgramEmitCount == 1 && HotT.ProgramEntrySha256 != ColdSha,
			    "Y2 processor-generated CSS edit must invalidate program/entry.bin and recompile");
			Check(HotCss != nullptr && HotCss->Size == 21 && HotCss->Sha256 == A::ContentSha256(Read(CssPath)),
			    "Y2 incremental snapshot must update CSS size (20 -> 21) and digest");
			Check(RunAppExitCode(AppPath) == 24, "Y2 incremental generated app must return 24");
			const std::string HotSha = HotT.ProgramEntrySha256;
			HotRes = {};

			// 3. Independent clean rebuild -> VM returns 24 and matches incremental entry digest.
			{
				B::FServices FreshServices = S;
				FreshServices.Identity += "-fresh";
				B::FBuildRequest FreshQ = Q;
				FreshQ.OutputDirectory = PathUtil::ToUtf8(Dir / "clean-out");
				B::FBuildResult FreshRes;
				CheckBuild(B::FBuilder::Plan(FreshQ, FreshServices, Plan, E), E, "y2 gen fresh plan");
				CheckBuild(B::FBuilder::Execute(*Plan, FreshRes, E), E, "y2 gen fresh exec");
				Check(RunAppExitCode(FreshRes.Targets.front().Artifacts.front().Path) == 24 &&
				          FreshRes.Targets.front().ProgramEntrySha256 == HotSha,
				    "Y2 independent clean rebuild must return 24 and match incremental digest");
			}

			// 4. Unchanged repeated build -> reuses program/entry.bin (emit == 0), VM returns 24.
			{
				B::FBuildResult RepeatRes;
				CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen repeat plan");
				CheckBuild(B::FBuilder::Execute(*Plan, RepeatRes, E), E, "y2 gen repeat exec");
				Check(RepeatRes.Targets.front().ReusedProgramEntry &&
				          RepeatRes.Targets.front().ProgramEmitCount == 0 &&
				          RepeatRes.Targets.front().ProgramEntrySha256 == HotSha &&
				          RunAppExitCode(AppPath) == 24,
				    "Y2 unchanged repeated build must reuse program/entry.bin and return 24");
			}

			// 5. Equal-length edit (24px -> 16px, both 21 bytes) -> must invalidate and return 16.
			Write(CssPath, ".card { gap: 16px; }\n");
			Check(fs::file_size(CssPath) == 21, "equal-length edit keeps 21 bytes");
			{
				B::FBuildResult EqRes;
				CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen eqlen plan");
				CheckBuild(B::FBuilder::Execute(*Plan, EqRes, E), E, "y2 gen eqlen exec");
				const auto& EqT = EqRes.Targets.front();
				const auto* EqCss = FindCssInput(EqT);
				Check(!EqT.ReusedProgramEntry && EqT.ProgramEmitCount == 1 && EqT.ProgramEntrySha256 != HotSha &&
				          EqCss != nullptr && EqCss->Size == 21 && EqCss->Sha256 == A::ContentSha256(Read(CssPath)) &&
				          RunAppExitCode(AppPath) == 16,
				    "Y2 equal-length CSS edit must invalidate, update digest, and return 16");
			}

			// 6. Dual-purpose same-path read (Context.ReadResource + Context.ReadDependency) merges purposes and invalidates.
			AlsoReadDep->store(true);
			Write(CssPath, ".card { gap: 19px; }\n");
			{
				B::FBuildResult DualRes;
				CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen dual plan");
				CheckBuild(B::FBuilder::Execute(*Plan, DualRes, E), E, "y2 gen dual exec");
				const auto* DualCss = FindCssInput(DualRes.Targets.front());
				Check(!DualRes.Targets.front().ReusedProgramEntry &&
				          DualCss != nullptr &&
				          (DualCss->PurposeMask & CompileInputPurposeMask(ECompileInputPurpose::Resource)) != 0 &&
				          (DualCss->PurposeMask & CompileInputPurposeMask(ECompileInputPurpose::ProcessorDependency)) != 0 &&
				          RunAppExitCode(AppPath) == 19,
				    "Y2 dual-purpose Resource+Dependency read must merge purposes and return 19");
			}
			AlsoReadDep->store(false);

			// 7. Bad content / forced failure must NOT replace previous valid app (still returns 19).
			Write(CssPath, "INVALID CSS CONTENT\n");
			{
				B::FBuildResult BadRes;
				CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen bad plan");
				Check(!B::FBuilder::Execute(*Plan, BadRes, E), "Y2 invalid generated code must fail build");
				Check(RunAppExitCode(AppPath) == 19, "Y2 failed build must preserve previous valid application");
			}

			// 8. Deleted resource must fail plan/build and preserve previous valid app (still returns 19).
			fs::remove(CssPath);
			{
				std::shared_ptr<const B::FBuildPlan> MissingPlan;
				Check(!B::FBuilder::Plan(Q, S, MissingPlan, E), "Y2 deleted packaged resource must fail planning");
				Check(RunAppExitCode(AppPath) == 19, "Y2 deleted resource failure must preserve previous valid application");
			}

			// 9. Recovery after failure -> build succeeds and VM returns 32.
			Write(CssPath, ".card { gap: 32px; }\n");
			{
				B::FBuildResult RecoverRes;
				CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen recover plan");
				CheckBuild(B::FBuilder::Execute(*Plan, RecoverRes, E), E, "y2 gen recover exec");
				Check(!RecoverRes.Targets.front().ReusedProgramEntry && RunAppExitCode(AppPath) == 32,
				    "Y2 recovery after failure must rebuild and return 32");
			}

			// 10. Loading 0.7.1 frozen proofVersion=2 receipt (with PurposeMask=16) must safely invalidate and rebuild with v3.
			{
				J LegacyV2 = J::parse(Read(ReceiptPath));
				LegacyV2["compileInputs"]["proofVersion"] = 2;
				for (auto& FileEntry : LegacyV2["compileInputs"]["files"])
				{
					if (FileEntry.is_array() && FileEntry.size() >= 4 &&
					    FileEntry.at(0).get<std::string>().find("vswcss") != std::string::npos)
					{
						FileEntry[3] = CompileInputPurposeMask(ECompileInputPurpose::Resource);
					}
				}
				Write(ReceiptPath, LegacyV2.dump());

				B::FBuildResult AfterV2;
				CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "y2 gen legacy v2 plan");
				CheckBuild(B::FBuilder::Execute(*Plan, AfterV2, E), E, "y2 gen legacy v2 exec");
				const J RebuiltReceipt = J::parse(Read(ReceiptPath));
				Check(!AfterV2.Targets.front().ReusedProgramEntry &&
				          AfterV2.Targets.front().ProgramEmitCount == 1 &&
				          RebuiltReceipt.at("compileInputs").value("proofVersion", std::uint32_t{0}) == 3u &&
				          RunAppExitCode(AppPath) == 32,
				    "Y2 frozen 0.7.1 proofVersion=2 receipt must safely invalidate and rebuild as proofVersion=3");
			}
			std::cout << "[PASS] Y2 processor-generated resource invalidation (8/24/24, 20->21, eq-len, dual, failure/recovery, v2->v3)\n";
		}
	}

	void Up07J14CatalogDigestAndLightweightPlanVerification(const fs::path& Root)
	{
		fs::create_directories(Root / "src");
		fs::create_directories(Root / "extra");
		Write(Root / "src/main.vs", "int main() { return j14_host_value(); }\n");
		Write(Root / "veroscript-build.json", J{
		    {"format", "veroscript-build"},
		    {"formatVersion", "0.1.1"},
		    {"defaultTargets", {"app"}},
		    {"profiles", {{"release", J::object()}}},
		    {"targets", {
		        {"app", {
		            {"kind", "application"},
		            {"mode", "compiled"},
		            {"entry", "src/main.vs"},
		            {"output", "app.vsapp"},
		            {"packageName", "j14.app"},
		            {"packageVersion", "1"},
		            {"options", {{"version", "1.0.0"}}},
		        }},
		    }},
		}.dump(2));

		int StateA = 41;
		int StateB = 99;
		auto HostFn = [](const FNativeCallContext& Ctx, FValue& Out, std::string&)
		{
			const auto* Value = static_cast<const int*>(Ctx.UserData);
			Out = Value ? *Value : 0;
			return true;
		};

		FHostBindingRegistry Reg1;
		std::string RegError;
		Check(Reg1.RegisterNative("j14_host_value", ENativeType::Int, {}, HostFn, &StateA, RegError),
		    "J14 register Reg1 native: " + RegError);
		const auto Snap1 = Reg1.CreateRuntimeSnapshot();

		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		S.Identity = "j14-host-v1";
		S.Compile.Bindings = Snap1.get();
		S.Owners = {Snap1};

		// 1. Multiple plans on the same runtime snapshot compute catalog digest exactly once.
		const auto DigestBefore = GetHostBindingCatalogDigestStatistics();
		std::shared_ptr<const B::FBuildPlan> Plan1, Plan2, Plan3;
		B::FDiagnostic E;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan1, E), E, "j14 plan 1");
		CheckBuild(B::FBuilder::Plan(Q, S, Plan2, E), E, "j14 plan 2");
		CheckBuild(B::FBuilder::Plan(Q, S, Plan3, E), E, "j14 plan 3");
		Check(Plan1->GetIdentity() == Plan2->GetIdentity() && Plan2->GetIdentity() == Plan3->GetIdentity(),
		    "J14 identical snapshot plans must have identical identity");
		const auto DigestAfter = GetHostBindingCatalogDigestStatistics();
		Check(DigestAfter.SnapshotDigestComputes == DigestBefore.SnapshotDigestComputes + 1 &&
		          DigestAfter.SnapshotDigestHits >= DigestBefore.SnapshotDigestHits + 2,
		    "J14 repeated planning on the same snapshot must compute catalog digest only once");

		// 2. Execute, InspectApplication, and CanReuseApplicationInspection use lightweight VerifyPlanCurrent without full re-plan.
		const auto VerifyBefore = B::Detail::GetBuildPlanVerificationStatistics();
		B::FBuildResult ExecRes;
		CheckBuild(B::FBuilder::Execute(*Plan1, ExecRes, E), E, "j14 execute");
		B::FApplicationInspectionResult InspRes;
		CheckBuild(B::FBuilder::InspectApplication(*Plan1, InspRes, E), E, "j14 inspect");
		Check(InspRes.Route == B::EApplicationInspectionRoute::Declarations && InspRes.Declarations.InputSnapshot.has_value(),
		    "J14 inspection should take declaration route");
		Check(B::FBuilder::CanReuseApplicationInspection(*Plan1, InspRes.PlanIdentity, *InspRes.Declarations.InputSnapshot),
		    "J14 inspection reuse should succeed on unchanged plan");
		const auto VerifyAfter = B::Detail::GetBuildPlanVerificationStatistics();
		Check(VerifyAfter.VerifyCurrentHits >= VerifyBefore.VerifyCurrentHits + 3 &&
		          VerifyAfter.FullPlanCalls == VerifyBefore.FullPlanCalls,
		    "J14 unchanged Execute/Inspect/CanReuse must hit VerifyPlanCurrent without full re-plan");

		// 3. Another FHostBindingRegistry instance with identical revision and identical catalog JSON is rejected by default.
		FHostBindingRegistry Reg2;
		Check(Reg2.RegisterNative("j14_host_value", ENativeType::Int, {}, HostFn, &StateB, RegError),
		    "J14 register Reg2 native: " + RegError);
		Check(Reg2.GetRevision() == Reg1.GetRevision(), "J14 Reg1 and Reg2 should share the same process-local revision");
		const auto Snap2 = Reg2.CreateRuntimeSnapshot();
		B::FServices SOtherInstance = S;
		SOtherInstance.Compile.Bindings = Snap2.get();
		SOtherInstance.Owners = {Snap2};
		const auto CrossInstanceVerify = B::Detail::VerifyPlanCurrent(*Plan1, Q, SOtherInstance);
		Check(CrossInstanceVerify.Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
		    "J14 another binding instance with identical revision and JSON must be rejected");
		Check(InspRes.Declarations.PreparedProgram &&
		          InspRes.Declarations.PreparedProgram->MatchesHost(nullptr, Snap1.get()) &&
		          !InspRes.Declarations.PreparedProgram->MatchesHost(nullptr, Snap2.get()),
		    "J14 CompilePrepared/MatchesHost must still enforce strict host binding match");

		// 4. Replacing callback UserData in-place with identical catalog JSON & revision invalidates plan.
		class FMutableUserDataCatalog final : public IHostBindingCatalog
		{
		public:
			explicit FMutableUserDataCatalog(const IHostBindingCatalog& Base)
				: Natives(Base.GetNativeFunctions()), Functions(Base.GetFunctions()), Types(Base.GetTypes()), Rev(Base.GetRevision()) {}
			const std::vector<FNativeFunction>& GetNativeFunctions() const override { return Natives; }
			std::uint64_t GetRevision() const noexcept override { return Rev; }
			const std::vector<FHostFunctionDesc>& GetFunctions() const override { return Functions; }
			const std::vector<FHostTypeDesc>& GetTypes() const override { return Types; }
			const FHostFunctionDesc* FindFunction(std::string_view Name) const override
			{
				for (const auto& F : Functions) if (F.Name == Name) return &F;
				return nullptr;
			}
			const FHostTypeDesc* FindType(std::string_view) const override { return nullptr; }
			const FHostTypeDesc* FindType(FHostTypeId) const override { return nullptr; }
			std::vector<FNativeFunction> Natives;
			std::vector<FHostFunctionDesc> Functions;
			std::vector<FHostTypeDesc> Types;
			std::uint64_t Rev = 0;
		};
		auto CustomCatalog = std::make_shared<FMutableUserDataCatalog>(*Snap1);
		B::FServices SCustom = S;
		SCustom.Compile.Bindings = CustomCatalog.get();
		SCustom.Owners = {CustomCatalog};
		std::shared_ptr<const B::FBuildPlan> CustomPlan;
		CheckBuild(B::FBuilder::Plan(Q, SCustom, CustomPlan, E), E, "j14 custom catalog plan");
		CustomCatalog->Natives[0].UserData = &StateB;
		Check(B::Detail::VerifyPlanCurrent(*CustomPlan, Q, SCustom).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
		    "J14 replacing callback UserData with identical JSON/revision must stale VerifyPlanCurrent");
		B::FBuildResult CustomExec;
		Check(!B::FBuilder::Execute(*CustomPlan, CustomExec, E) && E.Code == "plan-stale",
		    "J14 Execute must fail with plan-stale when callback UserData changed");

		// 5. InvalidateRuntimeBindings on mutable registry (even with empty Services.Identity) invalidates plan.
		{
			B::FServices SMutable;
			SMutable.Compile.Bindings = &Reg1;
			std::shared_ptr<const B::FBuildPlan> MutablePlan;
			CheckBuild(B::FBuilder::Plan(Q, SMutable, MutablePlan, E), E, "j14 mutable plan");
			Reg1.InvalidateRuntimeBindings();
			Check(B::Detail::VerifyPlanCurrent(*MutablePlan, Q, SMutable).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 InvalidateRuntimeBindings must stale VerifyPlanCurrent");
			B::FBuildResult MutableExec;
			Check(!B::FBuilder::Execute(*MutablePlan, MutableExec, E) && E.Code == "plan-stale",
			    "J14 Execute must reject plan after InvalidateRuntimeBindings");
		}

		// 6. Normalized input collector checks: output dir default vs explicit, services, limits, overlays, search roots, missing candidate.
		{
			auto QExplicitOut = Q;
			QExplicitOut.OutputDirectory = PathUtil::ToUtf8(Root / "dist");
			Check(B::Detail::VerifyPlanCurrent(*Plan1, QExplicitOut, S).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 switching default vs explicit outputDirectory must stale plan");

			auto SIdentity = S;
			SIdentity.Identity = "j14-host-v2";
			Check(B::Detail::VerifyPlanCurrent(*Plan1, Q, SIdentity).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 changing Services.Identity must stale plan");

			auto QLimits = Q;
			QLimits.Limits.Content.MaxFileBytes -= 1;
			Check(B::Detail::VerifyPlanCurrent(*Plan1, QLimits, S).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 changing Limits must stale plan");

			auto SOverlay = S;
			SOverlay.Compile.SourceOverlays.push_back({PathUtil::ToUtf8(Root / "src/main.vs"), "int main() { return 1; }\n"});
			Check(B::Detail::VerifyPlanCurrent(*Plan1, Q, SOverlay).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 adding SourceOverlay must stale plan");

			const std::string ExtraRoot = PathUtil::ToUtf8(Root / "extra");
			auto SSearchRoot = S;
			SSearchRoot.Compile.ImportPaths.push_back(ExtraRoot);
			Check(B::Detail::VerifyPlanCurrent(*Plan1, Q, SSearchRoot).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 adding search root must stale plan");

			// Plan with extra search root, then add/remove a source file inside it.
			std::shared_ptr<const B::FBuildPlan> SearchPlan;
			CheckBuild(B::FBuilder::Plan(Q, SSearchRoot, SearchPlan, E), E, "j14 search root plan");
			Write(Root / "extra/helper.vs", "int helper() { return 1; }\n");
			Check(B::Detail::VerifyPlanCurrent(*SearchPlan, Q, SSearchRoot).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 adding file in search root must stale plan");
			fs::remove(Root / "extra/helper.vs");
			Check(B::Detail::VerifyPlanCurrent(*SearchPlan, Q, SSearchRoot).Status == B::Detail::FPlanVerificationResult::EStatus::Current,
			    "J14 restoring search root inventory must match plan again");

			// Missing candidate proof: creating previously absent veroscript-project.json stales plan.
			Write(Root / "veroscript-project.json", "{\"format\":\"veroscript-project\",\"formatVersion\":\"0.1.1\",\"name\":\"j14\",\"version\":\"1.0.0\"}");
			Check(B::Detail::VerifyPlanCurrent(*Plan1, Q, S).Status == B::Detail::FPlanVerificationResult::EStatus::Stale,
			    "J14 creating previously missing veroscript-project.json must stale plan");
			fs::remove(Root / "veroscript-project.json");
		}

		// 7. Mid-flight binding invalidation before commit must fail with plan-stale and preserve previous output.
		{
			const auto AppPath = PathUtil::FromUtf8(ExecRes.Targets.front().Artifacts.front().Path);
			ExecRes = {};
			const auto PreviousBytes = Read(AppPath);
			FHostBindingRegistry RegMid;
			Check(RegMid.RegisterNative("j14_host_value", ENativeType::Int, {}, HostFn, &StateA, RegError), "J14 RegMid");
			B::FServices SMid;
			SMid.Identity = "j14-midflight";
			SMid.Compile.Bindings = &RegMid;
			SMid.WriteModulePackage = [&](const B::FModulePackageWriteContext& Ctx, B::FDiagnostic& Diag)
			{
				RegMid.InvalidateRuntimeBindings();
				std::vector<std::uint8_t> Bytes;
				if (!BuildPackage(Ctx.Module, Ctx.Options, Bytes, Diag.Message)) return false;
				Write(PathUtil::FromUtf8(Ctx.OutputPath), std::string(Bytes.begin(), Bytes.end()));
				return true;
			};
			std::shared_ptr<const B::FBuildPlan> MidPlan;
			CheckBuild(B::FBuilder::Plan(Q, SMid, MidPlan, E), E, "j14 midflight plan");
			B::FBuildResult MidRes;
			const bool MidOk = B::FBuilder::Execute(*MidPlan, MidRes, E);
			Check(!MidOk && E.Code == "plan-stale" && Read(AppPath) == PreviousBytes,
			    "J14 mid-flight binding invalidation before commit must fail with plan-stale and preserve previous output (ok=" +
			        std::to_string(MidOk) + ", code=" + E.Code + ", msg=" + E.Message + ")");
		}

		// 8. Symlink retargeting inside search root (best-effort when OS permits symlink creation).
		{
			const auto Target1 = Root / "symlink-target-1";
			const auto Target2 = Root / "symlink-target-2";
			fs::create_directories(Target1);
			fs::create_directories(Target2);
			Write(Target1 / "link_a.vs", "int link_val() { return 1; }\n");
			Write(Target2 / "link_b.vs", "int link_val() { return 2; }\n");
			const auto LinkPath = Root / "src/linked_dir";
			std::error_code LinkErr;
			fs::create_directory_symlink(Target1, LinkPath, LinkErr);
			if (!LinkErr)
			{
				std::shared_ptr<const B::FBuildPlan> LinkPlan;
				CheckBuild(B::FBuilder::Plan(Q, S, LinkPlan, E), E, "j14 symlink plan");
				fs::remove(LinkPath, LinkErr);
				fs::create_directory_symlink(Target2, LinkPath, LinkErr);
				if (!LinkErr)
				{
					// Symlink directories are skipped during scan; direct physical symlink input must be rejected.
					const auto LinkRootStr = PathUtil::ToUtf8(LinkPath);
					auto SLinkRoot = S;
					SLinkRoot.Compile.ImportPaths.push_back(LinkRootStr);
					std::shared_ptr<const B::FBuildPlan> BadLinkPlan;
					Check(!B::FBuilder::Plan(Q, SLinkRoot, BadLinkPlan, E),
					    "J14 symlink search root must be rejected by Physical()");
				}
				fs::remove(LinkPath, LinkErr);
			}
		}

		std::cout << "[PASS] UP-07 J14 catalog digest, callback/instance isolation, and lightweight plan re-verification\n";
	}

	void Up07J15LayerReuseAndSinglePassArchiveConsumption(const fs::path& Root)
	{
		fs::create_directories(Root / "src");
		fs::create_directories(Root / "resources");
		Write(Root / "src/main.vs", "int main() { return 77; }\n");
		Write(Root / "resources/config.txt", "v1");
		const auto WriterInput = Root / "writer-meta.txt";
		Write(WriterInput, "meta-1");

		auto WriteConfig = [&](const std::string& Mode, const J& ProtectionJson = J::object())
		{
			J Target = {
			    {"kind", "application"},
			    {"mode", Mode},
			    {"entry", "src/main.vs"},
			    {"output", "app.vsapp"},
			    {"packageName", "j15.app"},
			    {"packageVersion", "1"},
			    {"options", {{"version", "1.0.0"}}},
			    {"files", J::array({{{"from", "resources"}, {"to", "resources"}}})},
			};
			if (!ProtectionJson.empty())
			{
				Target["protection"] = ProtectionJson;
			}
			Write(Root / "veroscript-build.json", J{
			    {"format", "veroscript-build"},
			    {"formatVersion", "0.1.1"},
			    {"defaultTargets", {"application"}},
			    {"profiles", {{"release", J::object()}}},
			    {"targets", {{"application", Target}}},
			}.dump(2));
		};

		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FDiagnostic E;

		// 1. Default writer: single archive assembly, no outer archive re-open.
		WriteConfig("compiled");
		{
			B::FServices S;
			S.Identity = "j15-default-v1";
			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FBuildResult Res;
			const auto Before = B::Detail::GetBuildExecutionStatistics();
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "j15 default plan");
			CheckBuild(B::FBuilder::Execute(*Plan, Res, E), E, "j15 default exec");
			const auto After = B::Detail::GetBuildExecutionStatistics();
			Check(After.DefaultModulePackageWrites == Before.DefaultModulePackageWrites + 1 &&
			          After.CustomModulePackageWrites == Before.CustomModulePackageWrites &&
			          After.ArchiveAssemblies == Before.ArchiveAssemblies + 1 &&
			          After.ApplicationMemoryOpens == Before.ApplicationMemoryOpens &&
			          After.ApplicationFileOpens == Before.ApplicationFileOpens,
			    "J15 default writer counts mismatch");
		}

		// 2. Custom deterministic writer (no artifact signature): single archive assembly + memory open/prepare, zero file open!
		int WriterCalls = 0;
		int PrepareCalls = 0;
		int WriterFailMode = 0;
		auto MakeCustomServices = [&](bool Deterministic)
		{
			B::FServices S;
			S.Identity = "j15-custom-v1";
			S.bModulePackageWriterDeterministic = Deterministic;
			S.WriteModulePackage = [&](const B::FModulePackageWriteContext& Ctx, B::FDiagnostic& Diag)
			{
				++WriterCalls;
				Ctx.TrackInput(PathUtil::ToUtf8(WriterInput));
				if (WriterFailMode == 1)
				{
					Write(PathUtil::FromUtf8(Ctx.OutputPath), "corrupt-not-a-package");
					return true;
				}
				auto Opts = Ctx.Options;
				const auto Meta = Read(WriterInput);
				Opts.HostMetadata["j15.meta"] = {Meta.begin(), Meta.end()};
				if (WriterFailMode == 2)
				{
					Opts.PackageName = "wrong.j15.app";
				}
				std::vector<std::uint8_t> Image;
				if (!BuildPackage(Ctx.Module, Opts, Image, Diag.Message)) return false;
				Write(PathUtil::FromUtf8(Ctx.OutputPath), std::string(Image.begin(), Image.end()));
				return true;
			};
			S.Application.PreparePackage = [&](const FPackageData& Pkg, std::string& Err)
			{
				++PrepareCalls;
				if (!Pkg.HostMetadata.count("j15.meta"))
				{
					Err = "missing j15.meta";
					return false;
				}
				return true;
			};
			return S;
		};

		fs::path PublishedAppPath;
		{
			auto S = MakeCustomServices(true);
			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FBuildResult Res;
			const auto Before = B::Detail::GetBuildExecutionStatistics();
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "j15 custom plan");
			CheckBuild(B::FBuilder::Execute(*Plan, Res, E), E, "j15 custom exec");
			const auto After = B::Detail::GetBuildExecutionStatistics();
			PublishedAppPath = PathUtil::FromUtf8(Res.Targets.front().Artifacts.front().Path);
			Check(WriterCalls == 1 && PrepareCalls == 1 &&
			          After.CustomModulePackageWrites == Before.CustomModulePackageWrites + 1 &&
			          After.CustomWriterPackagePreValidations == Before.CustomWriterPackagePreValidations + 1 &&
			          After.ArchiveAssemblies == Before.ArchiveAssemblies + 1 &&
			          After.ApplicationMemoryOpens == Before.ApplicationMemoryOpens + 1 &&
			          After.ApplicationMemoryPrepares == Before.ApplicationMemoryPrepares + 1 &&
			          After.ApplicationFileOpens == Before.ApplicationFileOpens &&
			          After.ApplicationFilePrepares == Before.ApplicationFilePrepares,
			    "J15 custom writer without artifact signature must use single-pass memory Open+Prepare");

			// 3. Resource-only repack: reuses program/entry.bin, skips custom writer, still validates in memory once!
			Write(Root / "resources/config.txt", "v2-resource-only");
			const auto BeforeRepack = B::Detail::GetBuildExecutionStatistics();
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "j15 repack plan");
			CheckBuild(B::FBuilder::Execute(*Plan, Res, E), E, "j15 repack exec");
			const auto AfterRepack = B::Detail::GetBuildExecutionStatistics();
			Check(Res.Targets.front().ReusedProgramEntry && Res.Targets.front().ProgramEmitCount == 0 &&
			          WriterCalls == 1 && PrepareCalls == 2 &&
			          AfterRepack.ProgramEntryReuses == BeforeRepack.ProgramEntryReuses + 1 &&
			          AfterRepack.CustomModulePackageWrites == BeforeRepack.CustomModulePackageWrites &&
			          AfterRepack.ArchiveAssemblies == BeforeRepack.ArchiveAssemblies + 1 &&
			          AfterRepack.ApplicationMemoryOpens == BeforeRepack.ApplicationMemoryOpens + 1 &&
			          AfterRepack.ApplicationMemoryPrepares == BeforeRepack.ApplicationMemoryPrepares + 1 &&
			          AfterRepack.ApplicationFileOpens == BeforeRepack.ApplicationFileOpens,
			    "J15 resource-only repack must reuse program entry and validate via memory path");

			// 4. Writer tracked input change invalidates program entry reuse and re-runs custom writer!
			Write(WriterInput, "meta-2");
			const auto BeforeWriterChange = B::Detail::GetBuildExecutionStatistics();
			CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "j15 writer input change plan");
			CheckBuild(B::FBuilder::Execute(*Plan, Res, E), E, "j15 writer input change exec");
			const auto AfterWriterChange = B::Detail::GetBuildExecutionStatistics();
			Check(!Res.Targets.front().ReusedProgramEntry && WriterCalls == 2 &&
			          AfterWriterChange.ProgramEntryReuses == BeforeWriterChange.ProgramEntryReuses &&
			          AfterWriterChange.CustomModulePackageWrites == BeforeWriterChange.CustomModulePackageWrites + 1,
			    "J15 writer tracked input change must invalidate reuse and re-run writer");
		}

		// 5. Pre-validation errors (module-package-image, module-package-identity) fail BEFORE archive Open/Prepare and preserve output!
		{
			const auto PreviousPublished = Read(PublishedAppPath);
			auto SNonDet = MakeCustomServices(false);
			std::shared_ptr<const B::FBuildPlan> Plan;
			CheckBuild(B::FBuilder::Plan(Q, SNonDet, Plan, E), E, "j15 nondet plan");

			for (const auto& Case : {std::pair{1, std::string("module-package-image")}, std::pair{2, std::string("module-package-identity")}})
			{
				WriterFailMode = Case.first;
				const auto BeforeFail = B::Detail::GetBuildExecutionStatistics();
				B::FBuildResult FailRes;
				const bool Ok = B::FBuilder::Execute(*Plan, FailRes, E);
				const auto AfterFail = B::Detail::GetBuildExecutionStatistics();
				Check(!Ok && E.Code == Case.second && E.Target == "application" &&
				          Read(PublishedAppPath) == PreviousPublished &&
				          AfterFail.ApplicationMemoryOpens == BeforeFail.ApplicationMemoryOpens &&
				          AfterFail.ApplicationFileOpens == BeforeFail.ApplicationFileOpens,
				    "J15 pre-validation failure must reject before Open/Prepare with code " + Case.second);
			}
			WriterFailMode = 0;

			// Non-deterministic writer must NOT grant whole-target cache OR program-entry reuse.
			B::FBuildResult NonDetRes1, NonDetRes2;
			CheckBuild(B::FBuilder::Execute(*Plan, NonDetRes1, E), E, "j15 nondet exec 1");
			NonDetRes1 = {};
			CheckBuild(B::FBuilder::Execute(*Plan, NonDetRes2, E), E, "j15 nondet exec 2");
			Check(!NonDetRes2.Targets.front().Cached && !NonDetRes2.Targets.front().ReusedProgramEntry,
			    "J15 non-deterministic writer must not grant target cache or program-entry reuse");
		}

		// 6. Custom writer with SignatureScope == "artifact" must genuinely read and validate the final file on disk!
		{
			class FJ15Crypto final : public A::ICryptoProvider
			{
			public:
				std::string GetIdentity() const override { return "j15-test-crypto/1"; }
				bool Random(std::vector<std::uint8_t>& Out, std::string&) const override
				{
					Out.assign(Out.size(), 0x5Au);
					return true;
				}
				bool Encrypt(const std::vector<std::uint8_t>& Plain, const std::vector<std::uint8_t>&,
				    const std::vector<std::uint8_t>&, const std::vector<std::uint8_t>&,
				    std::vector<std::uint8_t>& Cipher, std::string&) const override
				{
					Cipher = Plain;
					return true;
				}
				bool Decrypt(const std::vector<std::uint8_t>& Cipher, const std::vector<std::uint8_t>&,
				    const std::vector<std::uint8_t>&, const std::vector<std::uint8_t>&,
				    std::vector<std::uint8_t>& Plain, std::string&) const override
				{
					Plain = Cipher;
					return true;
				}
				bool Sign(const std::vector<std::uint8_t>& Msg, const std::vector<std::uint8_t>& Key,
				    std::vector<std::uint8_t>& Sig, std::string&) const override
				{
					const auto Digest = A::ContentSha256(Msg) + ":" + std::string(Key.begin(), Key.end());
					Sig.assign(Digest.begin(), Digest.end());
					return true;
				}
				bool Verify(const std::vector<std::uint8_t>& Msg, const std::vector<std::uint8_t>& Key,
				    const std::vector<std::uint8_t>& Sig, std::string& Err) const override
				{
					std::vector<std::uint8_t> Expected;
					Sign(Msg, Key, Expected, Err);
					return Sig == Expected;
				}
			};
			class FJ15Keys final : public A::IProtectionKeys
			{
			public:
				std::string GetIdentity() const override { return "j15-test-keys/1"; }
				bool Get(const std::string& Key, const std::string& Version, const std::string&,
				    A::FProtectionKey& Out, std::string&) const override
				{
					Out.Id = Key;
					Out.Version = Version.empty() ? "1" : Version;
					Out.Secret = {'k', 'e', 'y', '-', '1'};
					Out.Public = {'k', 'e', 'y', '-', '1'};
					return true;
				}
			};
			A::FTrustPolicy Policy;
			Policy.RequireSignature = true;
			Policy.MinimumSignatures = 1;
			Policy.Identity = "j15-trust/1";
			auto Protection = std::make_shared<A::FProtection>(
			    std::make_shared<FJ15Crypto>(), std::make_shared<FJ15Keys>(), Policy);

			WriteConfig("compiled", {{"signature", {{"algorithm", "ed25519"}, {"keyRef", "app-sign"}, {"keyVersion", "1"}, {"scope", "artifact"}}}});
			auto SArtifact = MakeCustomServices(false);
			SArtifact.Protection = Protection;
			std::shared_ptr<const B::FBuildPlan> ArtPlan;
			B::FBuildResult ArtRes;
			const auto BeforeArt = B::Detail::GetBuildExecutionStatistics();
			CheckBuild(B::FBuilder::Plan(Q, SArtifact, ArtPlan, E), E, "j15 artifact sig plan");
			CheckBuild(B::FBuilder::Execute(*ArtPlan, ArtRes, E), E, "j15 artifact sig exec");
			const auto AfterArt = B::Detail::GetBuildExecutionStatistics();
			Check(AfterArt.ArchiveAssemblies == BeforeArt.ArchiveAssemblies + 1 &&
			          AfterArt.ApplicationFileOpens == BeforeArt.ApplicationFileOpens + 1 &&
			          AfterArt.ApplicationFilePrepares == BeforeArt.ApplicationFilePrepares + 1 &&
			          AfterArt.ApplicationMemoryOpens == BeforeArt.ApplicationMemoryOpens &&
			          AfterArt.ApplicationMemoryPrepares == BeforeArt.ApplicationMemoryPrepares,
			    "J15 SignatureScope==artifact must genuinely open and prepare the final signed file on disk");
		}

		// 7. Source application uses single archive assembly + memory Open/Prepare (no duplicate WriteArchive).
		{
			WriteConfig("source");
			B::FServices SSource;
			SSource.Identity = "j15-source-v1";
			std::shared_ptr<const B::FBuildPlan> SrcPlan;
			B::FBuildResult SrcRes;
			const auto BeforeSrc = B::Detail::GetBuildExecutionStatistics();
			CheckBuild(B::FBuilder::Plan(Q, SSource, SrcPlan, E), E, "j15 source plan");
			CheckBuild(B::FBuilder::Execute(*SrcPlan, SrcRes, E), E, "j15 source exec");
			const auto AfterSrc = B::Detail::GetBuildExecutionStatistics();
			Check(AfterSrc.ArchiveAssemblies == BeforeSrc.ArchiveAssemblies + 1 &&
			          AfterSrc.ApplicationMemoryOpens == BeforeSrc.ApplicationMemoryOpens + 1 &&
			          AfterSrc.ApplicationMemoryPrepares == BeforeSrc.ApplicationMemoryPrepares + 1 &&
			          AfterSrc.ApplicationFileOpens == BeforeSrc.ApplicationFileOpens,
			    "J15 source application must assemble archive once and consume in memory");
		}

		// 8. Separated layer reuse boundaries: cacheable compile processor denies whole-target cache
		//    (HasStableCompileInputs == false) while allowing resource-only program/entry.bin reuse
		//    (HasVerifiableProgramCompileInputs == true).
		{
			WriteConfig("compiled");
			class FJ15NoopProcessor final : public ICompileProcessor
			{
			public:
				void Process(const FCompileProcessingContext&, FCompileProcessingOutput&) override {}
			};
			auto Reg = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Desc;
			Desc.ProcessorId = "j15.noop.proc";
			Desc.Version = "1.0.0";
			Desc.Cacheable = true;
			Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
			Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, std::nullopt,
			    CompilePhaseMask(ECompileProcessingPhase::Members)});
			Desc.Factory = []() { return std::make_unique<FJ15NoopProcessor>(); };
			std::string RegErr;
			Check(Reg->Register(std::move(Desc), RegErr), "J15 register cacheable processor: " + RegErr);
			Reg->Freeze();

			B::FServices SProc;
			SProc.Identity = "j15-proc-layer-sep";
			SProc.Compile.CompileProcessing.Registry = Reg;
			SProc.Compile.CompileProcessing.ImplementationFingerprint = "j15-proc-impl-1";

			std::shared_ptr<const B::FBuildPlan> P1, P2;
			B::FBuildResult R1, R2;
			CheckBuild(B::FBuilder::Plan(Q, SProc, P1, E), E, "j15 proc plan 1");
			CheckBuild(B::FBuilder::Execute(*P1, R1, E), E, "j15 proc exec 1");
			Check(!R1.Targets.front().Cached && !R1.Targets.front().ReusedProgramEntry, "J15 proc first build must compile");
			R1 = {};

			Write(Root / "resources/config.txt", "v3-proc-repack");
			const auto BeforeProcRepack = B::Detail::GetBuildExecutionStatistics();
			CheckBuild(B::FBuilder::Plan(Q, SProc, P2, E), E, "j15 proc plan 2");
			CheckBuild(B::FBuilder::Execute(*P2, R2, E), E, "j15 proc exec 2");
			const auto AfterProcRepack = B::Detail::GetBuildExecutionStatistics();
			Check(!R2.Targets.front().Cached &&
			          R2.Targets.front().ReusedProgramEntry &&
			          R2.Targets.front().ProgramEmitCount == 0 &&
			          AfterProcRepack.ProgramEntryReuses == BeforeProcRepack.ProgramEntryReuses + 1,
			    "J15 cacheable processor must deny whole-target cache while permitting resource-only program/entry.bin reuse");
		}

		std::cout << "[PASS] UP-07 J15 separated layer reuse & single-pass archive memory consumption\n";
	}

	void Up08J16RevocableDeclarationDiscoveryReuseAndRetry(const fs::path& Root)
	{
		fs::create_directories(Root / "src");
		const auto MainPath = Root / "src/main.vs";
		Write(Root / "src/helper.vs", "export int j16_helper() { return 1; }\n");
		const auto WriteSingleAppConfig = [&](const std::string& ExtraTarget = {})
		{
			J Targets = {
			    {"app", {
			        {"kind", "application"},
			        {"mode", "compiled"},
			        {"entry", "src/main.vs"},
			        {"output", "app.vsapp"},
			        {"packageName", "j16.app"},
			        {"packageVersion", "1"},
			        {"options", {{"version", "1.0.0"}}},
			    }},
			};
			J Defaults = J::array({"app"});
			if (!ExtraTarget.empty())
			{
				Targets["helper"] = {
				    {"kind", "library"},
				    {"entry", "src/helper.vs"},
				    {"output", "helper.vslib"},
				    {"packageName", "j16.helper"},
				    {"packageVersion", "1"},
				};
				Defaults.push_back("helper");
			}
			Write(Root / "veroscript-build.json", J{
			    {"format", "veroscript-build"},
			    {"formatVersion", "0.1.1"},
			    {"defaultTargets", Defaults},
			    {"profiles", {{"release", J::object()}}},
			    {"targets", Targets},
			}.dump(2));
		};

		const auto RunAppCode = [&](const fs::path& AppPath) -> int
		{
			A::FDiagnostic AppErr;
			const auto App = A::FApplication::Open(PathUtil::ToUtf8(AppPath), A::CreateApplicationServices(), AppErr);
			Check(bool(App), "J16 open app: " + AppErr.Code + ": " + AppErr.Message);
			FArtifactData EntryBytes;
			Check(App->Read("program/entry.bin", EntryBytes, AppErr, {}, "application-image"),
			    "J16 read program/entry.bin: " + AppErr.Message);
			FPackageData Package;
			std::string PkgErr;
			Check(ReadPackage(FByteView(EntryBytes.Bytes), Package, PkgErr), "J16 decode package: " + PkgErr);
			std::ostringstream Out, Err;
			VeroScriptVm Vm(Out, std::cin, Err);
			std::string VmErr;
			Check(Vm.SetVmBackendFactory(VeroScript::Test::VmFactory(), VmErr), "J16 attach VM: " + VmErr);
			Check(Vm.Execute(*Package.Module, ERunMode::Script, {}, nullptr), "J16 run app: " + Err.str());
			return Vm.GetProcessExitCode();
		};

		WriteSingleAppConfig();
		const std::string BaseSourceV1 =
		    "#define J16_SCALE 1\n"
		    "int g_seed = 10;\n"
		    "@J16Tag(tag=\"v1\")\n"
		    "struct Widget {\n"
		    "    int base = 5;\n"
		    "    int compute(int x) {\n"
		    "        return (x + base) * J16_SCALE;\n"
		    "    }\n"
		    "};\n"
		    "int main() {\n"
		    "    Widget w = Widget();\n"
		    "    return w.compute(g_seed);\n"
		    "}\n";
		Write(MainPath, BaseSourceV1);

		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Root);
		B::FServices S;
		S.Identity = "j16-noext-v1";
		S.Compile.CompileProcessing.AnnotationDefinitions.push_back({"j16.tag", "j16", "J16Tag", "", "", {}, AnnotationAllTargets, true});

		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan1;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan1, E), E, "j16 noext plan 1");

		auto MakeDefaultHooks = [&](std::string& LastBoundContract)
		{
			B::FTwoPhaseDiscoveryBuildHooks Hooks;
			Hooks.OnFullDiscovery = [&](const B::FApplicationInspectionResult& Insp,
			                            std::string& OutContract,
			                            std::shared_ptr<const B::FBuildPlan>&,
			                            B::FDiagnostic&)
			{
				Check(Insp.DiscoveryCredential.has_value() && Insp.DiscoveryCredential->IsValid(),
				    "J16 OnFullDiscovery must receive a valid discovery credential");
				OutContract = "contract:" + Insp.DiscoveryCredential->DiscoveryReflectionDigest;
				LastBoundContract = OutContract;
				return true;
			};
			Hooks.VerifyFormalBindingBeforeCommit = [&](const std::string& CurrentFormalDigest,
			                                            const std::string& ExpectedDiscDigest,
			                                            const std::string&,
			                                            const std::string& ExpectedContract,
			                                            std::string& OutMismatch)
			{
				if (CurrentFormalDigest != ExpectedDiscDigest)
				{
					OutMismatch = "reflection-projection-changed";
					return false;
				}
				if (ExpectedContract != "contract:" + CurrentFormalDigest)
				{
					OutMismatch = "binding-contract-changed";
					return false;
				}
				return true;
			};
			return Hooks;
		};

		// 1. No-extension path: initial full discovery + build, then ordinary body-only edit -> 0 full discovery calls!
		std::string BoundContract1;
		B::FTwoPhaseDiscoveryBuildResult Res1;
		const auto StatsBefore1 = B::Detail::GetDeclarationDiscoveryStatistics();
		CheckBuild(B::FBuilder::ExecuteWithDeclarationDiscovery(*Plan1, nullptr, MakeDefaultHooks(BoundContract1), Res1, E),
		    E, "j16 noext initial discovery + build");
		const auto StatsAfter1 = B::Detail::GetDeclarationDiscoveryStatistics();
		Check(Res1.FullDiscoveryCalls == 1 && Res1.FormalBuildCalls == 1 &&
		          !Res1.bSkippedDiscovery && !Res1.bRetriedFullDiscovery &&
		          StatsAfter1.FullDiscoveryCalls == StatsBefore1.FullDiscoveryCalls + 1 &&
		          Res1.UpdatedCredential.has_value() && Res1.UpdatedCredential->IsValid(),
		    "J16 initial run must perform 1 full discovery and issue a valid credential");
		Check(Res1.Inspection && Res1.Inspection->Declarations.PreparedProgram &&
		          Res1.UpdatedCredential->DiscoveryReflectionDigest != Res1.Inspection->Declarations.PreparedProgram->GetFingerprint(),
		    "J16 canonical reflection projection digest must NOT be Prepared->GetFingerprint()");

		const auto Cred1 = *Res1.UpdatedCredential;
		const auto Insp1PlanId = Res1.Inspection->PlanIdentity;
		const auto Insp1Snapshot = *Res1.Inspection->Declarations.InputSnapshot;
		const auto AppPath = PathUtil::FromUtf8(Res1.Build.Targets.front().Artifacts.front().Path);
		const fs::path ReceiptPath = AppPath.parent_path() / ".veroscript-build.json";
		Res1 = {};
		Check(RunAppCode(AppPath) == 15, "J16 initial app should return 15");
		{
			const J Receipt = J::parse(Read(ReceiptPath));
			Check(Receipt.contains("declarationDiscovery") &&
			          Receipt.at("declarationDiscovery").value("formatVersion", 0) == 1 &&
			          !Receipt.at("declarationDiscovery").value("formalReflectionDigest", "").empty(),
			    "J16 build receipt must record dedicated declarationDiscovery fields");
		}

		// Edit ONLY ordinary body in main.vs (15 -> 42).
		const std::string BaseSourceV2 =
		    "#define J16_SCALE 1\n"
		    "int g_seed = 10;\n"
		    "@J16Tag(tag=\"v1\")\n"
		    "struct Widget {\n"
		    "    int base = 5;\n"
		    "    int compute(int x) {\n"
		    "        int delta = 27;\n"
		    "        return (x + base + delta) * J16_SCALE;\n"
		    "    }\n"
		    "};\n"
		    "int main() {\n"
		    "    Widget w = Widget();\n"
		    "    return w.compute(g_seed);\n"
		    "}\n";
		Write(MainPath, BaseSourceV2);
		std::shared_ptr<const B::FBuildPlan> Plan2;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan2, E), E, "j16 noext plan 2");
		Check(Plan2->GetIdentity() != Plan1->GetIdentity(),
		    "J16 body-only edit must change FBuildPlan::GetIdentity()");

		// Strict CanReuseApplicationInspection MUST remain false when plan identity changed!
		Check(!B::FBuilder::CanReuseApplicationInspection(*Plan2, Insp1PlanId, Insp1Snapshot),
		    "J16 strict CanReuseApplicationInspection must NOT be relaxed across body edits");

		// Caller that cannot verify and revoke before commit must be rejected from skipping!
		const auto NoRevokeDecision = B::FBuilder::CanSkipDeclarationDiscovery(*Plan2, Cred1, false);
		Check(NoRevokeDecision.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover &&
		          NoRevokeDecision.Reason == "caller-cannot-verify-and-revoke",
		    "J16 caller unable to verify/revoke before commit must not skip discovery");

		// Two-phase revocable caller skips full discovery (FullDiscoveryCalls == 0)!
		B::FTwoPhaseDiscoveryBuildResult Res2;
		const auto StatsBefore2 = B::Detail::GetDeclarationDiscoveryStatistics();
		CheckBuild(B::FBuilder::ExecuteWithDeclarationDiscovery(*Plan2, &Cred1,
		               MakeDefaultHooks(BoundContract1), Res2, E),
		    E, "j16 noext body-only skip build");
		const auto StatsAfter2 = B::Detail::GetDeclarationDiscoveryStatistics();
		Check(Res2.bSkippedDiscovery && !Res2.bRetriedFullDiscovery &&
		          Res2.FullDiscoveryCalls == 0 && Res2.FormalBuildCalls == 1 &&
		          StatsAfter2.FullDiscoveryCalls == StatsBefore2.FullDiscoveryCalls &&
		          StatsAfter2.DiscoverySkipHits == StatsBefore2.DiscoverySkipHits + 1,
		    "J16 no-extension body-only edit must execute 0 full discovery calls");
		Check(!Res2.Build.Targets.front().Cached &&
		          !Res2.Build.Targets.front().ReusedProgramEntry &&
		          Res2.Build.Targets.front().ProgramEmitCount == 1,
		    "J16 discovery hit must NEVER grant whole-target cache or program-entry reuse");
		Check(RunAppCode(AppPath) == 42, "J16 body-only skip build must produce updated output 42");
		Check(Res2.UpdatedCredential.has_value() && Res2.UpdatedCredential->FormalReflectionDigest == Cred1.FormalReflectionDigest &&
		          Res2.UpdatedCredential->FormalBindingContractDigest == BoundContract1,
		    "J16 skipped discovery formal reflection & binding contract must match full build");
		Res2 = {};

		// 2. Frozen, cacheable compile processor path: discovery skip succeeds while strict CanReuseApplicationInspection stays false!
		{
			class FJ16MemberGenProcessor final : public ICompileProcessor
			{
			public:
				void Process(const FCompileProcessingContext& Ctx, FCompileProcessingOutput& Out) override
				{
					if (Ctx.Event == ECompileProcessingEvent::Declaration && Ctx.Declaration &&
					    Ctx.Declaration->Target == EAnnotationTarget::Struct &&
					    Ctx.Declaration->Name == "Widget")
					{
						FCompileScope Scope;
						Scope.ModuleId = Ctx.ModuleId;
						Scope.OwnerId = Ctx.Declaration->Id;
						Scope.Snapshot = Ctx.Snapshot;
						Out.AddDeclaration(Scope, "int generated_bonus() { return 7; }");
					}
				}
			};

			auto ProcReg = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Desc;
			Desc.ProcessorId = "j16.member.gen";
			Desc.Version = "1.0.0";
			Desc.Cacheable = true;
			Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
			Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
			Desc.Subscriptions.push_back({ECompileProcessingEvent::Declaration, AnnotationTargetMask(EAnnotationTarget::Struct),
			    {}, {}, std::nullopt, CompilePhaseMask(ECompileProcessingPhase::Members)});
			Desc.Factory = []() { return std::make_unique<FJ16MemberGenProcessor>(); };
			std::string RegErr;
			Check(ProcReg->Register(std::move(Desc), RegErr), "J16 register frozen processor: " + RegErr);

			// Unfrozen registry MUST be rejected for discovery reuse!
			B::FServices SUnfrozen = S;
			SUnfrozen.Identity = "j16-proc-v1";
			SUnfrozen.Compile.CompileProcessing.Registry = ProcReg;
			SUnfrozen.Compile.CompileProcessing.ImplementationFingerprint = "j16-proc-impl-1";
			{
				std::shared_ptr<const B::FBuildPlan> UnfrozenPlan;
				B::FApplicationInspectionResult UnfrozenInsp;
				CheckBuild(B::FBuilder::Plan(Q, SUnfrozen, UnfrozenPlan, E), E, "j16 unfrozen plan");
				CheckBuild(B::FBuilder::InspectApplication(*UnfrozenPlan, UnfrozenInsp, E), E, "j16 unfrozen inspect");
				Check(UnfrozenInsp.DiscoveryCredential.has_value() && !UnfrozenInsp.DiscoveryCredential->IsValid() &&
				          !UnfrozenInsp.DiscoveryCredential->IncompletenessReasons.empty(),
				    "J16 unfrozen processor registry must mark discovery credential ineligible with explicit reason");
			}

			// Freeze registry -> eligible for discovery reuse!
			ProcReg->Freeze();
			B::FServices SProc = SUnfrozen;

			// Missing ImplementationFingerprint MUST be rejected!
			{
				auto SNoFp = SProc;
				SNoFp.Compile.CompileProcessing.ImplementationFingerprint.clear();
				std::shared_ptr<const B::FBuildPlan> NoFpPlan;
				B::FApplicationInspectionResult NoFpInsp;
				CheckBuild(B::FBuilder::Plan(Q, SNoFp, NoFpPlan, E), E, "j16 nofp plan");
				CheckBuild(B::FBuilder::InspectApplication(*NoFpPlan, NoFpInsp, E), E, "j16 nofp inspect");
				Check(NoFpInsp.DiscoveryCredential.has_value() && !NoFpInsp.DiscoveryCredential->IsValid(),
				    "J16 missing processor ImplementationFingerprint must mark credential ineligible");
			}

			// Non-cacheable processor MUST be rejected!
			{
				auto BadReg = std::make_shared<FCompileProcessorRegistry>();
				FCompileProcessorDesc BadDesc;
				BadDesc.ProcessorId = "j16.noncacheable";
				BadDesc.Version = "1.0.0";
				BadDesc.Cacheable = false;
				BadDesc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
				BadDesc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, std::nullopt,
				    CompilePhaseMask(ECompileProcessingPhase::Members)});
				BadDesc.Factory = []() { return std::make_unique<FJ16MemberGenProcessor>(); };
				Check(BadReg->Register(std::move(BadDesc), RegErr), "J16 register non-cacheable proc");
				BadReg->Freeze();
				auto SBadProc = SProc;
				SBadProc.Compile.CompileProcessing.Registry = BadReg;
				std::shared_ptr<const B::FBuildPlan> BadProcPlan;
				B::FApplicationInspectionResult BadProcInsp;
				CheckBuild(B::FBuilder::Plan(Q, SBadProc, BadProcPlan, E), E, "j16 noncacheable plan");
				CheckBuild(B::FBuilder::InspectApplication(*BadProcPlan, BadProcInsp, E), E, "j16 noncacheable inspect");
				Check(BadProcInsp.DiscoveryCredential.has_value() && !BadProcInsp.DiscoveryCredential->IsValid(),
				    "J16 non-cacheable processor must mark credential ineligible");
			}

			// ReadDependency callback MUST be rejected!
			{
				auto SReadDep = SProc;
				SReadDep.Compile.CompileProcessing.ReadDependency = [](std::string_view, std::string&) { return false; };
				std::shared_ptr<const B::FBuildPlan> ReadDepPlan;
				B::FApplicationInspectionResult ReadDepInsp;
				CheckBuild(B::FBuilder::Plan(Q, SReadDep, ReadDepPlan, E), E, "j16 readdep plan");
				CheckBuild(B::FBuilder::InspectApplication(*ReadDepPlan, ReadDepInsp, E), E, "j16 readdep inspect");
				Check(ReadDepInsp.DiscoveryCredential.has_value() && !ReadDepInsp.DiscoveryCredential->IsValid(),
				    "J16 ReadDependency callback must mark credential ineligible");
			}

			// Valid frozen cacheable processor path!
			const std::string ProcSrcV1 =
			    "int g_seed = 10;\n"
			    "@J16Tag(tag=\"v1\")\n"
			    "struct Widget {\n"
			    "    int base = 5;\n"
			    "    int compute(int x) {\n"
			    "        return x + base;\n"
			    "    }\n"
			    "};\n"
			    "int main() {\n"
			    "    Widget w = Widget();\n"
			    "    return w.compute(g_seed) + w.generated_bonus();\n"
			    "}\n";
			Write(MainPath, ProcSrcV1);
			std::shared_ptr<const B::FBuildPlan> ProcPlan1;
			CheckBuild(B::FBuilder::Plan(Q, SProc, ProcPlan1, E), E, "j16 proc plan 1");
			std::string ProcContract;
			B::FTwoPhaseDiscoveryBuildResult ProcRes1;
			CheckBuild(B::FBuilder::ExecuteWithDeclarationDiscovery(*ProcPlan1, nullptr,
			               MakeDefaultHooks(ProcContract), ProcRes1, E),
			    E, "j16 proc initial discovery + build");
			Check(ProcRes1.FullDiscoveryCalls == 1 && ProcRes1.UpdatedCredential.has_value() &&
			          ProcRes1.UpdatedCredential->IsValid() && RunAppCode(AppPath) == 22,
			    "J16 frozen cacheable processor initial build must succeed and return 22");
			// Strict CanReuseApplicationInspection MUST stay false for processor path!
			Check(!B::FBuilder::CanReuseApplicationInspection(*ProcPlan1, ProcRes1.Inspection->PlanIdentity,
			          *ProcRes1.Inspection->Declarations.InputSnapshot),
			    "J16 strict CanReuseApplicationInspection must stay false when processor registry is set");
			const auto ProcCred1 = *ProcRes1.UpdatedCredential;
			ProcRes1 = {};

			// Edit ordinary body with frozen cacheable processor -> FullDiscoveryCalls == 0!
			const std::string ProcSrcV2 =
			    "int g_seed = 10;\n"
			    "@J16Tag(tag=\"v1\")\n"
			    "struct Widget {\n"
			    "    int base = 5;\n"
			    "    int compute(int x) {\n"
			    "        return x + base + 10;\n"
			    "    }\n"
			    "};\n"
			    "int main() {\n"
			    "    Widget w = Widget();\n"
			    "    return w.compute(g_seed) + w.generated_bonus();\n"
			    "}\n";
			Write(MainPath, ProcSrcV2);
			std::shared_ptr<const B::FBuildPlan> ProcPlan2;
			CheckBuild(B::FBuilder::Plan(Q, SProc, ProcPlan2, E), E, "j16 proc plan 2");
			Check(ProcPlan2->GetIdentity() != ProcPlan1->GetIdentity(), "J16 proc body edit must change plan identity");
			B::FTwoPhaseDiscoveryBuildResult ProcRes2;
			const auto ProcStatsBefore = B::Detail::GetDeclarationDiscoveryStatistics();
			CheckBuild(B::FBuilder::ExecuteWithDeclarationDiscovery(*ProcPlan2, &ProcCred1,
			               MakeDefaultHooks(ProcContract), ProcRes2, E),
			    E, "j16 proc body-only skip build");
			const auto ProcStatsAfter = B::Detail::GetDeclarationDiscoveryStatistics();
			Check(ProcRes2.bSkippedDiscovery && ProcRes2.FullDiscoveryCalls == 0 &&
			          ProcStatsAfter.FullDiscoveryCalls == ProcStatsBefore.FullDiscoveryCalls &&
			          !ProcRes2.Build.Targets.front().Cached &&
			          !ProcRes2.Build.Targets.front().ReusedProgramEntry &&
			          RunAppCode(AppPath) == 32,
			    "J16 frozen cacheable processor body-only edit must skip discovery (0 calls) and emit 32");
		}

		// 3. Exhaustive negative cases that MUST reject skipping discovery!
		// Restore clean baseline V2 without processor.
		Write(MainPath, BaseSourceV2);
		std::shared_ptr<const B::FBuildPlan> CleanPlan;
		CheckBuild(B::FBuilder::Plan(Q, S, CleanPlan, E), E, "j16 clean baseline plan");
		std::string CleanContract;
		B::FTwoPhaseDiscoveryBuildResult CleanRes;
		CheckBuild(B::FBuilder::ExecuteWithDeclarationDiscovery(*CleanPlan, nullptr,
		               MakeDefaultHooks(CleanContract), CleanRes, E),
		    E, "j16 clean baseline build");
		const auto CleanCred = *CleanRes.UpdatedCredential;
		const std::string SavedCleanReceipt = Read(ReceiptPath);
		CleanRes = {};

		const auto AssertSkipRejected = [&](const std::string& Label, const std::string& EditedSource)
		{
			Write(MainPath, EditedSource);
			std::shared_ptr<const B::FBuildPlan> EditPlan;
			CheckBuild(B::FBuilder::Plan(Q, S, EditPlan, E), E, ("j16 reject plan: " + Label).c_str());
			const auto Decision = B::FBuilder::CanSkipDeclarationDiscovery(*EditPlan, CleanCred, true);
			Check(Decision.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover && !Decision.Reason.empty(),
			    "J16 negative case MUST reject skipping discovery: " + Label + " (got status=" +
			        std::to_string(static_cast<int>(Decision.Status)) + ", reason=" + Decision.Reason + ")");
			Write(MainPath, BaseSourceV2);
		};

		// 3a. Equal-length global initializer change (10 -> 20).
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("int g_seed = 10;");
			Check(Pos != std::string::npos, "find g_seed");
			Src.replace(Pos, 16, "int g_seed = 20;");
			AssertSkipRejected("equal-length-global-initializer", Src);
		}
		// 3b. Signature change (int x -> int y).
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("int compute(int x)");
			Check(Pos != std::string::npos, "find compute");
			Src.replace(Pos, 18, "int compute(int y)");
			AssertSkipRejected("signature-change", Src);
		}
		// 3c. Annotation change ("v1" -> "v2").
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("@J16Tag(tag=\"v1\")");
			Check(Pos != std::string::npos, "find annotation");
			Src.replace(Pos, 17, "@J16Tag(tag=\"v2\")");
			AssertSkipRejected("annotation-change", Src);
		}
		// 3d. Local type inside body.
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("int delta = 27;");
			Check(Pos != std::string::npos, "find delta");
			Src.replace(Pos, 15, "struct LocalBox { int v; }; int delta = 27;");
			AssertSkipRejected("local-type-in-body", Src);
		}
		// 3e. Preprocessor directive change (outside body & inside body).
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("#define J16_SCALE 1");
			Check(Pos != std::string::npos, "find define");
			Src.replace(Pos, 19, "#define J16_SCALE 2");
			AssertSkipRejected("preprocessor-define-change", Src);
		}
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("int delta = 27;");
			Check(Pos != std::string::npos, "find delta");
			Src.replace(Pos, 15, "#if 1\nint delta = 27;\n#endif");
			AssertSkipRejected("preprocessor-directive-in-body", Src);
		}
		// 3f. Generation marker / doc comment inside body.
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("int delta = 27;");
			Check(Pos != std::string::npos, "find delta");
			Src.replace(Pos, 15, "int delta = __LINE__;");
			AssertSkipRejected("generation-marker-__LINE__-in-body", Src);
		}
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("int delta = 27;");
			Check(Pos != std::string::npos, "find delta");
			Src.replace(Pos, 15, "/// doc marker\nint delta = 27;");
			AssertSkipRejected("doc-comment-marker-in-body", Src);
		}
		// 3f-081. 0.8.1 new syntax discovery guards (INT-01 / UP-08 J16).
		{
			std::string Src = BaseSourceV2;
			const auto Pos = Src.find("int delta = 27;");
			Check(Pos != std::string::npos, "find delta for decltype");
			Src.replace(Pos, 15, "decltype(x) delta = 27;");
			AssertSkipRejected("081-decltype-in-body", Src);
		}
		{
			// Shorthand generic `int sh(auto v) { ... }` body edit must reject discovery skip.
			const std::string ShBase =
			    "int sh(auto v) { return v + 1; }\n"
			    "auto ded() { return 10; }\n"
			    "int main() { return sh(5) + ded(); }\n";
			Write(MainPath, ShBase);
			std::shared_ptr<const B::FBuildPlan> ShPlan;
			CheckBuild(B::FBuilder::Plan(Q, S, ShPlan, E), E, "j16 081 sh baseline plan");
			std::string ShContract;
			B::FTwoPhaseDiscoveryBuildResult ShRes;
			CheckBuild(B::FBuilder::ExecuteWithDeclarationDiscovery(*ShPlan, nullptr,
			               MakeDefaultHooks(ShContract), ShRes, E),
			    E, "j16 081 sh baseline build");
			const auto ShCred = *ShRes.UpdatedCredential;

			// Edit shorthand generic body
			Write(MainPath,
			    "int sh(auto v) { return v + 2; }\n"
			    "auto ded() { return 10; }\n"
			    "int main() { return sh(5) + ded(); }\n");
			std::shared_ptr<const B::FBuildPlan> ShEditPlan;
			CheckBuild(B::FBuilder::Plan(Q, S, ShEditPlan, E), E, "j16 081 sh edit plan");
			const auto ShDec = B::FBuilder::CanSkipDeclarationDiscovery(*ShEditPlan, ShCred, true);
			Check(ShDec.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover,
			    "J16 081 shorthand generic `int sh(auto v)` body edit must reject discovery skip");

			// Edit deduced return body (`int` -> `string`)
			Write(MainPath,
			    "int sh(auto v) { return v + 1; }\n"
			    "auto ded() { return \"hi\"; }\n"
			    "int main() { return sh(5) + ded(); }\n");
			std::shared_ptr<const B::FBuildPlan> DedEditPlan;
			CheckBuild(B::FBuilder::Plan(Q, S, DedEditPlan, E), E, "j16 081 ded edit plan");
			const auto DedDec = B::FBuilder::CanSkipDeclarationDiscovery(*DedEditPlan, ShCred, true);
			Check(DedDec.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover,
			    "J16 081 deduced return `auto ded()` body edit must reject discovery skip");

			// Restore CleanPlan baseline
			Write(MainPath, BaseSourceV2);
		}
		// 3g. Incomplete read set in credential.
		{
			auto IncompleteCred = CleanCred;
			IncompleteCred.PhysicalInputs->bComplete = false;
			const auto Dec = B::FBuilder::CanSkipDeclarationDiscovery(*CleanPlan, IncompleteCred, true);
			Check(Dec.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover,
			    "J16 incomplete read set must reject skipping discovery");
		}
		// 3h. Multi-purpose / non-ScriptSource input change (e.g., ScriptSource | Resource).
		{
			auto MixedCred = CleanCred;
			for (auto& File : MixedCred.PhysicalInputs->Files)
			{
				File.PurposeMask |= CompileInputPurposeMask(ECompileInputPurpose::Resource);
			}
			Write(MainPath, BaseSourceV1);
			std::shared_ptr<const B::FBuildPlan> MixedPlan;
			CheckBuild(B::FBuilder::Plan(Q, S, MixedPlan, E), E, "j16 mixed purpose plan");
			const auto Dec = B::FBuilder::CanSkipDeclarationDiscovery(*MixedPlan, MixedCred, true);
			Check(Dec.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover &&
			          Dec.Reason == "non-script-or-multipurpose-input-changed",
			    "J16 mixed-purpose input change must reject skipping discovery");
			Write(MainPath, BaseSourceV2);
		}
		// 3i. StandardBuild route (multi-target graph) must NEVER issue discovery credential!
		{
			WriteSingleAppConfig("helper");
			std::shared_ptr<const B::FBuildPlan> StdPlan;
			CheckBuild(B::FBuilder::Plan(Q, S, StdPlan, E), E, "j16 standard build plan");
			B::FApplicationInspectionResult StdInsp;
			CheckBuild(B::FBuilder::InspectApplication(*StdPlan, StdInsp, E), E, "j16 standard build inspect");
			Check(StdInsp.Route == B::EApplicationInspectionRoute::StandardBuild &&
			          !StdInsp.DiscoveryCredential.has_value(),
			    "J16 StandardBuild route must NEVER issue a discovery credential");
			const auto StdSkip = B::FBuilder::CanSkipDeclarationDiscovery(*StdPlan, CleanCred, true);
			Check(StdSkip.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover &&
			          StdSkip.Reason == "standard-build-route",
			    "J16 StandardBuild route must reject skipping discovery");
			WriteSingleAppConfig();
			Write(ReceiptPath, SavedCleanReceipt);
		}
		// 3j. Legacy receipt missing declarationDiscovery fields MUST reject skipping discovery!
		{
			J LegacyReceipt = J::parse(SavedCleanReceipt);
			LegacyReceipt.erase("declarationDiscovery");
			Write(ReceiptPath, LegacyReceipt.dump());

			const auto LegacyDec = B::FBuilder::CanSkipDeclarationDiscovery(*CleanPlan, CleanCred, true);
			Check(LegacyDec.Status == B::EDeclarationDiscoverySkipStatus::MustRediscover &&
			          LegacyDec.Reason == "legacy-receipt-missing-discovery-fields",
			    "J16 legacy receipt missing declarationDiscovery fields must reject skipping discovery");
			Write(ReceiptPath, SavedCleanReceipt);
		}

		// 4. Forced structure/binding mismatch -> AT MOST ONE bounded retry!
		// 4a. First verify fails (simulating mismatch), retry succeeds -> FullDiscoveryCalls == 1, FormalBuildCalls == 2.
		{
			const std::string BodyV3 =
			    "#define J16_SCALE 1\n"
			    "int g_seed = 10;\n"
			    "@J16Tag(tag=\"v1\")\n"
			    "struct Widget {\n"
			    "    int base = 5;\n"
			    "    int compute(int x) {\n"
			    "        return (x + base + 40) * J16_SCALE;\n"
			    "    }\n"
			    "};\n"
			    "int main() {\n"
			    "    Widget w = Widget();\n"
			    "    return w.compute(g_seed);\n"
			    "}\n";
			Write(MainPath, BodyV3);
			std::shared_ptr<const B::FBuildPlan> Plan3;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan3, E), E, "j16 retry recover plan");

			int VerifyCalls = 0;
			B::FTwoPhaseDiscoveryBuildHooks RetryRecoverHooks;
			RetryRecoverHooks.OnFullDiscovery = [&](const B::FApplicationInspectionResult& Insp,
			                                        std::string& OutContract,
			                                        std::shared_ptr<const B::FBuildPlan>&,
			                                        B::FDiagnostic&)
			{
				OutContract = "recovered:" + Insp.DiscoveryCredential->DiscoveryReflectionDigest;
				return true;
			};
			RetryRecoverHooks.VerifyFormalBindingBeforeCommit = [&](const std::string&, const std::string&,
			                                                        const std::string&, const std::string&,
			                                                        std::string& OutMismatch)
			{
				++VerifyCalls;
				if (VerifyCalls == 1)
				{
					OutMismatch = "forced-first-binding-mismatch";
					return false;
				}
				return true;
			};

			B::FTwoPhaseDiscoveryBuildResult RetryRes;
			CheckBuild(B::FBuilder::ExecuteWithDeclarationDiscovery(*Plan3, &CleanCred, RetryRecoverHooks, RetryRes, E),
			    E, "j16 retry recover build");
			Check(!RetryRes.bSkippedDiscovery && RetryRes.bRetriedFullDiscovery &&
			          RetryRes.FullDiscoveryCalls == 1 && RetryRes.FormalBuildCalls == 2 &&
			          VerifyCalls == 2 && RunAppCode(AppPath) == 55,
			    "J16 forced mismatch must revoke candidate, retry full discovery once, and publish 55");
			RetryRes = {};
		}

		// 4b. Persistent mismatch -> retry AT MOST ONCE, fail, and PRESERVE previous valid output (55)!
		{
			const std::string PreviousAppBytes = Read(AppPath);
			const std::string BodyV4 =
			    "#define J16_SCALE 1\n"
			    "int g_seed = 10;\n"
			    "@J16Tag(tag=\"v1\")\n"
			    "struct Widget {\n"
			    "    int base = 5;\n"
			    "    int compute(int x) {\n"
			    "        return (x + base + 50) * J16_SCALE;\n"
			    "    }\n"
			    "};\n"
			    "int main() {\n"
			    "    Widget w = Widget();\n"
			    "    return w.compute(g_seed);\n"
			    "}\n";
			Write(MainPath, BodyV4);
			std::shared_ptr<const B::FBuildPlan> Plan4;
			CheckBuild(B::FBuilder::Plan(Q, S, Plan4, E), E, "j16 persistent mismatch plan");

			int AlwaysFailCalls = 0;
			B::FTwoPhaseDiscoveryBuildHooks AlwaysFailHooks;
			AlwaysFailHooks.VerifyFormalBindingBeforeCommit = [&](const std::string&, const std::string&,
			                                                      const std::string&, const std::string&,
			                                                      std::string& OutMismatch)
			{
				++AlwaysFailCalls;
				OutMismatch = "persistent-binding-mismatch";
				return false;
			};
			B::FTwoPhaseDiscoveryBuildResult FailRetryRes;
			const bool Ok = B::FBuilder::ExecuteWithDeclarationDiscovery(*Plan4, &CleanCred, AlwaysFailHooks, FailRetryRes, E);
			Check(!Ok && FailRetryRes.bRetriedFullDiscovery &&
			          FailRetryRes.FullDiscoveryCalls == 1 && FailRetryRes.FormalBuildCalls == 2 &&
			          AlwaysFailCalls == 2 &&
			          Read(AppPath) == PreviousAppBytes && RunAppCode(AppPath) == 55,
			    "J16 persistent mismatch must retry at most once, fail, and preserve previous valid output 55");
		}

		// 4c. Cancellation must NEVER retry and must preserve previous valid output!
		{
			const std::string PreviousAppBytes = Read(AppPath);
			auto QCancel = Q;
			bool bTriggerCancel = false;
			QCancel.CheckCancelled = [&]()
			{
				if (bTriggerCancel)
				{
					throw std::runtime_error("j16 user cancelled");
				}
			};
			std::shared_ptr<const B::FBuildPlan> CancelPlan;
			CheckBuild(B::FBuilder::Plan(QCancel, S, CancelPlan, E), E, "j16 cancel plan");

			bTriggerCancel = true;
			const auto CancelDec = B::FBuilder::CanSkipDeclarationDiscovery(*CancelPlan, CleanCred, true);
			Check(CancelDec.Status == B::EDeclarationDiscoverySkipStatus::Cancelled,
			    "J16 CanSkipDeclarationDiscovery must report Cancelled when cancelled");

			B::FTwoPhaseDiscoveryBuildResult CancelRes;
			const bool CancelOk = B::FBuilder::ExecuteWithDeclarationDiscovery(*CancelPlan, &CleanCred,
			    MakeDefaultHooks(CleanContract), CancelRes, E);
			Check(!CancelOk && CancelRes.FullDiscoveryCalls == 0 && !CancelRes.bRetriedFullDiscovery &&
			          Read(AppPath) == PreviousAppBytes && RunAppCode(AppPath) == 55,
			    "J16 cancellation must NOT retry discovery and must preserve previous valid output");
		}

		// 4d. Real compile error inside body must report honestly, NOT retry discovery, and preserve previous output!
		{
			const std::string PreviousAppBytes = Read(AppPath);
			const std::string BrokenBody =
			    "#define J16_SCALE 1\n"
			    "int g_seed = 10;\n"
			    "@J16Tag(tag=\"v1\")\n"
			    "struct Widget {\n"
			    "    int base = 5;\n"
			    "    int compute(int x) {\n"
			    "        return x + nonexistent_symbol_j16;\n"
			    "    }\n"
			    "};\n"
			    "int main() {\n"
			    "    Widget w = Widget();\n"
			    "    return w.compute(g_seed);\n"
			    "}\n";
			Write(MainPath, BrokenBody);
			std::shared_ptr<const B::FBuildPlan> BrokenPlan;
			CheckBuild(B::FBuilder::Plan(Q, S, BrokenPlan, E), E, "j16 broken body plan");
			B::FTwoPhaseDiscoveryBuildResult BrokenRes;
			const bool BrokenOk = B::FBuilder::ExecuteWithDeclarationDiscovery(*BrokenPlan, &CleanCred,
			    MakeDefaultHooks(CleanContract), BrokenRes, E);
			Check(!BrokenOk && E.Code == "compile" && BrokenRes.FullDiscoveryCalls == 0 &&
			          !BrokenRes.bRetriedFullDiscovery &&
			          Read(AppPath) == PreviousAppBytes && RunAppCode(AppPath) == 55,
			    "J16 real compile error must report honestly without retrying discovery and preserve previous output");
		}

		std::cout << "[PASS] UP-08 J16 revocable declaration discovery reuse, canonical reflection projection & single bounded retry\n";
	}
}
int main(int Count, char** Values)
{
	try
	{
		if (Count != 2) return 2;
		const auto Root = fs::absolute(PathUtil::FromUtf8(Values[1])) / ("build-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		fs::create_directories(Root);
		ProviderBoundaries(Root / "provider-boundaries");
		Exercise(Root);
		ScriptSteps(Root / "script-steps");
		SourceCompilation(Root / "source-options");
		HostImportPaths(Root / "host-imports");
		PublicationCancellation(Root / "publication-cancellation");
		ApplicationInspection(Root / "application-inspection");
		InspectionProcessing(Root / "inspection-processing");
		ModulePackageWriter(Root / "module-writer");
		LauncherInputs(Root / "launcher-inputs");
		CrossTargetApplications(Root / "cross-target");
		CrossTargetLayoutsAndMacOsApp(Root / "cross-layouts");
		ArchiveOnlyResourceRefresh(Root / "w14-resource-refresh");
		CompileReuseSessionSharing(Root / "w10-reuse-session");
		ProgramEntryReuseCacheabilityAndProof(Root / "build01-program-entry-proof");
		BuildKeyCommonFieldsAndInvalidation(Root / "u4-common-keys");
		ExternalCssHotReloadReuse(Root / "gui27-css-hotreload");
		Up07J14CatalogDigestAndLightweightPlanVerification(Root / "up07-j14");
		Up07J15LayerReuseAndSinglePassArchiveConsumption(Root / "up07-j15");
		Up08J16RevocableDeclarationDiscoveryReuseAndRetry(Root / "up08-j16");
		std::cout << "Build graph, references, source trees, cache and output ownership: passed\n";
		return 0;
	}
	catch (const std::exception& E)
	{
		std::cerr << E.what() << '\n';
		return 1;
	}
}
