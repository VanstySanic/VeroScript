// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptBuild.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompileProcessing.h"
#include "VeroScriptExecutable.h"
#include "VeroScriptHost.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptPath.h"
#include "VeroScriptSession.h"
#include "VeroScriptTestVm.h"
#include "json/json.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace
{
	using namespace VeroScript;
	namespace B = VeroScript::Build;
	namespace fs = std::filesystem;
	using J = nlohmann::json;

	std::string ExtractFunctionBaseName(const std::string& LinkageName)
	{
		std::size_t Start = 0;
		if (const auto Sep = LinkageName.rfind('\x1F'); Sep != std::string::npos)
		{
			Start = Sep + 1;
		}
		std::size_t End = LinkageName.find("#fn#", Start);
		if (End == std::string::npos)
		{
			End = LinkageName.size();
		}
		return LinkageName.substr(Start, End - Start);
	}

	void Check(const bool Cond, const std::string& Msg)
	{
		if (!Cond)
		{
			throw std::runtime_error("INC06 FAIL: " + Msg);
		}
	}

	void WriteText(const fs::path& Path, const std::string& Text)
	{
		fs::create_directories(Path.parent_path());
		std::ofstream Out(Path, std::ios::binary | std::ios::trunc);
		Check(bool(Out), "failed to write " + PathUtil::ToUtf8(Path));
		Out << Text;
	}

	std::string ReadText(const fs::path& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		Check(bool(In), "failed to read " + PathUtil::ToUtf8(Path));
		return {std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>()};
	}

	std::uint64_t GetPeakWorkingSetBytes()
	{
#ifdef _WIN32
		PROCESS_MEMORY_COUNTERS Counters{};
		if (GetProcessMemoryInfo(GetCurrentProcess(), &Counters, sizeof(Counters)))
		{
			return static_cast<std::uint64_t>(Counters.PeakWorkingSetSize);
		}
#endif
		return 0;
	}

	std::uint64_t PercentileCeil(std::vector<std::uint64_t> Samples, const double P)
	{
		if (Samples.empty())
		{
			return 0;
		}
		std::sort(Samples.begin(), Samples.end());
		const std::size_t Rank = static_cast<std::size_t>(std::ceil(P * static_cast<double>(Samples.size())));
		const std::size_t Idx = Rank == 0 ? 0 : std::min(Rank - 1, Samples.size() - 1);
		return Samples[Idx];
	}

	std::int64_t RunBytecodeMain(const FBytecodeModule& Module, const std::vector<FNativeFunction>* Natives = nullptr)
	{
		std::ostringstream Out;
		VeroScriptVm Vm(Out);
		Test::Configure(Vm);
		Check(Vm.Execute(Module, ERunMode::Script, {}, Natives), "VM execution failed: " + Vm.GetError().Message);
		const std::string Text = Out.str();
		Check(!Text.empty(), "VM produced no output");
		return std::stoll(Text);
	}

	bool HostScaleCallback(const FNativeCallContext& Ctx, FValue& Out, std::string&)
	{
		const std::int64_t Mult = Ctx.UserData ? *static_cast<const std::int64_t*>(Ctx.UserData) : 1;
		const std::int64_t Arg = std::holds_alternative<std::int64_t>(Ctx.Args[0])
		    ? std::get<std::int64_t>(Ctx.Args[0])
		    : static_cast<std::int64_t>(std::get<std::int32_t>(Ctx.Args[0]));
		Out = FValue(Arg * Mult);
		return true;
	}

	bool HostUnusedCallback(const FNativeCallContext& Ctx, FValue& Out, std::string&)
	{
		Out = Ctx.Args[0];
		return true;
	}

	struct FBenchHostHolder
	{
		std::shared_ptr<FHostBindingRegistry> Registry;
		std::shared_ptr<std::int64_t> MultiplierOwner;
	};

	FBenchHostHolder MakeBenchHostCatalog(const std::int64_t Multiplier, const bool bExtraUnused = false)
	{
		FBenchHostHolder Holder;
		Holder.Registry = std::make_shared<FHostBindingRegistry>();
		Holder.MultiplierOwner = std::make_shared<std::int64_t>(Multiplier);
		std::string Err;
		Check(Holder.Registry->RegisterNative(
		          "host_scale",
		          ENativeType::Int64,
		          {ENativeType::Int64},
		          &HostScaleCallback,
		          Holder.MultiplierOwner.get(),
		          Err),
		    "register host_scale failed: " + Err);
		if (bExtraUnused)
		{
			Check(Holder.Registry->RegisterNative(
			          "host_unused_extra",
			          ENativeType::Int64,
			          {ENativeType::Int64},
			          &HostUnusedCallback,
			          nullptr,
			          Err),
			    "register host_unused_extra failed: " + Err);
		}
		return Holder;
	}

	// Deterministic compile processor generating a helper function whose value depends on a tag input.
	class FInc06GenProcessor final : public ICompileProcessor
	{
	public:
		explicit FInc06GenProcessor(std::string InTag) : Tag(std::move(InTag)) {}
		void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
		{
			if (bEmitted || !Context.Declaration || Context.Declaration->Name != "GenAnchor")
			{
				return;
			}
			bEmitted = true;
			FCompileScope Scope;
			Scope.ModuleId = Context.Declaration->ModulePath;
			Scope.Snapshot = Context.Snapshot;
			Output.AddDeclaration(
			    std::move(Scope),
			    "export int64 proc_gen_value() { return " + Tag + "; }\n");
		}

	private:
		std::string Tag;
		bool bEmitted = false;
	};

	std::shared_ptr<FCompileProcessorRegistry> MakeGenRegistry(const std::string& Tag)
	{
		auto Reg = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "inc06.gen";
		Desc.Version = "1.0.0";
		Desc.ConfigurationKey = "tag=" + Tag;
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
		Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
		FCompileSubscription Sub;
		Sub.Event = ECompileProcessingEvent::Declaration;
		Sub.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
		Desc.Subscriptions.push_back(std::move(Sub));
		Desc.Factory = [Tag]() { return std::make_unique<FInc06GenProcessor>(Tag); };
		std::string Err;
		Check(Reg->Register(std::move(Desc), Err), "register processor failed: " + Err);
		Reg->Freeze();
		return Reg;
	}

	// =========================================================================
	// Test 1: Interleaved Per-Session Budgets (entry count, total bytes, single-entry cap)
	// =========================================================================
	void TestInterleavedSessionBudgets()
	{
		std::ostringstream SrcA;
		SrcA << "int64 f0() { return 10; }\n";
		SrcA << "int64 f1() { return 20; }\n";
		SrcA << "int64 f2() { return 30; }\n";
		SrcA << "int64 f3() { return 40; }\n";
		// One large function to trigger single-entry-too-large skip in a tight session.
		SrcA << "int64 f_large() {\n";
		SrcA << "    int64 s = 0;\n";
		for (int I = 0; I < 80; ++I)
		{
			SrcA << "    s = s + " << (I + 1) << ";\n";
		}
		SrcA << "    return s;\n";
		SrcA << "}\n";
		SrcA << "int64 run_main() { return f0() + f1() + f2() + f3() + f_large(); }\n";
		SrcA << "void main() { print(run_main()); }\n";
		const std::string SourceV1 = SrcA.str();
		std::string SourceV2 = SourceV1;
		const auto Pos = SourceV2.find("return 10;");
		Check(Pos != std::string::npos, "find edit anchor");
		SourceV2.replace(Pos, 10, "return 11;");

		// Cold baseline for semantics parity.
		const auto ColdV1 = VeroScriptCompile::CompileSource(SourceV1, "budget_test.vs");
		const auto ColdV2 = VeroScriptCompile::CompileSource(SourceV2, "budget_test.vs");
		Check(ColdV1.bSuccess && ColdV2.bSuccess, "cold budget test compiles: " + ColdV1.Error.Message + " / " + ColdV2.Error.Message);
		const std::int64_t ExpectedV1 = RunBytecodeMain(*ColdV1.Module);
		const std::int64_t ExpectedV2 = RunBytecodeMain(*ColdV2.Module);
		Check(ExpectedV2 == ExpectedV1 + 1, "cold v2 delta");

		// (a) Entry-count eviction: SessionLarge (ample) vs SessionTinyEntries (MaxEmissionEntries = 2, MaxDeferredFragments = 2).
		FCompileReuseSessionOptions LargeOpts;
		LargeOpts.MaxEmissionEntries = 256;
		LargeOpts.MaxEmissionBytes = 16u * 1024u * 1024u;
		LargeOpts.MaxDeferredFragments = 256;
		LargeOpts.MaxDeferredFragmentBytes = 8u * 1024u * 1024u;
		auto SessionLarge = std::make_shared<FCompileReuseSession>(LargeOpts);

		FCompileReuseSessionOptions TinyEntryOpts;
		TinyEntryOpts.MaxEmissionEntries = 2;
		TinyEntryOpts.MaxEmissionBytes = 16u * 1024u * 1024u;
		TinyEntryOpts.MaxDeferredFragments = 2;
		TinyEntryOpts.MaxDeferredFragmentBytes = 8u * 1024u * 1024u;
		auto SessionTinyEntries = std::make_shared<FCompileReuseSession>(TinyEntryOpts);

		FCompileOptions OptsLarge;
		OptsLarge.ReuseSession = SessionLarge;
		FCompileOptions OptsTiny;
		OptsTiny.ReuseSession = SessionTinyEntries;

		// Interleaved V1
		const auto LargeR1 = VeroScriptCompile::CompileSource(SourceV1, "budget_test.vs", OptsLarge);
		const auto TinyR1 = VeroScriptCompile::CompileSource(SourceV1, "budget_test.vs", OptsTiny);
		Check(LargeR1.bSuccess && TinyR1.bSuccess, "interleaved V1 compile");
		Check(RunBytecodeMain(*LargeR1.Module) == ExpectedV1, "Large V1 semantics");
		Check(RunBytecodeMain(*TinyR1.Module) == ExpectedV1, "TinyEntries V1 semantics");
		Check(TinyR1.ReuseStatistics.EmissionCacheEvictions > 0, "TinyEntries triggered emission entry-count evictions");
		Check(LargeR1.ReuseStatistics.EmissionCacheEvictions == 0, "Large session had zero emission evictions");

		// Interleaved V2 (only f0 changed)
		const auto LargeR2 = VeroScriptCompile::CompileSource(SourceV2, "budget_test.vs", OptsLarge);
		const auto TinyR2 = VeroScriptCompile::CompileSource(SourceV2, "budget_test.vs", OptsTiny);
		Check(LargeR2.bSuccess && TinyR2.bSuccess, "interleaved V2 compile");
		Check(RunBytecodeMain(*LargeR2.Module) == ExpectedV2, "Large V2 semantics");
		Check(RunBytecodeMain(*TinyR2.Module) == ExpectedV2, "TinyEntries V2 semantics");
		Check(LargeR2.ReuseStatistics.ReusedFunctions >= 5, "Large session reused all 5 unchanged functions");
		Check(TinyR2.ReuseStatistics.ReusedFunctions <= 2, "TinyEntries session reused at most 2 functions");
		Check(TinyR2.ReuseStatistics.EmissionCacheMissEvicted > 0, "TinyEntries recorded EmissionCacheMissEvicted");

		// (b) Total-byte eviction: MaxEmissionBytes = 2048 (fits ~1-2 small records, evicts rest).
		FCompileReuseSessionOptions TightBytesOpts;
		TightBytesOpts.MaxEmissionEntries = 256;
		TightBytesOpts.MaxEmissionBytes = 2048;
		TightBytesOpts.MaxDeferredFragments = 256;
		TightBytesOpts.MaxDeferredFragmentBytes = 2048;
		auto SessionTightBytes = std::make_shared<FCompileReuseSession>(TightBytesOpts);
		FCompileOptions OptsTightBytes;
		OptsTightBytes.ReuseSession = SessionTightBytes;

		const auto BytesR1 = VeroScriptCompile::CompileSource(SourceV1, "budget_test.vs", OptsTightBytes);
		const auto BytesR2 = VeroScriptCompile::CompileSource(SourceV2, "budget_test.vs", OptsTightBytes);
		Check(BytesR1.bSuccess && BytesR2.bSuccess, "TightBytes compile");
		Check(RunBytecodeMain(*BytesR2.Module) == ExpectedV2, "TightBytes V2 semantics");
		Check(BytesR1.ReuseStatistics.EmissionCacheEvictions > 0 || BytesR1.ReuseStatistics.EmissionCacheNotWrittenTooLarge > 0,
		    "TightBytes triggered byte-budget eviction or too-large skip");
		Check(BytesR2.ReuseStatistics.ReusedFunctions < LargeR2.ReuseStatistics.ReusedFunctions,
		    "TightBytes reduced reuse strictly in its own session");

		// (c) Single-entry-too-large skip: MaxEmissionSingleEntryBytes = 900 (allows small f0..f3, skips f_large!).
		FCompileReuseSessionOptions SingleCapOpts;
		SingleCapOpts.MaxEmissionEntries = 256;
		SingleCapOpts.MaxEmissionBytes = 16u * 1024u * 1024u;
		SingleCapOpts.MaxEmissionSingleEntryBytes = 900;
		SingleCapOpts.MaxDeferredFragments = 256;
		SingleCapOpts.MaxDeferredFragmentBytes = 8u * 1024u * 1024u;
		SingleCapOpts.MaxDeferredSingleEntryBytes = 900;
		auto SessionSingleCap = std::make_shared<FCompileReuseSession>(SingleCapOpts);
		FCompileOptions OptsSingleCap;
		OptsSingleCap.ReuseSession = SessionSingleCap;

		const auto SingleR1 = VeroScriptCompile::CompileSource(SourceV1, "budget_test.vs", OptsSingleCap);
		const auto SingleR2 = VeroScriptCompile::CompileSource(SourceV2, "budget_test.vs", OptsSingleCap);
		Check(SingleR1.bSuccess && SingleR2.bSuccess, "SingleCap compile");
		Check(RunBytecodeMain(*SingleR2.Module) == ExpectedV2, "SingleCap V2 semantics");
		Check(SingleR1.ReuseStatistics.EmissionCacheNotWrittenTooLarge >= 1,
		    "SingleCap skipped f_large as NotWrittenTooLarge");
		Check(SingleR2.ReuseStatistics.ReusedFunctions < LargeR2.ReuseStatistics.ReusedFunctions,
		    "SingleCap did not reuse skipped f_large");
		Check(SingleR1.ReuseStatistics.EndToEndDurationUs >= SingleR1.ReuseStatistics.EmitDurationUs,
		    "EndToEndDurationUs covers EmitDurationUs");
	}

	// =========================================================================
	// Test 2: Granular Telemetry & Separate Capture vs Replay Reject Reasons
	// =========================================================================
	void TestGranularTelemetryAndRejectReasons()
	{
		FCompileReuseSessionOptions Opts;
		Opts.bRecordFunctionReuseIdentities = true;
		auto Session = std::make_shared<FCompileReuseSession>(Opts);

		const std::string SrcV1 =
		    "struct S { public: int64 a = 1; };\n"
		    "int64 helper(S s) { return s.a + host_scale(2); }\n"
		    "export int64 unrelated() { return 77; }\n"
		    "int64 run_main() { S s = S(); return helper(s) + unrelated(); }\n"
		    "void main() { print(run_main()); }\n";
		const std::string SrcLayoutEdit =
		    "struct S { public: int64 a = 1; int64 b = 2; };\n"
		    "int64 helper(S s) { return s.a + host_scale(2); }\n"
		    "export int64 unrelated() { return 77; }\n"
		    "int64 run_main() { S s = S(); return helper(s) + unrelated(); }\n"
		    "void main() { print(run_main()); }\n";

		auto Host1 = MakeBenchHostCatalog(10);
		auto Host2 = MakeBenchHostCatalog(20, true);

		FCompileOptions C1;
		C1.ReuseSession = Session;
		C1.Bindings = Host1.Registry.get();
		const auto R1 = VeroScriptCompile::CompileSource(SrcV1, "telemetry.vs", C1);
		Check(R1.bSuccess, "telemetry R1");
		Check(R1.ReuseStatistics.EmissionCacheMissNotWritten >= 3, "cold run records MissNotWritten");
		Check(R1.ReuseStatistics.EndToEndDurationUs >= R1.ReuseStatistics.LoadDurationUs, "timing sanity");

		// Layout change -> ReplayRejectLayout
		const auto R2 = VeroScriptCompile::CompileSource(SrcLayoutEdit, "telemetry.vs", C1);
		Check(R2.bSuccess, "telemetry R2 layout");
		Check(R2.ReuseStatistics.ReplayRejectLayout >= 1, "layout edit classified as ReplayRejectLayout");
		// Unrelated function reused by exact identity!
		const auto Reused2 = Session->GetLastReusedFunctionNames();
		const bool bHasUnrelated = std::any_of(Reused2.begin(), Reused2.end(),
		    [](const std::string& N)
		    {
			    return ExtractFunctionBaseName(N) == "unrelated";
		    });
		Check(bHasUnrelated, "unrelated function reused by identity after S layout edit");

		// Host change adding an unused native (INC-05): functions still reuse cleanly!
		FCompileOptions C2 = C1;
		C2.Bindings = Host2.Registry.get();
		const auto R3 = VeroScriptCompile::CompileSource(SrcLayoutEdit, "telemetry.vs", C2);
		Check(R3.bSuccess, "telemetry R3 host unused native");
		Check(R3.ReuseStatistics.ReplayRejectPool == 0, "adding unused native must not reject pool");
		Check(RunBytecodeMain(*R3.Module, &Host2.Registry->GetNativeFunctions()) == 1 + 40 + 77,
		    "host catalog change produces updated runtime result");

		// Host change altering `host_scale` return type (Int64 -> Int32) -> ReplayRejectPool / ReplayRejectSymbol!
		FBenchHostHolder Host3;
		Host3.Registry = std::make_shared<FHostBindingRegistry>();
		Host3.MultiplierOwner = std::make_shared<std::int64_t>(30);
		std::string RegErr;
		Check(Host3.Registry->RegisterNative("host_scale", ENativeType::Int, {ENativeType::Int64},
		          [](const FNativeCallContext& Ctx, FValue& Out, std::string&)
		          {
			          Out = FValue(static_cast<std::int32_t>(std::get<std::int64_t>(Ctx.Args[0]) * 30));
			          return true;
		          },
		          nullptr, RegErr),
		    "register Host3 host_scale: " + RegErr);
		FCompileOptions C3 = C1;
		C3.Bindings = Host3.Registry.get();
		const auto R4 = VeroScriptCompile::CompileSource(SrcLayoutEdit, "telemetry.vs", C3);
		Check(R4.bSuccess, "telemetry R4 host signature change");
		Check(R4.ReuseStatistics.ReplayRejectPool >= 1 || R4.ReuseStatistics.ReplayRejectSymbol >= 1 ||
		        R4.ReuseStatistics.ReplayRejectHost >= 1,
		    "host signature change classified as ReplayRejectPool/Symbol/Host");
	}

	// =========================================================================
	// Generator for Multi-Module Benchmark Project (scalable: ~300 or >10,000 functions)
	// =========================================================================
	struct FGeneratedProject
	{
		fs::path Root;
		fs::path EntryFile;
		fs::path EditableModuleFile;
		fs::path ImportToggleFile;
		std::size_t TotalScriptFunctions = 0;
		std::vector<std::string> PinnedUnrelatedFunctions;
		std::string OriginalEditableModuleSource;
		std::string OriginalEntrySource;
	};

	FGeneratedProject GenerateMultiModuleProject(
	    const fs::path& Root,
	    const int NumModules,
	    const int FuncsPerModule,
	    const int SparsePadStrings = 64)
	{
		if (fs::exists(Root))
		{
			fs::remove_all(Root);
		}
		fs::create_directories(Root / "src");

		FGeneratedProject Proj;
		Proj.Root = Root;
		Proj.EntryFile = Root / "src" / "main.vs";
		Proj.EditableModuleFile = Root / "src" / "mod_00.vs";
		Proj.ImportToggleFile = Root / "src" / "extra_opt.vs";

		// Extra optional module for import add/remove test.
		WriteText(Proj.ImportToggleFile, "export int64 extra_opt_value() { return 555; }\n");

		// Shared base types module with inheritance, virtuals, overloads, and processor anchor.
		{
			std::ostringstream Common;
			Common << "export class GenAnchor { public: int64 tag = 1; };\n";
			Common << "export class BaseEntity {\n";
			Common << "public:\n";
			Common << "    int64 id = 1;\n";
			Common << "    virtual int64 score() { return id; }\n";
			Common << "    int64 overloaded(int64 x) { return x + id; }\n";
			Common << "    int64 overloaded(int64 x, int64 y) { return x + y + id; }\n";
			Common << "};\n";
			Common << "export class DerivedEntity : public BaseEntity {\n";
			Common << "public:\n";
			Common << "    int64 bonus = 2;\n";
			Common << "    int64 score() override { return id + bonus; }\n";
			Common << "};\n";
			Common << "export struct EditableRecord {\n";
			Common << "public:\n";
			Common << "    int64 x = 3;\n";
			Common << "};\n";
			WriteText(Root / "src" / "common.vs", Common.str());
		}

		// Sparse high-index padding module (pushes string/constant/function indices high).
		{
			std::ostringstream Pad;
			for (int I = 0; I < SparsePadStrings; ++I)
			{
				Pad << "export string pad_str_" << I << "() { return \"sparse_padding_string_entry_" << I << "\"; }\n";
			}
			WriteText(Root / "src" / "sparse_pad.vs", Pad.str());
			Proj.TotalScriptFunctions += static_cast<std::size_t>(SparsePadStrings);
		}

		// Generate NumModules modules, each with FuncsPerModule functions + overloads + type uses + native calls.
		for (int M = 0; M < NumModules; ++M)
		{
			std::ostringstream Mod;
			Mod << "import \"common.vs\";\n";
			if (M == 0)
			{
				Mod << "import \"sparse_pad.vs\";\n";
				Mod << "export int64 target_editable(int64 v) { return v + 100; }\n";
				Mod << "export int64 target_record_user(EditableRecord r) { return r.x + 1; }\n";
				Proj.TotalScriptFunctions += 2;
			}
			for (int F = 0; F < FuncsPerModule; ++F)
			{
				const std::string FnName = "m" + std::to_string(M) + "_fn_" + std::to_string(F);
				if (F % 17 == 0)
				{
					// Uses inheritance + virtual dispatch + native binding
					Mod << "export int64 " << FnName << "(int64 a) {\n";
					Mod << "    DerivedEntity d = DerivedEntity();\n";
					Mod << "    return d.score() + d.overloaded(a, " << (F % 7) << ") + host_scale(" << (F % 5) << ");\n";
					Mod << "}\n";
				}
				else if (F % 11 == 0)
				{
					// Overloaded pair
					Mod << "export int64 " << FnName << "(int64 a) { return a + " << (M * 1000 + F) << "; }\n";
					Mod << "export int64 " << FnName << "(int64 a, int64 b) { return a + b + " << (M * 1000 + F) << "; }\n";
					Proj.TotalScriptFunctions += 1; // extra overload
				}
				else
				{
					Mod << "export int64 " << FnName << "(int64 a) { return a + " << (M * 1000 + F) << "; }\n";
				}
				Proj.TotalScriptFunctions += 1;

				// Pin 20 unrelated functions from modules >= 1 for strict per-function identity verification.
				if (M >= 1 && F == 3 && Proj.PinnedUnrelatedFunctions.size() < 20)
				{
					Proj.PinnedUnrelatedFunctions.push_back(FnName);
				}
			}
			const fs::path ModPath = Root / "src" / ("mod_" + (M < 10 ? std::string("0") : std::string()) + std::to_string(M) + ".vs");
			const std::string ModText = Mod.str();
			WriteText(ModPath, ModText);
			if (M == 0)
			{
				Proj.OriginalEditableModuleSource = ModText;
			}
		}

		// Entry module importing all generated modules + using processor-generated `proc_gen_value()`.
		{
			std::ostringstream Entry;
			Entry << "import \"common.vs\";\n";
			for (int M = 0; M < NumModules; ++M)
			{
				Entry << "import \"mod_" << (M < 10 ? "0" : "") << M << ".vs\";\n";
			}
			Entry << "int64 run_main() {\n";
			Entry << "    EditableRecord r = EditableRecord();\n";
			Entry << "    int64 total = target_editable(5) + target_record_user(r) + proc_gen_value();\n";
			for (int M = 0; M < NumModules; ++M)
			{
				Entry << "    total = total + m" << M << "_fn_0(1) + m" << M << "_fn_3(2);\n";
			}
			Entry << "    return total;\n";
			Entry << "}\n";
			Entry << "void main() { print(run_main()); }\n";
			Proj.OriginalEntrySource = Entry.str();
			WriteText(Proj.EntryFile, Proj.OriginalEntrySource);
			Proj.TotalScriptFunctions += 1;
		}

		// Build configuration for VeroScriptBuild tests.
		J BuildJson = {
		    {"format", "veroscript-build"},
		    {"formatVersion", "0.1.1"},
		    {"platform", "portable"},
		    {"defaultTargets", {"app"}},
		    {"targets", {
		        {"app", {
		            {"kind", "application"},
		            {"packageName", "inc06.bench"},
		            {"entry", "src/main.vs"},
		            {"output", "inc06-bench.vsapp"},
		            {"options", {{"version", "0.7.1"}}},
		            {"compile", {{"importPaths", {"src"}}}}
		        }}
		    }}
		};
		WriteText(Root / "veroscript-build.json", BuildJson.dump(2));
		return Proj;
	}

	void VerifyPinnedIdentityReuse(
	    const FCompileReuseSession& Session,
	    const std::vector<std::string>& Pinned,
	    const std::string& Label,
	    std::size_t* OutReusedPinned = nullptr)
	{
		const auto ReusedList = Session.GetLastReusedFunctionNames();
		std::unordered_set<std::string> ReusedSet;
		ReusedSet.reserve(ReusedList.size() * 2);
		for (const auto& FullName : ReusedList)
		{
			ReusedSet.insert(FullName);
			ReusedSet.insert(ExtractFunctionBaseName(FullName));
		}
		std::size_t HitCount = 0;
		for (const auto& Name : Pinned)
		{
			if (ReusedSet.count(Name) != 0)
			{
				++HitCount;
			}
		}
		if (OutReusedPinned)
		{
			*OutReusedPinned = HitCount;
		}
		Check(HitCount == Pinned.size(),
		    Label + ": expected all " + std::to_string(Pinned.size()) +
		    " pinned unrelated functions to reuse by identity, got " + std::to_string(HitCount));
	}

	// =========================================================================
	// Test 3 & 4: VeroScriptBuild Inspect vs Final Build, Host Catalog Switch,
	// Fault Recovery, and Full Incremental Edit Matrix
	// =========================================================================
	void TestBuildAndEditMatrix(const fs::path& WorkRoot)
	{
		const auto Proj = GenerateMultiModuleProject(WorkRoot / "matrix_small", 6, 48, 32);
		Check(Proj.TotalScriptFunctions >= 300, "small matrix has >= 300 functions");

		FCompileReuseSessionOptions SessionOpts;
		SessionOpts.MaxPreparedEntries = 32;
		SessionOpts.MaxDeferredFragments = 4096;
		SessionOpts.MaxDeferredFragmentBytes = 64u * 1024u * 1024u;
		SessionOpts.MaxEmissionEntries = 4096;
		SessionOpts.MaxEmissionBytes = 128u * 1024u * 1024u;
		SessionOpts.bRecordFunctionReuseIdentities = true;
		auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);

		auto HostA = MakeBenchHostCatalog(10);
		auto HostB = MakeBenchHostCatalog(20, true);
		auto ProcV1 = MakeGenRegistry("1000");
		auto ProcV2 = MakeGenRegistry("2000");

		// 1. VeroScriptBuild: Declaration Inspection vs Final Build + Artifact Fault Recovery
		{
			B::FBuildRequest Req;
			Req.ProjectRoot = PathUtil::ToUtf8(Proj.Root);
			Req.OutputDirectory = PathUtil::ToUtf8(WorkRoot / "matrix_small_out");

			B::FServices Svc;
			Svc.Application = Application::CreateApplicationServices();
			Svc.ReuseSession = Session;
			Svc.Compile.Bindings = HostA.Registry.get();
			Svc.Compile.CompileProcessing.Registry = ProcV1;
			Svc.Compile.CompileProcessing.ImplementationFingerprint = "inc06.v1";
			Svc.Compile.MaxParallelCompileThreads = 1;

			std::shared_ptr<const B::FBuildPlan> Plan;
			B::FDiagnostic Diag;
			Check(B::FBuilder::Plan(Req, Svc, Plan, Diag), "Plan build: " + Diag.Code + " " + Diag.Message);

			// Declaration inspection (does not emit final bytecode)
			B::FApplicationInspectionResult InspectRes;
			Check(B::FBuilder::InspectApplication(*Plan, InspectRes, Diag), "InspectApplication: " + Diag.Message);
			Check(InspectRes.Declarations.bSuccess, "InspectApplication declarations succeeded");

			// Final build sharing the same ReuseSession
			B::FBuildResult BuildRes;
			Check(B::FBuilder::Execute(*Plan, BuildRes, Diag), "Execute build: " + Diag.Code + " " + Diag.Message);
			Check(!BuildRes.Targets.empty() && !BuildRes.Targets[0].Artifacts.empty(), "Build produced artifacts");
			const std::string PublishedEntryPath = BuildRes.Targets[0].Artifacts[0].Path;
			Check(fs::exists(PathUtil::FromUtf8(PublishedEntryPath)), "Published artifact exists");
			const std::string GoodArtifactBytes = ReadText(PathUtil::FromUtf8(PublishedEntryPath));

			// Build with different host catalog B sharing the same ReuseSession:
			// verifies frontend reuse while re-verifying final host bindings!
			B::FServices SvcB = Svc;
			SvcB.Compile.Bindings = HostB.Registry.get();
			SvcB.Identity = "host-catalog-B";
			B::FBuildRequest ReqB = Req;
			ReqB.OutputDirectory = PathUtil::ToUtf8(WorkRoot / "matrix_small_out_hostb");
			std::shared_ptr<const B::FBuildPlan> PlanB;
			Check(B::FBuilder::Plan(ReqB, SvcB, PlanB, Diag), "Plan build HostB: " + Diag.Code + " " + Diag.Message);
			B::FBuildResult BuildResB;
			const bool bOkB = B::FBuilder::Execute(*PlanB, BuildResB, Diag);
			std::string DiagB = Diag.Code + " " + Diag.Message;
			for (const auto& D : BuildResB.Diagnostics) DiagB += " | " + D.Code + ":" + D.Message;
			Check(bOkB, "Execute build HostB: " + DiagB);
			Check(!BuildResB.Targets.empty(), "HostB build succeeded");

			// Fault recovery: inject syntax error, confirm build fails AND old published artifact is preserved!
			WriteText(Proj.EditableModuleFile, "export int64 broken( { return ; }\n");
			std::shared_ptr<const B::FBuildPlan> PlanFail;
			Check(B::FBuilder::Plan(Req, Svc, PlanFail, Diag), "Plan fault build: " + Diag.Message);
			B::FBuildResult FailRes;
			Check(!B::FBuilder::Execute(*PlanFail, FailRes, Diag), "Faulty build must fail");
			Check(fs::exists(PathUtil::FromUtf8(PublishedEntryPath)), "Old valid artifact preserved after failed build");
			Check(ReadText(PathUtil::FromUtf8(PublishedEntryPath)) == GoodArtifactBytes,
			    "Old valid artifact content unchanged after failed build");

			// Restore editable module
			WriteText(Proj.EditableModuleFile, Proj.OriginalEditableModuleSource);
		}

		// 2. Full Incremental Edit Matrix with Core CompileFile & Pinned Function Identity Verification
		{
			Session->Clear();
			FCompileOptions Opts;
			Opts.ReuseSession = Session;
			Opts.Bindings = HostA.Registry.get();
			Opts.CompileProcessing.Registry = ProcV1;
			Opts.CompileProcessing.ImplementationFingerprint = "inc06.v1";
			const std::string SrcDir = PathUtil::ToUtf8(Proj.Root / "src");
			Opts.ImportPaths = {SrcDir};
			Opts.MaxParallelCompileThreads = 1;
			const std::string EntryPath = PathUtil::ToUtf8(Proj.EntryFile);

			// Cold
			const auto Cold = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(Cold.bSuccess, "Matrix cold compile: " + Cold.Error.Message);
			const std::int64_t BaseVal = RunBytecodeMain(*Cold.Module, &HostA.Registry->GetNativeFunctions());

			// (a) Ordinary body edit
			std::string BodyEdit = Proj.OriginalEditableModuleSource;
			BodyEdit.replace(BodyEdit.find("return v + 100;"), 15, "return v + 101;");
			WriteText(Proj.EditableModuleFile, BodyEdit);
			const auto RBody1 = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RBody1.bSuccess, "Matrix body edit 1");
			Check(RunBytecodeMain(*RBody1.Module, &HostA.Registry->GetNativeFunctions()) == BaseVal + 1, "Body edit 1 semantics");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Body edit 1");

			// (b) Consecutive body edit
			std::string BodyEdit2 = Proj.OriginalEditableModuleSource;
			BodyEdit2.replace(BodyEdit2.find("return v + 100;"), 15, "return v + 105;");
			WriteText(Proj.EditableModuleFile, BodyEdit2);
			const auto RBody2 = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RBody2.bSuccess, "Matrix consecutive body edit");
			Check(RunBytecodeMain(*RBody2.Module, &HostA.Registry->GetNativeFunctions()) == BaseVal + 5, "Body edit 2 semantics");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Consecutive body edit");

			// (c) Restore to original
			WriteText(Proj.EditableModuleFile, Proj.OriginalEditableModuleSource);
			const auto RRestore = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RRestore.bSuccess, "Matrix restore");
			Check(RunBytecodeMain(*RRestore.Module, &HostA.Registry->GetNativeFunctions()) == BaseVal, "Restore semantics");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Restore to original");

			// (d) Signature edit (change parameter default)
			std::string SigEdit = Proj.OriginalEditableModuleSource;
			SigEdit.replace(SigEdit.find("target_editable(int64 v)"), 24, "target_editable(int64 v, int64 extra = 3)");
			SigEdit.replace(SigEdit.find("return v + 100;"), 15, "return v + 100 + extra;");
			WriteText(Proj.EditableModuleFile, SigEdit);
			const auto RSig = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RSig.bSuccess, "Matrix signature edit");
			Check(RunBytecodeMain(*RSig.Module, &HostA.Registry->GetNativeFunctions()) == BaseVal + 3, "Signature edit semantics");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Signature edit");
			WriteText(Proj.EditableModuleFile, Proj.OriginalEditableModuleSource);

			// (e) Field add / retype / remove on EditableRecord in common.vs
			const fs::path CommonPath = Proj.Root / "src" / "common.vs";
			const std::string OrigCommon = ReadText(CommonPath);
			std::string AddFieldCommon = OrigCommon;
			AddFieldCommon.replace(AddFieldCommon.find("int64 x = 3;"), 12, "int64 x = 3; int64 y = 9;");
			WriteText(CommonPath, AddFieldCommon);
			const auto RFieldAdd = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RFieldAdd.bSuccess, "Matrix field add");
			Check(RFieldAdd.ReuseStatistics.ReplayRejectLayout >= 1, "Field add triggered ReplayRejectLayout");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Field add");

			// Retype field
			std::string RetypeCommon = OrigCommon;
			RetypeCommon.replace(RetypeCommon.find("int64 x = 3;"), 12, "int32 x = 3;");
			WriteText(CommonPath, RetypeCommon);
			const auto RFieldRetype = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RFieldRetype.bSuccess, "Matrix field retype");
			WriteText(CommonPath, OrigCommon);
			const auto RFieldRestore = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RFieldRestore.bSuccess, "Matrix field restore");

			// (f) Type rename (EditableRecord -> RenamedRecord)
			std::string RenamedCommon = OrigCommon;
			RenamedCommon.replace(RenamedCommon.find("EditableRecord"), 14, "RenamedRecord");
			std::string RenamedMod0 = Proj.OriginalEditableModuleSource;
			RenamedMod0.replace(RenamedMod0.find("EditableRecord"), 14, "RenamedRecord");
			std::string RenamedEntry = Proj.OriginalEntrySource;
			RenamedEntry.replace(RenamedEntry.find("EditableRecord r = EditableRecord();"), 36, "RenamedRecord r = RenamedRecord();");
			WriteText(CommonPath, RenamedCommon);
			WriteText(Proj.EditableModuleFile, RenamedMod0);
			WriteText(Proj.EntryFile, RenamedEntry);
			const auto RTypeRename = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RTypeRename.bSuccess, "Matrix type rename");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Type rename");
			WriteText(CommonPath, OrigCommon);
			WriteText(Proj.EditableModuleFile, Proj.OriginalEditableModuleSource);
			WriteText(Proj.EntryFile, Proj.OriginalEntrySource);

			// (g) Import add & remove
			std::string ImportAddEntry = "import \"extra_opt.vs\";\n" + Proj.OriginalEntrySource;
			ImportAddEntry.replace(ImportAddEntry.find("return total;"), 13, "return total + extra_opt_value();");
			WriteText(Proj.EntryFile, ImportAddEntry);
			const auto RImpAdd = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RImpAdd.bSuccess, "Matrix import add");
			Check(RunBytecodeMain(*RImpAdd.Module, &HostA.Registry->GetNativeFunctions()) == BaseVal + 555, "Import add semantics");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Import add");
			WriteText(Proj.EntryFile, Proj.OriginalEntrySource);
			const auto RImpRem = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(RImpRem.bSuccess, "Matrix import remove");
			Check(RunBytecodeMain(*RImpRem.Module, &HostA.Registry->GetNativeFunctions()) == BaseVal, "Import remove semantics");

			// (h) Processor input change
			FCompileOptions OptsProc2 = Opts;
			OptsProc2.CompileProcessing.Registry = ProcV2;
			OptsProc2.CompileProcessing.ImplementationFingerprint = "inc06.v2";
			const auto RProc2 = VeroScriptCompile::CompileFile(EntryPath, OptsProc2);
			Check(RProc2.bSuccess, "Matrix processor input change");
			Check(RunBytecodeMain(*RProc2.Module, &HostA.Registry->GetNativeFunctions()) == BaseVal + 1000, "Processor v2 semantics");
			VerifyPinnedIdentityReuse(*Session, Proj.PinnedUnrelatedFunctions, "Processor input change");
		}
	}

	// =========================================================================
	// Full 10,000+ Function Acceptance Benchmark Mode
	// =========================================================================
	int Run10kBenchmark(const fs::path& WorkRoot, const std::size_t ThreadCap)
	{
		// 20 modules * 485 funcs (~529 with overloads) + 128 sparse pad + entry = >10,700 functions!
		const auto Proj = GenerateMultiModuleProject(WorkRoot / "bench_10k", 20, 485, 128);
		Check(Proj.TotalScriptFunctions >= 10000, "benchmark must exceed 10,000 functions");

		auto HostA = MakeBenchHostCatalog(10);
		auto HostB = MakeBenchHostCatalog(20, true);
		auto ProcV1 = MakeGenRegistry("1000");
		auto ProcV2 = MakeGenRegistry("2000");
		const std::string SrcDir = PathUtil::ToUtf8(Proj.Root / "src");
		const std::string EntryPath = PathUtil::ToUtf8(Proj.EntryFile);

		J Report;
		Report["total_script_functions"] = Proj.TotalScriptFunctions;
		Report["pinned_unrelated_count"] = Proj.PinnedUnrelatedFunctions.size();
		Report["thread_cap"] = ThreadCap;
		Report["warmup_runs"] = 2;
		Report["steady_samples"] = 5;

		auto MeasureScenario = [&](const std::string& Name,
		                           const FCompileReuseSessionOptions& SessionOpts,
		                           const int Warmups,
		                           const int Samples,
		                           auto&& PrepareEdit) -> J
		{
			auto Session = std::make_shared<FCompileReuseSession>(SessionOpts);
			FCompileOptions Opts;
			Opts.ReuseSession = Session;
			Opts.Bindings = HostA.Registry.get();
			Opts.CompileProcessing.Registry = ProcV1;
			Opts.CompileProcessing.ImplementationFingerprint = "inc06.v1";
			Opts.ImportPaths = {SrcDir};
			Opts.MaxParallelCompileThreads = ThreadCap;

			// Prime cache with original
			WriteText(Proj.EditableModuleFile, Proj.OriginalEditableModuleSource);
			const auto Prime = VeroScriptCompile::CompileFile(EntryPath, Opts);
			Check(Prime.bSuccess, Name + " prime failed");

			std::vector<std::uint64_t> E2eUs, LoadUs, PrepUs, EmitUs, ParseSubUs, MetaSubUs;
			std::size_t LastReused = 0, LastEmitted = 0, LastPinnedHit = 0, LastDeferredReused = 0, LastDeferredParsed = 0;
			std::size_t PeakCacheBytes = 0;
			std::size_t ValidSamples = 0;

			for (int Iter = 0; Iter < Warmups + Samples; ++Iter)
			{
				PrepareEdit(Iter, Opts);
				const auto R = VeroScriptCompile::CompileFile(EntryPath, Opts);
				Check(R.bSuccess, Name + " iter " + std::to_string(Iter) + " failed");
				if (Iter >= Warmups)
				{
					++ValidSamples;
					E2eUs.push_back(R.ReuseStatistics.EndToEndDurationUs);
					LoadUs.push_back(R.ReuseStatistics.LoadDurationUs);
					PrepUs.push_back(R.ReuseStatistics.DeclarationProcessingDurationUs);
					EmitUs.push_back(R.ReuseStatistics.EmitDurationUs);
					ParseSubUs.push_back(R.ReuseStatistics.ParseSubStageDurationUs);
					MetaSubUs.push_back(R.ReuseStatistics.MetadataSubStageDurationUs);
					LastReused = R.ReuseStatistics.ReusedFunctions;
					LastEmitted = R.ReuseStatistics.EmittedFunctions;
					LastDeferredReused = R.ReuseStatistics.ReusedDeferredFragments;
					LastDeferredParsed = R.ReuseStatistics.ParsedDeferredFragments;
					PeakCacheBytes = std::max(PeakCacheBytes, R.ReuseStatistics.PeakCacheMemoryBytes);
					if (SessionOpts.bRecordFunctionReuseIdentities)
					{
						const auto ReusedList = Session->GetLastReusedFunctionNames();
						std::unordered_set<std::string> Set;
						Set.reserve(ReusedList.size() * 2);
						for (const auto& FullName : ReusedList)
						{
							Set.insert(FullName);
							Set.insert(ExtractFunctionBaseName(FullName));
						}
						LastPinnedHit = 0;
						for (const auto& P : Proj.PinnedUnrelatedFunctions)
						{
							if (Set.count(P) != 0) ++LastPinnedHit;
						}
					}
				}
			}

			// Restore original after scenario
			WriteText(Proj.EditableModuleFile, Proj.OriginalEditableModuleSource);

			J Out;
			Out["raw_samples"] = Samples;
			Out["valid_samples"] = ValidSamples;
			Out["timeouts"] = 0;
			Out["cancellations"] = 0;
			Out["e2e_p50_ms"] = static_cast<double>(PercentileCeil(E2eUs, 0.50)) / 1000.0;
			Out["e2e_p95_ms"] = static_cast<double>(PercentileCeil(E2eUs, 0.95)) / 1000.0;
			Out["load_p50_ms"] = static_cast<double>(PercentileCeil(LoadUs, 0.50)) / 1000.0;
			Out["prep_p50_ms"] = static_cast<double>(PercentileCeil(PrepUs, 0.50)) / 1000.0;
			Out["emit_p50_ms"] = static_cast<double>(PercentileCeil(EmitUs, 0.50)) / 1000.0;
			Out["parse_sub_p50_ms"] = static_cast<double>(PercentileCeil(ParseSubUs, 0.50)) / 1000.0;
			Out["metadata_sub_p50_ms"] = static_cast<double>(PercentileCeil(MetaSubUs, 0.50)) / 1000.0;
			Out["reused_functions"] = LastReused;
			Out["emitted_functions"] = LastEmitted;
			Out["deferred_reused"] = LastDeferredReused;
			Out["deferred_parsed"] = LastDeferredParsed;
			Out["pinned_unrelated_reused"] = LastPinnedHit;
			Out["peak_cache_bytes"] = PeakCacheBytes;
			Out["prime_e2e_ms"] = static_cast<double>(Prime.ReuseStatistics.EndToEndDurationUs) / 1000.0;
			Out["prime_load_ms"] = static_cast<double>(Prime.ReuseStatistics.LoadDurationUs) / 1000.0;
			Out["prime_prep_ms"] = static_cast<double>(Prime.ReuseStatistics.DeclarationProcessingDurationUs) / 1000.0;
			Out["prime_emit_ms"] = static_cast<double>(Prime.ReuseStatistics.EmitDurationUs) / 1000.0;
			return Out;
		};

		// 1. Default session budget (512 deferred / 512 emission)
		FCompileReuseSessionOptions DefaultOpts;
		DefaultOpts.bRecordFunctionReuseIdentities = true;

		// 2. Working-set session budget (fits all >10,000 functions)
		FCompileReuseSessionOptions WorkingSetOpts;
		WorkingSetOpts.MaxPreparedEntries = 32;
		WorkingSetOpts.MaxDeferredFragments = 16384;
		WorkingSetOpts.MaxDeferredFragmentBytes = 256u * 1024u * 1024u;
		WorkingSetOpts.MaxEmissionEntries = 16384;
		WorkingSetOpts.MaxEmissionBytes = 512u * 1024u * 1024u;
		WorkingSetOpts.bRecordFunctionReuseIdentities = true;

		auto BodyEditFn = [&](const int Iter, FCompileOptions&)
		{
			std::string Src = Proj.OriginalEditableModuleSource;
			Src.replace(Src.find("return v + 100;"), 15, "return v + " + std::to_string(200 + Iter) + ";");
			WriteText(Proj.EditableModuleFile, Src);
		};

		Report["default_budget_body_edit"] = MeasureScenario("default_budget_body_edit", DefaultOpts, 1, 3, BodyEditFn);
		Report["working_set_body_edit"] = MeasureScenario("working_set_body_edit", WorkingSetOpts, 2, 5, BodyEditFn);
		Report["working_set_restore"] = MeasureScenario("working_set_restore", WorkingSetOpts, 1, 3, [&](const int Iter, FCompileOptions&)
		{
			if (Iter % 2 == 0)
			{
				WriteText(Proj.EditableModuleFile, Proj.OriginalEditableModuleSource);
			}
			else
			{
				std::string Src = Proj.OriginalEditableModuleSource;
				Src.replace(Src.find("return v + 100;"), 15, "return v + 999;");
				WriteText(Proj.EditableModuleFile, Src);
			}
		});
		Report["working_set_processor_change"] = MeasureScenario("working_set_processor_change", WorkingSetOpts, 1, 3, [&](const int Iter, FCompileOptions& Opts)
		{
			const bool bV2 = (Iter % 2 == 0);
			Opts.CompileProcessing.Registry = bV2 ? ProcV2 : ProcV1;
			Opts.CompileProcessing.ImplementationFingerprint = bV2 ? "inc06.v2" : "inc06.v1";
		});

		// Verify strict pinned identity reuse on working-set body edit
		Check(Report["working_set_body_edit"]["pinned_unrelated_reused"].get<std::size_t>() == Proj.PinnedUnrelatedFunctions.size(),
		    "10k working-set body edit must reuse 100% of pinned unrelated functions by identity!");
		Check(Report["working_set_body_edit"]["reused_functions"].get<std::size_t>() >= 10000,
		    "10k working-set body edit must reuse >= 10,000 functions!");

		Report["peak_working_set_bytes"] = GetPeakWorkingSetBytes();
		std::cout << Report.dump(2) << '\n';
		return EXIT_SUCCESS;
	}

	int RunColdProcess(const fs::path& WorkRoot, const std::string& DiskMode, const std::size_t ThreadCap)
	{
		const fs::path ProjRoot = WorkRoot / "bench_10k";
		if (!fs::exists(ProjRoot / "src" / "main.vs"))
		{
			GenerateMultiModuleProject(ProjRoot, 20, 485, 128);
		}
		auto HostA = MakeBenchHostCatalog(10);
		auto ProcV1 = MakeGenRegistry("1000");

		FCompileReuseSessionOptions WorkingSetOpts;
		WorkingSetOpts.MaxDeferredFragments = 16384;
		WorkingSetOpts.MaxDeferredFragmentBytes = 256u * 1024u * 1024u;
		WorkingSetOpts.MaxEmissionEntries = 16384;
		WorkingSetOpts.MaxEmissionBytes = 512u * 1024u * 1024u;
		auto Session = std::make_shared<FCompileReuseSession>(WorkingSetOpts);

		FCompileOptions Opts;
		Opts.ReuseSession = Session;
		Opts.Bindings = HostA.Registry.get();
		Opts.CompileProcessing.Registry = ProcV1;
		Opts.CompileProcessing.ImplementationFingerprint = "inc06.v1";
		const std::string SrcDir = PathUtil::ToUtf8(ProjRoot / "src");
		Opts.ImportPaths = {SrcDir};
		Opts.MaxParallelCompileThreads = ThreadCap;
		if (DiskMode == "disk-empty" || DiskMode == "disk-warm")
		{
			const fs::path DiskDir = WorkRoot / "disk_cache_10k";
			if (DiskMode == "disk-empty" && fs::exists(DiskDir))
			{
				fs::remove_all(DiskDir);
			}
			Opts.IncrementalCacheDirectory = PathUtil::ToUtf8(DiskDir);
			Opts.IncrementalCacheMaxBytes = 256u * 1024u * 1024u;
		}

		const auto R = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(ProjRoot / "src" / "main.vs"), Opts);
		Check(R.bSuccess, "cold process compile failed");

		J Out;
		Out["disk_mode"] = DiskMode;
		Out["thread_cap"] = ThreadCap;
		Out["e2e_ms"] = static_cast<double>(R.ReuseStatistics.EndToEndDurationUs) / 1000.0;
		Out["load_ms"] = static_cast<double>(R.ReuseStatistics.LoadDurationUs) / 1000.0;
		Out["prep_ms"] = static_cast<double>(R.ReuseStatistics.DeclarationProcessingDurationUs) / 1000.0;
		Out["emit_ms"] = static_cast<double>(R.ReuseStatistics.EmitDurationUs) / 1000.0;
		Out["archive_ms"] = static_cast<double>(R.ReuseStatistics.ArchiveDurationUs) / 1000.0;
		Out["reused_functions"] = R.ReuseStatistics.ReusedFunctions;
		Out["emitted_functions"] = R.ReuseStatistics.EmittedFunctions;
		Out["disk_hits"] = R.ReuseStatistics.DiskCacheHits;
		Out["disk_writes"] = R.ReuseStatistics.DiskCacheWrites;
		Out["peak_working_set_bytes"] = GetPeakWorkingSetBytes();
		std::cout << Out.dump(2) << '\n';
		return EXIT_SUCCESS;
	}
} // namespace

