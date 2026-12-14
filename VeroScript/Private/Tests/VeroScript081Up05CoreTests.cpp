// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompileProcessing.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptVm.h"

#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace VeroScript;

namespace
{
	int GFailures = 0;

	void Check(bool Cond, const char* Expr, int Line)
	{
		if (!Cond)
		{
			std::cerr << "[FAIL] Line " << Line << ": " << Expr << "\n";
			++GFailures;
		}
	}

#define EXPECT(expr) Check(static_cast<bool>(expr), #expr, __LINE__)

	std::int32_t RunMainExitCode(const FBytecodeModule* Module, const IHostBindingCatalog* Bindings = nullptr)
	{
		if (!Module)
		{
			EXPECT(false);
			return -1;
		}
		std::ostringstream Output;
		std::ostringstream Errors;
		std::istringstream Input;
		VeroScriptVm Vm(Output, Input, Errors);
		VeroScript::Test::Configure(Vm);
		const bool bOk = Vm.Execute(
		    *Module, ERunMode::Script, {}, Bindings ? &Bindings->GetNativeFunctions() : nullptr);
		EXPECT(bOk);
		if (!bOk)
		{
			std::cerr << "VM error: " << Errors.str() << "\n";
			return -1;
		}
		return static_cast<std::int32_t>(Vm.GetProcessExitCode());
	}

	std::vector<std::uint32_t> CollectFunctionLineNumbers(const FBytecodeModule* Module, std::string_view FuncName)
	{
		std::vector<std::uint32_t> Lines;
		if (!Module) return Lines;
		for (const auto& Fn : Module->Functions)
		{
			if (Fn.Name == FuncName || Fn.Name.find(FuncName) != std::string::npos)
			{
				for (const auto& Entry : Fn.DebugLines)
				{
					if (Entry.Line != 0)
					{
						Lines.push_back(Entry.Line);
					}
				}
				break;
			}
		}
		return Lines;
	}

	struct FHostCallbackState
	{
		int Bias = 0;
		int Calls = 0;
		bool bDestroyed = false;
	};

	bool HostAddCallback(const FNativeCallContext& Context, FValue& OutReturn, std::string& OutError)
	{
		(void)OutError;
		auto* State = static_cast<FHostCallbackState*>(Context.UserData);
		if (!State || State->bDestroyed)
		{
			std::cerr << "[FATAL] Invoked callback on destroyed host state!\n";
			std::abort();
		}
		++State->Calls;
		const auto A = std::get<std::int32_t>(Context.Args[0]);
		const auto B = std::get<std::int32_t>(Context.Args[1]);
		OutReturn = static_cast<std::int32_t>(A + B + State->Bias);
		return true;
	}

	std::shared_ptr<FHostBindingRegistry> MakeHostRegistry(FHostCallbackState* State, bool bDifferentSemantics = false)
	{
		auto Reg = std::make_shared<FHostBindingRegistry>();
		std::vector<ENativeType> Params = bDifferentSemantics
		    ? std::vector<ENativeType>{ENativeType::Int, ENativeType::Int, ENativeType::Int}
		    : std::vector<ENativeType>{ENativeType::Int, ENativeType::Int};
		std::string Err;
		EXPECT(Reg->RegisterNative("host_add", ENativeType::Int, std::move(Params), &HostAddCallback, State, Err));
		return Reg;
	}

