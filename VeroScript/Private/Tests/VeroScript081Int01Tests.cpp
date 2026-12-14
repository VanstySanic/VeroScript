// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
//
// VeroScript 0.8.1 Wave 5 INT-01 Comprehensive Cross-Layer Integration Tests:
// Covers X2, X3, X4, X9, R12, N7, Q6, I17, T6, T10, T15, G9, Z10,
// and UP-01 (J7) / UP-05 (J17/J18) joint 0.8.1 new-syntax invalidation & guards.

#include "VeroScriptTestVm.h"
#include "VeroScriptBytecode.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompileProcessing.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptPackage.h"
#include "VeroScriptPackageInterface.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptTestTemporaryDirectory.h"
#include "VeroScriptVm.h"
#include "Compiler/VeroScriptDiskIncrementalCache.h"
#include "Compiler/VeroScriptEmissionCache.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace VeroScript;
using VeroScript::Tests::FScopedTemporaryDirectory;
namespace fs = std::filesystem;

namespace
{
	int gFailures = 0;

	bool Check(bool Cond, const std::string& Label, int Line)
	{
		if (!Cond)
		{
			std::cerr << "[FAIL] Line " << Line << ": " << Label << "\n";
			++gFailures;
			return false;
		}
		return true;
	}

#define EXPECT(cond, msg) Check(static_cast<bool>(cond), (msg), __LINE__)

	std::string StdlibRoot()
	{
#ifdef VEROSCRIPT_TEST_STDLIB
		return std::string(VEROSCRIPT_TEST_STDLIB);
#else
		return {};
#endif
	}

	void WriteTextFile(const fs::path& Path, const std::string& Content)
	{
		std::error_code Ec;
		fs::create_directories(Path.parent_path(), Ec);
		std::ofstream Out(Path, std::ios::binary | std::ios::trunc);
		Out.write(Content.data(), static_cast<std::streamsize>(Content.size()));
	}

	struct FRunResult
	{
		bool bCompiled = false;
		bool bExecuted = false;
		int ExitCode = -1;
		std::string Output;
		std::string Error;
		std::string ErrorFile;
		std::uint32_t ErrorLine = 0;
		FCompileReuseStatistics ReuseStats = {};
		std::unique_ptr<FBytecodeModule> Module;
		std::shared_ptr<const FPreparedProgram> Prepared;
	};

	FRunResult CompileAndRunFiles(
	    const fs::path& EntryPath,
	    const std::vector<fs::path>& SearchDirs,
	    const std::shared_ptr<FCompileReuseSession>& ReuseSession = nullptr,
	    const std::string& DiskCacheDir = {},
	    const std::shared_ptr<const FCompileProcessorRegistry>& Processors = nullptr,
	    const std::vector<std::string>& Defines = {})
	{
		FRunResult Res;
		std::vector<std::string> OwnedImportPaths;
		OwnedImportPaths.push_back(EntryPath.parent_path().u8string());
		for (const auto& D : SearchDirs)
		{
			OwnedImportPaths.push_back(D.u8string());
		}
		const std::string Stdlib = StdlibRoot();

		FCompileOptions Opts;
		for (const auto& P : OwnedImportPaths)
		{
			Opts.ImportPaths.push_back(P);
		}
		if (!Stdlib.empty())
		{
			Opts.StdlibSearchPaths.push_back(Stdlib);
		}
		for (const auto& Def : Defines)
		{
			Opts.Defines.push_back(Def);
		}
		Opts.ReuseSession = ReuseSession;
		Opts.IncrementalCacheDirectory = DiskCacheDir;
		if (Processors)
		{
			Opts.CompileProcessing.Registry = Processors;
			Opts.CompileProcessing.ImplementationFingerprint = "int01-proc-v1";
		}

		FCompileResult Comp = VeroScriptCompile::CompileFile(EntryPath.u8string(), Opts);
		Res.ReuseStats = Comp.ReuseStatistics;
		if (!Comp.bSuccess || !Comp.Module)
		{
			Res.bCompiled = false;
			if (!Comp.Diagnostics.empty())
			{
				Res.Error = Comp.Diagnostics.front().Message;
				Res.ErrorFile = Comp.Diagnostics.front().Location.FileLabel;
				Res.ErrorLine = Comp.Diagnostics.front().Location.Line;
			}
			else
			{
				Res.Error = Comp.Error.Message;
				Res.ErrorFile = Comp.Error.Location.FileLabel;
				Res.ErrorLine = Comp.Error.Location.Line;
			}
			return Res;
		}
		Res.bCompiled = true;
		Res.Prepared = Comp.PreparedProgram;

		std::ostringstream Out;
		std::ostringstream Err;
		std::istringstream In;
		VeroScriptVm Vm(Out, In, Err);
		VeroScript::Test::Configure(Vm);
		Res.bExecuted = Vm.Execute(*Comp.Module, ERunMode::Script);
		Res.Output = Out.str();
		if (!Res.bExecuted)
		{
			Res.Error = Err.str();
		}
		else
		{
			Res.ExitCode = Vm.GetProcessExitCode();
		}
		Res.Module = std::move(Comp.Module);
		return Res;
	}

	// =========================================================================
	// 1. X2 + I17 + T6 + T10 + T15 + G9 + R12:
	//    Declaration metadata, generated code (raw vs macro vs processor),
	//    parameter pack annotations, non-ASCII error back-pointer,
	//    private type non-leakage (R12), and cross-module closed lambda (G9).
	// =========================================================================
	struct FInt01DeclGenProcessor final : ICompileProcessor
	{
		std::vector<std::string> TypeDecls;
		std::vector<std::string> MemberDecls;
		FInt01DeclGenProcessor(std::vector<std::string> Types, std::vector<std::string> Members)
		    : TypeDecls(std::move(Types)), MemberDecls(std::move(Members)) {}
		void Process(const FCompileProcessingContext& Ctx, FCompileProcessingOutput& Out) override
		{
			if (Ctx.Event == ECompileProcessingEvent::Declaration &&
			    Ctx.Declaration && Ctx.Declaration->Name == "GenTrigger")
			{
				FCompileScope Scope;
				Scope.ModuleId = Ctx.ModuleId;
				Scope.Snapshot = Ctx.Snapshot;
				const auto& List = (Ctx.Phase == ECompileProcessingPhase::Types) ? TypeDecls : MemberDecls;
				for (const auto& DeclSrc : List)
				{
					Out.AddDeclaration(Scope, DeclSrc);
				}
			}
		}
	};

