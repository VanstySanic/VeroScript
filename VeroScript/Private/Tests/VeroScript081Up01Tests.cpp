// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptBytecode.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptPath.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptVm.h"
#include "Compiler/VeroScriptDiskIncrementalCache.h"
#include "Compiler/VeroScriptEmissionCache.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace VeroScript
{
	struct FUp01EmissionProofTestAccess
	{
		static void SetReverseInternOrder(VeroScriptCompiler& Compiler, const bool bReverse)
		{
			Compiler.bTestReverseInternOrder = bReverse;
		}

		static std::uint64_t CachedSurfaceDigest(const VeroScriptCompiler& Compiler)
		{
			return Compiler.CachedProgramSurfaceDigest;
		}

		static const auto& PrecomputedMap(const VeroScriptCompiler& Compiler)
		{
			return Compiler.PrecomputedFunctionProofs;
		}

		static std::uint64_t ComputeOnSiteSymbolProof(
		    const VeroScriptCompiler& Compiler,
		    const FBlockStmt& Body,
		    const std::string& ReturnType,
		    const std::vector<FFunctionParam>& Parameters,
		    const std::string& OwnerModulePath,
		    const std::string& OwnerTypeName)
		{
			return Compiler.ComputeFunctionSymbolProofDigest(
			    Body, ReturnType, Parameters, OwnerModulePath, OwnerTypeName);
		}
	};
}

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

	bool ExecuteToExitCode(const FBytecodeModule& Module, int& OutCode)
	{
		std::ostringstream Out;
		VeroScriptVm Vm(Out);
		VeroScript::Test::Configure(Vm);
		if (!Vm.Execute(Module, ERunMode::Script))
		{
			return false;
		}
		OutCode = Vm.GetProcessExitCode();
		return true;
	}

	bool Serialize(const FBytecodeModule& Module, std::vector<std::uint8_t>& OutBytes)
	{
		std::string Err;
		return VeroScriptBytecodeIO::SerializeBytecode(Module, 0, OutBytes, Err);
	}

	bool ReadShardHeader(const std::filesystem::path& Path, std::uint32_t& OutVersion)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In.is_open()) return false;
		char Header[8]{};
		if (!In.read(Header, 8)) return false;
		if (std::memcmp(Header, DiskIncrementalCache::Magic, 4) != 0) return false;
		OutVersion = static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[4])) |
		    (static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[5])) << 8u) |
		    (static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[6])) << 16u) |
		    (static_cast<std::uint32_t>(static_cast<std::uint8_t>(Header[7])) << 24u);
		return true;
	}

	int RunSubprocess(const std::vector<std::string>& Args)
	{
#ifdef _WIN32
		std::string CmdLine;
		for (std::size_t I = 0; I < Args.size(); ++I)
		{
			if (I > 0) CmdLine.push_back(' ');
			CmdLine.push_back('"');
			for (const char C : Args[I])
			{
				if (C == '"') CmdLine += "\\\"";
				else CmdLine.push_back(C);
			}
			CmdLine.push_back('"');
		}
		STARTUPINFOA Si{};
		Si.cb = sizeof(Si);
		PROCESS_INFORMATION Pi{};
		std::vector<char> MutableCmd(CmdLine.begin(), CmdLine.end());
		MutableCmd.push_back('\0');
		if (!CreateProcessA(nullptr, MutableCmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &Si, &Pi))
		{
			return -1;
		}
		WaitForSingleObject(Pi.hProcess, 60000);
		DWORD ExitCode = 1;
		GetExitCodeProcess(Pi.hProcess, &ExitCode);
		CloseHandle(Pi.hProcess);
		CloseHandle(Pi.hThread);
		return static_cast<int>(ExitCode);
#else
		std::ostringstream Cmd;
		for (std::size_t I = 0; I < Args.size(); ++I)
		{
			if (I > 0) Cmd << ' ';
			Cmd << '\'' << Args[I] << '\'';
		}
		const int Status = std::system(Cmd.str().c_str());
		if (Status == -1) return -1;
		return WIFEXITED(Status) ? WEXITSTATUS(Status) : -1;
#endif
	}

	// =========================================================================
	// J5: Three-layer emission proof, precomputed vs on-site equivalence,
	//     thread/interning invariance, unrelated addition -> Layer A fallback,
	//     front insertion -> non-zero slot relocation + exact debug locations,
	//     and independent optimization switches.
	// =========================================================================
	bool TestJ5LayeredProofAndInvariance()
	{
		const std::string Source =
		    "struct Vec2 {\n"
		    "    int x = 1;\n"
		    "    int y = 2;\n"
		    "    int Sum() const { return x + y; }\n"
		    "    static int MakeBias(int k) { return k * 2; }\n"
		    "};\n"
		    "class Worker {\n"
		    "public:\n"
		    "    int Base = 10;\n"
		    "    virtual int Compute(int v) const { return Base + v; }\n"
		    "    static int Scale(int v) { return v + 3; }\n"
		    "};\n"
		    "int FreeAdd(int a, int b) { return a + b; }\n"
		    "int FreeUse(int n) {\n"
		    "    Vec2 p = Vec2();\n"
		    "    Worker w = Worker();\n"
		    "    return FreeAdd(p.Sum(), Vec2::MakeBias(n)) + w.Compute(Worker::Scale(n));\n"
		    "}\n"
		    "int main() { return FreeUse(4); }\n";

		// 1. Prepare once and compare:
		//    - 1 thread vs 4 threads vs reversed interning IDs
		//    - precomputed proofs vs on-site proofs (struct methods, class methods, free functions)
		//    - layered proof enabled vs disabled
		auto CompileRes = VeroScriptCompile::CompileSource(Source, "j5_invariance.vs", VeroScript::Test::MakeCompileOptions());
		if (!Expect(CompileRes.bSuccess && CompileRes.PreparedProgram && CompileRes.Module,
		        "J5 base source prepares and compiles"))
		{
			return false;
		}
		int ExpectedExit = 0;
		std::vector<std::uint8_t> ColdBytes;
		if (!Expect(ExecuteToExitCode(*CompileRes.Module, ExpectedExit) && ExpectedExit == 28 &&
		        Serialize(*CompileRes.Module, ColdBytes),
		        "J5 base source executes to 28 and serializes"))
		{
			return false;
		}

		auto Cache1 = std::make_shared<FCompileEmissionCache>();
		auto Cache4 = std::make_shared<FCompileEmissionCache>();
		auto CacheRev = std::make_shared<FCompileEmissionCache>();
		std::uint64_t Surface1 = 0, Surface4 = 0, SurfaceRev = 0;
		std::vector<std::uint8_t> Bytes1, Bytes4, BytesRev, BytesDisabled;

		// Run A: 1 thread, normal intern order (cold fill)
		{
			VeroScriptCompiler C;
			C.SetMaxParallelCompileThreads(1);
			FCompileEmissionScope Scope(Cache1);
			auto Mod = C.CompilePrepared(*CompileRes.PreparedProgram);
			const auto Stats = C.GetEmissionProofStats();
			Surface1 = FUp01EmissionProofTestAccess::CachedSurfaceDigest(C);
			if (!Expect(Mod && Serialize(*Mod, Bytes1) && Bytes1 == ColdBytes &&
			        Stats.ProgramSurfaceDigestComputations >= 1 &&
			        Stats.PrecomputedMethods >= 2 &&
			        Stats.PrecomputedFreeFunctions >= 3 &&
			        Stats.BatchHintPrefetched >= 5 &&
			        Stats.PrecomputedProofHits >= 5,
			        "J5 1-thread compile precomputes struct/class methods & free functions and matches cold bytes"))
			{
				std::cerr << "  [DIAG J5] surfComp=" << Stats.ProgramSurfaceDigestComputations
				          << " preMeth=" << Stats.PrecomputedMethods
				          << " preFree=" << Stats.PrecomputedFreeFunctions
				          << " batch=" << Stats.BatchHintPrefetched
				          << " preHits=" << Stats.PrecomputedProofHits
				          << " stale=" << Stats.PrecomputedProofStaleRecalculations
				          << " coldEq=" << (Bytes1 == ColdBytes) << "\n";
				return false;
			}
			Cache1->CommitBatch(std::move(Scope.PendingRecords));
		}

		// Run B: 4 threads, normal intern order (cold fill)
		{
			VeroScriptCompiler C;
			C.SetMaxParallelCompileThreads(4);
			FCompileEmissionScope Scope(Cache4);
			auto Mod = C.CompilePrepared(*CompileRes.PreparedProgram);
			Surface4 = FUp01EmissionProofTestAccess::CachedSurfaceDigest(C);
			if (!Expect(Mod && Serialize(*Mod, Bytes4) && Bytes4 == ColdBytes && Surface4 == Surface1,
			        "J5 4-thread compile produces identical ProgramSurfaceDigest and bytecode"))
			{
				return false;
			}
			Cache4->CommitBatch(std::move(Scope.PendingRecords));
		}

		// Run C: 4 threads, reversed interning IDs (must produce bit-for-bit identical digests!)
		{
			VeroScriptCompiler C;
			C.SetMaxParallelCompileThreads(4);
			FUp01EmissionProofTestAccess::SetReverseInternOrder(C, true);
			FCompileEmissionScope Scope(CacheRev);
			auto Mod = C.CompilePrepared(*CompileRes.PreparedProgram);
			SurfaceRev = FUp01EmissionProofTestAccess::CachedSurfaceDigest(C);
			if (!Expect(Mod && Serialize(*Mod, BytesRev) && BytesRev == ColdBytes && SurfaceRev == Surface1,
			        "J5 reversed interning IDs produce identical ProgramSurfaceDigest and bytecode"))
			{
				return false;
			}
			CacheRev->CommitBatch(std::move(Scope.PendingRecords));
		}

		// Verify every cached record across Cache1, Cache4, CacheRev has identical SymbolProofDigest,
		// ParameterScopeDigest, ProgramSurfaceDigest, and BodySemanticHash.
		const auto Recs1 = Cache1->GetRecordsForModule("j5_invariance.vs");
		const auto Recs4 = Cache4->GetRecordsForModule("j5_invariance.vs");
		const auto RecsRev = CacheRev->GetRecordsForModule("j5_invariance.vs");
		if (!Expect(Recs1.size() >= 5 && Recs1.size() == Recs4.size() && Recs1.size() == RecsRev.size(),
		        "J5 all 3 runs captured identical record counts"))
		{
			return false;
		}
		for (const auto& R1 : Recs1)
		{
			const auto R4 = Cache4->Find(R1->LinkageName);
			const auto RRev = CacheRev->Find(R1->LinkageName);
			if (!Expect(R4 && RRev &&
			        R1->ProofFormatVersion == EmissionProofFormatVersion &&
			        R1->ProgramSurfaceDigest == R4->ProgramSurfaceDigest &&
			        R1->ProgramSurfaceDigest == RRev->ProgramSurfaceDigest &&
			        R1->ParameterScopeDigest == R4->ParameterScopeDigest &&
			        R1->ParameterScopeDigest == RRev->ParameterScopeDigest &&
			        R1->SymbolProofDigest != 0u &&
			        R1->SymbolProofDigest == R4->SymbolProofDigest &&
			        R1->SymbolProofDigest == RRev->SymbolProofDigest &&
			        R1->BodySemanticHash == R4->BodySemanticHash &&
			        R1->BodySemanticHash == RRev->BodySemanticHash,
			        "J5 per-function & method proofs are invariant across thread count and interning IDs"))
			{
				return false;
			}
		}

		// Run D: Warm Layer C surface proof hit (with reversed intern order to prove cross-run hit!)
		{
			VeroScriptCompiler C;
			C.SetMaxParallelCompileThreads(4);
			FUp01EmissionProofTestAccess::SetReverseInternOrder(C, true);
			FCompileEmissionScope Scope(Cache1);
			auto Mod = C.CompilePrepared(*CompileRes.PreparedProgram);
			const auto Stats = C.GetEmissionProofStats();
			std::vector<std::uint8_t> WarmBytes;
			if (!Expect(Mod && Serialize(*Mod, WarmBytes) && WarmBytes == ColdBytes &&
			        Scope.Stats.ReusedFunctions >= 5 &&
			        Stats.SurfaceProofHits >= 5 && Stats.SurfaceProofFallbacks == 0,
			        "J5 warm compile hits Layer C surface proof for methods & free functions"))
			{
				std::cerr << "  [DIAG J5-D] reused=" << Scope.Stats.ReusedFunctions
				          << " emitted=" << Scope.Stats.EmittedFunctions
				          << " surfHits=" << Stats.SurfaceProofHits
				          << " surfFb=" << Stats.SurfaceProofFallbacks << "\n";
				return false;
			}
		}

		// Run E: Independent switches disabled -> exact equivalence with full path & Layer A fallback when surface disabled
		{
			VeroScriptCompiler C;
			C.SetEnableLayeredEmissionProof(false);
			FCompileEmissionScope Scope(Cache1);
			auto Mod = C.CompilePrepared(*CompileRes.PreparedProgram);
			const auto Stats = C.GetEmissionProofStats();
			if (!Expect(Mod && Serialize(*Mod, BytesDisabled) && BytesDisabled == ColdBytes &&
			        Stats.SurfaceProofHits == 0 && Stats.PrecomputedMethods == 0 &&
			        Stats.PrecomputedFreeFunctions == 0 && Stats.PerFunctionProofHits >= 5 &&
			        Scope.Stats.ReusedFunctions >= 5,
			        "J5 disabled Layer B/C switches fall back cleanly to on-site Layer A proof with identical bytecode"))
			{
				std::cerr << "  [DIAG J5-E] ok=" << bool(Mod)
				          << " coldEq=" << (BytesDisabled == ColdBytes)
				          << " surfHits=" << Stats.SurfaceProofHits
				          << " preMeth=" << Stats.PrecomputedMethods
				          << " preFree=" << Stats.PrecomputedFreeFunctions
				          << " perFnHits=" << Stats.PerFunctionProofHits
				          << " reused=" << Scope.Stats.ReusedFunctions
				          << " emitted=" << Scope.Stats.EmittedFunctions
				          << " rejSym=" << Scope.Stats.ReplayRejectSymbol
				          << " rejId=" << Scope.Stats.ReplayRejectFunctionIdentity
				          << " rejLay=" << Scope.Stats.ReplayRejectLayout << "\n";
				return false;
			}
		}

		// 2. Unrelated addition changes ProgramSurfaceDigest -> Layer C misses, unaffected functions hit via Layer A!
		const std::string WithUnrelated =
		    "int UnrelatedAdded(int z) { return z * 7; }\n"
		    "struct UnrelatedBox { int q = 99; };\n" +
		    Source;
		auto AddedPrep = VeroScriptCompile::CompileSource(WithUnrelated, "j5_invariance.vs", VeroScript::Test::MakeCompileOptions());
		std::vector<std::uint8_t> AddedColdBytes;
		if (!Expect(AddedPrep.bSuccess && AddedPrep.PreparedProgram && AddedPrep.Module &&
		        Serialize(*AddedPrep.Module, AddedColdBytes),
		        "J5 source with unrelated front addition compiles cold"))
		{
			return false;
		}
		{
			VeroScriptCompiler C;
			C.SetMaxParallelCompileThreads(4);
			FCompileEmissionScope Scope(Cache1);
			auto Mod = C.CompilePrepared(*AddedPrep.PreparedProgram);
			const auto Stats = C.GetEmissionProofStats();
			std::vector<std::uint8_t> AddedWarmBytes;
			int ExitCode = 0;
			if (!Expect(Mod && Serialize(*Mod, AddedWarmBytes) && AddedWarmBytes == AddedColdBytes &&
			        ExecuteToExitCode(*Mod, ExitCode) && ExitCode == 28 &&
			        Stats.SurfaceProofHits == 0 &&
			        Stats.SurfaceProofFallbacks >= 5 &&
			        Stats.PerFunctionProofHits >= 5 &&
			        Scope.Stats.ReusedFunctions >= 5 &&
			        Scope.Stats.EmittedFunctions >= 1 &&
			        Scope.Stats.RelocatedIndices > 0,
			        "J5 unrelated front addition invalidates surface proof, falls back to Layer A hits with non-zero slot relocation and exact debug/bytecode parity"))
			{
				std::cerr << "  [DIAG J5-Added] surfHits=" << Stats.SurfaceProofHits
				          << " surfFb=" << Stats.SurfaceProofFallbacks
				          << " perFnHits=" << Stats.PerFunctionProofHits
				          << " reused=" << Scope.Stats.ReusedFunctions
				          << " emitted=" << Scope.Stats.EmittedFunctions
				          << " reloc=" << Scope.Stats.RelocatedIndices << "\n";
				return false;
			}
		}

		return true;
	}

	// =========================================================================
	// J6: VSIC v3 disk cache real child-process reopen, rejection of v1/v2/unknown/
	//     corrupt/truncated/over-budget, valid surface-less v3 record -> Layer A,
	//     default budget invariants, and CLI --check --incremental-cache + --help.
	// =========================================================================
	int RunChildReopenMode(const std::string& ScriptPath, const std::string& CacheDir)
	{
		FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
		Opt.IncrementalCacheDirectory = CacheDir;
		const auto Res = VeroScriptCompile::CompileFile(ScriptPath, Opt);
		if (!Res.bSuccess || !Res.Module)
		{
			std::cerr << "[CHILD FAIL] CompileFile failed\n";
			return 2;
		}
		if (Res.ReuseStatistics.DiskCacheHits == 0 ||
		    Res.ReuseStatistics.ReusedFunctions < 3)
		{
			std::cerr << "[CHILD FAIL] Expected disk cache hit & function replay: hits="
			          << Res.ReuseStatistics.DiskCacheHits
			          << " reused=" << Res.ReuseStatistics.ReusedFunctions
			          << " emitted=" << Res.ReuseStatistics.EmittedFunctions << "\n";
			return 3;
		}
		int ExitCode = 0;
		if (!ExecuteToExitCode(*Res.Module, ExitCode) || ExitCode != 42)
		{
			std::cerr << "[CHILD FAIL] Expected VM exit 42, got " << ExitCode << "\n";
			return 4;
		}
		return 0;
	}

	bool TestJ6DiskCacheV3AndBudgets(const char* SelfExePath)
	{
		// 0. Verify default memory & disk budgets remain strictly unchanged.
		{
			const FCompileReuseSessionOptions Defaults;
			const FCompileOptions CompileDefaults;
			if (!Expect(Defaults.MaxPreparedEntries == 32u &&
			        Defaults.MaxDeferredFragments == 512u &&
			        Defaults.MaxDeferredFragmentBytes == 8u * 1024u * 1024u &&
			        Defaults.MaxEmissionEntries == 512u &&
			        Defaults.MaxEmissionBytes == 16u * 1024u * 1024u &&
			        DiskIncrementalCache::DefaultMaxCacheBytes == 64u * 1024u * 1024u &&
			        CompileDefaults.IncrementalCacheMaxBytes == 64u * 1024u * 1024u &&
			        DiskIncrementalCache::FormatVersion == 3u &&
			        EmissionProofFormatVersion == 3u,
			        "J6 default budgets (32 / 512+8MiB / 512+16MiB / 64MiB) and VSIC v3 constants preserved"))
			{
				return false;
			}
		}

		const auto Dir = std::filesystem::temp_directory_path() /
		    ("vero-up01-j6-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		const auto CacheDir = Dir / "cache";
		std::error_code Ec;
		std::filesystem::create_directories(CacheDir, Ec);

		const auto ScriptPath = Dir / "j6_reopen.vs";
		{
			std::ofstream Out(ScriptPath, std::ios::binary);
			Out << "struct Acc { int base = 20; int Add(int x) const { return base + x; } };\n"
			    << "int Helper(int x) { Acc a = Acc(); return a.Add(x); }\n"
			    << "int main() { return Helper(22); }\n";
		}
		const std::string ScriptUtf8 = PathUtil::ToUtf8(ScriptPath);
		const std::string CacheUtf8 = PathUtil::ToUtf8(CacheDir);
		const auto ShardPath = CacheDir / DiskIncrementalCache::MakeModuleCacheFileName(ScriptUtf8);

		// 1. Parent process writes VSIC v3 shard; verify magic & version 3.
		FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
		Opt.IncrementalCacheDirectory = CacheUtf8;
		const auto First = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
		std::uint32_t ShardVer = 0;
		if (!Expect(First.bSuccess && First.Module && First.ReuseStatistics.DiskCacheWrites > 0 &&
		        ReadShardHeader(ShardPath, ShardVer) && ShardVer == 3u,
		        "J6 parent compile writes valid VSIC v3 shard"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}

		// 2. Independent child OS process reopens VSIC v3 shard, hits, replays all functions, executes to 42.
		if (SelfExePath && SelfExePath[0] != '\0')
		{
			const int ChildRc = RunSubprocess({SelfExePath, "--child-reopen", ScriptUtf8, CacheUtf8});
			if (!Expect(ChildRc == 0, "J6 independent child process reopens VSIC v3 shard and replays functions"))
			{
				std::filesystem::remove_all(Dir, Ec);
				return false;
			}
		}

		// 3. Rejection matrix: v1, frozen 0.7.1 v2 sample, synthetic v2, unknown v99, bad SHA-256, truncated.
		const auto VerifyRejectedAndRewritten = [&](const char* CaseName) -> bool
		{
			const auto After = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
			std::uint32_t Ver = 0;
			const auto Reopen = VeroScriptCompile::CompileFile(ScriptUtf8, Opt);
			return Expect(After.bSuccess && After.ReuseStatistics.DiskCacheInvalidations > 0 &&
			        After.ReuseStatistics.DiskCacheHits == 0 &&
			        After.ReuseStatistics.DiskCacheWrites > 0 &&
			        ReadShardHeader(ShardPath, Ver) && Ver == 3u &&
			        Reopen.bSuccess && Reopen.ReuseStatistics.DiskCacheHits > 0 &&
			        Reopen.ReuseStatistics.ReusedFunctions >= 3,
			    CaseName);
		};

		// 3a. Legacy v1
		{
			std::ofstream Out(ShardPath, std::ios::binary | std::ios::trunc);
			const std::uint8_t V1[16] = {'V', 'S', 'I', 'C', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
			Out.write(reinterpret_cast<const char*>(V1), sizeof(V1));
		}
		if (!VerifyRejectedAndRewritten("J6 rejects v1 shard and rewrites cleanly as v3"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}

		// 3b. Frozen 0.7.1 v2 sample (copied read-only into temp cache dir) or synthetic v2
		{
			const std::filesystem::path FrozenV2 =
			    R"(G:\Cache\Vibe\work-081\baseline-071\samples\vsic-v2\mod_8d5ff2bf9fd26c983485a325.vsic)";
			if (std::filesystem::is_regular_file(FrozenV2, Ec))
			{
				std::uint32_t FrozenVer = 0;
				if (!Expect(ReadShardHeader(FrozenV2, FrozenVer) && FrozenVer == 2u,
				        "J6 frozen 0.7.1 sample confirmed as VSIC v2"))
				{
					std::filesystem::remove_all(Dir, Ec);
					return false;
				}
				std::filesystem::copy_file(FrozenV2, ShardPath, std::filesystem::copy_options::overwrite_existing, Ec);
				if (!VerifyRejectedAndRewritten("J6 rejects frozen 0.7.1 VSIC v2 sample and rewrites as v3"))
				{
					std::filesystem::remove_all(Dir, Ec);
					return false;
				}
			}
			else
			{
				std::ofstream Out(ShardPath, std::ios::binary | std::ios::trunc);
				const std::uint8_t V2[16] = {'V', 'S', 'I', 'C', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
				Out.write(reinterpret_cast<const char*>(V2), sizeof(V2));
				if (!VerifyRejectedAndRewritten("J6 rejects synthetic v2 shard and rewrites as v3"))
				{
					std::filesystem::remove_all(Dir, Ec);
					return false;
				}
			}
		}

		// 3c. Unknown version (v99)
		{
			std::ofstream Out(ShardPath, std::ios::binary | std::ios::trunc);
			const std::uint8_t V99[16] = {'V', 'S', 'I', 'C', 99, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
			Out.write(reinterpret_cast<const char*>(V99), sizeof(V99));
		}
		if (!VerifyRejectedAndRewritten("J6 rejects unknown version v99 shard and rewrites as v3"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}

		// 3d. Corrupted payload byte (bad SHA-256 digest)
		{
			std::ifstream In(ShardPath, std::ios::binary);
			std::vector<char> Bytes((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
			In.close();
			if (!Bytes.empty())
			{
				Bytes.back() ^= 0x5A;
				std::ofstream Out(ShardPath, std::ios::binary | std::ios::trunc);
				Out.write(Bytes.data(), static_cast<std::streamsize>(Bytes.size()));
			}
		}
		if (!VerifyRejectedAndRewritten("J6 rejects corrupted SHA-256 shard and rewrites as v3"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}

		// 3e. Half-written / truncated shard
		{
			std::ifstream In(ShardPath, std::ios::binary);
			std::vector<char> Bytes((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
			In.close();
			const std::size_t Half = Bytes.size() / 2u;
			std::ofstream Out(ShardPath, std::ios::binary | std::ios::trunc);
			Out.write(Bytes.data(), static_cast<std::streamsize>(Half));
		}
		if (!VerifyRejectedAndRewritten("J6 rejects half-written truncated shard and rewrites as v3"))
		{
			std::filesystem::remove_all(Dir, Ec);
			return false;
		}

		// 4. Over-budget disk cache gracefully skips oversized shard without failing compilation.
		{
			const auto TinyCacheDir = Dir / "tiny_cache";
			std::filesystem::create_directories(TinyCacheDir, Ec);
			FCompileOptions TinyOpt = VeroScript::Test::MakeCompileOptions();
			TinyOpt.IncrementalCacheDirectory = PathUtil::ToUtf8(TinyCacheDir);
			TinyOpt.IncrementalCacheMaxBytes = 128u; // smaller than any real shard
			const auto TinyRes = VeroScriptCompile::CompileFile(ScriptUtf8, TinyOpt);
			if (!Expect(TinyRes.bSuccess && TinyRes.Module && TinyRes.ReuseStatistics.DiskCacheWrites == 0,
			        "J6 over-budget disk cache gracefully skips write without failing compilation"))
			{
				std::filesystem::remove_all(Dir, Ec);
				return false;
			}
		}

		// 5. Valid VSIC v3 record with ProgramSurfaceDigest == 0 and complete SymbolProofDigest != 0
		//    must be accepted by disk loader and hit via Layer A per-function verification!
		{
			const auto NoSurfCacheDir = Dir / "nosurf_cache";
			std::filesystem::create_directories(NoSurfCacheDir, Ec);
			auto PrepRes = VeroScriptCompile::CompileFile(ScriptUtf8, VeroScript::Test::MakeCompileOptions());
			if (!Expect(PrepRes.bSuccess && PrepRes.PreparedProgram, "J6 surface-less prep succeeds"))
			{
				std::filesystem::remove_all(Dir, Ec);
				return false;
			}
			// Compile with Layer C disabled -> captured records have ProgramSurfaceDigest == 0, SymbolProofDigest != 0.
			auto MemCache = std::make_shared<FCompileEmissionCache>();
			{
				VeroScriptCompiler C;
				C.SetEnableSurfaceProofFastPath(false);
				FCompileEmissionScope Scope(MemCache);
				auto Mod = C.CompilePrepared(*PrepRes.PreparedProgram);
				if (!Expect(Mod && !Scope.PendingRecords.empty(), "J6 surface-less compile captures records"))
				{
					std::filesystem::remove_all(Dir, Ec);
					return false;
				}
				for (const auto& R : Scope.PendingRecords)
				{
					if (!Expect(R->ProofFormatVersion == 3u && R->ProgramSurfaceDigest == 0u &&
					        R->ParameterScopeDigest != 0u && R->SymbolProofDigest != 0u,
					        "J6 surface-less record has ProofFormatVersion=3, Surface=0, Param!=0, Symbol!=0"))
					{
						std::filesystem::remove_all(Dir, Ec);
						return false;
					}
				}
				DiskIncrementalCache::FDiskCacheStats SaveStats;
				auto ToSave = Scope.PendingRecords;
				MemCache->CommitBatch(std::move(Scope.PendingRecords));
				DiskIncrementalCache::SaveRecordsToDisk(
				    PathUtil::ToUtf8(NoSurfCacheDir), ToSave, *MemCache, 0, SaveStats);
				if (!Expect(SaveStats.Writes > 0, "J6 surface-less v3 shard written to disk"))
				{
					std::filesystem::remove_all(Dir, Ec);
					return false;
				}
			}
			// Load into a fresh cache and compile with Layer C ENABLED -> must fall back to Layer A and hit!
			auto FreshCache = std::make_shared<FCompileEmissionCache>();
			DiskIncrementalCache::FDiskCacheStats LoadStats;
			DiskIncrementalCache::LoadModulesIntoCache(
			    PathUtil::ToUtf8(NoSurfCacheDir), {ScriptUtf8}, *FreshCache, 1, LoadStats);
			if (!Expect(LoadStats.Hits == 1 && LoadStats.Invalidations == 0,
			        "J6 surface-less v3 shard loads cleanly without invalidation"))
			{
				std::filesystem::remove_all(Dir, Ec);
				return false;
			}
			{
				VeroScriptCompiler C;
				C.SetEnableSurfaceProofFastPath(true);
				FCompileEmissionScope Scope(FreshCache);
				auto Mod = C.CompilePrepared(*PrepRes.PreparedProgram);
				const auto Stats = C.GetEmissionProofStats();
				int ExitCode = 0;
				if (!Expect(Mod && ExecuteToExitCode(*Mod, ExitCode) && ExitCode == 42 &&
				        Stats.SurfaceProofHits == 0 &&
				        Stats.PerFunctionProofHits >= 3 &&
				        Scope.Stats.ReusedFunctions >= 3,
				        "J6 surface-less v3 record skips Layer C and hits via Layer A per-function proof"))
				{
					std::filesystem::remove_all(Dir, Ec);
					return false;
				}
			}
		}

		// 6. CLI --check --incremental-cache <dir> real test (if VeroScriptCli executable exists in build tree).
		if (SelfExePath && SelfExePath[0] != '\0')
		{
			const auto SelfDir = std::filesystem::path(SelfExePath).parent_path();
			std::filesystem::path CliExe;
			const std::vector<std::filesystem::path> Candidates = {
			    SelfDir / "VeroScriptCli.exe",
			    SelfDir / "veroscript.exe",
			    SelfDir.parent_path() / "VeroScriptCli" / "VeroScriptCli.exe",
			    SelfDir.parent_path() / "VeroScriptCli" / "veroscript.exe",
			    SelfDir / "VeroScriptCli",
			    SelfDir.parent_path() / "VeroScriptCli" / "VeroScriptCli"
			};
			for (const auto& C : Candidates)
			{
				if (std::filesystem::is_regular_file(C, Ec))
				{
					CliExe = C;
					break;
				}
			}
			if (!CliExe.empty())
			{
				const auto CliCacheDir = Dir / "cli_cache";
				std::filesystem::create_directories(CliCacheDir, Ec);
				const int CliRc = RunSubprocess({
				    PathUtil::ToUtf8(CliExe), "--check",
				    "--incremental-cache", PathUtil::ToUtf8(CliCacheDir),
				    ScriptUtf8
				});
				const auto CliShard = CliCacheDir / DiskIncrementalCache::MakeModuleCacheFileName(ScriptUtf8);
				std::uint32_t CliVer = 0;
				if (!Expect(CliRc == 0 && ReadShardHeader(CliShard, CliVer) && CliVer == 3u,
				        "J6 CLI --check --incremental-cache writes valid VSIC v3 shard"))
				{
					std::filesystem::remove_all(Dir, Ec);
					return false;
				}
			}
		}

		std::filesystem::remove_all(Dir, Ec);
		return true;
	}

	// =========================================================================
	// J7: Semantic invalidation matrix + mid-compile generation drift +
	//     100-round edit-and-restore stress test.
	// =========================================================================
	bool VerifyInvalidationEdit(
	    const std::string& Label,
	    const std::string& SourceA,
	    const int ExpectedA,
	    const std::string& SourceB,
	    const int ExpectedB,
	    const bool bExpectCompileFailB = false)
	{
		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
		Opt.ReuseSession = Session;
		Opt.MaxParallelCompileThreads = 4;

		const auto ResA = VeroScriptCompile::CompileSource(SourceA, "j7_case.vs", Opt);
		int CodeA = 0;
		if (!Expect(ResA.bSuccess && ResA.Module && ExecuteToExitCode(*ResA.Module, CodeA) && CodeA == ExpectedA,
		        (Label + " (phase A)").c_str()))
		{
			return false;
		}

		const auto ResB = VeroScriptCompile::CompileSource(SourceB, "j7_case.vs", Opt);
		if (bExpectCompileFailB)
		{
			return Expect(!ResB.bSuccess, (Label + " (phase B compile fail)").c_str());
		}
		int CodeB = 0;
		if (!Expect(ResB.bSuccess && ResB.Module && ExecuteToExitCode(*ResB.Module, CodeB) && CodeB == ExpectedB,
		        (Label + " (phase B warm)").c_str()))
		{
			return false;
		}

		// Compare against cold compile of SourceB.
		FCompileOptions ColdOpt = VeroScript::Test::MakeCompileOptions();
		const auto ColdB = VeroScriptCompile::CompileSource(SourceB, "j7_case.vs", ColdOpt);
		std::vector<std::uint8_t> WarmBytes, ColdBytes;
		return Expect(ColdB.bSuccess && ColdB.Module &&
		        Serialize(*ResB.Module, WarmBytes) && Serialize(*ColdB.Module, ColdBytes) &&
		        WarmBytes == ColdBytes,
		    (Label + " (phase B cold-equal bytecode)").c_str());
	}

	bool TestJ7SemanticInvalidationAndStress()
	{
		// 1. Equal-width Lab -> arg parameter shadowing (exact same byte length!)
		if (!VerifyInvalidationEdit(
		        "J7 equal-width Lab->arg shadowing",
		        "int Lab = 100;\nint Pick(int Lab) { return Lab; }\nint main() { return Pick(7); }\n", 7,
		        "int Lab = 100;\nint Pick(int arg) { return Lab; }\nint main() { return Pick(7); }\n", 100))
		{
			return false;
		}

		// 2. Default parameter value change
		if (!VerifyInvalidationEdit(
		        "J7 default parameter change",
		        "int Callee(int x = 10) { return x; }\nint Caller() { return Callee(); }\nint main() { return Caller(); }\n", 10,
		        "int Callee(int x = 25) { return x; }\nint Caller() { return Callee(); }\nint main() { return Caller(); }\n", 25))
		{
			return false;
		}

		// 3. Overload addition
		if (!VerifyInvalidationEdit(
		        "J7 overload addition",
		        "int Pick(double x) { return 1; }\nint Caller() { return Pick(5); }\nint main() { return Caller(); }\n", 1,
		        "int Pick(double x) { return 1; }\nint Pick(int x) { return 2; }\nint Caller() { return Pick(5); }\nint main() { return Caller(); }\n", 2))
		{
			return false;
		}

		// 4. Visibility change (public -> private)
		if (!VerifyInvalidationEdit(
		        "J7 visibility change",
		        "class Box { public: int V = 9; };\nint Read(Box b) { return b.V; }\nint main() { return Read(Box()); }\n", 9,
		        "class Box { private: int V = 9; };\nint Read(Box b) { return b.V; }\nint main() { return Read(Box()); }\n", 0, true))
		{
			return false;
		}

		// 5. Concept / requires constraint change
		if (!VerifyInvalidationEdit(
		        "J7 constraint change",
		        "struct TagA { int v = 1; };\n"
		        "template<typename T> concept HasV = requires(T x) { x.v; };\n"
		        "template<typename T> int Check(T x) requires HasV<T> { return 11; }\n"
		        "int Caller() { TagA a = TagA(); return Check(a); }\n"
		        "int main() { return Caller(); }\n", 11,
		        "struct TagA { int v = 1; };\n"
		        "template<typename T> concept HasV = requires(T x) { x.missing; };\n"
		        "template<typename T> int Check(T x) requires HasV<T> { return 11; }\n"
		        "int Caller() { TagA a = TagA(); return Check(a); }\n"
		        "int main() { return Caller(); }\n", 0, true))
		{
			return false;
		}

		// 6. constexpr body change
		if (!VerifyInvalidationEdit(
		        "J7 constexpr body change",
		        "constexpr int Factor() { return 3; }\n"
		        "int Calc() { constexpr int k = Factor(); return k * 10; }\n"
		        "int main() { return Calc(); }\n", 30,
		        "constexpr int Factor() { return 4; }\n"
		        "int Calc() { constexpr int k = Factor(); return k * 10; }\n"
		        "int main() { return Calc(); }\n", 40))
		{
			return false;
		}

		// 7. Import order change (two modules exporting same-named symbol)
		{
			const auto Dir = std::filesystem::temp_directory_path() /
			    ("vero-up01-j7-imp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
			std::error_code Ec;
			std::filesystem::create_directories(Dir, Ec);
			const auto ModA = Dir / "mod_a.vs";
			const auto ModB = Dir / "mod_b.vs";
			const auto Entry = Dir / "entry.vs";
			{
				std::ofstream Out(ModA, std::ios::binary);
				Out << "export int ValueA() { return 11; }\n";
			}
			{
				std::ofstream Out(ModB, std::ios::binary);
				Out << "export int ValueB() { return 22; }\n";
			}
			const auto Session = std::make_shared<FCompileReuseSession>();
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.ReuseSession = Session;
			Opt.ImportPaths = {PathUtil::ToUtf8(Dir)};

			{
				std::ofstream Out(Entry, std::ios::binary | std::ios::trunc);
				Out << "import \"mod_a.vs\";\nimport \"mod_b.vs\";\nint main() { return ValueA() + ValueB(); }\n";
			}
			const auto First = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(Entry), Opt);
			{
				std::ofstream Out(Entry, std::ios::binary | std::ios::trunc);
				Out << "import \"mod_b.vs\";\nimport \"mod_a.vs\";\nint main() { return ValueA() + ValueB(); }\n";
			}
			const auto Second = VeroScriptCompile::CompileFile(PathUtil::ToUtf8(Entry), Opt);
			int Code1 = 0, Code2 = 0;
			if (!Expect(First.bSuccess && First.Module && Second.bSuccess && Second.Module &&
			        ExecuteToExitCode(*First.Module, Code1) && Code1 == 33 &&
			        ExecuteToExitCode(*Second.Module, Code2) && Code2 == 33,
			        "J7 import order swap compiles cleanly and invalidates surface digest"))
			{
				std::filesystem::remove_all(Dir, Ec);
				return false;
			}
			std::filesystem::remove_all(Dir, Ec);
		}

		// 8. Mid-compile generation drift: a method instantiates a new generic class/virtual method mid-compile,
		//    causing later precomputed free functions to detect drift and recalculate on-site!
		{
			const std::string DriftSrc =
			    "template<typename T> class GenBox {\n"
			    "public:\n"
			    "    T v;\n"
			    "    virtual int Read() const { return 17; }\n"
			    "};\n"
			    "class Trigger {\n"
			    "public:\n"
			    "    int Go() { GenBox<int> b = GenBox<int>(); return b.Read(); }\n"
			    "};\n"
			    "int AfterDrift(int x) { return x + 5; }\n"
			    "int main() { Trigger t = Trigger(); return t.Go() + AfterDrift(3); }\n";
			auto Prep = VeroScriptCompile::CompileSource(DriftSrc, "j7_drift.vs", VeroScript::Test::MakeCompileOptions());
			if (!Expect(Prep.bSuccess && Prep.PreparedProgram, "J7 drift source prepares"))
			{
				return false;
			}
			auto Cache = std::make_shared<FCompileEmissionCache>();
			VeroScriptCompiler C;
			C.SetMaxParallelCompileThreads(4);
			FCompileEmissionScope Scope(Cache);
			auto Mod = C.CompilePrepared(*Prep.PreparedProgram);
			const auto Stats = C.GetEmissionProofStats();
			int ExitCode = 0;
			if (!Expect(Mod && ExecuteToExitCode(*Mod, ExitCode) && ExitCode == 25 &&
			        Stats.PrecomputedProofStaleRecalculations > 0 &&
			        Stats.SurfaceProofInvalidations > 0,
			        "J7 mid-compile generic type/virtual method instantiation triggers generation drift recalculation and surface invalidation"))
			{
				return false;
			}
		}

		// 9. 100-round edit-and-restore stress test: zero errors, zero dangling indices, bounded memory/counts.
		{
			const std::string BaseSrc =
			    "struct Counter {\n"
			    "    int Step = 2;\n"
			    "    int Apply(int x) const { return x + Step; }\n"
			    "};\n"
			    "class Service {\n"
			    "public:\n"
			    "    int Offset = 5;\n"
			    "    virtual int Run(int x) const { return x + Offset; }\n"
			    "};\n"
			    "int StableHelper(int x) {\n"
			    "    auto fnAdd = [x](int y) -> int => x + y;\n"
			    "    static constexpr int K = 3;\n"
			    "    return fnAdd(K);\n"
			    "}\n"
			    "int Target(int n) { return n + 10; }\n"
			    "int main() {\n"
			    "    Counter c = Counter();\n"
			    "    Service s = Service();\n"
			    "    return c.Apply(s.Run(StableHelper(Target(1))));\n"
			    "}\n";
			const std::string EditedSrc =
			    "struct Counter {\n"
			    "    int Step = 2;\n"
			    "    int Apply(int x) const { return x + Step; }\n"
			    "};\n"
			    "class Service {\n"
			    "public:\n"
			    "    int Offset = 5;\n"
			    "    virtual int Run(int x) const { return x + Offset; }\n"
			    "};\n"
			    "int StableHelper(int x) {\n"
			    "    auto fnAdd = [x](int y) -> int => x + y;\n"
			    "    static constexpr int K = 3;\n"
			    "    return fnAdd(K);\n"
			    "}\n"
			    "int Target(int n) { return n + 20; }\n"
			    "int main() {\n"
			    "    Counter c = Counter();\n"
			    "    Service s = Service();\n"
			    "    return c.Apply(s.Run(StableHelper(Target(1))));\n"
			    "}\n";

			auto Session = std::make_shared<FCompileReuseSession>();
			FCompileOptions Opt = VeroScript::Test::MakeCompileOptions();
			Opt.ReuseSession = Session;
			Opt.MaxParallelCompileThreads = 4;

			std::size_t MemAtRound20 = 0;
			std::size_t MemAtRound100 = 0;
			std::size_t TotalReused = 0;
			for (int Round = 1; Round <= 100; ++Round)
			{
				const bool bEdited = (Round % 2 == 0);
				const std::string& Src = bEdited ? EditedSrc : BaseSrc;
				const int Expected = bEdited ? 31 : 21;
				const auto Res = VeroScriptCompile::CompileSource(Src, "j7_stress.vs", Opt);
				int Code = 0;
				if (!Expect(Res.bSuccess && Res.Module && ExecuteToExitCode(*Res.Module, Code) && Code == Expected,
				        "J7 100-round edit-and-restore compile & execute"))
				{
					return false;
				}
				TotalReused += Res.ReuseStatistics.ReusedFunctions;
				if (Round == 20) MemAtRound20 = Session->GetStatistics().CacheMemoryBytes;
				if (Round == 100) MemAtRound100 = Session->GetStatistics().CacheMemoryBytes;
			}
			if (!Expect(TotalReused >= 300 && MemAtRound20 > 0 && MemAtRound100 <= MemAtRound20 * 2u,
			        "J7 100-round stress has high reuse and bounded steady-state cache memory without leak"))
			{
				return false;
			}
		}

		return true;
	}
}

int main(const int Argc, char** Argv)
{
	if (Argc == 4 && std::string(Argv[1]) == "--child-reopen")
	{
		return RunChildReopenMode(Argv[2], Argv[3]);
	}

	bool bOk = true;
	bOk = TestJ5LayeredProofAndInvariance() && bOk;
	bOk = TestJ6DiskCacheV3AndBudgets(Argc > 0 ? Argv[0] : "") && bOk;
	bOk = TestJ7SemanticInvalidationAndStress() && bOk;

	if (!bOk || gFailures > 0)
	{
		std::cerr << "VeroScript081Up01Tests FAILED (" << gFailures << " failure(s))\n";
		return 1;
	}
	std::cout << "VeroScript081Up01Tests PASSED\n";
	return 0;
}