	// 1. J17: Consecutive body-only delta hits with multi-line + multi-byte UTF-8 shifts,
	//    exact bytecode/breakpoint/read-set equivalence with cold compilation.
	void TestJ17ConsecutiveBodyOnlyHitsAndUtf8LineShifts()
	{
		std::cout << "Running TestJ17ConsecutiveBodyOnlyHitsAndUtf8LineShifts...\n";
		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Opts;
		Opts.ReuseSession = Session;
		Opts.bBuildPreprocessLineMaps = true;
		Opts.bTrackInputSnapshot = true;

		const std::string SourceV1 =
		    "int helper(int x) {\n"
		    "    return x + 1;\n"
		    "}\n"
		    "struct Counter {\n"
		    "    int base = 10;\n"
		    "    int compute(int v) {\n"
		    "        return base + v;\n"
		    "    }\n"
		    "};\n"
		    "int after_shift(int a) {\n"
		    "    int t = a * 2;\n"
		    "    return t + 3;\n"
		    "}\n"
		    "int main() {\n"
		    "    Counter c = Counter();\n"
		    "    return helper(2) + c.compute(3) + after_shift(4);\n"
		    "}\n";

		const std::string SourceV2 =
		    "int helper(int x) {\n"
		    "    string tag = \"你好世界🚀\";\n"
		    "    int bonus = 5;\n"
		    "    int y = x + bonus;\n"
		    "    return y + 1;\n"
		    "}\n"
		    "struct Counter {\n"
		    "    int base = 10;\n"
		    "    int compute(int v) {\n"
		    "        // 中文注释🔥\n"
		    "        return base + v * 2;\n"
		    "    }\n"
		    "};\n"
		    "int after_shift(int a) {\n"
		    "    int t = a * 2;\n"
		    "    return t + 3;\n"
		    "}\n"
		    "int main() {\n"
		    "    Counter c = Counter();\n"
		    "    return helper(2) + c.compute(3) + after_shift(4);\n"
		    "}\n";

		// Second consecutive edit: delete lines & change same-line UTF-8 content.
		const std::string SourceV3 =
		    "int helper(int x) { string s = \"αβγδ😀\"; return x + 7; }\n"
		    "struct Counter {\n"
		    "    int base = 10;\n"
		    "    int compute(int v) {\n"
		    "        return base + v * 3;\n"
		    "    }\n"
		    "};\n"
		    "int after_shift(int a) {\n"
		    "    int t = a * 2;\n"
		    "    return t + 3;\n"
		    "}\n"
		    "int main() {\n"
		    "    Counter c = Counter();\n"
		    "    return helper(2) + c.compute(3) + after_shift(4);\n"
		    "}\n";

		const auto R1 = VeroScriptCompile::CompileSource(SourceV1, "j17_core.vs", Opts);
		if (!R1.bSuccess) std::cerr << "R1 err: " << R1.Error.Message << "\n";
		EXPECT(R1.bSuccess);
		EXPECT(R1.Diagnostics.empty());
		EXPECT(R1.ReuseStatistics.IncrementalPreparedHits == 0);
		EXPECT(RunMainExitCode(R1.Module.get()) == 3 + 13 + 11);

		// First body-only edit -> must hit incremental delta!
		const auto R2 = VeroScriptCompile::CompileSource(SourceV2, "j17_core.vs", Opts);
		if (!R2.bSuccess) std::cerr << "R2 err: " << R2.Error.Message << "\n";
		EXPECT(R2.bSuccess);
		EXPECT(R2.Diagnostics.empty());
		EXPECT(R2.ReuseStatistics.IncrementalPreparedHits == 1);
		EXPECT(R2.ReuseStatistics.IncrementalPreparedBodiesReplaced == 2);

		FCompileOptions ColdOpts;
		ColdOpts.bBuildPreprocessLineMaps = true;
		ColdOpts.bTrackInputSnapshot = true;
		const auto Cold2 = VeroScriptCompile::CompileSource(SourceV2, "j17_core.vs", ColdOpts);
		EXPECT(Cold2.bSuccess);
		EXPECT(RunMainExitCode(R2.Module.get()) == RunMainExitCode(Cold2.Module.get()));
		EXPECT(CollectFunctionLineNumbers(R2.Module.get(), "after_shift") ==
		       CollectFunctionLineNumbers(Cold2.Module.get(), "after_shift"));
		EXPECT(CollectFunctionLineNumbers(R2.Module.get(), "main") ==
		       CollectFunctionLineNumbers(Cold2.Module.get(), "main"));

		// Second consecutive body-only edit -> must also hit incremental delta!
		const auto R3 = VeroScriptCompile::CompileSource(SourceV3, "j17_core.vs", Opts);
		if (!R3.bSuccess) std::cerr << "R3 err: " << R3.Error.Message << "\n";
		EXPECT(R3.bSuccess);
		EXPECT(R3.Diagnostics.empty());
		EXPECT(R3.ReuseStatistics.IncrementalPreparedHits == 1);
		EXPECT(Session->GetStatistics().IncrementalPreparedHits == 2);

		const auto Cold3 = VeroScriptCompile::CompileSource(SourceV3, "j17_core.vs", ColdOpts);
		EXPECT(Cold3.bSuccess);
		EXPECT(RunMainExitCode(R3.Module.get()) == RunMainExitCode(Cold3.Module.get()));
		EXPECT(CollectFunctionLineNumbers(R3.Module.get(), "after_shift") ==
		       CollectFunctionLineNumbers(Cold3.Module.get(), "after_shift"));
		EXPECT(CollectFunctionLineNumbers(R3.Module.get(), "main") ==
		       CollectFunctionLineNumbers(Cold3.Module.get(), "main"));
	}