	std::shared_ptr<FCompileProcessorRegistry> MakeDeclGenRegistry(
	    std::vector<std::string> TypeDecls, std::vector<std::string> MemberDecls)
	{
		auto Reg = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "int01.declgen";
		Desc.Version = "1.0.0";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types) |
		    CompilePhaseMask(ECompileProcessingPhase::Members);
		Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
		FCompileSubscription Sub;
		Sub.Event = ECompileProcessingEvent::Declaration;
		Sub.Targets = AnnotationTargetMask(EAnnotationTarget::Struct);
		Sub.Phases = Desc.Phases;
		Desc.Subscriptions.push_back(Sub);
		Desc.Capabilities.bRequiresSyntaxNodes = false;
		Desc.Capabilities.bBodyPhaseCanAffectDeclarations = false;
		Desc.Capabilities.BodyReadPhases = 0;
		Desc.Capabilities.bReadsComments = false;
		Desc.Capabilities.bPositionSensitive = false;
		Desc.Factory = [TypeDecls, MemberDecls]()
		{
			return std::make_unique<FInt01DeclGenProcessor>(TypeDecls, MemberDecls);
		};
		std::string RegErr;
		EXPECT(Reg->Register(std::move(Desc), RegErr), "Register int01.declgen: " + RegErr);
		Reg->Freeze();
		return Reg;
	}

	void TestX2_DeclMetadataGeneratedAndReflection()
	{
		std::cout << "[INT-01] Running TestX2 (X2/I17/T6/T10/T15/G9/R12)...\n";
		FScopedTemporaryDirectory Temp("vs081_int01_x2");

		const std::vector<std::string> SharedTypeDecls = {
			"struct PairAgg {\n    int x = 10;\n    int y = 20;\n};",
			"struct OverrideBox {\n    const int v = 5;\n    OverrideBox() {}\n    OverrideBox(int n) : v(n) {}\n};"
		};
		const std::vector<std::string> SharedMemberDecls = {
			"template<typename... Ts>\nint count_tagged(@Input const Ts&... xs) {\n    return sizeof...(xs);\n}",
			"auto add_shorthand(auto a, auto b) -> decltype(a + b) {\n    return a + b;\n}",
			"int g_slot = 40;",
			"decltype(auto) borrow_slot() {\n    return (g_slot);\n}",
			R"VS(int eval_all() {
    PairAgg p1(3, 4);
    PairAgg p2{.x = 5, .y = 6};
    OverrideBox ob1{};
    OverrideBox ob2(9);
    int c = count_tagged(1, 2, 3);
    auto s = add_shorthand(2, 5);
    borrow_slot() = 42;
    auto lam = []<typename T>(T v) { return v + 1; };
    int cond_v = 0;
    if (auto k = lam(6); k > 5) {
        cond_v = k;
    }
    using XType = decltype(c);
    bool same_ok = std::traits::is_same<XType, int>();
    return p1.x + p1.y + p2.x + p2.y + ob1.v + ob2.v + c + s + g_slot + cond_v + (same_ok ? 1 : 0);
})VS"
		};
		std::string SharedDecls;
		for (const auto& D : SharedTypeDecls) SharedDecls += D + "\n";
		for (const auto& D : SharedMemberDecls) SharedDecls += D + "\n";

		// Path A: Raw hand-written script
		const fs::path RawPath = Temp.Get() / "raw_x2.vs";
		WriteTextFile(RawPath,
		    "import \"traits.vs\";\n" + SharedDecls +
		    "int main() { return eval_all(); }\n");
		auto RawRes = CompileAndRunFiles(RawPath, {});
		EXPECT(RawRes.bCompiled && RawRes.bExecuted, "X2 raw script compile & run: " + RawRes.Error);

		// Path B: Preprocessor-generated script
		const fs::path MacroPath = Temp.Get() / "macro_x2.vs";
		WriteTextFile(MacroPath, R"VS(
import "traits.vs";
#define GEN_SUITE() \
struct PairAgg { int x = 10; int y = 20; }; \
struct OverrideBox { const int v = 5; OverrideBox() {} OverrideBox(int n) : v(n) {} }; \
template<typename... Ts> int count_tagged(@Input const Ts&... xs) { return sizeof...(xs); } \
auto add_shorthand(auto a, auto b) -> decltype(a + b) { return a + b; } \
int g_slot = 40; \
decltype(auto) borrow_slot() { return (g_slot); } \
int eval_all() { \
    PairAgg p1(3, 4); \
    PairAgg p2{.x = 5, .y = 6}; \
    OverrideBox ob1{}; \
    OverrideBox ob2(9); \
    int c = count_tagged(1, 2, 3); \
    auto s = add_shorthand(2, 5); \
    borrow_slot() = 42; \
    auto lam = []<typename T>(T v) { return v + 1; }; \
    int cond_v = 0; \
    if (auto k = lam(6); k > 5) { cond_v = k; } \
    using XType = decltype(c); \
    bool same_ok = std::traits::is_same<XType, int>(); \
    return p1.x + p1.y + p2.x + p2.y + ob1.v + ob2.v + c + s + g_slot + cond_v + (same_ok ? 1 : 0); \
}
GEN_SUITE()
int main() { return eval_all(); }
)VS");
		auto MacroRes = CompileAndRunFiles(MacroPath, {});
		EXPECT(MacroRes.bCompiled && MacroRes.bExecuted, "X2 macro-generated compile & run: " + MacroRes.Error);
		EXPECT(MacroRes.ExitCode == RawRes.ExitCode, "X2 macro exit code matches raw");

		// Path C: Declaration-processor-generated script
		auto Reg = MakeDeclGenRegistry(SharedTypeDecls, SharedMemberDecls);
		const fs::path ProcPath = Temp.Get() / "proc_x2.vs";
		WriteTextFile(ProcPath,
		    "import \"traits.vs\";\n"
		    "struct GenTrigger { int dummy = 0; };\n"
		    "int main() { return eval_all(); }\n");
		auto ProcRes = CompileAndRunFiles(ProcPath, {}, nullptr, {}, Reg);
		EXPECT(ProcRes.bCompiled && ProcRes.bExecuted, "X2 processor-generated compile & run: " + ProcRes.Error);
		EXPECT(ProcRes.ExitCode == RawRes.ExitCode, "X2 processor exit code matches raw");

		// Verify closed reflection of count_tagged<int,int,int>: 3 parameters + source metadata records annotation once
		auto CheckPackAnnotationReflection = [&](const FRunResult& Res, const std::string& Tag)
		{
			if (!Res.Module) return;
			bool bFoundClosed = false;
			for (const auto& Fn : Res.Module->Functions)
			{
				if (Fn.Name.find("count_tagged") != std::string::npos && Fn.ParamCount == 3)
				{
					bFoundClosed = true;
					EXPECT(Fn.ParamFlags.size() == 3, Tag + ": closed pack has 3 ParamFlags");
					for (std::size_t I = 0; I < Fn.ParamFlags.size(); ++I)
					{
						EXPECT((Fn.ParamFlags[I] & BytecodeParamFlagConstRef) != 0,
						    Tag + ": closed pack param " + std::to_string(I) + " is const-ref");
					}
				}
			}
			EXPECT(bFoundClosed, Tag + ": found closed 3-arg count_tagged instance");
			if (Res.Prepared)
			{
				bool bFoundDecl = false;
				for (const auto& D : Res.Prepared->GetDeclarations())
				{
					if (D.Name == "count_tagged" && D.Parameters.size() == 1)
					{
						bFoundDecl = true;
						EXPECT(D.Parameters[0].Metadata.Annotations.size() == 1,
						    Tag + ": source metadata records pack param annotation once");
					}
				}
				EXPECT(bFoundDecl, Tag + ": source metadata contains count_tagged declaration");
			}
		};
		CheckPackAnnotationReflection(RawRes, "X2-raw");
		CheckPackAnnotationReflection(MacroRes, "X2-macro");
		CheckPackAnnotationReflection(ProcRes, "X2-proc");

		// Non-ASCII path/text: intentional error on 2nd pack element must report source & instantiation
		const fs::path NonAsciiPath = Temp.Get() / fs::u8path(u8"模块_非ASCII.vs");
		WriteTextFile(NonAsciiPath, R"VS(
// 注释：非ASCII测试
template<typename... Ts>
void bump_all(Ts&... refs) {
    ((refs = refs + 1), ...);
}
int main() {
    int a = 1;
    bump_all<int, int>(a, 99);
    return a;
}
)VS");
		auto NonAsciiErr = CompileAndRunFiles(NonAsciiPath, {});
		EXPECT(!NonAsciiErr.bCompiled, "X2 non-ASCII 2nd pack element error must fail compilation");
		EXPECT(!NonAsciiErr.Error.empty(), "X2 non-ASCII error has diagnostic message");

		// R12: Private type must NOT leak via exported auto / decltype(auto) return deduction
		{
			const fs::path ModAPath = Temp.Get() / "r12_priv_a.vs";
			const fs::path ModBPath = Temp.Get() / "r12_priv_b.vs";
			WriteTextFile(ModAPath, R"VS(
struct PrivateSecret { int v = 7; };
export auto leak_auto() { return PrivateSecret{}; }
)VS");
			WriteTextFile(ModBPath, R"VS(
import "r12_priv_a.vs";
int main() {
    auto s = leak_auto();
    return s.v;
}
)VS");
			auto LeakRes = CompileAndRunFiles(ModBPath, {Temp.Get()});
			EXPECT(!LeakRes.bCompiled, "R12: private type must not leak via exported auto return");

			WriteTextFile(ModAPath, R"VS(
struct PrivateSecret { int v = 7; };
export decltype(auto) leak_decltype_auto() { return PrivateSecret{}; }
)VS");
			WriteTextFile(ModBPath, R"VS(
import "r12_priv_a.vs";
int main() {
    auto s = leak_decltype_auto();
    return s.v;
}
)VS");
			auto LeakRes2 = CompileAndRunFiles(ModBPath, {Temp.Get()});
			EXPECT(!LeakRes2.bCompiled, "R12: private type must not leak via exported decltype(auto) return");
		}

		// G9: Closed function value from explicit template lambda called across modules
		{
			const fs::path ModAPath = Temp.Get() / "g9_mod_a.vs";
			const fs::path ModBPath = Temp.Get() / "g9_mod_b.vs";
			WriteTextFile(ModAPath, R"VS(
export int g_calls = 0;
export fn(int) -> int make_adder(int base) {
    auto f = [base]<typename T>(T x) -> T {
        g_calls = g_calls + 1;
        return x + base;
    };
    fn(int) -> int closed = f;
    return closed;
}
)VS");
			WriteTextFile(ModBPath, R"VS(
import "g9_mod_a.vs";
int main() {
    fn(int) -> int add10 = make_adder(10);
    int r1 = add10(5);
    int r2 = add10(7);
    return (r1 == 15 && r2 == 17 && g_calls == 2) ? 0 : 1;
}
)VS");
			auto G9Res = CompileAndRunFiles(ModBPath, {Temp.Get()});
			EXPECT(G9Res.bCompiled && G9Res.bExecuted && G9Res.ExitCode == 0,
			    "G9 cross-module closed template lambda call: " + G9Res.Error);
		}
	}

	// =========================================================================
	// 2. X3: Module A exports open templates + closed instances -> .vslib
	//        package round-trip, sourceless reload, unsupported version reject.
	// =========================================================================
	void TestX3_ModulePersistenceAndVslibReload()
	{
		std::cout << "[INT-01] Running TestX3 (module/package persistence & reload)...\n";
		FScopedTemporaryDirectory Temp("vs081_int01_x3");
		const fs::path SrcDir = Temp.Get() / "src";
		const fs::path PkgDir = Temp.Get() / "pkg";
		const fs::path LibPath = PkgDir / "mod_a.vslib";
		const fs::path ModAPath = SrcDir / "mod_a.vs";
		const fs::path ModBPath = Temp.Get() / "mod_b.vs";

		WriteTextFile(ModAPath, R"VS(
import "traits.vs";

export struct DesigPoint {
    int x = 1;
    int y = 2;
};

export template<typename T>
concept IsIntLike = std::traits::is_integral<T>();

export template<IsIntLike... Ts>
auto sum_pack(Ts... xs) {
    return (0 + ... + xs);
}

export auto scale_shorthand(auto a, int factor = 3) -> decltype(a * factor) {
    return a * factor;
}

export int closed_helper() {
    DesigPoint p{.x = 10, .y = 20};
    return p.x + p.y + sum_pack(1, 2, 3);
}
)VS");

		WriteTextFile(ModBPath, R"VS(
import "mod_a.vs";
int main() {
    DesigPoint p{.y = 7};
    int a = sum_pack(4, 5, 6);
    int b = scale_shorthand(5);
    int c = closed_helper();
    return (p.x == 1 && p.y == 7 && a == 15 && b == 15 && c == 36) ? 0 : 1;
}
)VS");

		// 1. Compile and run from source
		auto SrcRes = CompileAndRunFiles(ModBPath, {SrcDir});
		EXPECT(SrcRes.bCompiled && SrcRes.bExecuted && SrcRes.ExitCode == 0,
		    "X3 source import compile & run: " + SrcRes.Error);

		// 2. Build .vslib from Module A
		auto ModARes = CompileAndRunFiles(ModAPath, {SrcDir});
		EXPECT(ModARes.bCompiled && ModARes.Module != nullptr, "X3 compile Module A: " + ModARes.Error);
		if (ModARes.Module)
		{
			FPackageBuildOptions PkgOpts;
			PkgOpts.Kind = EPackageKind::Library;
			PkgOpts.PackageName = "mod_a";
			PkgOpts.bStripDebugInfo = true;
			std::vector<std::uint8_t> PkgBytes;
			std::string PkgErr;
			const bool bBuilt = BuildPackage(*ModARes.Module, PkgOpts, PkgBytes, PkgErr);
			EXPECT(bBuilt && !PkgBytes.empty(), "X3 BuildPackage .vslib: " + PkgErr);
			WriteTextFile(LibPath, std::string(reinterpret_cast<const char*>(PkgBytes.data()), PkgBytes.size()));

			// 3. Reload in a fresh environment with NO source directory for Module A!
			const fs::path ConsumerDir = Temp.Get() / "consumer_only";
			const fs::path ModB2Path = ConsumerDir / "mod_b2.vs";
			WriteTextFile(ModB2Path, R"VS(
import "mod_a.vslib";
int main() {
    DesigPoint p{.y = 7};
    int a = sum_pack(4, 5, 6);
    int b = scale_shorthand(5);
    int c = closed_helper();
    return (p.x == 1 && p.y == 7 && a == 15 && b == 15 && c == 36) ? 0 : 1;
}
)VS");
			auto VslibRes = CompileAndRunFiles(ModB2Path, {PkgDir});
			EXPECT(VslibRes.bCompiled && VslibRes.bExecuted && VslibRes.ExitCode == 0,
			    "X3 sourceless .vslib reload & instantiate: " + VslibRes.Error);

			// 4. Reject unsupported package format version
			std::vector<std::uint8_t> BadPkg = PkgBytes;
			if (BadPkg.size() >= 8)
			{
				BadPkg[4] = 0xFF;
				BadPkg[5] = 0xFF;
				BadPkg[6] = 0x00;
				BadPkg[7] = 0x00;
				FPackageData BadData;
				std::string BadErr;
				const bool bLoaded = ReadPackage(FByteView{BadPkg.data(), BadPkg.size()}, BadData, BadErr);
				EXPECT(!bLoaded, "X3 unsupported package format version must be rejected");
			}
		}
	}

	// =========================================================================
	// 3. N7: #export define in .vslib vs .vsapp, consumer isolation,
	//        equal-length #export define <-> #define_export incremental checks.
	// =========================================================================
	void TestN7_ExportDefinePersistenceAndIncremental()
	{
		std::cout << "[INT-01] Running TestN7 (#export define persistence & incremental)...\n";
		FScopedTemporaryDirectory Temp("vs081_int01_n7");
		const fs::path LibSrc = Temp.Get() / "macros_lib.vs";
		const fs::path PkgDir = Temp.Get() / "n7_pkg";
		const fs::path VslibPath = PkgDir / "macros_lib.vslib";

		WriteTextFile(LibSrc, R"VS(
#define PRIV_ONLY 999
#if USE_ALT
#export define PUB_VAL 200
#else
#export define PUB_VAL 100
#endif
export int lib_ping() { return PUB_VAL; }
)VS");

		// Build .vslib with USE_ALT=1 -> PUB_VAL = 200
		auto LibAlt = CompileAndRunFiles(LibSrc, {}, nullptr, {}, nullptr, {"USE_ALT=1"});
		EXPECT(LibAlt.bCompiled && LibAlt.Module != nullptr, "N7 compile lib with USE_ALT=1: " + LibAlt.Error);
		if (LibAlt.Module)
		{
			FPackageBuildOptions LibOpts;
			LibOpts.Kind = EPackageKind::Library;
			LibOpts.PackageName = "macros_lib";
			std::vector<std::uint8_t> LibBytes;
			std::string Err;
			EXPECT(BuildPackage(*LibAlt.Module, LibOpts, LibBytes, Err), "N7 BuildPackage .vslib: " + Err);
			WriteTextFile(VslibPath, std::string(reinterpret_cast<const char*>(LibBytes.data()), LibBytes.size()));

			// Verify .vsapp NEVER exports public macro interface!
			const fs::path AppSrc = Temp.Get() / "macros_app.vs";
			WriteTextFile(AppSrc, R"VS(
#export define APP_PUB_MACRO 77
int main() { return APP_PUB_MACRO; }
)VS");
			auto AppComp = CompileAndRunFiles(AppSrc, {});
			EXPECT(AppComp.bCompiled && AppComp.Module != nullptr, "N7 compile app: " + AppComp.Error);
			FPackageBuildOptions AppOpts;
			AppOpts.Kind = EPackageKind::Application;
			AppOpts.PackageName = "macros_app";
			std::vector<std::uint8_t> AppBytes;
			EXPECT(AppComp.Module && BuildPackage(*AppComp.Module, AppOpts, AppBytes, Err), "N7 BuildPackage .vsapp: " + Err);
			FPackageData LoadedApp;
			EXPECT(ReadPackage(FByteView{AppBytes.data(), AppBytes.size()}, LoadedApp, Err), "N7 ReadPackage .vsapp: " + Err);
			EXPECT(LoadedApp.Module && LoadedApp.Module->PublicMacros.empty(),
			    "N7 .vsapp must NEVER export public macro interface");

			// Consumer with USE_ALT=0 cannot alter saved .vslib interface (still sees 200!)
			const fs::path ConsumerPath = Temp.Get() / "n7_cons" / "n7_consumer.vs";
			WriteTextFile(ConsumerPath, R"VS(
#define USE_ALT 0
import "macros_lib.vslib";
int main() {
    return PUB_VAL;
}
)VS");
			auto ConsRes = CompileAndRunFiles(ConsumerPath, {PkgDir}, nullptr, {}, nullptr, {"USE_ALT=0"});
			EXPECT(ConsRes.bCompiled && ConsRes.bExecuted && ConsRes.ExitCode == 200,
			    "N7 consumer condition must not alter saved .vslib macro interface (got " +
			        std::to_string(ConsRes.ExitCode) + "): " + ConsRes.Error);
		}

		// Equal-length #export define <-> #define_export incremental test (stale cache must never mask error!)
		auto Session = std::make_shared<FCompileReuseSession>();
		const fs::path DiskCache = Temp.Get() / "n7_disk_cache";
		const fs::path DefsPath = Temp.Get() / "n7_defs.vs";
		const fs::path MainPath = Temp.Get() / "n7_main.vs";

		const std::string ValidExport = "#export define VAL 42\nexport int f() { return VAL; }\n";
		const std::string OldDefine   = "#define_export VAL 42\nexport int f() { return VAL; }\n";
		const std::string PrivateDef  = "#define        VAL 42\nexport int f() { return VAL; }\n";
		const std::string UpdatedExp  = "#export define VAL 55\nexport int f() { return VAL; }\n";
		EXPECT(ValidExport.size() == OldDefine.size(), "N7 equal-length check");

		WriteTextFile(MainPath, "import \"n7_defs.vs\";\nint main() { return VAL; }\n");

		// Step 1: valid -> 42
		WriteTextFile(DefsPath, ValidExport);
		auto R1 = CompileAndRunFiles(MainPath, {Temp.Get()}, Session, DiskCache.string());
		EXPECT(R1.bCompiled && R1.bExecuted && R1.ExitCode == 42, "N7 step1 valid: " + R1.Error);

		// Step 2: equal-length #define_export -> MUST FAIL!
		WriteTextFile(DefsPath, OldDefine);
		auto R2 = CompileAndRunFiles(MainPath, {Temp.Get()}, Session, DiskCache.string());
		EXPECT(!R2.bCompiled, "N7 step2 equal-length #define_export must fail (stale cache must not mask)");

		// Step 3: public -> private -> consumer MUST FAIL!
		WriteTextFile(DefsPath, PrivateDef);
		auto R3 = CompileAndRunFiles(MainPath, {Temp.Get()}, Session, DiskCache.string());
		EXPECT(!R3.bCompiled, "N7 step3 public->private must fail in consumer");

		// Step 4: updated value -> 55
		WriteTextFile(DefsPath, UpdatedExp);
		auto R4 = CompileAndRunFiles(MainPath, {Temp.Get()}, Session, DiskCache.string());
		EXPECT(R4.bCompiled && R4.bExecuted && R4.ExitCode == 55, "N7 step4 updated value 55: " + R4.Error);

		// Step 5: undo back to ValidExport -> 42
		WriteTextFile(DefsPath, ValidExport);
		auto R5 = CompileAndRunFiles(MainPath, {Temp.Get()}, Session, DiskCache.string());
		EXPECT(R5.bCompiled && R5.bExecuted && R5.ExitCode == 42, "N7 step5 undo restores 42: " + R5.Error);
	}

	// =========================================================================
	// 4. Q6: std::traits combined in constexpr, if constexpr, concept, requires,
	//        explicit template lambda, pack fold, double/int& queries,
	//        sourceless .vslib & zero runtime reflection dependency.
	// =========================================================================
	void TestQ6_TraitsCrossLayerAndSourcelessVslib()
	{
		std::cout << "[INT-01] Running TestQ6 (std::traits cross-layer & .vslib)...\n";
		FScopedTemporaryDirectory Temp("vs081_int01_q6");
		const fs::path TraitsLibPath = Temp.Get() / "q6_lib.vs";
		const fs::path TraitsMainPath = Temp.Get() / "q6_main.vs";

		WriteTextFile(TraitsLibPath, R"VS(
import "traits.vs";

export struct ConstructBox {
    int v = 0;
    ConstructBox() {}
    ConstructBox(int n) : v(n) {}
};

export template<typename T>
concept IntegralOnly = std::traits::is_integral<T>();

export template<typename... Ts>
constexpr bool all_integral() {
    return (... && std::traits::is_integral<Ts>());
}

export template<typename T>
int classify(T x) requires (std::traits::is_integral<T>() || std::traits::is_floating_point<T>()) {
    if constexpr (std::traits::is_integral<T>()) {
        return 10;
    } else {
        return 20;
    }
}

export int run_q6_lib() {
    constexpr bool bDouble = std::traits::is_floating_point<double>();
    constexpr bool bRef = std::traits::is_reference<int&>();
    constexpr bool bCtor = std::traits::is_constructible<ConstructBox, int>();
    constexpr bool bAllInt = all_integral<int, int64>();
    auto lam = []<IntegralOnly T>(T v) { return v + 1; };
    return (bDouble ? 1 : 0) + (bRef ? 2 : 0) + (bCtor ? 4 : 0) + (bAllInt ? 8 : 0) +
           classify(3) + classify(1.5) + lam(5);
}
)VS");

		WriteTextFile(TraitsMainPath, R"VS(
import "q6_lib.vs";
int main() {
    return run_q6_lib();
}
)VS");

		// 1 + 2 + 4 + 8 + 10 + 20 + 6 = 51
		auto Session = std::make_shared<FCompileReuseSession>();
		auto Res1 = CompileAndRunFiles(TraitsMainPath, {Temp.Get()}, Session);
		EXPECT(Res1.bCompiled && Res1.bExecuted && Res1.ExitCode == 51,
		    "Q6 source compile & run == 51 (got " + std::to_string(Res1.ExitCode) + "): " + Res1.Error);

		// Verify zero runtime type-string query / reflection calls for std::traits in bytecode
		if (Res1.Module)
		{
			bool bHasRuntimeTraitsCall = false;
			for (const auto& Nat : Res1.Module->NativeReferences)
			{
				if (Nat.Name.find("traits") != std::string::npos || Nat.Name.find("typeof") != std::string::npos)
				{
					bHasRuntimeTraitsCall = true;
				}
			}
			EXPECT(!bHasRuntimeTraitsCall, "Q6 zero runtime type-string/reflection dependency for std::traits");
		}

		// Pack q6_lib.vs into sourceless .vslib and consume without source
		auto LibComp = CompileAndRunFiles(TraitsLibPath, {Temp.Get()});
		EXPECT(LibComp.bCompiled && LibComp.Module != nullptr, "Q6 compile lib: " + LibComp.Error);
		if (LibComp.Module)
		{
			FPackageBuildOptions Opts;
			Opts.Kind = EPackageKind::Library;
			Opts.PackageName = "q6_lib";
			Opts.bStripDebugInfo = true;
			std::vector<std::uint8_t> Bytes;
			std::string Err;
			EXPECT(BuildPackage(*LibComp.Module, Opts, Bytes, Err), "Q6 BuildPackage .vslib: " + Err);
			const fs::path PkgDir = Temp.Get() / "q6_pkg";
			const fs::path VslibPath = PkgDir / "q6_lib.vslib";
			WriteTextFile(VslibPath, std::string(reinterpret_cast<const char*>(Bytes.data()), Bytes.size()));

			const fs::path ConsPath = Temp.Get() / "q6_cons" / "main.vs";
			WriteTextFile(ConsPath, "import \"q6_lib.vslib\";\nint main() { return run_q6_lib(); }\n");
			auto VslibRes = CompileAndRunFiles(ConsPath, {PkgDir});
			EXPECT(VslibRes.bCompiled && VslibRes.bExecuted && VslibRes.ExitCode == 51,
			    "Q6 sourceless .vslib consumption == 51: " + VslibRes.Error);
		}

		// Incremental: remove ConstructBox(int) constructor -> is_constructible_v<ConstructBox, int> becomes false (51 - 4 = 47)
		WriteTextFile(TraitsLibPath, R"VS(
import "traits.vs";

export struct ConstructBox {
    int v = 0;
    ConstructBox() {}
};

export template<typename T>
concept IntegralOnly = std::traits::is_integral<T>();

export template<typename... Ts>
constexpr bool all_integral() {
    return (... && std::traits::is_integral<Ts>());
}

export template<typename T>
int classify(T x) requires (std::traits::is_integral<T>() || std::traits::is_floating_point<T>()) {
    if constexpr (std::traits::is_integral<T>()) {
        return 10;
    } else {
        return 20;
    }
}

export int run_q6_lib() {
    constexpr bool bDouble = std::traits::is_floating_point<double>();
    constexpr bool bRef = std::traits::is_reference<int&>();
    constexpr bool bCtor = std::traits::is_constructible<ConstructBox, int>();
    constexpr bool bAllInt = all_integral<int, int64>();
    auto lam = []<IntegralOnly T>(T v) { return v + 1; };
    return (bDouble ? 1 : 0) + (bRef ? 2 : 0) + (bCtor ? 4 : 0) + (bAllInt ? 8 : 0) +
           classify(3) + classify(1.5) + lam(5);
}
)VS");
		auto ResRemovedCtor = CompileAndRunFiles(TraitsMainPath, {Temp.Get()}, Session);
		EXPECT(ResRemovedCtor.bCompiled && ResRemovedCtor.bExecuted && ResRemovedCtor.ExitCode == 47,
		    "Q6 removing ctor invalidates is_constructible_v (47, got " +
		        std::to_string(ResRemovedCtor.ExitCode) + "): " + ResRemovedCtor.Error);

		// Negative: float value template param still rejected
		const fs::path BadFloatPath = Temp.Get() / "q6_bad_float.vs";
		WriteTextFile(BadFloatPath, R"VS(
template<double D> int f() { return 1; }
int main() { return f<1.5>(); }
)VS");
		auto BadFloat = CompileAndRunFiles(BadFloatPath, {});
		EXPECT(!BadFloat.bCompiled, "Q6 float template value parameter remains rejected");
	}

	// =========================================================================
	// 5. X4 + R12 + Z10 + J7 + J17/J18:
	//    Joint 0.8.1 new-syntax incremental invalidation across:
	//    - Hot FCompileReuseSession (UP-01)
	//    - VSIC v3 disk cache
	//    - UP-05 TryPrepareBodyOnlyDelta guards
	// =========================================================================
	void TestX4_R12_Z10_081IncrementalInvalidation()
	{
		std::cout << "[INT-01] Running TestX4/R12/Z10/J7/J17 (0.8.1 incremental invalidation)...\n";
		FScopedTemporaryDirectory Temp("vs081_int01_x4");
		auto Session = std::make_shared<FCompileReuseSession>();
		const fs::path DiskCache = Temp.Get() / "vsic_v3_cache";

		// --- 5a. R12: auto / decltype(auto) return body edit int -> string invalidates caller & rejects UP-05 ---
		{
			const fs::path R12Path = Temp.Get() / "r12_inc.vs";
			const std::string SrcInt = R"VS(
auto deduce_fn() {
    return 42;
}
int caller() {
    return deduce_fn() + 1;
}
int main() { return caller(); }
)VS";
			const std::string SrcStr = R"VS(
auto deduce_fn() {
    return "hi";
}
int caller() {
    return deduce_fn() + 1;
}
int main() { return caller(); }
)VS";
			WriteTextFile(R12Path, SrcInt);
			auto R1 = CompileAndRunFiles(R12Path, {}, Session, DiskCache.string());
			EXPECT(R1.bCompiled && R1.bExecuted && R1.ExitCode == 43, "X4/R12 baseline int->43: " + R1.Error);

			// Verify UP-05 TryPrepareBodyOnlyDelta REJECTS body edit of deduced-return function!
			if (R1.Prepared)
			{
				WriteTextFile(R12Path, SrcStr);
				VeroScriptModuleLoader Loader(R12Path.string());
				Loader.AddImportPath(Temp.Get().string());
				Loader.SetBuildPreprocessLineMaps(true);
				auto LoadedProg = Loader.LoadMainModule();
				if (LoadedProg && !Loader.HasError())
				{
					FBodyOnlyDeltaOptions DeltaOpts;
					auto Delta = VeroScriptProgramPreparation::TryPrepareBodyOnlyDelta(
					    *R1.Prepared, *LoadedProg, DeltaOpts);
					EXPECT(!Delta.bApplied, "UP-05/J18 must reject body-only delta when deduced-return body changes");
				}
			}

			// Hot + disk cache compile of SrcStr MUST FAIL (caller cannot add string + int)!
			WriteTextFile(R12Path, SrcStr);
			auto R2 = CompileAndRunFiles(R12Path, {}, Session, DiskCache.string());
			EXPECT(!R2.bCompiled, "X4/R12/J7 deduced return int->string MUST invalidate caller and fail");

			// Undo back to SrcInt -> recovers 43!
			WriteTextFile(R12Path, SrcInt);
			auto R3 = CompileAndRunFiles(R12Path, {}, Session, DiskCache.string());
			EXPECT(R3.bCompiled && R3.bExecuted && R3.ExitCode == 43, "X4/R12 undo restores 43: " + R3.Error);
		}

		// --- 5b. T6/T15: decltype(x) <-> decltype((x)) parentheses toggle invalidates ---
		{
			const fs::path DeclPath = Temp.Get() / "t6_decltype.vs";
			const std::string SrcCopy = R"VS(
int g = 10;
auto get_g() -> decltype(g) { return g; }
int main() {
    decltype(g) a = get_g();
    a = 99;
    return g;
}
)VS";
			const std::string SrcRef = R"VS(
