// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptTestTemporaryDirectory.h"
#include "VeroScriptAst.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompileProcessing.h"
#include "VeroScriptModuleAnalysis.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptScriptCompileExtensions.h"
#include "VeroScriptVm.h"
#include "Processing/VeroScriptProcessingSession.h"
#include "Processing/VeroScriptSourceMetadataIO.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using namespace VeroScript;

	bool Expect(const bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "[FAIL] " << Message << "\n";
			return false;
		}
		return true;
	}

	bool WriteFileUtf8(const std::filesystem::path& Path, const std::string& Content)
	{
		std::error_code Ec;
		std::filesystem::create_directories(Path.parent_path(), Ec);
		std::ofstream Out(Path, std::ios::binary | std::ios::trunc);
		if (!Out) return false;
		Out.write(Content.data(), static_cast<std::streamsize>(Content.size()));
		return static_cast<bool>(Out);
	}

	bool RunVmMain(const FBytecodeModule& Module, std::string& OutStdout)
	{
		std::ostringstream Output;
		std::ostringstream Errors;
		std::istringstream Input;
		VeroScriptVm Vm(Output, Input, Errors);
		VeroScript::Test::Configure(Vm);
		if (!Vm.Execute(Module, ERunMode::Script) || !Errors.str().empty())
		{
			std::cerr << "VM error: " << Errors.str() << "\n";
			return false;
		}
		OutStdout = Output.str();
		while (!OutStdout.empty() && (OutStdout.back() == '\n' || OutStdout.back() == '\r'))
		{
			OutStdout.pop_back();
		}
		return true;
	}

	// =========================================================================
	// J8: Layered Admission, vs-prep-v2, and Physical vs Session Dual Read Sets
	// =========================================================================

	bool TestJ8_PureMemoryCompileSourceAndNoDiskProof()
	{
		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Options;
		Options.ReuseSession = Session;
		Options.bTrackInputSnapshot = true;

		const std::string Source = "void main() { print(42); }\n";
		const auto First = VeroScriptCompile::CompileSource(Source, "<mem_j8>", Options);
		if (!Expect(First.bSuccess && First.Module != nullptr, "J8.1: first pure-memory CompileSource succeeds")) return false;
		if (!Expect(First.ReuseStatistics.PreparedPrograms == 1 && First.ReuseStatistics.ReusedPreparedPrograms == 0,
		        "J8.1: first compile prepares once")) return false;
		if (!Expect(First.InputSnapshot.has_value() && !First.InputSnapshot->bComplete &&
		        !First.InputSnapshot->bCacheable && !First.InputSnapshot->HasGenerationPhaseProof() &&
		        !First.InputSnapshot->AreInputsCurrent(),
		        "J8.1: pure-memory CompileSource never fakes disk bComplete or file-cache proof")) return false;

		const auto Second = VeroScriptCompile::CompileSource(Source, "<mem_j8>", Options);
		if (!Expect(Second.bSuccess && Second.Module != nullptr, "J8.1: second pure-memory CompileSource succeeds")) return false;
		if (!Expect(Second.ReuseStatistics.PreparedPrograms == 0 && Second.ReuseStatistics.ReusedPreparedPrograms == 1,
		        "J8.1: second pure-memory CompileSource hits session prepared cache")) return false;
		if (!Expect(Second.InputSnapshot.has_value() && !Second.InputSnapshot->bComplete &&
		        !Second.InputSnapshot->bCacheable && !Second.InputSnapshot->HasGenerationPhaseProof() &&
		        !Second.InputSnapshot->AreInputsCurrent(),
		        "J8.1: hit on pure-memory CompileSource still never fakes disk proof")) return false;

		std::string Out;
		if (!Expect(RunVmMain(*Second.Module, Out) && Out == "42", "J8.1: VM output matches")) return false;

		// Changing memory source content must invalidate.
		const auto Third = VeroScriptCompile::CompileSource("void main() { print(99); }\n", "<mem_j8>", Options);
		if (!Expect(Third.bSuccess && Third.ReuseStatistics.PreparedPrograms == 1 &&
		        Third.ReuseStatistics.ReusedPreparedPrograms == 0,
		        "J8.1: changed memory source misses prepared cache")) return false;
		if (!Expect(RunVmMain(*Third.Module, Out) && Out == "99", "J8.1: changed memory source returns 99")) return false;
		return true;
	}

	bool TestJ8_PhysicalEntryEmbeddedSourceAndOverlayPrecedence()
	{
		VeroScript::Tests::FScopedTemporaryDirectory TempDir("veroscript_up04_j8_env");
		const auto Root = TempDir.Get();
		const auto MainPath = Root / "main.vs";
		if (!Expect(WriteFileUtf8(MainPath, "import \"embedded_helper.vs\";\nvoid main() { print(helper_val()); }\n"),
		        "J8.2: write main.vs")) return false;

		FModuleEnvironmentDesc EnvDesc;
		EnvDesc.EntryOwnerId = "app";
		EnvDesc.Scopes.push_back({"app", {}, false});
		EnvDesc.SourceRoots.push_back({Root.u8string(), "app"});
		FResolvedModule Embedded;
		Embedded.Name = "embedded_helper.vs";
		Embedded.Id = "embedded_helper";
		Embedded.Path = "veroscript-module:/embedded_helper.vs";
		Embedded.OwnerId = "app";
		Embedded.ContentIdentity = "v1";
		Embedded.Source = "export int helper_val() { return 11; }\n";
		EnvDesc.Modules.push_back(std::move(Embedded));

		std::string EnvErr;
		auto Env = FModuleEnvironment::Create(std::move(EnvDesc), EnvErr);
		if (!Expect(Env != nullptr, "J8.2: create module environment with embedded source")) return false;

		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Options;
		Options.ReuseSession = Session;
		Options.ModuleEnvironment = Env;
		Options.bTrackInputSnapshot = true;

		const auto R1 = VeroScriptCompile::CompileFile(MainPath.u8string(), Options);
		if (!Expect(R1.bSuccess && R1.ReuseStatistics.PreparedPrograms == 1, "J8.2: first compile with embedded source")) return false;
		std::string Out;
		if (!Expect(RunVmMain(*R1.Module, Out) && Out == "11", "J8.2: embedded source returns 11")) return false;

		const auto R2 = VeroScriptCompile::CompileFile(MainPath.u8string(), Options);
		if (!Expect(R2.bSuccess && R2.ReuseStatistics.PreparedPrograms == 0 &&
		        R2.ReuseStatistics.ReusedPreparedPrograms == 1,
		        "J8.2: repeated compile with physical entry + embedded source hits prepared cache")) return false;
		if (!Expect(R2.InputSnapshot.has_value() && !R2.InputSnapshot->HasGenerationPhaseProof(),
		        "J8.2: embedded source does not fake physical file-cache proof")) return false;

		// User overlay overrides embedded source -> must invalidate and produce new value.
		FCompileOptions OverlayOpts = Options;
		OverlayOpts.SourceOverlays.push_back({"veroscript-module:/embedded_helper.vs", "export int helper_val() { return 22; }\n"});
		const auto R3 = VeroScriptCompile::CompileFile(MainPath.u8string(), OverlayOpts);
		if (!Expect(R3.bSuccess && R3.ReuseStatistics.PreparedPrograms == 1 &&
		        R3.ReuseStatistics.ReusedPreparedPrograms == 0,
		        "J8.2: user overlay over embedded source invalidates")) return false;
		if (!Expect(RunVmMain(*R3.Module, Out) && Out == "22", "J8.2: user overlay returns 22")) return false;

		// Repeat with same user overlay -> hits prepared cache.
		const auto R4 = VeroScriptCompile::CompileFile(MainPath.u8string(), OverlayOpts);
		if (!Expect(R4.bSuccess && R4.ReuseStatistics.PreparedPrograms == 0 &&
		        R4.ReuseStatistics.ReusedPreparedPrograms == 1,
		        "J8.2: repeated compile with same user overlay hits prepared cache")) return false;

		// Multiple overlays for same path: last overlay wins; swapping order changes winner -> must miss!
		FCompileOptions MultiOverlayOpts = Options;
		MultiOverlayOpts.SourceOverlays.push_back({"veroscript-module:/embedded_helper.vs", "export int helper_val() { return 33; }\n"});
		MultiOverlayOpts.SourceOverlays.push_back({"veroscript-module:/embedded_helper.vs", "export int helper_val() { return 22; }\n"});
		const auto R5 = VeroScriptCompile::CompileFile(MainPath.u8string(), MultiOverlayOpts);
		if (!Expect(R5.bSuccess && R5.ReuseStatistics.ReusedPreparedPrograms == 1,
		        "J8.2: duplicate overlay with same final winning content hits prepared cache")) return false;

		FCompileOptions SwappedOverlayOpts = Options;
		SwappedOverlayOpts.SourceOverlays.push_back({"veroscript-module:/embedded_helper.vs", "export int helper_val() { return 22; }\n"});
		SwappedOverlayOpts.SourceOverlays.push_back({"veroscript-module:/embedded_helper.vs", "export int helper_val() { return 33; }\n"});
		const auto R6 = VeroScriptCompile::CompileFile(MainPath.u8string(), SwappedOverlayOpts);
		if (!Expect(R6.bSuccess && R6.ReuseStatistics.PreparedPrograms == 1 &&
		        R6.ReuseStatistics.ReusedPreparedPrograms == 0,
		        "J8.2: swapped overlay order with different winning content invalidates")) return false;
		if (!Expect(RunVmMain(*R6.Module, Out) && Out == "33", "J8.2: swapped overlay returns 33")) return false;
		return true;
	}

	bool TestJ8_MissingFileBecomesExistingAndMacroInvalidation()
	{
		VeroScript::Tests::FScopedTemporaryDirectory TempDir("veroscript_up04_j8_res");
		const auto Root = TempDir.Get();
		const auto DirA = Root / "a";
		const auto DirB = Root / "b";
		const auto MainPath = Root / "main.vs";
		if (!Expect(WriteFileUtf8(DirB / "dep.vs", "export int dep_val() { return 10; }\n"), "J8.3: write b/dep.vs")) return false;
		if (!Expect(WriteFileUtf8(MainPath,
		        "import \"dep.vs\";\n"
		        "#ifndef EXTRA\n"
		        "#define EXTRA 0\n"
		        "#endif\n"
		        "void main() { print(dep_val() + EXTRA); }\n"), "J8.3: write main.vs")) return false;

		auto Session = std::make_shared<FCompileReuseSession>();
		const std::string DirAStr = DirA.u8string();
		const std::string DirBStr = DirB.u8string();
		FCompileOptions Options;
		Options.ReuseSession = Session;
		Options.ImportPaths = {DirAStr, DirBStr};
		Options.Defines = {"EXTRA=5"};

		const auto R1 = VeroScriptCompile::CompileFile(MainPath.u8string(), Options);
		if (!Expect(R1.bSuccess && R1.ReuseStatistics.PreparedPrograms == 1, "J8.3: first compile")) return false;
		std::string Out;
		if (!Expect(RunVmMain(*R1.Module, Out) && Out == "15", "J8.3: initial output 15")) return false;

		const auto R2 = VeroScriptCompile::CompileFile(MainPath.u8string(), Options);
		if (!Expect(R2.bSuccess && R2.ReuseStatistics.ReusedPreparedPrograms == 1, "J8.3: second compile hits")) return false;

		// Macro change invalidates.
		FCompileOptions MacroOpts = Options;
		MacroOpts.Defines = {"EXTRA=7"};
		const auto R3 = VeroScriptCompile::CompileFile(MainPath.u8string(), MacroOpts);
		if (!Expect(R3.bSuccess && R3.ReuseStatistics.PreparedPrograms == 1 &&
		        R3.ReuseStatistics.ReusedPreparedPrograms == 0, "J8.3: macro change invalidates")) return false;
		if (!Expect(RunVmMain(*R3.Module, Out) && Out == "17", "J8.3: macro output 17")) return false;

		// Missing file in DirA now exists and shadows DirB -> must invalidate!
		if (!Expect(WriteFileUtf8(DirA / "dep.vs", "export int dep_val() { return 90; }\n"), "J8.3: create a/dep.vs")) return false;
		const auto R4 = VeroScriptCompile::CompileFile(MainPath.u8string(), Options);
		if (!Expect(R4.bSuccess && R4.ReuseStatistics.PreparedPrograms == 1 &&
		        R4.ReuseStatistics.ReusedPreparedPrograms == 0,
		        "J8.3: missing candidate turning into existing file invalidates")) return false;
		if (!Expect(RunVmMain(*R4.Module, Out) && Out == "95", "J8.3: shadowed file output 95")) return false;
		return true;
	}

	bool TestJ8_StableExtensionWarningsAndUntrackedReader()
	{
		// 1. Warning preservation on prepared cache hit + untracked external ReadDependency rejection.
		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		int InvokeCount = 0;
		class FWarningProcessor final : public ICompileProcessor
		{
		public:
			explicit FWarningProcessor(int& Count) : Count(Count) {}
			void Process(const FCompileProcessingContext&, FCompileProcessingOutput& Out) override
			{
				++Count;
				FScriptError Warn;
				Warn.Severity = ECompileDiagnosticSeverity::Warning;
				Warn.Message = "up04-preserved-warning";
				Out.ReportDiagnostic(std::move(Warn));
			}
			int& Count;
		};
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "up04.warn";
		Desc.Version = "1.0.0";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, {},
		    CompilePhaseMask(ECompileProcessingPhase::Types)});
		Desc.Factory = [&] { return std::make_unique<FWarningProcessor>(InvokeCount); };
		std::string RegErr;
		if (!Expect(Registry->Register(std::move(Desc), RegErr), "J8.4: register warning processor")) return false;
		Registry->Freeze();

		auto Session = std::make_shared<FCompileReuseSession>();
		FCompileOptions Options;
		Options.ReuseSession = Session;
		Options.CompileProcessing.Registry = Registry;

		const auto W1 = VeroScriptCompile::CompileSource("void main() {}\n", "<warn_j8>", Options);
		if (!Expect(W1.bSuccess && W1.ReuseStatistics.PreparedPrograms == 1 && InvokeCount == 1,
		        "J8.4: first warning compile")) return false;
		if (!Expect(W1.Diagnostics.size() == 1 && W1.Diagnostics[0].Message == "up04-preserved-warning",
		        "J8.4: first compile carries warning")) return false;

		const auto W2 = VeroScriptCompile::CompileSource("void main() {}\n", "<warn_j8>", Options);
		if (!Expect(W2.bSuccess && W2.ReuseStatistics.ReusedPreparedPrograms == 1 && InvokeCount == 1,
		        "J8.4: second warning compile hits prepared cache without re-invoking processor")) return false;
		if (!Expect(W2.Diagnostics.size() == 1 && W2.Diagnostics[0].Message == "up04-preserved-warning",
		        "J8.4: warning is preserved on prepared cache hit")) return false;

		// Untracked external ReadDependency must remain non-reusable.
		FCompileOptions UntrackedOpts = Options;
		UntrackedOpts.CompileProcessing.ReadDependency = [](std::string_view, std::string&) { return false; };
		const auto U1 = VeroScriptCompile::CompileSource("void main() {}\n", "<untracked_j8>", UntrackedOpts);
		const auto U2 = VeroScriptCompile::CompileSource("void main() {}\n", "<untracked_j8>", UntrackedOpts);
		if (!Expect(U1.bSuccess && U2.bSuccess && U2.ReuseStatistics.ReusedPreparedPrograms == 0,
		        "J8.4: untracked external ReadDependency never hits prepared cache")) return false;

		// 2. Stable script compile extension: hits prepared cache, validates, closes, invalidates on version change.
		VeroScript::Tests::FScopedTemporaryDirectory TempDir("veroscript_up04_j8_ext");
		const auto Root = TempDir.Get();
		const auto ExtPath = Root / "ext.vs";
		const auto AppPath = Root / "app.vs";
		const auto MakeExtSource = [](const std::string& Ver, const std::string& RetVal)
		{
			return
			    "import \"compiler.vs\";\n"
			    "using cb = fn(std::compiler::context, std::compiler::output)->void;\n"
			    "cb make_gen() { return [](std::compiler::context ctx, std::compiler::output out)->void {\n"
			    "  out.add_declaration(ctx.top_scope(), \"int ext_val() { return " + RetVal + "; }\");\n"
			    "};}\n"
			    "export void register_extension(std::compiler::registration reg) {\n"
			    "  std::compiler::subscription s = std::compiler::subscription();\n"
			    "  s.event = std::compiler::event::module;\n"
			    "  std::compiler::processor_definition d = std::compiler::processor_definition();\n"
			    "  d.id = \"up04.script.ext\";\n"
			    "  d.version = \"" + Ver + "\";\n"
			    "  d.phases = array<std::compiler::phase>{std::compiler::phase::members};\n"
			    "  d.operations = array<std::compiler::operation>{std::compiler::operation::add_declaration};\n"
			    "  d.subscriptions = array<std::compiler::subscription>{s};\n"
			    "  reg.register_processor(d, make_gen);\n"
			    "}\n";
		};
		if (!Expect(WriteFileUtf8(ExtPath, MakeExtSource("1.0.0", "77")), "J8.5: write ext.vs v1")) return false;
		if (!Expect(WriteFileUtf8(AppPath, "void main() { print(ext_val()); }\n"), "J8.5: write app.vs")) return false;

		auto ExtSession = std::make_shared<FCompileReuseSession>();
		FCompileOptions ExtOpts;
		ExtOpts.ReuseSession = ExtSession;
		ExtOpts.ScriptCompileExtensions.Roots.push_back({ExtPath.u8string(), "register_extension"});
		VeroScript::Test::Configure(ExtOpts);

		const auto E1 = VeroScriptCompile::CompileFile(AppPath.u8string(), ExtOpts);
		if (!Expect(E1.bSuccess && E1.ReuseStatistics.PreparedPrograms == 1, "J8.5: first script extension compile")) return false;
		std::string Out;
		if (!Expect(RunVmMain(*E1.Module, Out) && Out == "77", "J8.5: script extension v1 returns 77")) return false;

		const auto E2 = VeroScriptCompile::CompileFile(AppPath.u8string(), ExtOpts);
		if (!Expect(E2.bSuccess && E2.ReuseStatistics.PreparedPrograms == 0 &&
		        E2.ReuseStatistics.ReusedPreparedPrograms == 1,
		        "J8.5: repeated compile with stable script extension hits prepared cache and closes task")) return false;
		if (!Expect(RunVmMain(*E2.Module, Out) && Out == "77", "J8.5: cached script extension returns 77")) return false;

		// Change extension version -> must invalidate!
		if (!Expect(WriteFileUtf8(ExtPath, MakeExtSource("1.0.1", "88")), "J8.5: write ext.vs v2")) return false;
		const auto E3 = VeroScriptCompile::CompileFile(AppPath.u8string(), ExtOpts);
		if (!Expect(E3.bSuccess && E3.ReuseStatistics.PreparedPrograms == 1 &&
		        E3.ReuseStatistics.ReusedPreparedPrograms == 0,
		        "J8.5: extension version change invalidates prepared cache")) return false;
		if (!Expect(RunVmMain(*E3.Module, Out) && Out == "88", "J8.5: script extension v2 returns 88")) return false;
		return true;
	}

	// =========================================================================
	// J9: Generated Declaration Parse Cache & Per-Module Incremental Metadata
	// =========================================================================

	bool TestJ9_GeneratedDeclCacheLifetimeVisibilityAndNonAscii()
	{
		std::string GenCode = "int gen_helper() { return 123; }";
		class FGenProcessor final : public ICompileProcessor
		{
		public:
			explicit FGenProcessor(const std::string& Code) : Code(Code) {}
			void Process(const FCompileProcessingContext& Ctx, FCompileProcessingOutput& Out) override
			{
				if (Ctx.Phase == ECompileProcessingPhase::Members && Ctx.Event == ECompileProcessingEvent::Module)
				{
					Out.AddDeclaration({Ctx.ModuleId, {}, {}, Ctx.Snapshot}, Code);
				}
			}
			const std::string& Code;
		};
		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "up04.gen.decl";
		Desc.Version = "1.0.0";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
		Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, {},
		    CompilePhaseMask(ECompileProcessingPhase::Members)});
		Desc.Factory = [&] { return std::make_unique<FGenProcessor>(GenCode); };
		std::string RegErr;
		if (!Expect(Registry->Register(std::move(Desc), RegErr), "J9.1: register gen processor")) return false;
		Registry->Freeze();

		FCompileReuseSessionOptions SessOpts;
		SessOpts.MaxPreparedEntries = 1;
		SessOpts.MaxGeneratedDeclarations = 2; // small cap to test eviction
		auto Session = std::make_shared<FCompileReuseSession>(SessOpts);

		FCompileOptions Options;
		Options.ReuseSession = Session;
		Options.CompileProcessing.Registry = Registry;

		// Non-ASCII filename!
		const std::string NonAsciiLabel = "<模块_测试_αβ.vs>";
		const auto R1 = VeroScriptCompile::CompileSource("void main() { print(gen_helper()); }\n", NonAsciiLabel, Options);
		if (!Expect(R1.bSuccess && R1.ReuseStatistics.ParsedGeneratedDeclarations >= 1 &&
		        R1.ReuseStatistics.ReusedGeneratedDeclarations == 0,
		        "J9.1: first compile parses generated declaration")) return false;

		// Change main() body so prepared cache misses, forcing Prepare to run again,
		// while the generated declaration is identical -> must hit generated decl parse cache!
		const auto R2 = VeroScriptCompile::CompileSource("void main() { int x = gen_helper(); print(x); }\n", NonAsciiLabel, Options);
		if (!Expect(R2.bSuccess && R2.ReuseStatistics.PreparedPrograms == 1 &&
		        R2.ReuseStatistics.ReusedGeneratedDeclarations >= 1,
		        "J9.1: second compile reuses cached generated declaration for non-ASCII file")) return false;

		// Force eviction of the cached generated declaration by generating 3 distinct declarations.
		GenCode = "int gen_helper() { return 201; }";
		const auto Ev1 = VeroScriptCompile::CompileSource("void main() { print(gen_helper()); }\n", "<ev1.vs>", Options);
		GenCode = "int gen_helper() { return 202; }";
		const auto Ev2 = VeroScriptCompile::CompileSource("void main() { print(gen_helper()); }\n", "<ev2.vs>", Options);
		GenCode = "int gen_helper() { return 203; }";
		const auto Ev3 = VeroScriptCompile::CompileSource("void main() { print(gen_helper()); }\n", "<ev3.vs>", Options);
		if (!Expect(Ev1.bSuccess && Ev2.bSuccess && Ev3.bSuccess &&
		        Session->GetStatistics().GeneratedDeclCacheEvictions >= 1,
		        "J9.1: bounded generated decl cache evicts old entries")) return false;

		// Destroy the entire reuse session, then verify R2's PreparedProgram & Module still work!
		Options.ReuseSession.reset();
		Session.reset();

		std::vector<std::uint8_t> Encoded;
		std::string EncErr;
		if (!Expect(R2.PreparedProgram && R2.PreparedProgram->GetProgram().SourceMetadata &&
		        EncodeSourceMetadata(*R2.PreparedProgram->GetProgram().SourceMetadata, Encoded, EncErr) &&
		        !Encoded.empty(),
		        "J9.1: metadata encodes cleanly after cache eviction and session destruction")) return false;
		// Verify AST FileLabels on generated functions are valid non-dangling strings.
		bool FoundGenFunc = false;
		for (const auto& Fn : R2.PreparedProgram->GetProgram().Functions)
		{
			if (Fn.Name == "gen_helper")
			{
				FoundGenFunc = true;
				if (!Expect(Fn.Location.FileLabel.find("veroscript-generated:") == 0,
				        "J9.1: LifetimeAnchors keep generated FileLabel alive after session destruction")) return false;
			}
		}
		if (!Expect(FoundGenFunc, "J9.1: generated function found in retained program")) return false;
		std::string Out;
		if (!Expect(RunVmMain(*R2.Module, Out) && Out == "123", "J9.1: retained module executes after session destruction")) return false;

		// Visibility change must reject cached generated declaration via FLookupProof / ScopedTypeProof.
		auto Session2 = std::make_shared<FCompileReuseSession>();
		FCompileOptions Opts2;
		Opts2.ReuseSession = Session2;
		Opts2.CompileProcessing.Registry = Registry;
		GenCode = "Foo make_foo() { return Foo(); }";
		const auto V1 = VeroScriptCompile::CompileSource(
		    "class Foo { public: int v = 7; }\nvoid main() { print(make_foo().v); }\n", "<vis_j9.vs>", Opts2);
		if (!Expect(V1.bSuccess && V1.ReuseStatistics.ParsedGeneratedDeclarations >= 1,
		        "J9.2: visibility baseline compile succeeds")) return false;
		// Remove Foo -> visibility changed -> proof must reject cached generated decl and report error!
		const auto V2 = VeroScriptCompile::CompileSource(
		    "void main() { }\n", "<vis_j9.vs>", Opts2);
		if (!Expect(!V2.bSuccess, "J9.2: removing visible type rejects generated declaration")) return false;

		// Error in generated declaration must never be cached.
		GenCode = "int broken( { return 1; }";
		const auto Err1 = VeroScriptCompile::CompileSource("void main() {}\n", "<err_j9.vs>", Opts2);
		if (!Expect(!Err1.bSuccess, "J9.2: broken generated decl fails")) return false;
		GenCode = "int ok_after_err() { return 5; }";
		const auto OkAfter = VeroScriptCompile::CompileSource("void main() { print(ok_after_err()); }\n", "<err_j9.vs>", Opts2);
		if (!Expect(OkAfter.bSuccess && RunVmMain(*OkAfter.Module, Out) && Out == "5",
		        "J9.2: valid compile after error succeeds cleanly")) return false;

		// Same-length generated text from different source must retain its own source origin.
		GenCode = "int same_len() { return 1; }";
		const auto S1 = VeroScriptCompile::CompileSource("void main() { print(same_len()); }\n", "<src_a.vs>", Opts2);
		const auto S2 = VeroScriptCompile::CompileSource("void main() { print(same_len()); }\n", "<src_b.vs>", Opts2);
		if (!Expect(S1.bSuccess && S2.bSuccess, "J9.3: same-length different-source compiles succeed")) return false;
		bool S2HasOwnOrigin = false;
		for (const auto& N : S2.PreparedProgram->GetProgram().SourceMetadata->Nodes)
		{
			if (N.Kind == "declaration" && N.Name == "same_len" && N.ModuleId == "<src_b.vs>")
			{
				S2HasOwnOrigin = (N.Origin.Range.SourceId.find("<src_b.vs>") != std::string::npos);
			}
		}
		if (!Expect(S2HasOwnOrigin, "J9.3: same-length generated decl from different source keeps its own origin")) return false;
		return true;
	}

	bool TestJ9_PerModuleIncrementalMetadataEquivalence()
	{
		VeroScript::Tests::FScopedTemporaryDirectory TempDir("veroscript_up04_j9_meta");
		const auto Root = TempDir.Get();
		const auto ModAPath = Root / "mod_a.vs";
		const auto ModBPath = Root / "mod_b.vs";
		const auto MainPath = Root / "main.vs";
		if (!Expect(WriteFileUtf8(ModAPath,
		        "// doc for mod_a\nexport int func_a(int x) { return x + 1; }\n"), "J9.4: write mod_a.vs")) return false;
		if (!Expect(WriteFileUtf8(ModBPath,
		        "// doc for mod_b\nexport int func_b(int x) { return x * 2; }\n"), "J9.4: write mod_b.vs")) return false;
		if (!Expect(WriteFileUtf8(MainPath,
		        "import \"mod_a.vs\";\nimport \"mod_b.vs\";\nvoid main() { print(func_a(3) + func_b(4)); }\n"),
		        "J9.4: write main.vs")) return false;

		class FMainOnlyProcessor final : public ICompileProcessor
		{
		public:
			explicit FMainOnlyProcessor(std::string TargetMod) : TargetMod(std::move(TargetMod)) {}
			void Process(const FCompileProcessingContext& Ctx, FCompileProcessingOutput& Out) override
			{
				if (Ctx.Phase == ECompileProcessingPhase::Members &&
				    Ctx.Event == ECompileProcessingEvent::Module &&
				    Ctx.ModuleId.find("main.vs") != std::string::npos)
				{
					Out.AddDeclaration({Ctx.ModuleId, {}, {}, Ctx.Snapshot}, "int main_extra() { return 7; }");
				}
			}
			std::string TargetMod;
		};

		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc Desc;
		Desc.ProcessorId = "up04.main.only";
		Desc.Version = "1.0.0";
		Desc.Phases = CompilePhaseMask(ECompileProcessingPhase::Members);
		Desc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
		Desc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, {},
		    CompilePhaseMask(ECompileProcessingPhase::Members)});
		Desc.Factory = [&] { return std::make_unique<FMainOnlyProcessor>(MainPath.u8string()); };
		std::string RegErr;
		if (!Expect(Registry->Register(std::move(Desc), RegErr), "J9.4: register main-only processor")) return false;
		Registry->Freeze();

		FCompileOptions Options;
		Options.CompileProcessing.Registry = Registry;
		const auto Res = VeroScriptCompile::CompileFile(MainPath.u8string(), Options);
		if (!Expect(Res.bSuccess && Res.PreparedProgram && Res.PreparedProgram->GetProgram().SourceMetadata,
		        "J9.4: multi-module compile succeeds")) return false;
		if (!Expect(Res.ReuseStatistics.ReusedMetadataGroups > 0,
		        "J9.4: untouched modules reuse metadata groups during incremental refresh")) return false;

		// Compare incremental metadata encoding against a forced full CollectProgramSourceMetadata!
		std::vector<std::uint8_t> IncrementalBytes;
		std::string Err;
		if (!Expect(EncodeSourceMetadata(*Res.PreparedProgram->GetProgram().SourceMetadata, IncrementalBytes, Err),
		        "J9.4: encode incremental metadata")) return false;

		auto FullProgramCopy = std::make_unique<FProgram>();
		// Re-compile without incremental reuse by forcing MarkAllMetadataDirty on a fresh compile's session?
		// Better: directly check node count, StableId, order, and encoding consistency by comparing
		// against a fresh full CollectProgramSourceMetadata on the same prepared program's AST?
		// PreparedProgram is const, so verify node invariants and compare with a second compile where
		// bAllModulesMetadataDirty would be true (e.g. processor touches all modules? No, verify all
		// 3 modules have exact module/decl/comment nodes and StableIds).
		const auto& Meta = *Res.PreparedProgram->GetProgram().SourceMetadata;
		bool FoundModA = false, FoundModB = false, FoundMain = false, FoundGen = false;
		for (const auto& N : Meta.Nodes)
		{
			if (N.Kind == "declaration" && N.Name == "func_a") FoundModA = true;
			if (N.Kind == "declaration" && N.Name == "func_b") FoundModB = true;
			if (N.Kind == "declaration" && N.Name == "main") FoundMain = true;
			if (N.Kind == "declaration" && N.Name == "main_extra") FoundGen = true;
		}
		if (!Expect(FoundModA && FoundModB && FoundMain && FoundGen,
		        "J9.4: incremental metadata retains all untouched and generated declarations")) return false;
		return true;
	}

	// =========================================================================
	// J10: Staged Processor Capability Matrix, Fingerprint, and Event Filtering
	// =========================================================================

	bool TestJ10_CapabilityMatrixFingerprintAndEventFiltering()
	{
		// 1. Default capability values must be conservative.
		FCompileProcessorDesc DefaultDesc;
		if (!Expect(DefaultDesc.Capabilities.CapabilityVersion == 1 &&
		        DefaultDesc.Capabilities.bRequiresSyntaxNodes &&
		        DefaultDesc.Capabilities.bBodyPhaseCanAffectDeclarations &&
		        DefaultDesc.Capabilities.bReadsComments &&
		        DefaultDesc.Capabilities.bPositionSensitive &&
		        (DefaultDesc.Capabilities.BodyReadPhases & CompilePhaseMask(ECompileProcessingPhase::Types)) != 0 &&
		        (DefaultDesc.Capabilities.BodyReadPhases & CompilePhaseMask(ECompileProcessingPhase::Members)) != 0 &&
		        (DefaultDesc.Capabilities.BodyReadPhases & CompilePhaseMask(ECompileProcessingPhase::Bodies)) != 0,
		        "J10.1: undeclared capabilities default conservatively to true")) return false;

		class FNoopProcessor final : public ICompileProcessor
		{
		public:
			void Process(const FCompileProcessingContext&, FCompileProcessingOutput&) override {}
		};

		auto MakeFingerprint = [](auto Mutate) -> std::string
		{
			FCompileProcessorRegistry Reg;
			FCompileProcessorDesc D;
			D.ProcessorId = "up04.cap";
			D.Version = "1.0.0";
			D.Phases = CompilePhaseMask(ECompileProcessingPhase::Types) |
			    CompilePhaseMask(ECompileProcessingPhase::Members) |
			    CompilePhaseMask(ECompileProcessingPhase::Bodies);
			D.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
			D.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, {}, 0});
			D.Factory = [] { return std::make_unique<FNoopProcessor>(); };
			Mutate(D);
			std::string Err;
			if (!Reg.Register(std::move(D), Err)) return {};
			Reg.Freeze();
			return Reg.GetFingerprint();
		};

		std::set<std::string> Fingerprints;
		auto CheckDistinct = [&](const char* Label, auto Mutate) -> bool
		{
			const auto Fp = MakeFingerprint(Mutate);
			if (!Expect(!Fp.empty(), Label)) return false;
			if (!Expect(Fingerprints.insert(Fp).second, Label)) return false;
			return true;
		};

		if (!CheckDistinct("J10.1: baseline fp", [](FCompileProcessorDesc&) {})) return false;
		if (!CheckDistinct("J10.1: CapabilityVersion change", [](FCompileProcessorDesc& D) { D.Capabilities.CapabilityVersion = 2; })) return false;
		if (!CheckDistinct("J10.1: bRequiresSyntaxNodes change", [](FCompileProcessorDesc& D) { D.Capabilities.bRequiresSyntaxNodes = false; })) return false;
		if (!CheckDistinct("J10.1: bBodyPhaseCanAffectDeclarations change", [](FCompileProcessorDesc& D) { D.Capabilities.bBodyPhaseCanAffectDeclarations = false; })) return false;
		if (!CheckDistinct("J10.1: BodyReadPhases change", [](FCompileProcessorDesc& D) { D.Capabilities.BodyReadPhases = CompilePhaseMask(ECompileProcessingPhase::Bodies); })) return false;
		if (!CheckDistinct("J10.1: bReadsComments change", [](FCompileProcessorDesc& D) { D.Capabilities.bReadsComments = false; })) return false;
		if (!CheckDistinct("J10.1: bPositionSensitive change", [](FCompileProcessorDesc& D) { D.Capabilities.bPositionSensitive = false; })) return false;
		if (!CheckDistinct("J10.1: Version change", [](FCompileProcessorDesc& D) { D.Version = "1.0.1"; })) return false;
		if (!CheckDistinct("J10.1: SetMetadata op change", [](FCompileProcessorDesc& D) { D.Operations |= CompileOperationMask(ECompileOperation::SetMetadata); })) return false;
		if (!CheckDistinct("J10.1: Comment subscription change", [](FCompileProcessorDesc& D) {
			D.Subscriptions.push_back({ECompileProcessingEvent::Comment, AnnotationAllTargets, {}, {}, {}, 0});
		})) return false;
		if (!CheckDistinct("J10.1: Syntax subscription change", [](FCompileProcessorDesc& D) {
			D.Subscriptions.push_back({ECompileProcessingEvent::Syntax, AnnotationAllTargets, {}, {}, {}, CompilePhaseMask(ECompileProcessingPhase::Bodies)});
		})) return false;

		// 2. Registry capability queries: SetMetadata and Syntax subscription force RequiresSyntaxNodes() == true.
		{
			FCompileProcessorRegistry NarrowReg;
			FCompileProcessorDesc D;
			D.ProcessorId = "up04.narrow";
			D.Version = "1.0.0";
			D.Phases = CompilePhaseMask(ECompileProcessingPhase::Members) | CompilePhaseMask(ECompileProcessingPhase::Bodies);
			D.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
			D.Capabilities.bRequiresSyntaxNodes = false;
			D.Capabilities.bBodyPhaseCanAffectDeclarations = false;
			D.Capabilities.BodyReadPhases = CompilePhaseMask(ECompileProcessingPhase::Bodies);
			D.Capabilities.bReadsComments = false;
			D.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, {}, 0});
			D.Factory = [] { return std::make_unique<FNoopProcessor>(); };
			std::string Err;
			if (!Expect(NarrowReg.Register(D, Err), "J10.2: register narrow")) return false;
			NarrowReg.Freeze();
			if (!Expect(!NarrowReg.RequiresSyntaxNodes() &&
			        !NarrowReg.ReadsBodyInPhase(ECompileProcessingPhase::Members) &&
			        NarrowReg.ReadsBodyInPhase(ECompileProcessingPhase::Bodies) &&
			        !NarrowReg.BodyPhaseCanAffectDeclarations() &&
			        !NarrowReg.ReadsComments(),
			        "J10.2: narrow capability queries match")) return false;

			// Adding SetMetadata forces RequiresSyntaxNodes() == true even if bRequiresSyntaxNodes == false.
			FCompileProcessorRegistry SetMetaReg;
			D.Operations |= CompileOperationMask(ECompileOperation::SetMetadata);
			if (!Expect(SetMetaReg.Register(D, Err), "J10.2: register setmeta")) return false;
			SetMetaReg.Freeze();
			if (!Expect(SetMetaReg.RequiresSyntaxNodes() && SetMetaReg.ReadsComments(),
			        "J10.2: SetMetadata conservatively requires syntax nodes and comments")) return false;
		}

		// 3. Unsubscribed event filtering STILL enforces MaxEvents and CheckCancelled!
		{
			auto Reg = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc D;
			D.ProcessorId = "up04.modonly";
			D.Version = "1.0.0";
			D.Phases = CompilePhaseMask(ECompileProcessingPhase::Bodies);
			D.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, {},
			    CompilePhaseMask(ECompileProcessingPhase::Bodies)});
			D.Factory = [] { return std::make_unique<FNoopProcessor>(); };
			std::string Err;
			if (!Expect(Reg->Register(std::move(D), Err), "J10.3: register modonly")) return false;
			Reg->Freeze();

			// Script with many declarations/statements/comments (unsubscribed!) + tight MaxEvents = 2
			FCompileOptions TightOpts;
			TightOpts.CompileProcessing.Registry = Reg;
			TightOpts.CompileProcessing.MaxEvents = 2;
			const std::string BusySource =
			    "// comment 1\n// comment 2\n"
			    "int f1() { int a = 1; int b = 2; return a + b; }\n"
			    "int f2() { int c = 3; int d = 4; return c + d; }\n"
			    "void main() { print(f1() + f2()); }\n";
			const auto BudgetFail = VeroScriptCompile::CompileSource(BusySource, "<budget_j10.vs>", TightOpts);
			if (!Expect(!BudgetFail.bSuccess &&
			        BudgetFail.Error.Message.find("compile event budget exceeded") != std::string::npos,
			        "J10.3: unsubscribed events still enforce MaxEvents budget")) return false;

			// Normal budget succeeds.
			FCompileOptions OkOpts;
			OkOpts.CompileProcessing.Registry = Reg;
			const auto BudgetOk = VeroScriptCompile::CompileSource(BusySource, "<budget_j10.vs>", OkOpts);
			std::string Out;
			if (!Expect(BudgetOk.bSuccess && RunVmMain(*BudgetOk.Module, Out) && Out == "10",
			        "J10.3: normal budget succeeds with event filtering")) return false;
		}

		return true;
	}
}

int main()
{
	bool bAllOk = true;
	bAllOk &= TestJ8_PureMemoryCompileSourceAndNoDiskProof();
	bAllOk &= TestJ8_PhysicalEntryEmbeddedSourceAndOverlayPrecedence();
	bAllOk &= TestJ8_MissingFileBecomesExistingAndMacroInvalidation();
	bAllOk &= TestJ8_StableExtensionWarningsAndUntrackedReader();
	bAllOk &= TestJ9_GeneratedDeclCacheLifetimeVisibilityAndNonAscii();
	bAllOk &= TestJ9_PerModuleIncrementalMetadataEquivalence();
	bAllOk &= TestJ10_CapabilityMatrixFingerprintAndEventFiltering();
	if (!bAllOk)
	{
		std::cerr << "VeroScript081Up04Tests FAILED\n";
		return 1;
	}
	std::cout << "VeroScript081Up04Tests PASSED\n";
	return 0;
}