	// 2. J17: Unprovable shift & non-body changes fall back cleanly with explicit reason.
	void TestJ17UnprovableShiftAndNonBodyFallback()
	{
		std::cout << "Running TestJ17UnprovableShiftAndNonBodyFallback...\n";
		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Opts;
		Opts.ReuseSession = Session;
		Opts.bBuildPreprocessLineMaps = false; // No line maps when macros transform source -> UnprovableShift!

		const std::string MacroV1 =
		    "#define OFFSET 10\n"
		    "int f(int x) {\n"
		    "    return x + OFFSET;\n"
		    "}\n"
		    "int main() { return f(1); }\n";
		const std::string MacroV2 =
		    "#define OFFSET 10\n"
		    "int f(int x) {\n"
		    "    return x + OFFSET + 5;\n"
		    "}\n"
		    "int main() { return f(1); }\n";

		const auto R1 = VeroScriptCompile::CompileSource(MacroV1, "j17_macro.vs", Opts);
		EXPECT(R1.bSuccess);
		const auto R2 = VeroScriptCompile::CompileSource(MacroV2, "j17_macro.vs", Opts);
		EXPECT(R2.bSuccess);
		EXPECT(R2.ReuseStatistics.IncrementalPreparedHits == 0);
		EXPECT(R2.ReuseStatistics.IncrementalPreparedFallbacks == 1);
		EXPECT(R2.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::UnprovableShift);
		EXPECT(RunMainExitCode(R2.Module.get()) == 16);

		// Non-body change (signature change) -> NonBodyRegionChanged fallback.
		Opts.bBuildPreprocessLineMaps = true;
		Session->Clear();
		const std::string SigV1 = "int g(int a) { return a + 1; }\nint main() { return g(2); }\n";
		const std::string SigV2 = "int g(int b) { return b + 1; }\nint main() { return g(2); }\n";
		EXPECT(VeroScriptCompile::CompileSource(SigV1, "j17_sig.vs", Opts).bSuccess);
		const auto SigR2 = VeroScriptCompile::CompileSource(SigV2, "j17_sig.vs", Opts);
		EXPECT(SigR2.bSuccess);
		EXPECT(SigR2.ReuseStatistics.IncrementalPreparedHits == 0);
		EXPECT(SigR2.ReuseStatistics.IncrementalPreparedFallbacks == 1);
		EXPECT(SigR2.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::NonBodyRegionChanged);
	}

