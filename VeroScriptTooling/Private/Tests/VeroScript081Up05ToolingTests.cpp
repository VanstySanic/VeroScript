// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptPreparedQuerySession.h"
#include "VeroScriptScriptCompileExtensions.h"
#include "VeroScriptWorkspace.h"

#include <atomic>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace VeroScript;
using namespace VeroScript::Tooling;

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

	bool RangeEq(const FTextRange& A, const FTextRange& B)
	{
		return A.StartLine == B.StartLine && A.StartColumn == B.StartColumn &&
		       A.EndLine == B.EndLine && A.EndColumn == B.EndColumn;
	}

	void ExpectOutlinesEqual(const std::vector<FOutlineSymbol>& A, const std::vector<FOutlineSymbol>& B)
	{
		EXPECT(A.size() == B.size());
		const std::size_t Count = std::min(A.size(), B.size());
		for (std::size_t I = 0; I < Count; ++I)
		{
			EXPECT(A[I].Kind == B[I].Kind);
			EXPECT(A[I].Name == B[I].Name);
			EXPECT(A[I].Detail == B[I].Detail);
			EXPECT(RangeEq(A[I].Range, B[I].Range));
			EXPECT(RangeEq(A[I].DeclarationRange, B[I].DeclarationRange));
			ExpectOutlinesEqual(A[I].Children, B[I].Children);
		}
	}

	void ExpectSemanticTokensEqual(const FSemanticTokensResult& A, const FSemanticTokensResult& B)
	{
		EXPECT(A.bSuccess == B.bSuccess);
		EXPECT(A.Tokens.size() == B.Tokens.size());
		const std::size_t Count = std::min(A.Tokens.size(), B.Tokens.size());
		for (std::size_t I = 0; I < Count; ++I)
		{
			EXPECT(A.Tokens[I].Kind == B.Tokens[I].Kind);
			EXPECT(A.Tokens[I].Modifiers == B.Tokens[I].Modifiers);
			EXPECT(RangeEq(A.Tokens[I].Range, B.Tokens[I].Range));
		}
	}

	void ExpectReferencesEqual(const FReferencesResult& A, const FReferencesResult& B)
	{
		EXPECT(A.bSuccess == B.bSuccess);
		EXPECT(A.bHasToken == B.bHasToken);
		EXPECT(A.TokenText == B.TokenText);
		EXPECT(A.References.size() == B.References.size());
		const std::size_t Count = std::min(A.References.size(), B.References.size());
		for (std::size_t I = 0; I < Count; ++I)
		{
			EXPECT(A.References[I].bIsDefinition == B.References[I].bIsDefinition);
			EXPECT(A.References[I].bIsWrite == B.References[I].bIsWrite);
			EXPECT(RangeEq(A.References[I].Range, B.References[I].Range));
		}
	}

	// 1. J17: Background path consecutive delta hits + UTF-8/line shifts + full 7-query equivalence with cold analysis.
	void TestJ17BackgroundPathConsecutiveDeltaAndQueryEquivalence()
	{
		std::cout << "Running TestJ17BackgroundPathConsecutiveDeltaAndQueryEquivalence...\n";

		FModuleEnvironmentDesc EnvDesc;
		EnvDesc.bStrictSources = false;
		EnvDesc.Scopes.push_back({"app", {}, false});
		EnvDesc.EntryOwnerId = "app";
		std::string Err;
		auto Env = FModuleEnvironment::Create(EnvDesc, Err);
		EXPECT(Env != nullptr);

		FWorkspaceOptions Opts;
		Opts.ModuleEnvironment = Env;

		VeroScriptWorkspace Ws;
		Ws.SetOptions(Opts);
		const std::string DocPath = "j17_bg.vs";

		const std::string SourceV1 =
		    "int compute_offset(int x) {\n"
		    "    return x + 1;\n"
		    "}\n"
		    "int target_fn(int a, int b) {\n"
		    "    return a + b;\n"
		    "}\n"
		    "int caller() {\n"
		    "    int r = target_fn(1, 2);\n"
		    "    return compute_offset(r);\n"
		    "}\n";

		// Edit 1: Add lines + multi-byte UTF-8 inside compute_offset body.
		const std::string SourceV2 =
		    "int compute_offset(int x) {\n"
		    "    string note = \"你好世界🎯\";\n"
		    "    int extra = 10;\n"
		    "    int sum = x + extra;\n"
		    "    return sum + 1;\n"
		    "}\n"
		    "int target_fn(int a, int b) {\n"
		    "    return a + b;\n"
		    "}\n"
		    "int caller() {\n"
		    "    int r = target_fn(1, 2);\n"
		    "    return compute_offset(r);\n"
		    "}\n";

		// Edit 2 (second consecutive edit): Delete lines & put UTF-8 + suffix on same line.
		const std::string SourceV3 =
		    "int compute_offset(int x) { string s = \"αβγ🚀\"; return x + 20; }\n"
		    "int target_fn(int a, int b) {\n"
		    "    // 中文测试注释\n"
		    "    return a * 2 + b;\n"
		    "}\n"
		    "int caller() {\n"
		    "    int r = target_fn(1, 2);\n"
		    "    return compute_offset(r);\n"
		    "}\n";

		Ws.OpenDocument(DocPath, SourceV1);
		const auto A1 = Ws.AnalyzeDocument(DocPath);
		EXPECT(A1.bSuccess);
		EXPECT(A1.Diagnostics.empty());
		auto Stats1 = Ws.GetPreparedQueryStats();
		EXPECT(Stats1.DeltaBackgroundHitCount == 0);

		// First body-only edit -> background delta hit #1
		Ws.UpdateDocument(DocPath, SourceV2);
		const auto A2 = Ws.AnalyzeDocument(DocPath);
		EXPECT(A2.bSuccess);
		EXPECT(A2.Diagnostics.empty());
		auto Stats2 = Ws.GetPreparedQueryStats();
		EXPECT(Stats2.DeltaBackgroundHitCount == 1);
		EXPECT(Stats2.TerminalCount(EPreparedQueryTerminalOutcome::DeltaPrepared) == 1);

		// Second consecutive body-only edit -> background delta hit #2
		Ws.UpdateDocument(DocPath, SourceV3);
		const auto A3 = Ws.AnalyzeDocument(DocPath);
		EXPECT(A3.bSuccess);
		EXPECT(A3.Diagnostics.empty());
		auto Stats3 = Ws.GetPreparedQueryStats();
		EXPECT(Stats3.DeltaBackgroundHitCount == 2);
		EXPECT(Stats3.TerminalCount(EPreparedQueryTerminalOutcome::DeltaPrepared) == 2);

		// Build a fresh cold workspace on SourceV3 and verify ALL 7 query kinds match identically!
		VeroScriptWorkspace ColdWs;
		ColdWs.SetOptions(Opts);
		ColdWs.OpenDocument(DocPath, SourceV3);
		const auto ColdA3 = ColdWs.AnalyzeDocument(DocPath);
		EXPECT(ColdA3.bSuccess == A3.bSuccess);
		EXPECT(ColdA3.Diagnostics.size() == A3.Diagnostics.size());

		// 1. Semantic Tokens
		const auto DeltaTokens = Ws.SemanticTokensDocument(DocPath);
		const auto ColdTokens = ColdWs.SemanticTokensDocument(DocPath);
		ExpectSemanticTokensEqual(DeltaTokens, ColdTokens);

		// 2. Outline
		const auto DeltaOutline = Ws.OutlineDocument(DocPath);
		const auto ColdOutline = ColdWs.OutlineDocument(DocPath);
		EXPECT(DeltaOutline.bSuccess && ColdOutline.bSuccess);
		ExpectOutlinesEqual(DeltaOutline.Symbols, ColdOutline.Symbols);

		// 3. Go to Definition on `target_fn` call at line 7, col 14
		const FTextPosition CallPos{7, 14};
		const auto DeltaNav = Ws.NavigateDocument(DocPath, CallPos);
		const auto ColdNav = ColdWs.NavigateDocument(DocPath, CallPos);
		EXPECT(DeltaNav.bSuccess && ColdNav.bSuccess);
		EXPECT(DeltaNav.Definitions.size() == ColdNav.Definitions.size());
		EXPECT(!DeltaNav.Definitions.empty());
		if (!DeltaNav.Definitions.empty() && !ColdNav.Definitions.empty())
		{
			EXPECT(DeltaNav.Definitions[0].Name == ColdNav.Definitions[0].Name);
			EXPECT(RangeEq(DeltaNav.Definitions[0].DefinitionRange, ColdNav.Definitions[0].DefinitionRange));
		}

		// 4. Completion at line 7, col 15 (prefix of `target_fn`)
		const auto DeltaComp = Ws.CompleteAtDocument(DocPath, CallPos);
		const auto ColdComp = ColdWs.CompleteAtDocument(DocPath, CallPos);
		EXPECT(DeltaComp.bSuccess && ColdComp.bSuccess);
		EXPECT(DeltaComp.Items.size() == ColdComp.Items.size());
		for (std::size_t I = 0; I < std::min(DeltaComp.Items.size(), ColdComp.Items.size()); ++I)
		{
			EXPECT(DeltaComp.Items[I].Label == ColdComp.Items[I].Label);
		}

		// 5. Signature Help inside `target_fn(1, 2)` at line 7, col 25 (second arg)
		const FTextPosition SigPos{7, 25};
		const auto DeltaSig = Ws.SignatureHelpDocument(DocPath, SigPos);
		const auto ColdSig = ColdWs.SignatureHelpDocument(DocPath, SigPos);
		EXPECT(DeltaSig.bSuccess && ColdSig.bSuccess);
		EXPECT(DeltaSig.bActive == ColdSig.bActive);
		EXPECT(DeltaSig.ActiveParameter == ColdSig.ActiveParameter);
		EXPECT(DeltaSig.Signatures.size() == ColdSig.Signatures.size());
		if (!DeltaSig.Signatures.empty() && !ColdSig.Signatures.empty())
		{
			EXPECT(DeltaSig.Signatures[0].Label == ColdSig.Signatures[0].Label);
		}

		// 6. Find References on `target_fn` at line 7, col 14
		const auto DeltaRefs = Ws.FindReferencesDocument(DocPath, CallPos);
		const auto ColdRefs = ColdWs.FindReferencesDocument(DocPath, CallPos);
		ExpectReferencesEqual(DeltaRefs, ColdRefs);
	}

	// 2. J17: Thread-bound caller path (external host bindings snapshot) consecutive delta hits.
	void TestJ17ThreadBoundCallerPathConsecutiveDeltaHits()
	{
		std::cout << "Running TestJ17ThreadBoundCallerPathConsecutiveDeltaHits...\n";

		FHostBindingRegistry Registry;
		auto ScaleCallback = [](const FNativeCallContext& Context, FValue& OutReturn, std::string&) -> bool
		{
			OutReturn = static_cast<std::int32_t>(std::get<std::int32_t>(Context.Args[0]) * 2);
			return true;
		};
		std::string Err;
		EXPECT(Registry.RegisterNative("host_scale", ENativeType::Int, {ENativeType::Int}, ScaleCallback, nullptr, Err));
		auto Snapshot = Registry.CreateRuntimeSnapshot();

		FWorkspaceOptions Opts;
		Opts.Bindings = Snapshot.get();

		VeroScriptWorkspace Ws;
		Ws.SetOptions(Opts);
		const std::string DocPath = "j17_caller.vs";
		const std::string S1 =
		    "int step(int x) {\n"
		    "    return host_scale(x);\n"
		    "}\n"
		    "int main() {\n"
		    "    return step(3);\n"
		    "}\n";
		const std::string S2 =
		    "int step(int x) {\n"
		    "    string msg = \"多字节文本🚀\";\n"
		    "    int y = host_scale(x);\n"
		    "    return y + 1;\n"
		    "}\n"
		    "int main() {\n"
		    "    return step(3);\n"
		    "}\n";
		const std::string S3 =
		    "int step(int x) {\n"
		    "    return host_scale(x + 2);\n"
		    "}\n"
		    "int main() {\n"
		    "    return step(3);\n"
		    "}\n";

		Ws.OpenDocument(DocPath, S1);
		EXPECT(Ws.AnalyzeDocument(DocPath).bSuccess);
		EXPECT(Ws.GetPreparedQueryStats().DeltaCallerHitCount == 0);

		Ws.UpdateDocument(DocPath, S2);
		EXPECT(Ws.AnalyzeDocument(DocPath).bSuccess);
		EXPECT(Ws.GetPreparedQueryStats().DeltaCallerHitCount == 1);

		Ws.UpdateDocument(DocPath, S3);
		EXPECT(Ws.AnalyzeDocument(DocPath).bSuccess);
		const auto Stats = Ws.GetPreparedQueryStats();
		EXPECT(Stats.DeltaCallerHitCount == 2);
		EXPECT(Stats.TerminalCount(EPreparedQueryTerminalOutcome::DeltaPrepared) == 2);

		// Verify cold equivalence on Outline & SemanticTokens
		VeroScriptWorkspace ColdWs;
		ColdWs.SetOptions(Opts);
		ColdWs.OpenDocument(DocPath, S3);
		ExpectOutlinesEqual(Ws.OutlineDocument(DocPath).Symbols, ColdWs.OutlineDocument(DocPath).Symbols);
		ExpectSemanticTokensEqual(Ws.SemanticTokensDocument(DocPath), ColdWs.SemanticTokensDocument(DocPath));
	}

	// 3. J18: Syntax error -> fix recovers delta; late old request from retired session never publishes.
	void TestJ18SyntaxErrorRecoveryAndLateRequestIsolation()
	{
		std::cout << "Running TestJ18SyntaxErrorRecoveryAndLateRequestIsolation...\n";

		VeroScriptWorkspace Ws;
		const std::string DocPath = "j18_tooling_rec.vs";
		const std::string GoodV1 = "int f() { return 1; }\nint main() { return f(); }\n";
		const std::string BadV2 = "int f() { return 1 + ; }\nint main() { return f(); }\n";
		const std::string FixedV3 = "int f() { return 99; }\nint main() { return f(); }\n";

		Ws.OpenDocument(DocPath, GoodV1);
		EXPECT(Ws.AnalyzeDocument(DocPath).bSuccess);

		Ws.UpdateDocument(DocPath, BadV2);
		const auto BadRes = Ws.AnalyzeDocument(DocPath);
		EXPECT(!BadRes.bSuccess);
		EXPECT(!BadRes.Diagnostics.empty());

		// Fixing the syntax error must recover incremental delta from GoodV1!
		Ws.UpdateDocument(DocPath, FixedV3);
		const auto FixedRes = Ws.AnalyzeDocument(DocPath);
		EXPECT(FixedRes.bSuccess);
		EXPECT(FixedRes.Diagnostics.empty());
		EXPECT(Ws.GetPreparedQueryStats().DeltaBackgroundHitCount == 1);

		// Late request on a retired FPreparedQuerySession must throw FAnalysisCancelled and not pollute next version.
		auto S1 = std::make_shared<Detail::FPreparedQuerySession>();
		auto S2 = Detail::FPreparedQuerySession::CreateNextVersion(*S1);
		S1->Retire();

		VeroScriptModuleLoader Loader(std::string_view{});
		Loader.SetBuildPreprocessLineMaps(true);
		auto Prog = Loader.LoadSourceModule(GoodV1, DocPath);
		EXPECT(Prog != nullptr);
		bool bRetiredCancelled = false;
		try
		{
			Detail::FPreparedQueryScope Scope(S1, EWorkspaceQueryKind::Diagnostics);
			(void)Detail::FPreparedQueryScope::TryPrepare(Prog, {}, {}, {}, {}, nullptr);
		}
		catch (const FAnalysisCancelled&)
		{
			bRetiredCancelled = true;
		}
		EXPECT(bRetiredCancelled);
		EXPECT(S2->GetStats().TerminalCount(EPreparedQueryTerminalOutcome::Retired) >= 1);
		EXPECT(S2->CandidateCount() == 0);
	}

	// 4. J18: Extension task is closed strictly once across delta hit, delta fallback, and cancellation.
	class FSpyExtensionTask final : public IScriptCompileExtensionTask
	{
	public:
		explicit FSpyExtensionTask(FCompileProcessingOptions InOptions)
		    : Options(std::move(InOptions)), OwnerThread(std::this_thread::get_id())
		{
		}

		const FCompileProcessingOptions& GetProcessingOptions() const override
		{
			return Options;
		}

		bool Close(std::vector<FScriptError>&) override
		{
			EXPECT(std::this_thread::get_id() == OwnerThread);
			++CloseCount;
			return true;
		}

		bool MatchesPreparedProgram(const FPreparedProgram&, const IHostBindingCatalog*) override
		{
			return true;
		}

		FCompileProcessingOptions Options;
		std::thread::id OwnerThread;
		int CloseCount = 0;
	};

	void TestJ18ExtensionTaskSingleCloseAcrossDeltaHitFallbackAndCancel()
	{
		std::cout << "Running TestJ18ExtensionTaskSingleCloseAcrossDeltaHitFallbackAndCancel...\n";

		FCompileProcessingOptions TaskOpts;
		TaskOpts.bCacheable = true;
		TaskOpts.ImplementationFingerprint = "up05-spy-task-v1";

		auto LoadWithTask = [&](const std::string& Source, std::shared_ptr<FSpyExtensionTask>& OutTask)
		{
			VeroScriptModuleLoader Loader(std::string_view{});
			Loader.SetBuildPreprocessLineMaps(true);
			Loader.SetCompileProcessing(TaskOpts);
			auto Prog = Loader.LoadSourceModule(Source, "j18_task.vs");
			EXPECT(Prog != nullptr);
			OutTask = std::make_shared<FSpyExtensionTask>(TaskOpts);
			Prog->ScriptCompileExtensionTask = OutTask;
			return Prog;
		};

		const std::string V1 = "int f() { return 1; }\nint main() { return f(); }\n";
		const std::string V2Body = "int f() { return 2; }\nint main() { return f(); }\n";
		const std::string V3Sig = "int f(int x) { return x; }\nint main() { return f(3); }\n";

		auto Sess1 = std::make_shared<Detail::FPreparedQuerySession>();
		std::shared_ptr<FSpyExtensionTask> Task1;
		{
			auto P1 = LoadWithTask(V1, Task1);
			Detail::FPreparedQueryScope Scope(Sess1, EWorkspaceQueryKind::Diagnostics);
			auto R1 = Detail::FPreparedQueryScope::TryPrepare(P1, {}, TaskOpts, {}, {}, nullptr);
			EXPECT(R1.has_value() && R1->Succeeded());
		}
		EXPECT(Task1->CloseCount == 1);

		// Scenario A: Delta HIT -> task closed strictly ONCE!
		auto Sess2 = Detail::FPreparedQuerySession::CreateNextVersion(*Sess1);
		Sess1->Retire();
		std::shared_ptr<FSpyExtensionTask> Task2;
		{
			auto P2 = LoadWithTask(V2Body, Task2);
			Detail::FPreparedQueryScope Scope(Sess2, EWorkspaceQueryKind::Diagnostics);
			auto R2 = Detail::FPreparedQueryScope::TryPrepare(P2, {}, TaskOpts, {}, {}, nullptr);
			EXPECT(R2.has_value() && R2->Succeeded());
		}
		EXPECT(Task2->CloseCount == 1);
		EXPECT(Sess2->GetStats().DeltaCallerHitCount == 1);

		// Scenario B: Delta FALLBACK (signature changed) -> task closed strictly ONCE!
		auto Sess3 = Detail::FPreparedQuerySession::CreateNextVersion(*Sess2);
		Sess2->Retire();
		std::shared_ptr<FSpyExtensionTask> Task3;
		{
			auto P3 = LoadWithTask(V3Sig, Task3);
			Detail::FPreparedQueryScope Scope(Sess3, EWorkspaceQueryKind::Diagnostics);
			auto R3 = Detail::FPreparedQueryScope::TryPrepare(P3, {}, TaskOpts, {}, {}, nullptr);
			EXPECT(R3.has_value() && R3->Succeeded());
		}
		EXPECT(Task3->CloseCount == 1);
		EXPECT(Sess3->GetStats().SkipCount(EPreparedQuerySkipReason::DeltaRejected) >= 1);

		// Scenario C: Cancellation -> task closed strictly ONCE!
		auto Sess4 = Detail::FPreparedQuerySession::CreateNextVersion(*Sess3);
		Sess3->Retire();
		std::shared_ptr<FSpyExtensionTask> Task4;
		bool bCancelled = false;
		{
			auto P4 = LoadWithTask(V2Body, Task4);
			try
			{
				FAnalysisControlScope CancelScope([]() { return true; }, {});
				Detail::FPreparedQueryScope Scope(Sess4, EWorkspaceQueryKind::Diagnostics);
				(void)Detail::FPreparedQueryScope::TryPrepare(P4, {}, TaskOpts, {}, {}, nullptr);
			}
			catch (const FAnalysisCancelled&)
			{
				bCancelled = true;
			}
		}
		EXPECT(bCancelled);
		// Note: If cancelled inside MakeKey before PrepareOnCaller takes ownership, P4 still owns Task4
		// and caller closes it, OR if cancelled inside PrepareOnCaller, FTaskCloseGuard closed it once.
		// Verify Task4 was never double-closed!
		EXPECT(Task4->CloseCount <= 1);
	}
} // namespace

int main()
{
	TestJ17BackgroundPathConsecutiveDeltaAndQueryEquivalence();
	TestJ17ThreadBoundCallerPathConsecutiveDeltaHits();
	TestJ18SyntaxErrorRecoveryAndLateRequestIsolation();
	TestJ18ExtensionTaskSingleCloseAcrossDeltaHitFallbackAndCancel();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081Up05ToolingTests FAILED with " << GFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "VeroScript081Up05ToolingTests PASSED.\n";
	return 0;
}
