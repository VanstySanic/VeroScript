// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptBytecode.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptPath.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptVm.h"
#include "Compiler/VeroScriptDiskIncrementalCache.h"
#include "Compiler/VeroScriptEmissionCache.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using namespace VeroScript;

	int gFailures = 0;

	bool Expect(const bool Condition, const char* Label)
	{
		if (!Condition)
		{
			std::cerr << "[FAIL] " << Label << "\n";
			++gFailures;
			return false;
		}
		return true;
	}

	bool CheckCategorySumInvariant(const FCompileReuseStatistics& Stats, const char* Context)
	{
		const std::size_t Sum =
		    Stats.CaptureRejectGenericInstantiation +
		    Stats.CaptureRejectImplicitSpecialMember +
		    Stats.CaptureRejectGenericStaticField +
		    Stats.CaptureRejectClosure +
		    Stats.CaptureRejectUnclassified;
		if (Sum != Stats.CaptureRejectSideEffect)
		{
			std::cerr << "[FAIL] Category sum invariant violated in " << Context
			          << ": sum=" << Sum << " vs CaptureRejectSideEffect=" << Stats.CaptureRejectSideEffect << "\n";
			++gFailures;
			return false;
		}
		return true;
	}

	bool ExecuteToOutputAndCode(const FBytecodeModule& Module, std::string& OutStdout, int& OutCode)
	{
		std::ostringstream Out;
		VeroScriptVm Vm(Out);
		VeroScript::Test::Configure(Vm);
		if (!Vm.Execute(Module, ERunMode::Script))
		{
			return false;
		}
		OutStdout = Out.str();
		OutCode = Vm.GetProcessExitCode();
		return true;
	}

	std::size_t CountFunctionsContaining(const FBytecodeModule& Module, const std::string_view Substring)
	{
		std::size_t Count = 0;
		for (const auto& Fn : Module.Functions)
		{
			if (Fn.Name.find(Substring) != std::string::npos)
			{
				++Count;
			}
		}
		return Count;
	}

	// =========================================================================
	// 1. Phase 1: exact primary-reason classification, separation from replay
	//    side-effect rejections, and zero half-records on rejection.
	// =========================================================================
	bool TestPhase1ClassificationAndNoHalfRecords()
	{
		const std::string Source =
		    "template<typename T> T PureId(T x) { return x + 1; }\n"
		    "struct PairBox { int a = 1; int b = 2; };\n"
		    "template<typename T> struct StaticCounter {\n"
		    "    static int Hits = 7;\n"
		    "    T val;\n"
		    "};\n"
		    "int UseGeneric(int v) { return PureId<int>(v); }\n"
		    "int UseImplicitAssign(int v) {\n"
		    "    PairBox p1 = PairBox();\n"
		    "    PairBox p2 = PairBox();\n"
		    "    p2.a = v;\n"
		    "    p1 = p2;\n"
		    "    return p1.a + p1.b;\n"
		    "}\n"
		    "int UseGenericStatic() {\n"
		    "    StaticCounter<int> s = StaticCounter<int>();\n"
		    "    s.val = StaticCounter<int>::Hits;\n"
		    "    return s.val;\n"
		    "}\n"
		    "int PlainFn(int x) { return x * 3; }\n"
		    "int main() { return UseGeneric(5) + UseImplicitAssign(4) + UseGenericStatic() + PlainFn(2); }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bRecordFunctionReuseIdentities = true;
		SessionOpts.bEnableSharedPureInstancePrototype = false; // Phase 1 observation mode
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);

		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto Res = VeroScriptCompile::CompileSource(Source, "phase1_classify.vs", Opts);
		if (!Expect(Res.bSuccess && Res.Module, "Phase1: compile succeeds")) return false;

		const auto& Stats = Res.ReuseStatistics;
		if (!CheckCategorySumInvariant(Stats, "Phase1 cold")) return false;
		if (!Expect(Stats.CaptureRejectSideEffect >= 2, "Phase1: side-effect rejections recorded")) return false;
		if (!Expect(Stats.CaptureRejectGenericInstantiation >= 1, "Phase1: GenericInstantiation classified")) return false;
		if (!Expect(Stats.CaptureRejectGenericStaticField >= 1, "Phase1: GenericStaticField classified")) return false;
		if (!Expect(Stats.ReplayRejectSideEffect == 0, "Phase1: ReplayRejectSideEffect strictly separate from CaptureRejectSideEffect")) return false;
		if (!Expect(Stats.CaptureRejectUniqueItems >= 2, "Phase1: unique rejected items tracked")) return false;
		if (!Expect(Stats.CaptureRejectReclaimableBytes > 0, "Phase1: reclaimable bytes tracked")) return false;

		// Verify zero half-records: on a 2nd compile in Phase 1 mode, PlainFn replays while
		// UseGeneric (rejected on cold) is NOT in cache and must re-emit cleanly.
		const auto Res2 = VeroScriptCompile::CompileSource(Source, "phase1_classify.vs", Opts);
		if (!Expect(Res2.bSuccess && Res2.Module, "Phase1: 2nd compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Res2.ReuseStatistics, "Phase1 hot")) return false;
		if (!Expect(Res2.ReuseStatistics.ReusedFunctions >= 1, "Phase1: PlainFn replays cleanly")) return false;
		if (!Expect(Res2.ReuseStatistics.EmissionCacheMissNotWritten >= 2, "Phase1: rejected functions left zero half-records")) return false;

		// Also verify direct FCompileEmissionScope telemetry fields (events, summaries, transactions).
		{
			auto Cache = std::make_shared<FCompileEmissionCache>();
			FCompileEmissionScope Scope(Cache, true, false);
			auto NoSessionOpts = VeroScript::Test::MakeCompileOptions();
			const auto DirectRes = VeroScriptCompile::CompileSource(Source, "phase1_direct.vs", NoSessionOpts);
			if (!Expect(DirectRes.bSuccess && DirectRes.Module, "Phase1 direct: compile succeeds")) return false;
			if (!Expect(Scope.CaptureRejectionEvents.size() == Scope.Stats.CaptureRejectSideEffect,
			        "Phase1 direct: event count == CaptureRejectSideEffect")) return false;
			if (!Expect(!Scope.CaptureRejectionSummaries.empty(),
			        "Phase1 direct: rejection summaries populated")) return false;
			for (const auto& Ev : Scope.CaptureRejectionEvents)
			{
				if (!Expect(Ev.TransactionId > 0 && !Ev.SourceFunctionName.empty() && !Ev.CanonicalInstanceKey.empty(),
				        "Phase1 direct: event records transaction id, source function, canonical key")) return false;
				if (!Expect(Cache->Find(Ev.SourceFunctionName) == nullptr,
				        "Phase1 direct: rejected source function has zero half-record in cache")) return false;
			}
		}

		// Verify VM equivalence with fresh full compile.
		auto FreshOpts = VeroScript::Test::MakeCompileOptions();
		const auto Fresh = VeroScriptCompile::CompileSource(Source, "phase1_classify.vs", FreshOpts);
		std::string OutA, OutB;
		int CodeA = -1, CodeB = -2;
		if (!Expect(ExecuteToOutputAndCode(*Res2.Module, OutA, CodeA) &&
		        ExecuteToOutputAndCode(*Fresh.Module, OutB, CodeB),
		        "Phase1: VM execution succeeds")) return false;
		if (!Expect(CodeA == CodeB && OutA == OutB, "Phase1: VM output matches full compile")) return false;

		return true;
	}

	// =========================================================================
	// 2. Phase 2: Double callers sharing a pure generic function instance
	//    with unique module-owned slot (never duplicated).
	// =========================================================================
	bool TestPhase2DoubleCallersAndUniqueSlot()
	{
		const std::string Source =
		    "template<typename T> T DoubleId(T x) { return x * 2 + 1; }\n"
		    "int CallerA(int x) { return DoubleId<int>(x) + 10; }\n"
		    "int CallerB(int x) { return DoubleId<int>(x) * 3; }\n"
		    "int main() { return CallerA(4) + CallerB(5); }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bRecordFunctionReuseIdentities = true;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);

		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto Cold = VeroScriptCompile::CompileSource(Source, "double_callers.vs", Opts);
		if (!Expect(Cold.bSuccess && Cold.Module, "DoubleCallers: cold compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Cold.ReuseStatistics, "DoubleCallers cold")) return false;
		if (!Expect(Cold.ReuseStatistics.CaptureRejectSideEffect == 0,
		        "DoubleCallers: cold compile has 0 CaptureRejectSideEffect with Phase 2")) return false;
		if (!Expect(Cold.ReuseStatistics.CapturedSharedPureInstances == 1,
		        "DoubleCallers: exactly 1 pure shared instance captured")) return false;
		if (!Expect(CountFunctionsContaining(*Cold.Module, "DoubleId#") == 1,
		        "DoubleCallers: cold module has unique slot for DoubleId<int>")) return false;

		const auto Hot = VeroScriptCompile::CompileSource(Source, "double_callers.vs", Opts);
		if (!Expect(Hot.bSuccess && Hot.Module, "DoubleCallers: hot compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Hot.ReuseStatistics, "DoubleCallers hot")) return false;
		if (!Expect(Hot.ReuseStatistics.EmittedFunctions == 0,
		        "DoubleCallers: hot compile emits 0 functions (full replay)")) return false;
		if (!Expect(Hot.ReuseStatistics.ReusedFunctions >= 3,
		        "DoubleCallers: all 3 callers (CallerA, CallerB, main) replayed")) return false;
		if (!Expect(Hot.ReuseStatistics.MaterializedSharedPureInstances == 1,
		        "DoubleCallers: DoubleId<int> materialized exactly once")) return false;
		if (!Expect(Hot.ReuseStatistics.ReusedSharedPureInstances >= 1,
		        "DoubleCallers: second caller reused existing DoubleId<int> slot")) return false;
		if (!Expect(CountFunctionsContaining(*Hot.Module, "DoubleId#") == 1,
		        "DoubleCallers: hot module has unique slot for DoubleId<int>")) return false;

		auto FreshOpts = VeroScript::Test::MakeCompileOptions();
		const auto Fresh = VeroScriptCompile::CompileSource(Source, "double_callers.vs", FreshOpts);
		std::string OutHot, OutFresh;
		int CodeHot = -1, CodeFresh = -2;
		if (!Expect(ExecuteToOutputAndCode(*Hot.Module, OutHot, CodeHot) &&
		        ExecuteToOutputAndCode(*Fresh.Module, OutFresh, CodeFresh),
		        "DoubleCallers: VM execution succeeds")) return false;
		if (!Expect(CodeHot == CodeFresh && CodeHot == 52 && OutHot == OutFresh,
		        "DoubleCallers: VM result matches full compile (52)")) return false;

		return true;
	}

	// =========================================================================
	// 3. Phase 2: Diamond sharing (Top -> MidLeft<int>, MidRight<int> -> Leaf<int>)
	// =========================================================================
	bool TestPhase2DiamondSharing()
	{
		const std::string Source =
		    "template<typename T> T Leaf(T x) { return x + 3; }\n"
		    "template<typename T> T MidLeft(T x) { return Leaf<T>(x) * 2; }\n"
		    "template<typename T> T MidRight(T x) { return Leaf<T>(x) + 5; }\n"
		    "int Top(int x) { return MidLeft<int>(x) + MidRight<int>(x); }\n"
		    "int main() { return Top(4); }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);

		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto Cold = VeroScriptCompile::CompileSource(Source, "diamond.vs", Opts);
		if (!Expect(Cold.bSuccess && Cold.Module, "Diamond: cold compile succeeds")) return false;
		if (!Expect(Cold.ReuseStatistics.CaptureRejectSideEffect == 0, "Diamond: 0 side-effect rejections")) return false;
		if (!Expect(Cold.ReuseStatistics.CapturedSharedPureInstances == 3,
		        "Diamond: captured 3 pure shared nodes (Leaf, MidLeft, MidRight)")) return false;

		const auto Hot = VeroScriptCompile::CompileSource(Source, "diamond.vs", Opts);
		if (!Expect(Hot.bSuccess && Hot.Module, "Diamond: hot compile succeeds")) return false;
		if (!Expect(Hot.ReuseStatistics.EmittedFunctions == 0 && Hot.ReuseStatistics.ReusedFunctions >= 2,
		        "Diamond: Top and main replayed cleanly")) return false;
		if (!Expect(Hot.ReuseStatistics.MaterializedSharedPureInstances == 3,
		        "Diamond: all 3 shared nodes materialized once in topological order")) return false;
		if (!Expect(CountFunctionsContaining(*Hot.Module, "Leaf#") == 1 &&
		        CountFunctionsContaining(*Hot.Module, "MidLeft#") == 1 &&
		        CountFunctionsContaining(*Hot.Module, "MidRight#") == 1,
		        "Diamond: every shared node occupies a unique slot")) return false;

		auto FreshOpts = VeroScript::Test::MakeCompileOptions();
		const auto Fresh = VeroScriptCompile::CompileSource(Source, "diamond.vs", FreshOpts);
		std::string OutHot, OutFresh;
		int CodeHot = -1, CodeFresh = -2;
		if (!Expect(ExecuteToOutputAndCode(*Hot.Module, OutHot, CodeHot) &&
		        ExecuteToOutputAndCode(*Fresh.Module, OutFresh, CodeFresh),
		        "Diamond: VM execution succeeds")) return false;
		if (!Expect(CodeHot == CodeFresh && CodeHot == 26 && OutHot == OutFresh,
		        "Diamond: VM result matches full compile (26)")) return false;

		return true;
	}

	// =========================================================================
	// 4. Phase 2: First caller deleted, modified, swapped, and template body
	//    edited (reverse invalidation).
	// =========================================================================
	bool TestPhase2FirstCallerDeletedModifiedSwappedAndReverseInvalidation()
	{
		const std::string SourceV1 =
		    "template<typename T> T SharedId(T x) { return x + 1; }\n"
		    "int FirstCaller(int x) { return SharedId<int>(x) + 10; }\n"
		    "int SecondCaller(int x) { return SharedId<int>(x) + 20; }\n"
		    "int ThirdCaller(int x) { return SharedId<int>(x) + 30; }\n"
		    "int main() { return FirstCaller(1) + SecondCaller(2) + ThirdCaller(3); }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bRecordFunctionReuseIdentities = true;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);

		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto ResV1 = VeroScriptCompile::CompileSource(SourceV1, "caller_mut.vs", Opts);
		if (!Expect(ResV1.bSuccess && ResV1.Module, "CallerMut: V1 cold compile succeeds")) return false;
		if (!Expect(ResV1.ReuseStatistics.CapturedSharedPureInstances == 1, "CallerMut: V1 captures SharedId<int>")) return false;

		// Sub-case A: Delete FirstCaller completely! SecondCaller & ThirdCaller must NOT lose SharedId<int>!
		const std::string SourceDeleted =
		    "template<typename T> T SharedId(T x) { return x + 1; }\n"
		    "int SecondCaller(int x) { return SharedId<int>(x) + 20; }\n"
		    "int ThirdCaller(int x) { return SharedId<int>(x) + 30; }\n"
		    "int main() { return SecondCaller(2) + ThirdCaller(3); }\n";
		const auto ResDel = VeroScriptCompile::CompileSource(SourceDeleted, "caller_mut.vs", Opts);
		if (!Expect(ResDel.bSuccess && ResDel.Module, "CallerMut: delete-first compile succeeds")) return false;
		if (!Expect(ResDel.ReuseStatistics.ReusedFunctions >= 2,
		        "CallerMut: SecondCaller and ThirdCaller replay after FirstCaller deleted")) return false;
		if (!Expect(ResDel.ReuseStatistics.MaterializedSharedPureInstances == 1,
		        "CallerMut: SecondCaller materializes SharedId<int> uniquely")) return false;
		if (!Expect(CountFunctionsContaining(*ResDel.Module, "SharedId#") == 1,
		        "CallerMut: unique SharedId<int> slot after FirstCaller deleted")) return false;
		{
			auto Fresh = VeroScriptCompile::CompileSource(SourceDeleted, "caller_mut.vs", VeroScript::Test::MakeCompileOptions());
			std::string OutA, OutB;
			int CodeA = -1, CodeB = -2;
			if (!Expect(ExecuteToOutputAndCode(*ResDel.Module, OutA, CodeA) &&
			        ExecuteToOutputAndCode(*Fresh.Module, OutB, CodeB) && CodeA == CodeB && CodeA == 57,
			        "CallerMut: delete-first VM result matches full compile (57)")) return false;
		}

		// Sub-case B: Swap order (ThirdCaller before FirstCaller, FirstCaller modified)!
		const std::string SourceSwapped =
		    "template<typename T> T SharedId(T x) { return x + 1; }\n"
		    "int ThirdCaller(int x) { return SharedId<int>(x) + 30; }\n"
		    "int SecondCaller(int x) { return SharedId<int>(x) + 20; }\n"
		    "int FirstCaller(int x) { return SharedId<int>(x) + 100; }\n"
		    "int main() { return FirstCaller(1) + SecondCaller(2) + ThirdCaller(3); }\n";
		const auto ResSwap = VeroScriptCompile::CompileSource(SourceSwapped, "caller_mut.vs", Opts);
		if (!Expect(ResSwap.bSuccess && ResSwap.Module, "CallerMut: swap+modify compile succeeds")) return false;
		if (!Expect(ResSwap.ReuseStatistics.ReusedFunctions >= 2,
		        "CallerMut: ThirdCaller and SecondCaller replay after swap")) return false;
		if (!Expect(CountFunctionsContaining(*ResSwap.Module, "SharedId#") == 1,
		        "CallerMut: unique SharedId<int> slot after swap")) return false;
		{
			auto Fresh = VeroScriptCompile::CompileSource(SourceSwapped, "caller_mut.vs", VeroScript::Test::MakeCompileOptions());
			std::string OutA, OutB;
			int CodeA = -1, CodeB = -2;
			if (!Expect(ExecuteToOutputAndCode(*ResSwap.Module, OutA, CodeA) &&
			        ExecuteToOutputAndCode(*Fresh.Module, OutB, CodeB) && CodeA == CodeB && CodeA == 159,
			        "CallerMut: swap+modify VM result matches full compile (159)")) return false;
		}

		// Sub-case C: Edit SharedId template body -> reverse invalidation must prevent stale replay!
		const std::string SourceTemplateEdited =
		    "template<typename T> T SharedId(T x) { return x + 50; }\n"
		    "int ThirdCaller(int x) { return SharedId<int>(x) + 30; }\n"
		    "int SecondCaller(int x) { return SharedId<int>(x) + 20; }\n"
		    "int FirstCaller(int x) { return SharedId<int>(x) + 100; }\n"
		    "int main() { return FirstCaller(1) + SecondCaller(2) + ThirdCaller(3); }\n";
		const auto ResTpl = VeroScriptCompile::CompileSource(SourceTemplateEdited, "caller_mut.vs", Opts);
		if (!Expect(ResTpl.bSuccess && ResTpl.Module, "CallerMut: template-edited compile succeeds")) return false;
		{
			auto Fresh = VeroScriptCompile::CompileSource(SourceTemplateEdited, "caller_mut.vs", VeroScript::Test::MakeCompileOptions());
			std::string OutA, OutB;
			int CodeA = -1, CodeB = -2;
			if (!Expect(ExecuteToOutputAndCode(*ResTpl.Module, OutA, CodeA) &&
			        ExecuteToOutputAndCode(*Fresh.Module, OutB, CodeB) && CodeA == CodeB && CodeA == 306,
			        "CallerMut: template body edit invalidated stale shared node (306)")) return false;
		}

		return true;
	}

	// =========================================================================
	// 5. Phase 2 negative: Implicit special member keeps original rejection &
	//    matches full compile.
	// =========================================================================
	bool TestPhase2ImplicitSpecialMemberRejected()
	{
		const std::string Source =
		    "struct Box { int a = 3; int b = 4; };\n"
		    "int CopyBoxes(int v) {\n"
		    "    Box x = Box();\n"
		    "    Box y = Box();\n"
		    "    y.a = v;\n"
		    "    x = y;\n"
		    "    return x.a + x.b;\n"
		    "}\n"
		    "int main() { return CopyBoxes(11); }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);
		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto Res = VeroScriptCompile::CompileSource(Source, "implicit_sm.vs", Opts);
		if (!Expect(Res.bSuccess && Res.Module, "ImplicitSM: compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Res.ReuseStatistics, "ImplicitSM")) return false;
		if (!Expect(Res.ReuseStatistics.CapturedSharedPureInstances == 0,
		        "ImplicitSM: implicit special member is NOT promoted to pure shared instance")) return false;

		auto Fresh = VeroScriptCompile::CompileSource(Source, "implicit_sm.vs", VeroScript::Test::MakeCompileOptions());
		std::string OutA, OutB;
		int CodeA = -1, CodeB = -2;
		if (!Expect(ExecuteToOutputAndCode(*Res.Module, OutA, CodeA) &&
		        ExecuteToOutputAndCode(*Fresh.Module, OutB, CodeB) && CodeA == CodeB && CodeA == 15,
		        "ImplicitSM: VM result matches full compile (15)")) return false;

		return true;
	}

	// =========================================================================
	// 6. Phase 2 negative: Generic static fields & initialization order/count
	//    strictly preserved (rejected, normal compile).
	// =========================================================================
	bool TestPhase2GenericStaticFieldAndInitOrder()
	{
		const std::string Source =
		    "int LogInit(int tag) { print(tag); return tag * 10; }\n"
		    "template<typename T> struct Reg {\n"
		    "    static int Order = LogInit(1);\n"
		    "    T value;\n"
		    "};\n"
		    "template<typename T> struct Reg2 {\n"
		    "    static int Order = LogInit(2);\n"
		    "    T value;\n"
		    "};\n"
		    "int TouchA() { Reg<int> r = Reg<int>(); r.value = Reg<int>::Order; return r.value; }\n"
		    "int TouchB() { Reg2<int> r = Reg2<int>(); r.value = Reg2<int>::Order; return r.value; }\n"
		    "int main() { return TouchA() + TouchB() + Reg<int>::Order; }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);
		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto Cold = VeroScriptCompile::CompileSource(Source, "generic_static.vs", Opts);
		if (!Expect(Cold.bSuccess && Cold.Module, "GenericStatic: cold compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Cold.ReuseStatistics, "GenericStatic cold")) return false;
		if (!Expect(Cold.ReuseStatistics.CaptureRejectGenericStaticField >= 2,
		        "GenericStatic: classified as CaptureRejectGenericStaticField")) return false;
		if (!Expect(Cold.ReuseStatistics.CapturedSharedPureInstances == 0,
		        "GenericStatic: NOT promoted to pure shared instance")) return false;

		const auto Hot = VeroScriptCompile::CompileSource(Source, "generic_static.vs", Opts);
		if (!Expect(Hot.bSuccess && Hot.Module, "GenericStatic: hot compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Hot.ReuseStatistics, "GenericStatic hot")) return false;

		auto Fresh = VeroScriptCompile::CompileSource(Source, "generic_static.vs", VeroScript::Test::MakeCompileOptions());
		std::string OutHot, OutFresh;
		int CodeHot = -1, CodeFresh = -2;
		if (!Expect(ExecuteToOutputAndCode(*Hot.Module, OutHot, CodeHot) &&
		        ExecuteToOutputAndCode(*Fresh.Module, OutFresh, CodeFresh),
		        "GenericStatic: VM execution succeeds")) return false;
		if (!Expect(CodeHot == CodeFresh && CodeHot == 40 && OutHot == OutFresh,
		        "GenericStatic: init count, init order, and return code 100% match full compile")) return false;

		return true;
	}

	// =========================================================================
	// 7. Phase 2 negative: Cyclic generic dependencies (self-recursive & mutual)
	//    strictly rejected and fall back to normal compile with exact output.
	// =========================================================================
	bool TestPhase2CyclicDependencyRejected()
	{
		const std::string Source =
		    "template<typename T> T Fact(T n) {\n"
		    "    if (n <= 1) return 1;\n"
		    "    return n * Fact<T>(n - 1);\n"
		    "}\n"
		    "int RunFact(int n) { return Fact<int>(n); }\n"
		    "int main() { return RunFact(5); }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);
		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto Cold = VeroScriptCompile::CompileSource(Source, "cyclic_generic.vs", Opts);
		if (!Expect(Cold.bSuccess && Cold.Module, "Cyclic: cold compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Cold.ReuseStatistics, "Cyclic cold")) return false;
		if (!Expect(Cold.ReuseStatistics.SharedPureInstanceRejectCycle >= 1,
		        "Cyclic: self-recursive generic rejected as cycle")) return false;
		if (!Expect(Cold.ReuseStatistics.CaptureRejectGenericInstantiation >= 1,
		        "Cyclic: caller keeps original GenericInstantiation rejection")) return false;
		if (!Expect(Cold.ReuseStatistics.CapturedSharedPureInstances == 0,
		        "Cyclic: recursive generic NOT promoted to pure shared instance")) return false;

		const auto Hot = VeroScriptCompile::CompileSource(Source, "cyclic_generic.vs", Opts);
		if (!Expect(Hot.bSuccess && Hot.Module, "Cyclic: hot compile succeeds")) return false;
		if (!CheckCategorySumInvariant(Hot.ReuseStatistics, "Cyclic hot")) return false;

		auto Fresh = VeroScriptCompile::CompileSource(Source, "cyclic_generic.vs", VeroScript::Test::MakeCompileOptions());
		std::string OutHot, OutFresh;
		int CodeHot = -1, CodeFresh = -2;
		if (!Expect(ExecuteToOutputAndCode(*Hot.Module, OutHot, CodeHot) &&
		        ExecuteToOutputAndCode(*Fresh.Module, OutFresh, CodeFresh) &&
		        CodeHot == CodeFresh && CodeHot == 120 && OutHot == OutFresh,
		        "Cyclic: VM result matches full compile (120)")) return false;

		return true;
	}

	// =========================================================================
	// 8. Phase 2: Complete transactional rollback on mid-batch fault AND
	//    cancellation before commit (never touches published cache).
	// =========================================================================
	bool TestPhase2RollbackOnFaultAndCancellation()
	{
		const std::string Source =
		    "template<typename T> T SharedScale(T x) { return x * 4; }\n"
		    "int CallerOne(int x) { return SharedScale<int>(x) + 2; }\n"
		    "int CallerTwo(int x) { return SharedScale<int>(x) + 3; }\n"
		    "int main() { return CallerOne(3) + CallerTwo(4); }\n";

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bRecordFunctionReuseIdentities = true;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);
		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;

		const auto Cold = VeroScriptCompile::CompileSource(Source, "rollback_test.vs", Opts);
		if (!Expect(Cold.bSuccess && Cold.Module, "Rollback: cold compile succeeds")) return false;
		if (!Expect(Cold.ReuseStatistics.CapturedSharedPureInstances == 1, "Rollback: captured SharedScale<int>")) return false;

		// Warm hot compile to discover the exact 1-based replay ordinal of CallerOne.
		const auto Warm = VeroScriptCompile::CompileSource(Source, "rollback_test.vs", Opts);
		if (!Expect(Warm.bSuccess && Warm.Module, "Rollback: warm compile succeeds")) return false;
		const auto ReusedNames = Session->GetLastReusedFunctionNames();
		std::size_t CallerOneOrdinal = 0;
		for (std::size_t I = 0; I < ReusedNames.size(); ++I)
		{
			if (ReusedNames[I].find("CallerOne") != std::string::npos)
			{
				CallerOneOrdinal = I + 1;
				break;
			}
		}
		if (!Expect(CallerOneOrdinal > 0, "Rollback: located CallerOne replay ordinal")) return false;

		// Sub-case A: Mid-transaction fault right inside CallerOne materializing SharedScale<int>.
		{
			FCompileEmissionFaultScope Fault(CallerOneOrdinal);
			const auto FaultRes = VeroScriptCompile::CompileSource(Source, "rollback_test.vs", Opts);
			if (!Expect(FaultRes.bSuccess && FaultRes.Module, "Rollback fault: compile recovers via normal emit")) return false;
			if (!Expect(FaultRes.ReuseStatistics.ReplayRejectRollback >= 1,
			        "Rollback fault: ReplayRejectRollback recorded")) return false;
			if (!Expect(FaultRes.ReuseStatistics.SharedPureInstanceRollbacks >= 1,
			        "Rollback fault: SharedPureInstanceRollbacks recorded")) return false;
			if (!Expect(CountFunctionsContaining(*FaultRes.Module, "SharedScale#") == 1,
			        "Rollback fault: no duplicate slot left after rollback + fallback emit")) return false;
			std::string Out;
			int Code = -1;
			if (!Expect(ExecuteToOutputAndCode(*FaultRes.Module, Out, Code) && Code == 33,
			        "Rollback fault: VM result exact (33)")) return false;
		}

		// Sub-case B: Cancellation before commit must leave published cache completely intact.
		{
			std::atomic<int> Checks{0};
			bool bCancelledOrFailed = false;
			FAnalysisControlScope CancelScope([&]()
			{
				return Checks.fetch_add(1) > 0;
			});
			try
			{
				const auto CancelRes = VeroScriptCompile::CompileSource(Source, "rollback_test.vs", Opts);
				bCancelledOrFailed = !CancelRes.bSuccess;
			}
			catch (const FAnalysisCancelled&)
			{
				bCancelledOrFailed = true;
			}
			if (!Expect(bCancelledOrFailed, "Rollback cancel: cancelled compile does not publish success")) return false;
		}

		// Subsequent normal compile must still replay cleanly from the untouched published cache!
		const auto AfterCancel = VeroScriptCompile::CompileSource(Source, "rollback_test.vs", Opts);
		if (!Expect(AfterCancel.bSuccess && AfterCancel.Module, "Rollback post-cancel: compile succeeds")) return false;
		if (!Expect(AfterCancel.ReuseStatistics.ReusedFunctions >= 3 && AfterCancel.ReuseStatistics.EmittedFunctions == 0,
		        "Rollback post-cancel: published cache untouched, all callers replay")) return false;
		if (!Expect(CountFunctionsContaining(*AfterCancel.Module, "SharedScale#") == 1,
		        "Rollback post-cancel: unique slot preserved")) return false;
		std::string Out;
		int Code = -1;
		if (!Expect(ExecuteToOutputAndCode(*AfterCancel.Module, Out, Code) && Code == 33,
		        "Rollback post-cancel: VM result exact (33)")) return false;

		return true;
	}

	// =========================================================================
	// 9. Unapproved memory-only shared nodes & dependent records NEVER written
	//    to VSIC v3 disk cache!
	// =========================================================================
	bool TestSharedNodesNeverWrittenToVsicV3()
	{
		const auto TempDir = std::filesystem::temp_directory_path() /
		    ("vero-replay01-vsic-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(TempDir);
		struct FCleanup
		{
			std::filesystem::path Dir;
			~FCleanup()
			{
				std::error_code Ec;
				std::filesystem::remove_all(Dir, Ec);
			}
		} Cleanup{TempDir};

		const auto SrcPath = TempDir / "vsic_shared.vs";
		const auto CacheDir = TempDir / "vsic_cache";
		{
			std::ofstream Out(SrcPath, std::ios::binary);
			Out << "export template<typename T> T SharedId(T x) { return x + 7; }\n"
			    << "export int UsesShared(int x) { return SharedId<int>(x); }\n"
			    << "export int PlainOnly(int x) { return x * 2; }\n"
			    << "int main() { return UsesShared(3) + PlainOnly(5); }\n";
		}

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.bEnableSharedPureInstancePrototype = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);
		auto Opts = VeroScript::Test::MakeCompileOptions();
		Opts.ReuseSession = Session;
		Opts.IncrementalCacheDirectory = PathUtil::ToUtf8(CacheDir);

		const auto Res = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(SrcPath), Opts);
		if (!Expect(Res.bSuccess && Res.Module, "VSIC exclusion: compile succeeds")) return false;
		if (!Expect(Res.ReuseStatistics.CapturedSharedPureInstances == 1, "VSIC exclusion: 1 shared node in memory")) return false;

		// Load disk shards into a brand new FCompileEmissionCache.
		FCompileEmissionCache FreshCache;
		DiskIncrementalCache::FDiskCacheStats LoadStats;
		DiskIncrementalCache::LoadModulesIntoCache(
		    PathUtil::ToUtf8(CacheDir),
		    Res.LoadedModulePaths,
		    FreshCache,
		    1,
		    LoadStats);

		const auto DiskRecords = FreshCache.GetRecordsForModule(PathUtil::ToUtf8(SrcPath));
		bool bFoundPlainOnly = false;
		bool bFoundUsesShared = false;
		bool bFoundSharedId = false;
		for (const auto& Rec : DiskRecords)
		{
			if (!Rec) continue;
			if (Rec->LinkageName.find("PlainOnly") != std::string::npos) bFoundPlainOnly = true;
			if (Rec->LinkageName.find("UsesShared") != std::string::npos) bFoundUsesShared = true;
			if (Rec->LinkageName.find("SharedId") != std::string::npos) bFoundSharedId = true;
		}
		if (!Expect(FreshCache.GetSharedPureInstanceCount() == 0,
		        "VSIC exclusion: 0 shared pure nodes loaded from VSIC v3")) return false;
		if (!Expect(bFoundPlainOnly,
		        "VSIC exclusion: PlainOnly IS persisted to VSIC v3")) return false;
		if (!Expect(!bFoundUsesShared && !bFoundSharedId,
		        "VSIC exclusion: UsesShared and SharedId are NOT written to VSIC v3")) return false;

		return true;
	}

	// =========================================================================
	// 10. Real shared_instance fixture benchmark & benefit measurement
	// =========================================================================
	bool TestSharedInstanceFixtureBenefit()
	{
		const std::filesystem::path BenchFixture =
		    "G:/Cache/Vibe/work-081/baseline-071/j1-bench/workloads/fixtures/shared_instance/main.vs";
		if (!std::filesystem::exists(BenchFixture))
		{
			std::cout << "[INFO] shared_instance fixture not found at " << BenchFixture.string() << " (skipping external fixture check)\n";
			return true;
		}
		const std::string MainPath = PathUtil::ToUtf8(BenchFixture);
		const std::string ImportDir = PathUtil::ToUtf8(BenchFixture.parent_path());

		auto RunMode = [&](const bool bEnablePhase2,
		                   FCompileReuseStatistics& OutColdStats,
		                   FCompileReuseStatistics& OutHotStats,
		                   int& OutExitCode) -> bool
		{
			FCompileReuseSessionOptions SessionOpts;
			SessionOpts.bRecordFunctionReuseIdentities = true;
			SessionOpts.bEnableSharedPureInstancePrototype = bEnablePhase2;
			auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);
			auto Opts = VeroScript::Test::MakeCompileOptions();
			Opts.ImportPaths.push_back(ImportDir);
			Opts.ReuseSession = Session;

			const auto Cold = VeroScriptCompile::CompileFile(MainPath, Opts);
			if (!Cold.bSuccess || !Cold.Module) return false;
			OutColdStats = Cold.ReuseStatistics;
			if (!CheckCategorySumInvariant(OutColdStats, bEnablePhase2 ? "Fixture P2 cold" : "Fixture P1 cold")) return false;

			const auto Hot = VeroScriptCompile::CompileFile(MainPath, Opts);
			if (!Hot.bSuccess || !Hot.Module) return false;
			OutHotStats = Hot.ReuseStatistics;
			if (!CheckCategorySumInvariant(OutHotStats, bEnablePhase2 ? "Fixture P2 hot" : "Fixture P1 hot")) return false;

			std::string Stdout;
			return ExecuteToOutputAndCode(*Hot.Module, Stdout, OutExitCode);
		};

		FCompileReuseStatistics P1Cold, P1Hot, P2Cold, P2Hot;
		int CodeP1 = -1, CodeP2 = -2;
		if (!Expect(RunMode(false, P1Cold, P1Hot, CodeP1), "Fixture: Phase 1 run succeeds")) return false;
		if (!Expect(RunMode(true, P2Cold, P2Hot, CodeP2), "Fixture: Phase 2 run succeeds")) return false;

		std::cout << "[REPLAY-01 shared_instance fixture]\n"
		          << "  Phase 1 (OFF) Cold: Emitted=" << P1Cold.EmittedFunctions
		          << " CaptureRejectSideEffect=" << P1Cold.CaptureRejectSideEffect
		          << " (GenericInst=" << P1Cold.CaptureRejectGenericInstantiation
		          << ", ImplicitSM=" << P1Cold.CaptureRejectImplicitSpecialMember
		          << ", GenericStatic=" << P1Cold.CaptureRejectGenericStaticField
		          << ", Closure=" << P1Cold.CaptureRejectClosure
		          << ", Unclassified=" << P1Cold.CaptureRejectUnclassified
		          << ") UniqueItems=" << P1Cold.CaptureRejectUniqueItems
		          << " ReclaimableBytes=" << P1Cold.CaptureRejectReclaimableBytes
		          << " EmitUs=" << P1Cold.EmitDurationUs << "\n"
		          << "  Phase 1 (OFF) Hot : Reused=" << P1Hot.ReusedFunctions
		          << " Emitted=" << P1Hot.EmittedFunctions
		          << " CaptureRejectSideEffect=" << P1Hot.CaptureRejectSideEffect
		          << " EmitUs=" << P1Hot.EmitDurationUs << "\n"
		          << "  Phase 2 (ON)  Cold: Emitted=" << P2Cold.EmittedFunctions
		          << " CaptureRejectSideEffect=" << P2Cold.CaptureRejectSideEffect
		          << " CapturedSharedPure=" << P2Cold.CapturedSharedPureInstances
		          << " EmitUs=" << P2Cold.EmitDurationUs << "\n"
		          << "  Phase 2 (ON)  Hot : Reused=" << P2Hot.ReusedFunctions
		          << " Emitted=" << P2Hot.EmittedFunctions
		          << " MaterializedShared=" << P2Hot.MaterializedSharedPureInstances
		          << " ReusedShared=" << P2Hot.ReusedSharedPureInstances
		          << " EmitUs=" << P2Hot.EmitDurationUs << "\n";

		if (!Expect(CodeP1 == CodeP2 && CodeP1 == 38, "Fixture: Phase 1 & Phase 2 VM exit code == 38")) return false;
		if (!Expect(P1Cold.CaptureRejectGenericInstantiation >= 1,
		        "Fixture: Phase 1 classifies shared_instance rejection as GenericInstantiation")) return false;
		if (!Expect(P2Cold.CaptureRejectSideEffect == 0 && P2Cold.CapturedSharedPureInstances == 1,
		        "Fixture: Phase 2 captures SharedId<int> with 0 side-effect rejections")) return false;
		if (!Expect(P2Hot.EmittedFunctions == 0 && P2Hot.ReusedFunctions > P1Hot.ReusedFunctions,
		        "Fixture: Phase 2 eliminates hot re-emission of first caller")) return false;

		return true;
	}
} // namespace

int main()
{
	std::cout << "Running VeroScript081Replay01Tests (REPLAY-01 / J21)...\n";
	TestPhase1ClassificationAndNoHalfRecords();
	TestPhase2DoubleCallersAndUniqueSlot();
	TestPhase2DiamondSharing();
	TestPhase2FirstCallerDeletedModifiedSwappedAndReverseInvalidation();
	TestPhase2ImplicitSpecialMemberRejected();
	TestPhase2GenericStaticFieldAndInitOrder();
	TestPhase2CyclicDependencyRejected();
	TestPhase2RollbackOnFaultAndCancellation();
	TestSharedNodesNeverWrittenToVsicV3();
	TestSharedInstanceFixtureBenefit();

	if (gFailures == 0)
	{
		std::cout << "ALL VeroScript081Replay01Tests PASSED\n";
		return 0;
	}
	std::cerr << gFailures << " failure(s) in VeroScript081Replay01Tests\n";
	return 1;
}