	// 3. J18: Different host semantics must reject; proven equivalent new host instance
	//    must rebind so freeing the old host instance still invokes the new host's callback!
	void TestJ18HostMismatchAndEquivalentHostRebind()
	{
		std::cout << "Running TestJ18HostMismatchAndEquivalentHostRebind...\n";
		auto Session = std::make_shared<FCompileReuseSession>();

		auto StateA = std::make_unique<FHostCallbackState>();
		StateA->Bias = 10;
		auto RegA = MakeHostRegistry(StateA.get(), false);
		auto SnapA = RegA->CreateRuntimeSnapshot();

		const std::string SrcV1 =
		    "int calc(int x) {\n"
		    "    return host_add(x, 2);\n"
		    "}\n"
		    "int main() { return calc(5); }\n";
		const std::string SrcV2 =
		    "int calc(int x) {\n"
		    "    return host_add(x, 3);\n"
		    "}\n"
		    "int main() { return calc(5); }\n";

		FCompileOptions OptsA;
		OptsA.ReuseSession = Session;
		OptsA.Bindings = SnapA.get();
		const auto R1 = VeroScriptCompile::CompileSource(SrcV1, "j18_host.vs", OptsA);
		EXPECT(R1.bSuccess);
		EXPECT(RunMainExitCode(R1.Module.get(), SnapA.get()) == 17);
		EXPECT(StateA->Calls == 1);

		// Case 1: Semantically different host B -> must reject with HostMismatch!
		FHostCallbackState StateB;
		StateB.Bias = 20;
		auto RegB = MakeHostRegistry(&StateB, true);
		auto SnapB = RegB->CreateRuntimeSnapshot();
		FCompileOptions OptsB;
		OptsB.ReuseSession = Session;
		OptsB.Bindings = SnapB.get();
		const std::string SrcB =
		    "int calc(int x) {\n"
		    "    return host_add(x, 2, 3);\n"
		    "}\n"
		    "int main() { return calc(5); }\n";
		const auto RB = VeroScriptCompile::CompileSource(SrcB, "j18_host.vs", OptsB);
		EXPECT(RB.bSuccess);
		EXPECT(RB.ReuseStatistics.IncrementalPreparedHits == 0);
		EXPECT(RB.ReuseStatistics.IncrementalPreparedFallbacks == 1);
		EXPECT(RB.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::HostMismatch);

		// Case 2: Semantically equivalent new host instance C -> must rebind via delta!
		Session->Clear();
		const auto R1Fresh = VeroScriptCompile::CompileSource(SrcV1, "j18_host.vs", OptsA);
		EXPECT(R1Fresh.bSuccess);

		FHostCallbackState StateC;
		StateC.Bias = 100;
		auto RegC = MakeHostRegistry(&StateC, false);
		auto SnapC = RegC->CreateRuntimeSnapshot();
		FCompileOptions OptsC;
		OptsC.ReuseSession = Session;
		OptsC.Bindings = SnapC.get();
		const auto RC = VeroScriptCompile::CompileSource(SrcV2, "j18_host.vs", OptsC);
		EXPECT(RC.bSuccess);
		EXPECT(RC.ReuseStatistics.IncrementalPreparedHits == 1);
		EXPECT(RC.ReuseStatistics.IncrementalPreparedHostRebinds == 1);
		EXPECT(RC.PreparedProgram->MatchesHost(nullptr, SnapC.get()));
		EXPECT(!RC.PreparedProgram->MatchesHost(nullptr, SnapA.get()));

		// Destroy/free old host A completely before executing!
		StateA->bDestroyed = true;
		SnapA.reset();
		RegA.reset();

		// Running RC with Host C must invoke Host C's callback (Bias = 100), never touching A!
		const auto ValC = RunMainExitCode(RC.Module.get(), SnapC.get());
		EXPECT(ValC == 108);
		EXPECT(StateC.Calls == 1);
	}