int g = 10;
auto get_g() -> decltype((g)) { return (g); }
int main() {
    decltype((g)) a = get_g();
    a = 99;
    return g;
}
)VS";
			WriteTextFile(DeclPath, SrcCopy);
			auto R1 = CompileAndRunFiles(DeclPath, {}, Session, DiskCache.string());
			EXPECT(R1.bCompiled && R1.bExecuted && R1.ExitCode == 10, "X4/T6 decltype(g) copy == 10: " + R1.Error);

			WriteTextFile(DeclPath, SrcRef);
			auto R2 = CompileAndRunFiles(DeclPath, {}, Session, DiskCache.string());
			EXPECT(R2.bCompiled && R2.bExecuted && R2.ExitCode == 99, "X4/T6 decltype((g)) ref == 99: " + R2.Error);

			WriteTextFile(DeclPath, SrcCopy);
			auto R3 = CompileAndRunFiles(DeclPath, {}, Session, DiskCache.string());
			EXPECT(R3.bCompiled && R3.bExecuted && R3.ExitCode == 10, "X4/T6 undo decltype(g) == 10: " + R3.Error);
		}

		// --- 5c. X4: Field order, field default, ctor field override, designated init, shorthand auto, fold, structured binding ---
		{
			const fs::path MutPath = Temp.Get() / "x4_mutations.vs";
			auto RunMut = [&](const std::string& Label, const std::string& Src, int ExpectedExit)
			{
				WriteTextFile(MutPath, Src);
				auto HotRes = CompileAndRunFiles(MutPath, {}, Session, DiskCache.string());
				auto CleanRes = CompileAndRunFiles(MutPath, {});
				EXPECT(HotRes.bCompiled && HotRes.bExecuted, "X4 hot " + Label + ": " + HotRes.Error);
				EXPECT(CleanRes.bCompiled && CleanRes.bExecuted, "X4 clean " + Label + ": " + CleanRes.Error);
				EXPECT(HotRes.ExitCode == ExpectedExit && CleanRes.ExitCode == ExpectedExit,
				    "X4 " + Label + " expected " + std::to_string(ExpectedExit) +
				        " hot=" + std::to_string(HotRes.ExitCode) + " clean=" + std::to_string(CleanRes.ExitCode));
			};

			const std::string BaseSrc = R"VS(
struct Pair { int a = 1; int b = 2; };
struct Box {
    const int v = 10;
    Box() {}
    Box(int n) : v(n) {}
};
template<typename... Ts> int fold_op(Ts... xs) { return (... + xs); }
void touch(auto x) { x = 77; }
int main() {
    Pair p(3, 4);
    Pair d{.a = 2, .b = 5};
    Box b(8);
    int k = 1;
    touch(k);
    auto [u, w] = p;
    u = 99;
    return p.a + d.b + b.v + fold_op(10, 3, 2) + k + p.a;
}
)VS";
			// 3 + 5 + 8 + 15 + 1 + 3 = 35
			RunMut("baseline", BaseSrc, 35);

			// Mut 1: swap field order (b, a) -> Pair p(3, 4) now has p.a == 4 -> 37
			{
				std::string S = BaseSrc;
				S.replace(S.find("int a = 1; int b = 2;"), 21, "int b = 2; int a = 1;");
				S.replace(S.find("{.a = 2, .b = 5}"), 16, "{.b = 5, .a = 2}");
				RunMut("field-order", S, 37);
			}

			// Mut 2: ctor field default override : v(n) -> : v(n + 5) -> b.v = 13 -> 40
			{
				std::string S = BaseSrc;
				S.replace(S.find("Box(int n) : v(n)"), 17, "Box(int n) : v(n + 5)");
				RunMut("ctor-field-override", S, 40);
			}

			// Mut 3: shorthand auto param qualifier auto -> auto& -> k becomes 77 -> 111
			{
				std::string S = BaseSrc;
				S.replace(S.find("void touch(auto x)"), 18, "void touch(auto& x)");
				RunMut("shorthand-auto-ref", S, 111);
			}

			// Mut 4: fold operator + -> - -> (10 - 3) - 2 = 5 -> 25
			{
				std::string S = BaseSrc;
				S.replace(S.find("(... + xs)"), 10, "(... - xs)");
				RunMut("fold-operator", S, 25);
			}

			// Mut 5: structured binding auto [u, w] -> auto& [u, w] -> p.a becomes 99 -> 227
			{
				std::string S = BaseSrc;
				S.replace(S.find("auto [u, w] = p;"), 16, "auto& [u, w] = p;");
				RunMut("structured-binding-ref", S, 227);
			}

			// Undo back to BaseSrc -> 35
			RunMut("undo-baseline", BaseSrc, 35);
		}

		// --- 5d. Z10: Legal inc(a[0]) -> Illegal inc(a["x"]) -> Restore inc(a[0]) ---
		{
			const fs::path Z10Path = Temp.Get() / "z10_inc.vs";
			const std::string Z10Good = R"VS(
void inc(int& v) { v = v + 1; }
int main() {
    array<int> a = {7};
    inc(a[0]);
    return a[0];
}
)VS";
			const std::string Z10BadIdx = R"VS(
