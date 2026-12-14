// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestEngine.h"
#include "../../../../../../VeroScript/Private/Tests/VeroScriptTestEngine.h"
#include "VeroScriptCppScriptCompileFixture.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptEngine.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptPath.h"
#include "VeroScriptSession.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace
{
	using namespace VeroScript;
	unsigned Failures = 0;
	void Require(bool Value, const std::string& Message)
	{
		if (!Value)
		{
			++Failures;
			std::cerr << "FAIL: " << Message << '\n';
		}
	}
	bool Returns(VeroScriptSession& S, const char* Name, int Expected)
	{
		FValue V;
		const auto R = S.CallFunction(Name, {}, &V);
		return R.bSuccess && std::get_if<std::int32_t>(&V) && std::get<std::int32_t>(V) == Expected;
	}
	void TestControls()
	{
		std::ostringstream Out, Err;
		FStreamEngineHost H(Out, Err);
		VeroScriptSession S(H);
		VeroScript::Test::Configure(S);
		auto A = std::make_shared<FExecutionControl>(), B = std::make_shared<FExecutionControl>();
		S.SetExecutionControl(A);
		S.SetScriptCompileExtensions({});
		S.SetExecutionControl(B);
		Require(!S.GetScriptCompileExtensions().ExecutionControl, "default compile control preserves configured inheritance");
		FScriptCompileExtensionsOptions P;
		P.ExecutionControl = B;
		S.SetScriptCompileExtensions(P);
		S.SetExecutionControl(A);
		Require(S.GetScriptCompileExtensions().ExecutionControl == B, "explicit compile control stays independent even when initially equal");
		FEngineConfig C;
		VeroScript::Test::Configure(C);
		C.ExecutionControl = A;
		C.ScriptCompileExtensions.ExecutionControl = A;
		S.SetExecutionControl(A);
		C.ExecutionControl = B;
		S.ApplyConfig(C);
		Require(S.GetScriptCompileExtensions().ExecutionControl == A, "ApplyConfig preserves explicit compile control equal to previous runtime control");
		S.SetExecutionControl(A);
		Require(S.GetScriptCompileExtensions().ExecutionControl == A, "independent compile control preserved across repeated replacements");
		C.ScriptCompileExtensions.ExecutionControl.reset();
		S.ApplyConfig(C);
		S.SetExecutionControl(A);
		Require(!S.GetScriptCompileExtensions().ExecutionControl, "ApplyConfig resets compile control inheritance");
		S.SetExecutionControl({});
		S.SetScriptCompileExtensions({});
		S.SetExecutionControl(B);
		Require(!S.GetScriptCompileExtensions().ExecutionControl, "initially null inherited control preserves configured inheritance");
	}
	void TestCompilerCallbacks(const std::filesystem::path& Directory)
	{
		std::ostringstream Out, Err;
		FStreamEngineHost H(Out, Err);
		VeroScriptSession S(H);
		VeroScript::Test::Configure(S);
		Require(S.LoadSource("int old(){return 42;}", "old.vs").bSuccess, "load prior callback program");
		FHostBindingRegistry Bindings;
		std::string Error;
		unsigned Calls = 0;
		bool Reject = false, Generated = false;
		struct FProbe
		{
			VeroScriptSession& Session;
			FHostBindingRegistry& Bindings;
			unsigned& Calls;
			bool& Reject;
			bool& Generated;
		} Probe{S, Bindings, Calls, Reject, Generated};
		Require(Bindings.RegisterNative(
					"host_probe", ENativeType::Void, {},
					[](const FNativeCallContext& Ctx, FValue&, std::string& E)
					{
						auto& P = *static_cast<FProbe*>(Ctx.UserData);
						++P.Calls;
						Require(!Returns(P.Session, P.Generated ? "value" : "old", P.Generated ? 15 : 42),
							"compiler native callback cannot execute the Session");
						P.Session.Clear();
						P.Session.SetScriptCompileExtensions({});
						Require(P.Session.GetScriptCompileExtensions().Bindings == &P.Bindings,
							"compiler native callback cannot mutate Session configuration");
						if (P.Reject)
						{
							E = "compiler callback rejected";
							return false;
						}
						return true;
					},
					&Probe, Error),
			"register compiler-only native callback: " + Error);
		FEngineConfig C;
		VeroScript::Test::Configure(C);
		C.ExecutionBackend = EExecutionBackend::Vm;
		C.StdlibSearchPaths = {VEROSCRIPT_CPP_STDLIB_DIR};
		C.bUseBytecodeCache = true;
		const auto Cache = PathUtil::ToUtf8(Directory / "callback-cache");
		C.BytecodeCacheDirectory = Cache;
		C.ScriptCompileExtensions.Roots = {{PathUtil::ToUtf8(Directory / "callback-builder.vs"), {}}};
		C.ScriptCompileExtensions.TimeoutMilliseconds = 20000;
		C.ScriptCompileExtensions.Bindings = &Bindings;
		C.ScriptCompileExtensions.Configuration = {{"amount", "5"}};
		std::string Extension = CppScriptFixture::Extension;
		Extension.replace(Extension.find("calls+=1;"), std::string("calls+=1;").size(), "host_probe();calls+=1;");
		C.SourceOverlays = {{C.ScriptCompileExtensions.Roots[0].Path, Extension}};
		C.CompileProcessing.ReadDependency = [](std::string_view, std::string& Text)
		{
			Text = "7";
			return true;
		};
		S.ApplyConfig(C);
		const auto Label = PathUtil::ToUtf8(Directory / "callback-main.vs");
		const auto Loaded = S.LoadSource(CppScriptFixture::Source, Label);
		Require(Loaded.bSuccess && Calls == 5 && Returns(S, "value", 15), "compiler-only binding executes across phases: " + Loaded.Error.Message);
		Require(!std::filesystem::exists(Directory / "callback-cache"), "non-deterministic compiler bindings suppress bytecode cache");
		Generated = true;
		Reject = true;
		const auto Failed = S.LoadSource(CppScriptFixture::Source, Label);
		Require(!Failed.bSuccess && Failed.Error.Message.find("compiler callback rejected") != std::string::npos
			&& Returns(S, "value", 15), "compiler callback failure restores Session guard and preserves program");
		Reject = false;
		Calls = 0;
		Require(S.RegisterNative("host_probe", ENativeType::Void, {},
					[](const FNativeCallContext&, FValue&, std::string&)
					{
						return true;
					}),
			"register ordinary business callback");
		C.ScriptCompileExtensions.Bindings = nullptr;
		S.SetScriptCompileExtensions(C.ScriptCompileExtensions);
		const auto Isolated = S.LoadSource(CppScriptFixture::Source, Label);
		Require(!Isolated.bSuccess && Calls == 0, "business binding catalog is not implicitly exposed to compiler scripts");
	}
	void TestPaths(const std::filesystem::path& Directory, EExecutionBackend Backend,
		const std::shared_ptr<const IJitBackendFactory>& Factory)
	{
		const auto Entry = Directory / "main.vs";
		const auto Label = PathUtil::ToUtf8(Entry);
		{
			std::ofstream F(Entry);
			F << CppScriptFixture::Source;
		}
		int Dependency = 7;
		FEngineConfig C;
		VeroScript::Test::Configure(C);
		C.ExecutionBackend = Backend;
		C.JitBackendFactory = Factory;
		C.bUseBytecodeCache = true;
		const auto CacheRoot = PathUtil::ToUtf8(Directory / "cache");
		C.BytecodeCacheDirectory = CacheRoot;
		C.StdlibSearchPaths = {VEROSCRIPT_CPP_STDLIB_DIR};
		C.ScriptCompileExtensions.Roots = {{PathUtil::ToUtf8(Directory / "builder.vs"), {}}};
		C.ScriptCompileExtensions.TimeoutMilliseconds = 20000;
		C.ScriptCompileExtensions.Configuration = {{"amount", "5"}};
		C.SourceOverlays = {{C.ScriptCompileExtensions.Roots[0].Path, CppScriptFixture::Extension}};
		C.CompileProcessing.ReadDependency = [&](std::string_view, std::string& Text)
		{
			Text = std::to_string(Dependency);
			return true;
		};
		std::ostringstream Out, Err;
		FStreamEngineHost H(Out, Err);
		for (const bool File : {false, true})
		{
			const auto Checked = File ? VeroScript::Test::FEngine::CheckFile(Label, H, C) : VeroScript::Test::FEngine::CheckSource(CppScriptFixture::Source, Label, H, C);
			Require(Checked.bSuccess, "Engine Check script extensions: " + Checked.Error.Message);
			std::filesystem::file_time_type Stamp;
			const auto Cache = PathUtil::FromUtf8(VeroScriptBytecodeIO::GetCachePathForScript(Label, CacheRoot));
			for (unsigned I = 0; I < 2; ++I)
			{
				Out.str("");
				const auto R = File ? VeroScript::Test::FEngine::RunFile(Label, H, C) : VeroScript::Test::FEngine::RunSource(CppScriptFixture::Source, Label, H, ERunMode::Script, C);
				Require(R.bSuccess && Out.str() == "15\n", "Engine execution with cross-phase script state: " + R.Error.Message);
				std::error_code E;
				if (I == 0)
				{
					std::filesystem::last_write_time(
						Cache, std::filesystem::file_time_type::clock::now() - std::chrono::hours(24), E);
					Stamp = std::filesystem::last_write_time(Cache, E);
				}
				else
				{
					Require(std::filesystem::last_write_time(Cache, E) == Stamp && !E,
						"script extension bytecode cache hit");
				}
			}
		}
		Dependency = 11;
		Out.str("");
		Require(VeroScript::Test::FEngine::RunFile(Label, H, C).bSuccess && Out.str() == "19\n", "script dependency invalidates bytecode cache");
		C.ScriptCompileExtensions.Configuration["amount"] = "9";
		Out.str("");
		Require(VeroScript::Test::FEngine::RunFile(Label, H, C).bSuccess && Out.str() == "23\n", "script configuration invalidates bytecode cache");
		auto Imported = C;
		Imported.ScriptCompileExtensions.Roots.clear();
		const std::string ImportSource = "import compiler \"builder.vs\";\n" + std::string(CppScriptFixture::Source);
		Out.str("");
		const auto ImportRun = VeroScript::Test::FEngine::RunSource(ImportSource, Label, H, ERunMode::Script, Imported);
		Require(ImportRun.bSuccess && Out.str() == "23\n", "Engine source-selected compile extension: " + ImportRun.Error.Message);
		Imported.ScriptCompileExtensions.bAllowSourceImports = false;
		Require(!VeroScript::Test::FEngine::CheckSource(ImportSource, Label, H, Imported).bSuccess, "Engine rejects disabled compiler imports");
		VeroScriptSession S(H);
		VeroScript::Test::Configure(S);
		S.ApplyConfig(C);
		S.SetScriptCompileExtensions(Imported.ScriptCompileExtensions);
		Require(!S.LoadSource(ImportSource, Label).bSuccess, "Session rejects disabled compiler imports");
		Imported.ScriptCompileExtensions.bAllowSourceImports = true;
		S.SetScriptCompileExtensions(Imported.ScriptCompileExtensions);
		Require(S.LoadSource(ImportSource, Label).bSuccess && Returns(S, "value", 23), "Session source-selected compile extension");
		S.SetScriptCompileExtensions(C.ScriptCompileExtensions);
		Require(S.LoadSource(CppScriptFixture::Source, Label).bSuccess && Returns(S, "value", 23), "Session source script extension loading");
		Require(S.LoadFile(Label).bSuccess, "Session file script extension loading");
		std::unique_ptr<FBytecodeModule> M;
		Require(S.CompileFile(Label, M).bSuccess && M && M->SourceMetadata &&
				std::any_of(M->SourceMetadata->Nodes.begin(), M->SourceMetadata->Nodes.end(),
					[](const auto& N)
					{
						return N.Name == "Generated" && N.Origin.ProcessorId == "cpp.script";
					}),
			"script generated metadata survives Session compilation");
		S.SetHotReloadEnabled(true);
		Require(S.Run(ERunMode::Eval).bSuccess && S.SetGlobal("kept", std::int32_t{10}).bSuccess, "initialize script generated hot reload state");
		Dependency = 13;
		Require(S.Reload().bSuccess && S.Run(ERunMode::Eval).bSuccess && Returns(S, "value", 34), "script generated reload preserves globals");
		auto Budget = C.ScriptCompileExtensions;
		Budget.MaxInstructions = 1;
		S.SetScriptCompileExtensions(Budget);
		Require(!S.Reload().bSuccess && Returns(S, "value", 34), "failed extension reload preserves active program");
		S.SetScriptCompileExtensions(C.ScriptCompileExtensions);
		auto Cancel = std::make_shared<FExecutionControl>();
		Cancel->RequestCancel();
		C.ExecutionControl = Cancel;
		Require(!VeroScript::Test::FEngine::CheckSource(CppScriptFixture::Source, Label, H, C).bSuccess, "Engine CheckSource inherits cancelled runtime control");
		Require(!VeroScript::Test::FEngine::CheckFile(Label, H, C).bSuccess, "Engine CheckFile inherits cancelled runtime control");
		Require(!VeroScript::Test::FEngine::RunSource(CppScriptFixture::Source, Label, H, ERunMode::Script, C).bSuccess, "Engine RunSource cancelled extension compilation");
		Require(!VeroScript::Test::FEngine::RunFile(Label, H, C).bSuccess, "Engine RunFile cancelled extension compilation");
		C.ScriptCompileExtensions.ExecutionControl = std::make_shared<FExecutionControl>();
		Require(VeroScript::Test::FEngine::CheckSource(CppScriptFixture::Source, Label, H, C).bSuccess, "Engine explicit compile control overrides cancelled runtime control");
		// A read-modify-write of unrelated options must not freeze an inherited token.
		S.SetExecutionControl(std::make_shared<FExecutionControl>());
		auto RoundTrip = S.GetScriptCompileExtensions();
		RoundTrip.Configuration["amount"] = "9";
		S.SetScriptCompileExtensions(std::move(RoundTrip));
		S.SetExecutionControl(Cancel);
		Require(!S.CompileFile(Label, M).bSuccess && !M && Returns(S, "value", 34) == false, "Session inherited cancellation rejects compilation and execution");
		Cancel->Reset();
		Require(Returns(S, "value", 34), "cancelled compilation leaves previous Session executable");
		auto Explicit = C.ScriptCompileExtensions;
		Explicit.ExecutionControl = Cancel;
		S.SetScriptCompileExtensions(Explicit);
		auto Next = std::make_shared<FExecutionControl>();
		Next->RequestCancel();
		S.SetExecutionControl(Next);
		Require(S.CompileFile(Label, M).bSuccess, "explicit Session compile control remains independent during compilation");
	}
	void TestEnvironmentBytecodeCacheBudgets(const std::filesystem::path& Directory)
	{
		const auto Work = Directory / "env_cache_budgets";
		const auto CacheDir = Work / "cache";
		std::filesystem::create_directories(Work);
		const auto ExtPath = Work / "ext.vs";
		const auto MainPath = Work / "main.vs";
		{
			std::ofstream Ext(ExtPath, std::ios::binary);
			Ext << "import \"compiler.vs\";\n"
			    << "using callback = fn(std::compiler::context, std::compiler::output) -> void;\n"
			    << "callback make_cb() { return [](std::compiler::context ctx, std::compiler::output out) -> void {\n"
			    << "    out.add_declaration(ctx.member_scope(), \"public:static int answer(){return 42;}\");\n"
			    << "}; }\n"
			    << "export void register_extension(std::compiler::registration reg) {\n"
			    << "    std::compiler::annotation_definition a = std::compiler::annotation_definition();\n"
			    << "    a.name = \"@Gen\"; a.targets = array<std::compiler::target>{std::compiler::target::class_type};\n"
			    << "    reg.register_annotation(a);\n"
			    << "    std::compiler::subscription s = std::compiler::subscription();\n"
			    << "    s.event = std::compiler::event::annotation; s.annotation_name = \"@Gen\";\n"
			    << "    s.targets = array<std::compiler::target>{std::compiler::target::class_type};\n"
			    << "    std::compiler::processor_definition p = std::compiler::processor_definition();\n"
			    << "    p.id = \"w9.budget.test\"; p.version = \"1\";\n"
			    << "    p.phases = array<std::compiler::phase>{std::compiler::phase::members};\n"
			    << "    p.operations = array<std::compiler::operation>{std::compiler::operation::add_declaration};\n"
			    << "    p.subscriptions = array<std::compiler::subscription>{s};\n"
			    << "    reg.register_processor(p, make_cb);\n"
			    << "}\n";
			std::ofstream Main(MainPath, std::ios::binary);
			Main << "@Gen class Holder {}\nint main() { return Holder::answer() == 42 ? 0 : 1; }\n";
		}
		FModuleEnvironmentDesc Desc;
		Desc.EntryOwnerId = "test.w9.budgets";
		Desc.Scopes.push_back({Desc.EntryOwnerId, {}, false});
		Desc.Scopes.push_back({"test.w9.stdlib", {}, true});
		Desc.SourceRoots.push_back({PathUtil::ToUtf8(Work), Desc.EntryOwnerId});
		Desc.SourceRoots.push_back({VEROSCRIPT_CPP_STDLIB_DIR, "test.w9.stdlib"});
		Desc.StdlibSearchPaths.push_back(VEROSCRIPT_CPP_STDLIB_DIR);
		std::string EnvError;
		const auto Env = FModuleEnvironment::Create(Desc, EnvError);
		Require(Env != nullptr, "create W9 budget test environment: " + EnvError);
		if (!Env) return;

		const std::string CacheDirUtf8 = PathUtil::ToUtf8(CacheDir);
		std::ostringstream Out, Err;
		FStreamEngineHost Host(Out, Err);
		FEngineConfig Loose;
		VeroScript::Test::Configure(Loose);
		Loose.ModuleEnvironment = Env;
		Loose.bUseBytecodeCache = true;
		Loose.BytecodeCacheDirectory = CacheDirUtf8;
		Loose.StdlibSearchPaths = {VEROSCRIPT_CPP_STDLIB_DIR};
		Loose.ScriptCompileExtensions.Roots = {{PathUtil::ToUtf8(ExtPath), "register_extension"}};
		Loose.ScriptCompileExtensions.Configuration["amount"] = "10";
		Loose.CompileProcessing.MaxOperations = 64;

		// 1. Cold run compiles and writes .vsbc + .proof (v3).
		const auto R1 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, Loose);
		Require(R1.bSuccess, "W9 budget cold run succeeds: " + Err.str());
		const std::string CachePath = VeroScriptBytecodeIO::GetCachePathForScript(
		    PathUtil::ToUtf8(MainPath), PathUtil::ToUtf8(CacheDir));
		const auto VsbcPath = PathUtil::FromUtf8(CachePath);
		const auto ProofPath = PathUtil::FromUtf8(CachePath + ".proof");
		Require(std::filesystem::is_regular_file(VsbcPath) && std::filesystem::is_regular_file(ProofPath),
		    "W9 budget cold run writes .vsbc and .proof");
		const auto ReadText = [](const std::filesystem::path& P)
		{
			std::ifstream In(P, std::ios::binary);
			return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		};
		const std::string ColdProofText = ReadText(ProofPath);
		Require(ColdProofText.find("vs-env-proof-v1\n") == 0 && ColdProofText.find("\nver=3\n") != std::string::npos,
		    "J6 C++ file cache proof must record ver=3");
		const auto ColdMtime = std::filesystem::last_write_time(VsbcPath);

		// 2. Warm run with identical budgets hits cache without rewriting .vsbc.
		const auto R2 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, Loose);
		Require(R2.bSuccess && std::filesystem::last_write_time(VsbcPath) == ColdMtime,
		    "W9 budget warm run reuses .vsbc without rewriting");

		// 2b. J6: Legacy 0.7.1 ver=2 proof sidecar must invalidate cache and trigger recompile to ver=3.
		{
			std::string LegacyProof = ColdProofText;
			const auto Pos = LegacyProof.find("\nver=3\n");
			Require(Pos != std::string::npos, "locate ver=3 in proof");
			LegacyProof.replace(Pos, 7, "\nver=2\n");
			{
				std::ofstream OutProof(ProofPath, std::ios::binary | std::ios::trunc);
				OutProof << LegacyProof;
			}
			const auto RLegacy = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, Loose);
			Require(RLegacy.bSuccess, "J6 run after ver=2 proof invalidation succeeds");
			const std::string RebuiltProof = ReadText(ProofPath);
			Require(RebuiltProof.find("\nver=3\n") != std::string::npos,
			    "J6 legacy ver=2 proof must trigger recompile and rewrite ver=3");
		}

		// 2c. J6: Missing proof sidecar must trigger recompile and recreate ver=3 proof.
		{
			std::filesystem::remove(ProofPath);
			const auto RMissing = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, Loose);
			Require(RMissing.bSuccess && std::filesystem::is_regular_file(ProofPath) &&
			            ReadText(ProofPath).find("\nver=3\n") != std::string::npos,
			    "J6 missing proof sidecar must trigger recompile and recreate ver=3 proof");
		}

		// 2d. J6: Changing extension configuration must invalidate cache.
		{
			auto DiffCfg = Loose;
			DiffCfg.ScriptCompileExtensions.Configuration["amount"] = "20";
			const auto RDiffCfg = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, DiffCfg);
			Require(RDiffCfg.bSuccess, "J6 changed extension configuration recompiles cleanly");
			const std::string DiffProof = ReadText(ProofPath);
			Require(DiffProof != ColdProofText && DiffProof.find("\nver=3\n") != std::string::npos,
			    "J6 changed extension configuration must produce distinct env key in proof");
			// Restore original cache entry for subsequent tight-budget checks.
			Require(VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, Loose).bSuccess,
			    "restore Loose cache entry");
		}

		// 2e. J6: Dependency content edit and import-resolution shadowing must invalidate .vsbc cache.
		{
			const auto DepWork = Work / "dep_res_invalidation";
			const auto FirstDir = DepWork / "first";
			const auto SecondDir = DepWork / "second";
			std::filesystem::create_directories(FirstDir);
			std::filesystem::create_directories(SecondDir);
			const auto DepMain = DepWork / "dep_main.vs";
			const auto SecondHelper = SecondDir / "helper.vs";
			const auto FirstHelper = FirstDir / "helper.vs";
			{
				std::ofstream F(DepMain, std::ios::binary | std::ios::trunc);
				F << "import \"helper.vs\";\nint main() { return helper_val(); }\n";
			}
			{
				std::ofstream F(SecondHelper, std::ios::binary | std::ios::trunc);
				F << "export int helper_val() { return 11; }\n";
			}
			FModuleEnvironmentDesc DepEnvDesc;
			DepEnvDesc.EntryOwnerId = "test.j6.dep";
			DepEnvDesc.Scopes.push_back({DepEnvDesc.EntryOwnerId, {}, false});
			DepEnvDesc.SourceRoots.push_back({PathUtil::ToUtf8(DepWork), DepEnvDesc.EntryOwnerId});
			DepEnvDesc.ImportPaths.push_back(PathUtil::ToUtf8(FirstDir));
			DepEnvDesc.ImportPaths.push_back(PathUtil::ToUtf8(SecondDir));
			std::string DepEnvErr;
			const auto DepEnv = FModuleEnvironment::Create(DepEnvDesc, DepEnvErr);
			Require(DepEnv != nullptr, "create J6 dep env: " + DepEnvErr);
			FEngineConfig DepCfg;
			VeroScript::Test::Configure(DepCfg);
			DepCfg.ModuleEnvironment = DepEnv;
			DepCfg.bUseBytecodeCache = true;
			DepCfg.BytecodeCacheDirectory = CacheDirUtf8;
			const auto D1 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(DepMain), Host, DepCfg);
			Require(D1.bSuccess && D1.ExitCode == 11, "J6 dep cold run returns 11");
			// Modify dependency content -> must invalidate cache and return 22.
			{
				std::ofstream F(SecondHelper, std::ios::binary | std::ios::trunc);
				F << "export int helper_val() { return 22; }\n";
			}
			const auto D2 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(DepMain), Host, DepCfg);
			Require(D2.bSuccess && D2.ExitCode == 22, "J6 dep edit invalidates cache and returns 22");
			// Add shadowing file in earlier search root -> resolution change must invalidate cache and return 33.
			{
				std::ofstream F(FirstHelper, std::ios::binary | std::ios::trunc);
				F << "export int helper_val() { return 33; }\n";
			}
			const auto D3 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(DepMain), Host, DepCfg);
			Require(D3.bSuccess && D3.ExitCode == 33, "J6 import shadowing invalidates cache and returns 33");
		}

		// 3. Tightening CompileProcessing.MaxOperations to 0 must NOT hit the looser .vsbc.
		auto Tight = Loose;
		Tight.CompileProcessing.MaxOperations = 0;
		Err.str("");
		Err.clear();
		const auto R3 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, Tight);
		Require(!R3.bSuccess, "W9 tightened CompileProcessing.MaxOperations must invalidate looser .vsbc cache");

		// 4. CPP-01: Tightening ScriptCompileExtensions.MaxInstructions must NOT hit the looser .vsbc.
		auto TightInstr = Loose;
		TightInstr.ScriptCompileExtensions.MaxInstructions = 1;
		Err.str("");
		Err.clear();
		const auto R4 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, TightInstr);
		Require(!R4.bSuccess, "CPP-01 tightened ScriptCompileExtensions.MaxInstructions must invalidate cache");

		// 5. CPP-01: Tightening CompileProcessing.MaxEvents to 0 must NOT hit the looser .vsbc.
		auto TightEvents = Loose;
		TightEvents.CompileProcessing.MaxEvents = 0;
		Err.str("");
		Err.clear();
		const auto R5 = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(MainPath), Host, TightEvents);
		Require(!R5.bSuccess, "CPP-01 tightened CompileProcessing.MaxEvents must invalidate cache");

		// 6. CPP-01: Source-import policy (bAllowSourceImports=false) must NOT reuse a cache built with bAllowSourceImports=true.
		{
			const auto SrcImportMain = Work / "src_import_main.vs";
			{
				std::ofstream Main(SrcImportMain, std::ios::binary);
				Main << "import compiler \"./ext.vs\";\n@Gen class Holder {}\nint main() { return Holder::answer() == 42 ? 0 : 1; }\n";
			}
			auto AllowImport = Loose;
			AllowImport.ScriptCompileExtensions.Roots.clear();
			AllowImport.ScriptCompileExtensions.bAllowSourceImports = true;
			Err.str("");
			Err.clear();
			const auto AllowRes = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(SrcImportMain), Host, AllowImport);
			Require(AllowRes.bSuccess, "CPP-01 source import allowed run succeeds: " + Err.str());

			auto DenyImport = AllowImport;
			DenyImport.ScriptCompileExtensions.bAllowSourceImports = false;
			Err.str("");
			Err.clear();
			const auto DenyRes = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(SrcImportMain), Host, DenyImport);
			Require(!DenyRes.bSuccess, "CPP-01 bAllowSourceImports=false must invalidate cache and reject source import");

			auto WrongRoot = AllowImport;
			WrongRoot.ScriptCompileExtensions.AllowedRoots = {PathUtil::ToUtf8(Work / "other_root")};
			Err.str("");
			Err.clear();
			const auto WrongRootRes = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(SrcImportMain), Host, WrongRoot);
			Require(!WrongRootRes.bSuccess, "CPP-01 changed AllowedRoots must invalidate cache");
		}

		// 7. CPP-01: Warnings emitted during compilation must never be silently lost on warm cache runs.
		{
			struct FWarningProcessor final : ICompileProcessor
			{
				void Process(const FCompileProcessingContext& Context, FCompileProcessingOutput& Output) override
				{
					if (Context.Phase == ECompileProcessingPhase::Types && Context.Event == ECompileProcessingEvent::Module)
					{
						FScriptError Warning;
						Warning.Severity = ECompileDiagnosticSeverity::Warning;
						Warning.Message = "cpp01.cache.warning";
						Warning.Location.FileLabel = Context.ModuleId;
						Warning.Location.Line = 1;
						Warning.Location.Column = 1;
						Output.ReportDiagnostic(std::move(Warning));
					}
				}
			};
			auto WarnRegistry = std::make_shared<FCompileProcessorRegistry>();
			FCompileProcessorDesc WarnDesc;
			WarnDesc.ProcessorId = "cpp01.warning.processor";
			WarnDesc.Version = "1.0.0";
			WarnDesc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
			WarnDesc.Subscriptions.push_back({ECompileProcessingEvent::Module, AnnotationAllTargets, {}, {}, std::nullopt,
			    CompilePhaseMask(ECompileProcessingPhase::Types)});
			WarnDesc.Cacheable = true;
			WarnDesc.Factory = []() { return std::make_unique<FWarningProcessor>(); };
			std::string RegErr;
			Require(WarnRegistry->Register(std::move(WarnDesc), RegErr), "register warning processor: " + RegErr);
			WarnRegistry->Freeze();

			const auto WarnMain = Work / "warn_main.vs";
			{
				std::ofstream Main(WarnMain, std::ios::binary);
				Main << "int main() { return 0; }\n";
			}
			auto WarnCfg = Loose;
			WarnCfg.ScriptCompileExtensions.Roots.clear();
			WarnCfg.CompileProcessing.Registry = WarnRegistry;
			WarnCfg.bUseBytecodeCache = true;

			Err.str("");
			Err.clear();
			const auto W1 = VeroScript::Test::FEngine::CheckFile(PathUtil::ToUtf8(WarnMain), Host, WarnCfg);
			Require(W1.bSuccess && !W1.Diagnostics.empty() &&
			            W1.Diagnostics.front().Severity == ECompileDiagnosticSeverity::Warning &&
			            W1.Diagnostics.front().Message == "cpp01.cache.warning",
			    "CPP-01 cold check emits warning");

			Err.str("");
			Err.clear();
			const auto W2 = VeroScript::Test::FEngine::CheckFile(PathUtil::ToUtf8(WarnMain), Host, WarnCfg);
			Require(W2.bSuccess && !W2.Diagnostics.empty() &&
			            W2.Diagnostics.front().Severity == ECompileDiagnosticSeverity::Warning &&
			            W2.Diagnostics.front().Message == "cpp01.cache.warning",
			    "CPP-01 warm check preserves warning without silent loss");

			Err.str("");
			Err.clear();
			const auto WR = VeroScript::Test::FEngine::RunFile(PathUtil::ToUtf8(WarnMain), Host, WarnCfg);
			Require(WR.bSuccess && Err.str().find("cpp01.cache.warning") != std::string::npos,
			    "CPP-01 warm run preserves warning on error stream");
		}
	}
}
int main(int Argc, char** Argv)
{
	std::shared_ptr<const VeroScript::IJitBackendFactory> Factory;
	if (Argc > 1)
	{
		std::string Error;
		Factory = VeroScript::LoadJitBackend(Argv[1], Error);
		if (!Factory)
		{
			std::cerr << Error << '\n';
			return 1;
		}
	}
	TestControls();
	const auto Directory = std::filesystem::temp_directory_path() / ("vero_cpp_script_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::filesystem::create_directories(Directory);
	TestCompilerCallbacks(Directory);
	TestEnvironmentBytecodeCacheBudgets(Directory);
	for (const auto Backend : {VeroScript::EExecutionBackend::Vm, VeroScript::EExecutionBackend::Mixed, VeroScript::EExecutionBackend::Jit})
	{
		if (Backend == VeroScript::EExecutionBackend::Jit && !Factory)
		{
			continue;
		}

		const auto D = Directory / std::to_string(static_cast<unsigned>(Backend));
		std::filesystem::create_directories(D);
		TestPaths(D, Backend, Factory);
	}
	std::error_code E;
	std::filesystem::remove_all(Directory, E);
	return Failures ? 1 : 0;
}