	// 4. J18: constexpr & deduced return signatures must conservatively reject & fall back.
	void TestJ18ConstexprAndDeducedReturnRejection()
	{
		std::cout << "Running TestJ18ConstexprAndDeducedReturnRejection...\n";
		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Opts;
		Opts.ReuseSession = Session;

		// constexpr function body change
		const std::string CeV1 =
		    "constexpr int Val() { return 10; }\n"
		    "int main() { return Val(); }\n";
		const std::string CeV2 =
		    "constexpr int Val() { return 42; }\n"
		    "int main() { return Val(); }\n";
		EXPECT(VeroScriptCompile::CompileSource(CeV1, "j18_ce.vs", Opts).bSuccess);
		const auto CeR2 = VeroScriptCompile::CompileSource(CeV2, "j18_ce.vs", Opts);
		EXPECT(CeR2.bSuccess);
		EXPECT(CeR2.ReuseStatistics.IncrementalPreparedHits == 0);
		EXPECT(CeR2.ReuseStatistics.IncrementalPreparedFallbacks == 1);
		EXPECT(CeR2.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::UnsupportedDeclarationShape);
		EXPECT(RunMainExitCode(CeR2.Module.get()) == 42);

		// auto deduced return body change
		Session->Clear();
		const std::string AutoV1 =
		    "auto MakeVal() { return 7; }\n"
		    "int main() { return MakeVal(); }\n";
		const std::string AutoV2 =
		    "auto MakeVal() { return 99; }\n"
		    "int main() { return MakeVal(); }\n";
		EXPECT(VeroScriptCompile::CompileSource(AutoV1, "j18_auto.vs", Opts).bSuccess);
		const auto AutoR2 = VeroScriptCompile::CompileSource(AutoV2, "j18_auto.vs", Opts);
		EXPECT(AutoR2.bSuccess);
		EXPECT(AutoR2.ReuseStatistics.IncrementalPreparedHits == 0);
		EXPECT(AutoR2.ReuseStatistics.IncrementalPreparedFallbacks == 1);
		EXPECT(AutoR2.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::UnsupportedDeclarationShape);
		EXPECT(RunMainExitCode(AutoR2.Module.get()) == 99);
	}

	// 5. J18: Body-observing processor, GeneratedOpRefs shift, and dependency/resource change.
	class FDepReadingMemberProcessor final : public ICompileProcessor
	{
	public:
		explicit FDepReadingMemberProcessor(std::string InDepPath) : DepPath(std::move(InDepPath)) {}

		void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
		{
			if (Context.Phase != ECompileProcessingPhase::Members || !Context.Declaration) return;
			if (Context.Declaration->Name != "TargetBox") return;
			std::string Content;
			int Val = 1;
			if (Context.ReadDependency && Context.ReadDependency(DepPath, Content))
			{
				Val = std::atoi(Content.c_str());
			}
			FCompileScope Scope;
			Scope.ModuleId = Context.ModuleId;
			Scope.OwnerId = Context.Declaration->Id;
			Scope.Snapshot = Context.Snapshot;
			Output.AddDeclaration(Scope, "public int GeneratedValue() { return " + std::to_string(Val) + "; }");
		}

	private:
		std::string DepPath;
	};

	class FBodyObserverProcessor final : public ICompileProcessor
	{
	public:
		void Process(const FCompileProcessingContext&, FCompileProcessingOutput&) override {}
	};

	void TestJ18ProcessorObservationGeneratedOpShiftAndDepChange()
	{
		std::cout << "Running TestJ18ProcessorObservationGeneratedOpShiftAndDepChange...\n";

		// Part A: Processor that observes bodies -> must reject with ProcessorIncompatible.
		{
			auto Registry = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Desc;
			Desc.ProcessorId = "test.body.observer";
			Desc.Version = "1.0.0";
			Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Bodies);
			Desc.Operations = 0;
			Desc.Subscriptions = {{ECompileProcessingEvent::Declaration, AnnotationTargetMask(EAnnotationTarget::Function)}};
			Desc.Factory = []() { return std::make_unique<FBodyObserverProcessor>(); };
			Desc.Capabilities.bRequiresSyntaxNodes = false;
			Desc.Capabilities.bBodyPhaseCanAffectDeclarations = false;
			Desc.Capabilities.BodyReadPhases = CompilePhaseMask(ECompileProcessingPhase::Bodies);
			Desc.Capabilities.bReadsComments = false;
			Desc.Capabilities.bPositionSensitive = false;
			std::string Err;
			EXPECT(Registry->Register(std::move(Desc), Err));
			Registry->Freeze();

			auto Session = std::make_shared<FCompileReuseSession>();
			FCompileOptions Opts;
			Opts.ReuseSession = Session;
			Opts.CompileProcessing.Registry = Registry;
			Opts.CompileProcessing.ImplementationFingerprint = "body-observer-v1";

			const std::string S1 = "int f() { return 1; }\nint main() { return f(); }\n";
			const std::string S2 = "int f() { return 2; }\nint main() { return f(); }\n";
			EXPECT(VeroScriptCompile::CompileSource(S1, "j18_obs.vs", Opts).bSuccess);
			const auto R2 = VeroScriptCompile::CompileSource(S2, "j18_obs.vs", Opts);
			EXPECT(R2.bSuccess);
			EXPECT(R2.ReuseStatistics.IncrementalPreparedHits == 0);
			EXPECT(R2.ReuseStatistics.IncrementalPreparedFallbacks == 1);
			EXPECT(R2.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::ProcessorIncompatible);
		}

