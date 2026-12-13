// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptPath.h"
#include "VeroScriptBuild.h"
#include "VeroScriptSession.h"
#include "VeroScriptHost.h"
#include "VeroScriptExecutable.h"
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
			    "fresh v2 receipt must reuse program/entry.bin on pure-archive resource update");
		}
	}
	void ExternalCssHotReloadReuse(const fs::path& Root)
	{
		// GUI-27: External .vswcss file tagged with ECompileInputPurpose::Resource skips script recompile
		// on CSS-only edits (program/entry.bin bytes remain identical) while archive carries new CSS bytes!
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
			bool bAlsoReadAsDependency = false;
			void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput&) override
			{
				if (Context.Phase != ECompileProcessingPhase::Types || Context.Event != ECompileProcessingEvent::Module)
				{
					return;
				}
				if (bAlsoReadAsDependency && Context.ReadDependency)
				{
					std::string Content;
					Context.ReadDependency(StylePath, Content);
				}
				else if (Context.ReadResource)
				{
					FResourceRequest Req;
					Req.ProviderId = "gui27.styles";
					Req.ModuleId = "app";
					Req.Group = "styles";
					Req.Path = StylePath;
					FResourceData Data;
					Context.ReadResource(Req, Data);
				}
			}
		};

		const auto Dir = Root / "css-only";
		const auto CssPath = Dir / "styles/theme.vswcss";
		Write(Dir / "main.vs", "int main() { return 7; }\n");
		Write(CssPath, ".card { gap: 8px; }\n");

		const J Config = {
		    {"format", "veroscript-build"}, {"formatVersion", "0.1.1"}, {"platform", "host"},
		    {"defaultTargets", {"app"}},
		    {"targets", {{"app", {
		        {"kind", "application"},
		        {"entry", "main.vs"},
		        {"packageName", "gui27.css.hotreload"},
		        {"options", {{"version", "1.0.0"}}},
		        {"files", J::array({J{{"from", "styles/theme.vswcss"}, {"to", "resources/theme.vswcss"}}})},
		        {"output", "app.vsapp"}
		    }}}}};
		Write(Dir / "veroscript-build.json", Config.dump());

		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "gui27.style.reader";
		Desc.Version = "1.0.0";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, std::nullopt,
		    CompilePhaseMask(ECompileProcessingPhase::Types)});
		Desc.Cacheable = true;
		const std::string CssPathStr = "styles/theme.vswcss";
		Desc.Factory = [CssPathStr]()
		{
			auto P = std::make_unique<FStyleResourceProcessor>();
			P->StylePath = CssPathStr;
			return P;
		};
		std::string RegErr;
		Check(Registry->Register(std::move(Desc), RegErr), "register gui27 style processor: " + RegErr);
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
		Check(bool(Env), "create gui27 module env: " + EnvErr);

		B::FServices S;
		S.Application = A::CreateApplicationServices();
		S.Identity = "gui27-css-hotreload";
		S.Compile.ModuleEnvironment = Env;
		S.Compile.CompileProcessing.Registry = Registry;

		B::FBuildRequest Q;
		Q.ProjectRoot = PathUtil::ToUtf8(Dir);
		B::FDiagnostic E;
		std::shared_ptr<const B::FBuildPlan> Plan;
		B::FBuildResult ColdRes;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "gui27 cold plan");
		CheckBuild(B::FBuilder::Execute(*Plan, ColdRes, E), E, "gui27 cold exec");
		const std::string ColdSha = ColdRes.Targets.front().ProgramEntrySha256;
		const std::string ColdAppPath = ColdRes.Targets.front().Artifacts.front().Path;

		A::FDiagnostic AppErr;
		std::vector<std::uint8_t> ColdEntryBytes;
		{
			const auto ColdApp = A::FApplication::Open(ColdAppPath, A::CreateApplicationServices(), AppErr);
			FArtifactData EntryData;
			Check(bool(ColdApp) && ColdApp->Read("program/entry.bin", EntryData, AppErr), "read cold entry.bin");
			ColdEntryBytes = EntryData.Bytes;
		}
		ColdRes = {};

		// Edit ONLY external .vswcss -> must reuse program/entry.bin with identical bytes!
		Write(CssPath, ".card { gap: 24px; }\n");
		B::FBuildResult HotRes;
		CheckBuild(B::FBuilder::Plan(Q, S, Plan, E), E, "gui27 hot plan");
		CheckBuild(B::FBuilder::Execute(*Plan, HotRes, E), E, "gui27 hot exec");
		Check(HotRes.Targets.front().ReusedProgramEntry &&
		          HotRes.Targets.front().ProgramEmitCount == 0 &&
		          HotRes.Targets.front().ProgramEntrySha256 == ColdSha,
		    "GUI-27 CSS-only edit must skip script recompile and reuse program/entry.bin");
		{
			const auto HotApp = A::FApplication::Open(HotRes.Targets.front().Artifacts.front().Path,
			    A::CreateApplicationServices(), AppErr);
			FArtifactData HotEntryBytes, HotCssBytes;
			Check(bool(HotApp) && HotApp->Read("program/entry.bin", HotEntryBytes, AppErr) &&
			          HotEntryBytes.Bytes == ColdEntryBytes,
			    "GUI-27 program/entry.bin bytes must remain byte-for-byte identical");
			Check(HotApp->Read("resources/theme.vswcss", HotCssBytes, AppErr) &&
			          std::string(HotCssBytes.Bytes.begin(), HotCssBytes.Bytes.end()).find("24px") != std::string::npos,
			    "GUI-27 archive must carry updated .vswcss content");
		}
		std::cout << "[PASS] GUI-27 external CSS-only hot reload skips script recompile\n";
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
		ExternalCssHotReloadReuse(Root / "gui27-css-hotreload");
		std::cout << "Build graph, references, source trees, cache and output ownership: passed\n";
		return 0;
	}
	catch (const std::exception& E)
	{
		std::cerr << E.what() << '\n';
		return 1;
	}
}