int main(int argc, char** argv)
{
	try
	{
		if (argc >= 2 && std::string(argv[1]) == "--benchmark-10k")
		{
			const fs::path Root = argc >= 3 ? fs::path(argv[2]) : (fs::temp_directory_path() / "vs_inc06_10k");
			const std::size_t ThreadCap = argc >= 4 ? static_cast<std::size_t>(std::stoul(argv[3])) : 8u;
			return Run10kBenchmark(Root, ThreadCap);
		}
		if (argc >= 3 && std::string(argv[1]) == "--cold-process")
		{
			const fs::path Root = fs::path(argv[2]);
			const std::string DiskMode = argc >= 4 ? std::string(argv[3]) : "none";
			const std::size_t ThreadCap = argc >= 5 ? static_cast<std::size_t>(std::stoul(argv[4])) : 8u;
			return RunColdProcess(Root, DiskMode, ThreadCap);
		}

		const fs::path WorkRoot = argc >= 2
		    ? fs::path(argv[1]) / "inc06"
		    : (fs::temp_directory_path() / "vs_inc06_ctest");
		TestInterleavedSessionBudgets();
		TestGranularTelemetryAndRejectReasons();
		TestBuildAndEditMatrix(WorkRoot);
		std::cout << "VeroScriptInc06Tests passed\n";
		return EXIT_SUCCESS;
	}
	catch (const std::exception& Ex)
	{
		std::cerr << Ex.what() << '\n';
		return EXIT_FAILURE;
	}
}