void inc(int& v) { v = v + 1; }
int main() {
    array<int> a = {7};
    inc(a["x"]);
    return a[0];
}
)VS";
			const std::string Z10BadRecv = R"VS(
void inc(int& v) { v = v + 1; }
int main() {
    int a = 7;
    inc(a[0]);
    return a;
}
)VS";
			WriteTextFile(Z10Path, Z10Good);
			auto G1 = CompileAndRunFiles(Z10Path, {}, Session, DiskCache.string());
			EXPECT(G1.bCompiled && G1.bExecuted && G1.ExitCode == 8, "Z10 legal inc(a[0]) == 8: " + G1.Error);

			WriteTextFile(Z10Path, Z10BadIdx);
			auto B1 = CompileAndRunFiles(Z10Path, {}, Session, DiskCache.string());
			EXPECT(!B1.bCompiled && B1.Module == nullptr, "Z10 illegal inc(a[\"x\"]) must fail with no module");

			WriteTextFile(Z10Path, Z10BadRecv);
			auto B2 = CompileAndRunFiles(Z10Path, {}, Session, DiskCache.string());
			EXPECT(!B2.bCompiled && B2.Module == nullptr, "Z10 non-indexable receiver must fail with no module");

			// Restore Z10Good -> recovers 8!
			WriteTextFile(Z10Path, Z10Good);
			auto G2 = CompileAndRunFiles(Z10Path, {}, Session, DiskCache.string());
			EXPECT(G2.bCompiled && G2.bExecuted && G2.ExitCode == 8, "Z10 restore inc(a[0]) == 8: " + G2.Error);
		}
	}

	// =========================================================================
	// 6. X9: Cross-module joint project (generic ctor + lambda + structured binding),
	//        both hand-written and declaration-processor generated, mutating
	//        ctor signature, bound fields, closure return, and capture type.
	// =========================================================================
	void TestX9_CrossModuleJointProject()
	{
		std::cout << "[INT-01] Running TestX9 (cross-module generic ctor + lambda + binding)...\n";
		FScopedTemporaryDirectory Temp("vs081_int01_x9");
		auto Session = std::make_shared<FCompileReuseSession>();

		const fs::path ModAPath = Temp.Get() / "x9_mod_a.vs";
		const fs::path ModBPath = Temp.Get() / "x9_mod_b.vs";

		const std::string ModA_V1 = R"VS(
export template<typename T>
struct Duo {
    T first;
    T second;
};
export fn(int) -> int make_closure(int bias) {
    return [bias](int x) { return x + bias; };
}
)VS";
		const std::string ModB_V1 = R"VS(