		// Part B: Non-body-observing member generator + resource/dependency file + GeneratedOpRefs shift.
		{
			const auto TempDir = std::filesystem::temp_directory_path() / "veroscript_up05_j18_dep";
			std::filesystem::create_directories(TempDir);
			const auto DepFile = TempDir / "value.txt";
			{
				std::ofstream Out(DepFile);
				Out << "55";
			}
			const std::string DepPath = DepFile.string();

			auto Registry = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc Desc;
			Desc.ProcessorId = "test.member.gen";
			Desc.Version = "1.0.0";
			Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
			Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
			Desc.Subscriptions = {{ECompileProcessingEvent::Declaration, AnnotationTargetMask(EAnnotationTarget::Class)}};
			Desc.Factory = [DepPath]() { return std::make_unique<FDepReadingMemberProcessor>(DepPath); };
			Desc.Capabilities.bRequiresSyntaxNodes = false;
			Desc.Capabilities.bBodyPhaseCanAffectDeclarations = false;
			Desc.Capabilities.BodyReadPhases = 0;
			Desc.Capabilities.bReadsComments = false;
			Desc.Capabilities.bPositionSensitive = false;
			std::string Err;
			EXPECT(Registry->Register(std::move(Desc), Err));
			Registry->Freeze();

			FModuleEnvironmentDesc EnvDesc;
			EnvDesc.bStrictSources = false;
			EnvDesc.Scopes.push_back({"app", {}, false});
			EnvDesc.EntryOwnerId = "app";
			EnvDesc.SourceRoots.push_back({TempDir.string(), "app"});
			EnvDesc.CompileProcessing.Registry = Registry;
			EnvDesc.CompileProcessing.ImplementationFingerprint = "member-gen-v1";
			auto Env = FModuleEnvironment::Create(EnvDesc, Err);
			if (!Env) std::cerr << "Env err: " << Err << "\n";
			EXPECT(Env != nullptr);

			auto Session = std::make_shared<FCompileReuseSession>();
			FCompileOptions Opts;
			Opts.ReuseSession = Session;
			Opts.ModuleEnvironment = Env;
			Opts.bBuildPreprocessLineMaps = true;

			const std::string SourceBase =
			    "int before_box() {\n"
			    "    return 1;\n"
			    "}\n"
			    "class TargetBox {\n"
			    "    public int x = 0;\n"
			    "};\n"
			    "int after_box() {\n"
			    "    return 2;\n"
			    "}\n"
			    "int main() {\n"
			    "    TargetBox b = new TargetBox();\n"
			    "    return before_box() + b.GeneratedValue() + after_box();\n"
			    "}\n";

			// Edit AFTER TargetBox: TargetBox anchor does NOT shift -> INCREMENTAL HIT!
			const std::string SourceEditAfter =
			    "int before_box() {\n"
			    "    return 1;\n"
			    "}\n"
			    "class TargetBox {\n"
			    "    public int x = 0;\n"
			    "};\n"
			    "int after_box() {\n"
			    "    int k = 10;\n"
			    "    return k + 2;\n"
			    "}\n"
			    "int main() {\n"
			    "    TargetBox b = new TargetBox();\n"
			    "    return before_box() + b.GeneratedValue() + after_box();\n"
			    "}\n";

			// Edit BEFORE TargetBox (adds lines so TargetBox shifts!) -> GeneratedOpRelocationFailed!
			const std::string SourceShiftBefore =
			    "int before_box() {\n"
			    "    int a = 3;\n"
			    "    int b = 4;\n"
			    "    return a + b;\n"
			    "}\n"
			    "class TargetBox {\n"
			    "    public int x = 0;\n"
			    "};\n"
			    "int after_box() {\n"
			    "    int k = 10;\n"
			    "    return k + 2;\n"
			    "}\n"
			    "int main() {\n"
			    "    TargetBox b = new TargetBox();\n"
			    "    return before_box() + b.GeneratedValue() + after_box();\n"
			    "}\n";

			const auto R1 = VeroScriptCompile::CompileSource(SourceBase, (TempDir / "entry.vs").string(), Opts);
			if (!R1.bSuccess) std::cerr << "PartB R1 err: " << R1.Error.Message << "\n";
			EXPECT(R1.bSuccess);
			EXPECT(RunMainExitCode(R1.Module.get()) == 1 + 55 + 2);

			const auto R2 = VeroScriptCompile::CompileSource(SourceEditAfter, (TempDir / "entry.vs").string(), Opts);
			EXPECT(R2.bSuccess);
			EXPECT(R2.ReuseStatistics.IncrementalPreparedHits == 1);
			EXPECT(RunMainExitCode(R2.Module.get()) == 1 + 55 + 12);

			const auto R3 = VeroScriptCompile::CompileSource(SourceShiftBefore, (TempDir / "entry.vs").string(), Opts);
			EXPECT(R3.bSuccess);
			EXPECT(R3.ReuseStatistics.IncrementalPreparedHits == 0);
			EXPECT(R3.ReuseStatistics.IncrementalPreparedFallbacks == 1);
			EXPECT(R3.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::GeneratedOpRelocationFailed);
			EXPECT(RunMainExitCode(R3.Module.get()) == 7 + 55 + 12);

			// Now modify dependency file content -> must reject with DependenciesChanged!
			{
				std::ofstream Out(DepFile);
				Out << "88";
			}
			const auto R4 = VeroScriptCompile::CompileSource(SourceEditAfter, (TempDir / "entry.vs").string(), Opts);
			EXPECT(R4.bSuccess);
			EXPECT(R4.ReuseStatistics.IncrementalPreparedHits == 0);
			EXPECT(R4.ReuseStatistics.IncrementalPreparedFallbacks == 1);
			EXPECT(R4.ReuseStatistics.LastIncrementalPreparedRejectReason == EBodyDeltaRejectReason::DependenciesChanged);
			EXPECT(RunMainExitCode(R4.Module.get()) == 1 + 88 + 12);

			std::error_code EC;
			std::filesystem::remove_all(TempDir, EC);
		}
	}

	// 6. J18: Syntax error -> fix recovers incremental delta; cancellation never pollutes next version.
	void TestJ18SyntaxErrorRecoveryAndCancellationIsolation()
	{
		std::cout << "Running TestJ18SyntaxErrorRecoveryAndCancellationIsolation...\n";
		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Opts;
		Opts.ReuseSession = Session;

		const std::string GoodV1 = "int f() { return 10; }\nint main() { return f(); }\n";
		const std::string BadV2 = "int f() { return 10 + ; }\nint main() { return f(); }\n";
		const std::string FixedV3 = "int f() { return 25; }\nint main() { return f(); }\n";
		const std::string CancelledV4 = "int f() { return 77; }\nint main() { return f(); }\n";
		const std::string GoodV5 = "int f() { return 30; }\nint main() { return f(); }\n";

		EXPECT(VeroScriptCompile::CompileSource(GoodV1, "j18_rec.vs", Opts).bSuccess);
		const auto BadRes = VeroScriptCompile::CompileSource(BadV2, "j18_rec.vs", Opts);
		EXPECT(!BadRes.bSuccess);

		// Fixing the syntax error must recover incremental delta from GoodV1!
		const auto FixedRes = VeroScriptCompile::CompileSource(FixedV3, "j18_rec.vs", Opts);
		EXPECT(FixedRes.bSuccess);
		EXPECT(FixedRes.ReuseStatistics.IncrementalPreparedHits == 1);
		EXPECT(RunMainExitCode(FixedRes.Module.get()) == 25);

		// Cancellation during compile must not pollute the session for GoodV5.
		bool bThrewCancel = false;
		try
		{
			FAnalysisControlScope CancelScope([]() { return true; }, {});
			(void)VeroScriptCompile::CompileSource(CancelledV4, "j18_rec.vs", Opts);
		}
		catch (const FAnalysisCancelled&)
		{
			bThrewCancel = true;
		}
		EXPECT(bThrewCancel);

		const auto FinalRes = VeroScriptCompile::CompileSource(GoodV5, "j18_rec.vs", Opts);
		EXPECT(FinalRes.bSuccess);
		EXPECT(FinalRes.ReuseStatistics.IncrementalPreparedHits == 1);
		EXPECT(RunMainExitCode(FinalRes.Module.get()) == 30);
	}

	// 7. UP-05 byte-for-byte serialization parity: width/line body edits must refresh
	//    :accepted / :active-input SourceMetadata documents so serialized bytecode matches cold compile.
	void TestUp05BytecodeSerializationParityOnWidthAndLineShift()
	{
		std::cout << "Running TestUp05BytecodeSerializationParityOnWidthAndLineShift...\n";
		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions WarmOpts;
		WarmOpts.ReuseSession = Session;
		FCompileOptions ColdOpts;

		const std::string Before = "int Read(){ int a=8; return a+1; }\nint main(){return Read();}";
		const std::string AfterCol = "int Read(){ int a=8;     return a+1; }\nint main(){return Read();}";
		const std::string AfterLine = "int Read(){ int a=8;\nreturn a+1; }\nint main(){return Read();}";

		EXPECT(VeroScriptCompile::CompileSource(Before, "up05_parity.vs", WarmOpts).bSuccess);
		for (const std::string& Edited : {AfterCol, AfterLine})
		{
			const auto Warm = VeroScriptCompile::CompileSource(Edited, "up05_parity.vs", WarmOpts);
			const auto Cold = VeroScriptCompile::CompileSource(Edited, "up05_parity.vs", ColdOpts);
			EXPECT(Warm.bSuccess && Cold.bSuccess && Warm.Module && Cold.Module);
			EXPECT(Warm.ReuseStatistics.IncrementalPreparedHits >= 1);
			std::vector<std::uint8_t> WarmBytes, ColdBytes;
			std::string Err;
			EXPECT(VeroScriptBytecodeIO::SerializeBytecode(*Warm.Module, 0, WarmBytes, Err));
			EXPECT(VeroScriptBytecodeIO::SerializeBytecode(*Cold.Module, 0, ColdBytes, Err));
			EXPECT(WarmBytes == ColdBytes);
		}
	}
} // namespace

int main()
{
	TestJ17ConsecutiveBodyOnlyHitsAndUtf8LineShifts();
	TestJ17UnprovableShiftAndNonBodyFallback();
	TestJ18HostMismatchAndEquivalentHostRebind();
	TestJ18ConstexprAndDeducedReturnRejection();
	TestJ18ProcessorObservationGeneratedOpShiftAndDepChange();
	TestJ18SyntaxErrorRecoveryAndCancellationIsolation();
	TestUp05BytecodeSerializationParityOnWidthAndLineShift();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081Up05CoreTests FAILED with " << GFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "VeroScript081Up05CoreTests PASSED.\n";
	return 0;
}