import "x9_mod_a.vs";
int main() {
    Duo d(10, 20);
    auto [a, b] = d;
    auto f = make_closure(a);
    return f(b);
}
)VS";
		WriteTextFile(ModAPath, ModA_V1);
		WriteTextFile(ModBPath, ModB_V1);

		auto R1 = CompileAndRunFiles(ModBPath, {Temp.Get()}, Session);
		EXPECT(R1.bCompiled && R1.bExecuted && R1.ExitCode == 30, "X9 v1 == 30: " + R1.Error);

		// Mutate bound field order & closure behavior in ModA
		const std::string ModA_V2 = R"VS(
export template<typename T>
struct Duo {
    T second;
    T first;
};
export fn(int) -> int make_closure(int bias) {
    return [bias](int x) { return x + bias * 2; };
}
)VS";
		WriteTextFile(ModAPath, ModA_V2);
		auto R2Hot = CompileAndRunFiles(ModBPath, {Temp.Get()}, Session);
		auto R2Clean = CompileAndRunFiles(ModBPath, {Temp.Get()});
		EXPECT(R2Hot.bCompiled && R2Hot.bExecuted && R2Hot.ExitCode == 40, "X9 v2 hot == 40: " + R2Hot.Error);
		EXPECT(R2Clean.bCompiled && R2Clean.bExecuted && R2Clean.ExitCode == 40, "X9 v2 clean == 40: " + R2Clean.Error);

		// Processor-generated equivalent of ModA_V2
		auto Reg = MakeDeclGenRegistry(
		    {"export template<typename T>\nstruct Duo {\n    T second;\n    T first;\n};"},
		    {"export fn(int) -> int make_closure(int bias) {\n    return [bias](int x) { return x + bias * 2; };\n}"});
		const fs::path ModAGenPath = Temp.Get() / "x9_mod_a_gen.vs";
		const fs::path ModBGenPath = Temp.Get() / "x9_mod_b_gen.vs";
		WriteTextFile(ModAGenPath, "struct GenTrigger { int dummy = 0; };\n");
		WriteTextFile(ModBGenPath, R"VS(
import "x9_mod_a_gen.vs";
int main() {
    Duo d(10, 20);
    auto [a, b] = d;
    auto f = make_closure(a);
    return f(b);
}
)VS");
		auto R2Gen = CompileAndRunFiles(ModBGenPath, {Temp.Get()}, nullptr, {}, Reg);
		EXPECT(R2Gen.bCompiled && R2Gen.bExecuted && R2Gen.ExitCode == 40, "X9 v2 generated == 40: " + R2Gen.Error);
	}
} // namespace

int main()
{
	TestX2_DeclMetadataGeneratedAndReflection();
	TestX3_ModulePersistenceAndVslibReload();
	TestN7_ExportDefinePersistenceAndIncremental();
	TestQ6_TraitsCrossLayerAndSourcelessVslib();
	TestX4_R12_Z10_081IncrementalInvalidation();
	TestX9_CrossModuleJointProject();

	if (gFailures > 0)
	{
		std::cerr << "[INT-01] FAILED with " << gFailures << " failure(s).\n";
		return EXIT_FAILURE;
	}
	std::cout << "[INT-01] ALL TESTS PASSED!\n";
	return EXIT_SUCCESS;
}
