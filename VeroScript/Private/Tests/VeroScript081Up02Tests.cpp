// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptLexer.h"
#include "VeroScriptModuleAnalysis.h"
#include "VeroScriptModuleAnalysisInternal.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptParser.h"
#include "Parser/VeroScriptParserLookup.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptVm.h"

#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_set>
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

	std::unique_ptr<FProgram> ParseSource(const std::string& Source, const std::string& FileLabel)
	{
		VeroScriptLexer Lexer(Source, FileLabel);
		VeroScriptParser Parser(Lexer.Tokenize(), FileLabel);
		auto Program = Parser.ParseProgram();
		if (Lexer.HasError() || Parser.HasError() || !Program)
		{
			std::cerr << "Parse error in " << FileLabel << ": " << Parser.GetError().Message << "\n";
			return nullptr;
		}
		return Program;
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
		return true;
	}

	struct FNoopCompileProcessor final : ICompileProcessor
	{
		void Process(const FCompileProcessingContext&, FCompileProcessingOutput&) override {}
	};

	// =========================================================================
	// J2.1: Compound types repeated prepare reuse with FModuleAnalysisSession
	// =========================================================================
	bool TestJ2CompoundTypesRepeatedPrepareReuse()
	{
		const std::string TypesSource = R"(
export class Widget
{
public:
	int value = 7;
	int Read() const { return value; }
};

export struct Outer
{
public:
	struct Inner
	{
		int x = 3;
	};
};

export struct Box<T>
{
	T item;
};

export using OptWidget = optional<Widget>;
export using WeakWidget = weak<Widget>;
export using NestedOptBox = Box<OptWidget>;
export using CallbackFn = fn(const Widget&, int) -> int;
)";

		const std::string AttrSource = R"(
@__std_attribute_library
export struct attribute<T>
{
	T current;
	T Get() const { return current; }
};
)";

		const auto MakeMainSource = [](const int EditValue) -> std::string
		{
			return R"(
import "types.vs";
import "attr.vs";

int useWeak(Widget w)
{
	weak<Widget> ref = w;
	WeakWidget ref2 = w;
	return w.Read();
}

double useAttribute()
{
	attribute<double> a = attribute<double>();
	a.current = 2.5;
	return a.Get();
}

int useOptional(Widget w)
{
	optional<Widget> o = w;
	OptWidget o2 = w;
	std::optional<int> oi = 5;
	return w.Read();
}

int useNestedAndArrays(Widget w)
{
	NestedOptBox b = NestedOptBox();
	Outer::Inner inner = Outer::Inner();
	array<Widget> arr = array<Widget>();
	int[4] fixedArr = {1, 2, 3, 4};
	const Widget cw = w;
	Widget const sw = w;
	const Widget const ccw = w;
	shared<Widget> sh = shared<Widget>();
	handle<Widget> hd = handle<Widget>();
	return inner.x + fixedArr[0] + cw.Read() + sw.Read() + ccw.Read();
}

int useFnType(Widget w)
{
	fn(const Widget&, int) -> int f = [](const Widget& x, int k) -> int { return x.Read() + k; };
	CallbackFn f2 = f;
	const Widget cw = w;
	return f2(cw, 1);
}

int editedFunc()
{
	return )" + std::to_string(EditValue) + R"(;
}

int main()
{
	Widget w = Widget();
	print(useWeak(w) + useOptional(w) + useNestedAndArrays(w) + useFnType(w) + editedFunc());
	return 0;
}
)";
		};

		auto Session = std::make_shared<FModuleAnalysisSession>();
		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		FCompileProcessorDesc ProcDesc;
		ProcDesc.ProcessorId = "up02.noop";
		ProcDesc.Version = "1.0.0";
		ProcDesc.Phases = CompilePhaseMask(ECompileProcessingPhase::Types);
		ProcDesc.Operations = CompileOperationMask(ECompileOperation::AddDeclaration);
		ProcDesc.Subscriptions.push_back({ECompileProcessingEvent::Module});
		ProcDesc.Factory = []() { return std::make_unique<FNoopCompileProcessor>(); };
		std::string RegErr;
		if (!Expect(Registry->Register(std::move(ProcDesc), RegErr), "register noop processor"))
		{
			std::cerr << "  Register error: " << RegErr << "\n";
			return false;
		}
		Registry->Freeze();

		FCompileProcessingOptions ProcOpts;
		ProcOpts.Registry = Registry;

		const auto PrepareAndRun = [&](const std::shared_ptr<FModuleAnalysisSession>& ActiveSession,
		                               const int EditValue,
		                               ModuleAnalysisInternal::FDeferredFragmentStats& OutStats,
		                               std::string& OutStdout) -> bool
		{
			FModuleAnalysisScope Scope(ActiveSession);
			VeroScriptModuleLoader Loader("up02_j2/main.vs");
			Loader.SetCompileProcessing(ProcOpts);
			Loader.SetSourceOverlay("up02_j2/types.vs", TypesSource);
			Loader.SetSourceOverlay("up02_j2/attr.vs", AttrSource);
			const std::string MainSrc = MakeMainSource(EditValue);
			auto Program = Loader.LoadSourceModule(MainSrc, "up02_j2/main.vs");
			if (!Program)
			{
				std::cerr << "LoadSourceModule failed: " << Loader.GetError().Message << "\n";
				return false;
			}
			auto Prep = VeroScriptProgramPreparation::PrepareWithProcessing(std::move(Program), ProcOpts);
			OutStats = ModuleAnalysisInternal::ConsumeActiveDeferredStats();
			if (!Prep.Succeeded())
			{
				std::cerr << "Prepare failed" << (Prep.Diagnostics.empty() ? "" : (": " + Prep.Diagnostics.front().Message)) << "\n";
				return false;
			}
			VeroScriptCompiler Compiler;
			auto Module = Compiler.CompilePrepared(*Prep.Prepared);
			if (!Module || Compiler.HasError())
			{
				std::cerr << "Compile failed: " << Compiler.GetError().Message << "\n";
				return false;
			}
			return RunVmMain(*Module, OutStdout);
		};

		ModuleAnalysisInternal::FDeferredFragmentStats ColdStats;
		std::string ColdOut;
		if (!Expect(PrepareAndRun(Session, 10, ColdStats, ColdOut), "J2 cold prepare and run succeeds"))
		{
			return false;
		}
		if (!Expect(ColdStats.ParsedFragments > 0, "J2 cold prepare parses deferred fragments"))
		{
			return false;
		}

		// Second prepare: only editedFunc() changes; all compound-type functions are unchanged
		// and must reuse without failing scoped-type proof on compound names.
		ModuleAnalysisInternal::FDeferredFragmentStats HotStats;
		std::string HotOut;
		if (!Expect(PrepareAndRun(Session, 20, HotStats, HotOut), "J2 hot prepare and run succeeds"))
		{
			return false;
		}
		if (!Expect(HotStats.ReusedFragments >= 5, "J2 unchanged compound-type fragments are reused"))
		{
			std::cerr << "  ReusedFragments=" << HotStats.ReusedFragments
			          << " ParsedFragments=" << HotStats.ParsedFragments
			          << " ProofFailed=" << HotStats.ProofFailed
			          << " ScopedTypeProofHits=" << HotStats.ScopedTypeProofHits
			          << " ScopedTypeProofFailed=" << HotStats.ScopedTypeProofFailed << "\n";
			return false;
		}
		if (!Expect(HotStats.ScopedTypeProofHits > 0, "J2 compound scoped-type proof records hits"))
		{
			return false;
		}
		if (!Expect(HotStats.ScopedTypeProofFailed == 0 && HotStats.ProofFailed == 0,
		        "J2 compound types do not fail scoped-type proof on unchanged fragments"))
		{
			std::cerr << "  ProofFailed=" << HotStats.ProofFailed
			          << " ScopedTypeProofFailed=" << HotStats.ScopedTypeProofFailed << "\n";
			return false;
		}
		// Verify shared lookup indexes were built once per generation during the hot stage.
		if (!Expect(HotStats.LookupIndexDeclarationBuilds >= 1 && HotStats.LookupIndexDeclarationBuilds <= 2,
		        "J2 hot prepare builds declaration index only once per stage"))
		{
			std::cerr << "  LookupIndexDeclarationBuilds=" << HotStats.LookupIndexDeclarationBuilds
			          << " NamespaceBuilds=" << HotStats.LookupIndexNamespaceBuilds
			          << " ForwardBuilds=" << HotStats.LookupIndexForwardBuilds << "\n";
			return false;
		}
		// Compare against a clean cold prepare for EditValue=20 to prove exact equivalence.
		auto FreshSession = std::make_shared<FModuleAnalysisSession>();
		ModuleAnalysisInternal::FDeferredFragmentStats FreshStats;
		std::string FreshOut;
		if (!Expect(PrepareAndRun(FreshSession, 20, FreshStats, FreshOut) && FreshOut == HotOut,
		        "J2 hot reused output matches clean cold output"))
		{
			return false;
		}
		return true;
	}

	// =========================================================================
	// J2.2: FParserLookupContext shared read-only indexes & generation counts
	// =========================================================================
	bool TestJ2SharedLookupIndexGenerations()
	{
		const std::string Source = R"(
namespace demo
{
	export class Widget { public: int v = 1; };
	export struct Item { int k = 2; };
}
)";
		auto Program = ParseSource(Source, "idx_gen.vs");
		if (!Expect(Program != nullptr, "index generation fixture parses"))
		{
			return false;
		}

		FParserLookupContext Context(*Program, nullptr);
		const std::unordered_set<std::string> EmptyVisible;

		// Build a FLookupProof covering declarations, forward types, and namespaces.
		VeroScriptParser::FLookupProof Proof;
		Proof.bComplete = true;
		Proof.ExternalForwardTypeQueries.emplace("demo.Widget", true);
		Proof.NamespaceQueries.emplace(std::string("idx_gen.vs") + '\x1F' + "demo", true);

		// Build a compound scoped type proof.
		FScopedTypeUse Use;
		Use.Name = "weak<demo.Widget>";
		Use.SourceName = "weak<demo::Widget>";
		Use.ContextModule = "idx_gen.vs";
		Use.Location.FileLabel = "idx_gen.vs";
		const auto ScopedProof = CaptureScopedTypeUseProof(
		    Use, nullptr, *Program, "idx_gen.vs", Context.GetHostNames(), &Context.GetImportIndex(), &Context);
		if (!Expect(ScopedProof.bValid, "compound proof captures cleanly"))
		{
			return false;
		}

		// Run 20 verifications in the same immutable generation.
		for (int I = 0; I < 20; ++I)
		{
			if (!Expect(VerifyParserLookupProof(Proof, Program.get(), "idx_gen.vs", EmptyVisible,
			        Context.GetHostNames(), true, &Context.GetImportIndex(), &Context),
			        "VerifyParserLookupProof succeeds using shared context"))
			{
				return false;
			}
			if (!Expect(VerifyScopedTypeUseProof(ScopedProof, *Program, "idx_gen.vs",
			        Context.GetHostNames(), &Context.GetImportIndex(), &Context),
			        "VerifyScopedTypeUseProof succeeds using shared context"))
			{
				return false;
			}
		}

		const auto Gen1Stats = Context.GetIndexBuildStats();
		if (!Expect(Gen1Stats.DeclarationIndexBuilds == 1 &&
		        Gen1Stats.NamespaceIndexBuilds == 1 &&
		        Gen1Stats.ForwardIndexBuilds == 1,
		        "gen 1 builds declaration, namespace, and forward indexes exactly once"))
		{
			std::cerr << "  Gen1: decl=" << Gen1Stats.DeclarationIndexBuilds
			          << " ns=" << Gen1Stats.NamespaceIndexBuilds
			          << " fwd=" << Gen1Stats.ForwardIndexBuilds << "\n";
			return false;
		}

		// Advance generation by appending a new declaration.
		FStructDecl Extra;
		Extra.Name = "demo.Extra";
		Extra.ModulePath = "idx_gen.vs";
		Extra.bExported = true;
		Program->Structs.push_back(std::move(Extra));

		for (int I = 0; I < 10; ++I)
		{
			if (!Expect(VerifyParserLookupProof(Proof, Program.get(), "idx_gen.vs", EmptyVisible,
			        Context.GetHostNames(), true, &Context.GetImportIndex(), &Context),
			        "gen 2 VerifyParserLookupProof succeeds"))
			{
				return false;
			}
			if (!Expect(VerifyScopedTypeUseProof(ScopedProof, *Program, "idx_gen.vs",
			        Context.GetHostNames(), &Context.GetImportIndex(), &Context),
			        "gen 2 VerifyScopedTypeUseProof succeeds"))
			{
				return false;
			}
		}

		const auto Gen2Stats = Context.GetIndexBuildStats();
		if (!Expect(Gen2Stats.DeclarationIndexBuilds == 2 &&
		        Gen2Stats.NamespaceIndexBuilds == 2 &&
		        Gen2Stats.ForwardIndexBuilds == 2,
		        "gen 2 increments declaration, namespace, and forward index builds by exactly 1"))
		{
			std::cerr << "  Gen2: decl=" << Gen2Stats.DeclarationIndexBuilds
			          << " ns=" << Gen2Stats.NamespaceIndexBuilds
			          << " fwd=" << Gen2Stats.ForwardIndexBuilds << "\n";
			return false;
		}
		return true;
	}

	// =========================================================================
	// J3.1: Strict invalidation cases
	// =========================================================================
	bool TestJ3StrictInvalidation()
	{
		const std::unordered_set<std::string> EmptyHosts;
		const std::unordered_set<std::string> EmptyVisible;

		// (a) Delete inner type inside weak<Widget> and fn(Widget)->int
		{
			auto Prog = ParseSource("export class Widget { public: int v = 1; };", "main.vs");
			if (!Expect(Prog != nullptr, "J3a fixture parses")) return false;
			FScopedTypeUse Use1;
			Use1.Name = "weak<Widget>";
			Use1.SourceName = "weak<Widget>";
			Use1.ContextModule = "main.vs";
			FScopedTypeUse Use2;
			Use2.Name = "fn(const Widget&, int) -> optional<Widget>";
			Use2.SourceName = "fn(const Widget&, int) -> optional<Widget>";
			Use2.ContextModule = "main.vs";
			const auto P1 = CaptureScopedTypeUseProof(Use1, nullptr, *Prog, "main.vs", EmptyHosts);
			const auto P2 = CaptureScopedTypeUseProof(Use2, nullptr, *Prog, "main.vs", EmptyHosts);
			if (!Expect(P1.bValid && P2.bValid, "J3a proofs capture")) return false;
			if (!Expect(VerifyScopedTypeUseProof(P1, *Prog, "main.vs", EmptyHosts) &&
			        VerifyScopedTypeUseProof(P2, *Prog, "main.vs", EmptyHosts), "J3a proofs verify before deletion"))
			{
				return false;
			}
			Prog->Classes.clear();
			if (!Expect(!VerifyScopedTypeUseProof(P1, *Prog, "main.vs", EmptyHosts) &&
			        !VerifyScopedTypeUseProof(P2, *Prog, "main.vs", EmptyHosts),
			        "J3a deleting inner type invalidates weak<Widget> and fn(...)->optional<Widget>"))
			{
				return false;
			}
		}

		// (b) Remove alias or change alias target in nested alias chain
		{
			auto Prog = ParseSource(
			    "export class Widget {}; export using A = optional<Widget>; export using B = weak<A>;",
			    "main.vs");
			if (!Expect(Prog != nullptr, "J3b fixture parses")) return false;
			FScopedTypeUse Use;
			Use.Name = "B";
			Use.SourceName = "B";
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, *Prog, "main.vs", EmptyHosts);
			if (!Expect(Proof.bValid && VerifyScopedTypeUseProof(Proof, *Prog, "main.vs", EmptyHosts),
			        "J3b nested alias proof captures and verifies"))
			{
				return false;
			}
			// Mutate inner alias A's target (same count!).
			Prog->TypeAliases[0].TypeName = "optional<int>";
			if (!Expect(!VerifyScopedTypeUseProof(Proof, *Prog, "main.vs", EmptyHosts),
			        "J3b changing inner alias target invalidates proof"))
			{
				return false;
			}
			// Restore and then remove inner alias A.
			Prog->TypeAliases[0].TypeName = "optional<Widget>";
			if (!Expect(VerifyScopedTypeUseProof(Proof, *Prog, "main.vs", EmptyHosts),
			        "J3b restoring alias target re-validates"))
			{
				return false;
			}
			Prog->TypeAliases.erase(Prog->TypeAliases.begin());
			if (!Expect(!VerifyScopedTypeUseProof(Proof, *Prog, "main.vs", EmptyHosts),
			        "J3b removing inner alias invalidates proof"))
			{
				return false;
			}
		}

		// (c) Revoke export on imported module declaration
		{
			FProgram Prog;
			FImportDecl Imp;
			Imp.ImporterModulePath = "main.vs";
			Imp.ResolvedPath = "dep.vs";
			Prog.Imports.push_back(Imp);
			FClassDecl Cls;
			Cls.Name = "Widget";
			Cls.ModulePath = "dep.vs";
			Cls.bExported = true;
			Cls.Scope.Id = "dep.vs/Widget";
			Prog.Classes.push_back(std::move(Cls));

			FScopedTypeUse Use;
			Use.Name = "weak<Widget>";
			Use.SourceName = "weak<Widget>";
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
			if (!Expect(Proof.bValid && VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3c exported type proof verifies"))
			{
				return false;
			}
			Prog.Classes[0].bExported = false;
			if (!Expect(!VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3c revoking export invalidates proof"))
			{
				return false;
			}
		}

		// (d) Swap same-name imports (import order change)
		{
			FProgram Prog;
			FImportDecl ImpA;
			ImpA.ImporterModulePath = "main.vs";
			ImpA.ResolvedPath = "a.vs";
			FImportDecl ImpB;
			ImpB.ImporterModulePath = "main.vs";
			ImpB.ResolvedPath = "b.vs";
			Prog.Imports.push_back(ImpA);
			Prog.Imports.push_back(ImpB);

			FStructDecl ItemA;
			ItemA.Name = "Item";
			ItemA.ModulePath = "a.vs";
			ItemA.bExported = true;
			ItemA.Scope.Id = "a.vs/Item";
			FStructDecl ItemB;
			ItemB.Name = "Item";
			ItemB.ModulePath = "b.vs";
			ItemB.bExported = true;
			ItemB.Scope.Id = "b.vs/Item";
			Prog.Structs.push_back(std::move(ItemA));
			Prog.Structs.push_back(std::move(ItemB));

			FScopedTypeUse Use;
			Use.Name = "optional<Item>";
			Use.SourceName = "optional<Item>";
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
			if (!Expect(Proof.bValid && VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3d initial import order verifies"))
			{
				return false;
			}
			std::swap(Prog.Imports[0], Prog.Imports[1]);
			if (!Expect(!VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3d swapping same-name import order invalidates proof"))
			{
				return false;
			}
		}

		// (e) Change forward resolution
		{
			FProgram Prog;
			FClassDecl Cls;
			Cls.Name = "Target";
			Cls.ModulePath = "main.vs";
			Cls.bExported = true;
			Prog.Classes.push_back(std::move(Cls));

			VeroScriptParser::FLookupProof FwdProof;
			FwdProof.bComplete = true;
			FwdProof.ExternalForwardTypeQueries.emplace("Target", true);
			FwdProof.ExternalForwardInterfaceQueries.emplace("Target", false);
			if (!Expect(VerifyParserLookupProof(FwdProof, &Prog, "main.vs", EmptyVisible, EmptyHosts, true),
			        "J3e forward proof verifies initially"))
			{
				return false;
			}
			// Change Target from class to interface (forward interface resolution changes!).
			Prog.Classes.clear();
			FInterfaceDecl Iface;
			Iface.Name = "Target";
			Iface.ModulePath = "main.vs";
			Iface.bExported = true;
			Prog.Interfaces.push_back(std::move(Iface));
			if (!Expect(!VerifyParserLookupProof(FwdProof, &Prog, "main.vs", EmptyVisible, EmptyHosts, true),
			        "J3e changing forward resolution from class to interface invalidates proof"))
			{
				return false;
			}
		}

		// (f) Same-count replacement (struct -> class, or type param -> value param)
		{
			FProgram Prog;
			FStructDecl S;
			S.Name = "Box";
			S.ModulePath = "main.vs";
			S.bExported = true;
			S.Scope.Id = "main.vs/Box";
			FTemplateParameter Tp;
			Tp.Name = "T";
			Tp.Kind = ETemplateParameterKind::Type;
			S.TemplateParameters.Assign({Tp});
			S.TypeParams = {"T"};
			Prog.Structs.push_back(std::move(S));

			FScopedTypeUse Use;
			Use.Name = "Box<int>";
			Use.SourceName = "Box<int>";
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
			if (!Expect(Proof.bValid && VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3f generic Box<int> proof verifies"))
			{
				return false;
			}
			// Same-count replacement: change template parameter kind from Type to Value!
			FTemplateParameter Vp;
			Vp.Name = "N";
			Vp.Kind = ETemplateParameterKind::Value;
			Vp.ValueTypeName = "int";
			Prog.Structs[0].TemplateParameters.Assign({Vp});
			if (!Expect(!VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3f same-count replacement of template param kind invalidates proof"))
			{
				return false;
			}
		}

		// (g) Name shadowing (soft builtin shadowed by user struct, and imported type shadowed by local)
		{
			FProgram Prog;
			FImportDecl Imp;
			Imp.ImporterModulePath = "main.vs";
			Imp.ResolvedPath = "dep.vs";
			Prog.Imports.push_back(Imp);
			FStructDecl DepItem;
			DepItem.Name = "Item";
			DepItem.ModulePath = "dep.vs";
			DepItem.bExported = true;
			DepItem.Scope.Id = "dep.vs/Item";
			Prog.Structs.push_back(std::move(DepItem));

			FScopedTypeUse Use;
			Use.Name = "optional<Item>";
			Use.SourceName = "optional<Item>";
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
			if (!Expect(Proof.bValid && VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3g initial optional<Item> verifies"))
			{
				return false;
			}

			// Shadow `Item` in main.vs!
			FStructDecl LocalItem;
			LocalItem.Name = "Item";
			LocalItem.ModulePath = "main.vs";
			LocalItem.bExported = false;
			LocalItem.Scope.Id = "main.vs/Item";
			Prog.Structs.push_back(std::move(LocalItem));
			if (!Expect(!VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3g shadowing Item in current module invalidates proof"))
			{
				return false;
			}
			Prog.Structs.pop_back();

			// Shadow soft-builtin `optional<T>` with user `struct optional<T>`!
			FStructDecl UserOpt;
			UserOpt.Name = "optional";
			UserOpt.ModulePath = "main.vs";
			UserOpt.Scope.Id = "main.vs/optional";
			FTemplateParameter Tp;
			Tp.Name = "T";
			Tp.Kind = ETemplateParameterKind::Type;
			UserOpt.TemplateParameters.Assign({Tp});
			UserOpt.TypeParams = {"T"};
			Prog.Structs.push_back(std::move(UserOpt));
			if (!Expect(!VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3g shadowing soft-builtin optional<T> invalidates proof"))
			{
				return false;
			}
		}

		// (h) Previously unresolved now visible
		{
			FProgram Prog;
			VeroScriptParser::FLookupProof UnresolvedProof;
			UnresolvedProof.bComplete = true;
			UnresolvedProof.ExternalForwardTypeQueries.emplace("LaterType", false);
			if (!Expect(VerifyParserLookupProof(UnresolvedProof, &Prog, "main.vs", EmptyVisible, EmptyHosts, true),
			        "J3h unresolved query verifies when absent"))
			{
				return false;
			}
			FStructDecl Later;
			Later.Name = "LaterType";
			Later.ModulePath = "main.vs";
			Later.bExported = true;
			Prog.Structs.push_back(std::move(Later));
			if (!Expect(!VerifyParserLookupProof(UnresolvedProof, &Prog, "main.vs", EmptyVisible, EmptyHosts, true),
			        "J3h previously unresolved name becoming visible invalidates proof"))
			{
				return false;
			}
		}

		// (i) Double-layer const preservation
		{
			auto Prog = ParseSource("export class HandleObj {};", "main.vs");
			if (!Expect(Prog != nullptr, "J3i fixture parses")) return false;
			const auto CaptureSig = [&](const std::string& TypeSpelling)
			{
				FScopedTypeUse Use;
				Use.Name = TypeSpelling;
				Use.ContextModule = "main.vs";
				return CaptureScopedTypeUseProof(Use, nullptr, *Prog, "main.vs", EmptyHosts);
			};
			const auto PPlain = CaptureSig("HandleObj");
			const auto PLead = CaptureSig("const HandleObj");
			const auto PTrail = CaptureSig("HandleObj const");
			const auto PBoth = CaptureSig("const HandleObj const");
			if (!Expect(PPlain.bValid && PLead.bValid && PTrail.bValid && PBoth.bValid,
			        "J3i all double-const forms capture cleanly"))
			{
				return false;
			}
			if (!Expect(PPlain.ResolutionSignature != PLead.ResolutionSignature &&
			        PLead.ResolutionSignature != PTrail.ResolutionSignature &&
			        PTrail.ResolutionSignature != PBoth.ResolutionSignature &&
			        PPlain.ResolutionSignature != PBoth.ResolutionSignature,
			        "J3i double-layer const signatures are all distinct"))
			{
				return false;
			}
		}

		return true;
	}

	// =========================================================================
	// J3.2: Unknown shell, cyclic alias, value/pack args, depth budget, missing context
	//       -> abandon reuse cleanly without turning valid syntax into errors
	// =========================================================================
	bool TestJ3SafeFallbackWithoutFalseErrors()
	{
		const std::unordered_set<std::string> EmptyHosts;

		// (a) Unknown shell
		{
			FProgram Prog;
			FScopedTypeUse Use;
			Use.Name = "UnknownShell<int>";
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
			if (!Expect(!Proof.bValid && !VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3.2a unknown shell abandons reuse cleanly"))
			{
				return false;
			}
		}

		// (b) Cyclic alias
		{
			FProgram Prog;
			FTypeAliasDecl A;
			A.Name = "CycleA";
			A.TypeName = "CycleB";
			A.ModulePath = "main.vs";
			A.Scope.Id = "main.vs/CycleA";
			FTypeAliasDecl B;
			B.Name = "CycleB";
			B.TypeName = "CycleA";
			B.ModulePath = "main.vs";
			B.Scope.Id = "main.vs/CycleB";
			Prog.TypeAliases.push_back(A);
			Prog.TypeAliases.push_back(B);

			FScopedTypeUse Use;
			Use.Name = "CycleA";
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
			if (!Expect(!Proof.bValid && !VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3.2b cyclic alias abandons reuse cleanly without infinite recursion"))
			{
				return false;
			}
		}

		// (c) Value arguments and parameter packs
		{
			FProgram Prog;
			FStructDecl Matrix;
			Matrix.Name = "Matrix";
			Matrix.ModulePath = "main.vs";
			Matrix.Scope.Id = "main.vs/Matrix";
			FTemplateParameter Tp;
			Tp.Name = "T";
			Tp.Kind = ETemplateParameterKind::Type;
			FTemplateParameter Vp;
			Vp.Name = "N";
			Vp.Kind = ETemplateParameterKind::Value;
			Vp.ValueTypeName = "int";
			Matrix.TemplateParameters.Assign({Tp, Vp});
			Matrix.TypeParams = {"T", "N"};
			Prog.Structs.push_back(std::move(Matrix));

			FStructDecl Tuple;
			Tuple.Name = "Tuple";
			Tuple.ModulePath = "main.vs";
			Tuple.Scope.Id = "main.vs/Tuple";
			FTemplateParameter Pack;
			Pack.Name = "Ts";
			Pack.Kind = ETemplateParameterKind::Type;
			Pack.bIsParameterPack = true;
			Tuple.TemplateParameters.Assign({Pack});
			Tuple.TypeParams = {"Ts"};
			Prog.Structs.push_back(std::move(Tuple));

			auto Ctx = std::make_shared<FDeferredSyntax>();
			Ctx->ModulePath = "main.vs";
			Ctx->CallableTemplateParameters.Assign({Tp, Vp, Pack});

			// Provable: Matrix<T, N>, Matrix<int, 4>, int[N], Tuple<Ts...>, Tuple<optional<Ts>...>
			for (const char* GoodType : {"Matrix<T, N>", "Matrix<int, 4>", "int[N]", "Tuple<Ts...>", "Tuple<optional<Ts>...>"})
			{
				FScopedTypeUse Use;
				Use.Name = GoodType;
				Use.Context = Ctx;
				const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
				if (!Expect(Proof.bValid && VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
				        GoodType))
				{
					std::cerr << "  Failed provable value/pack type: " << GoodType << "\n";
					return false;
				}
			}

			// Conservative fallback: complex value expr Matrix<int, N + 1>, unexpanded pack Tuple<Ts>, invalid pack int...
			for (const char* FallbackType : {"Matrix<int, N + 1>", "Tuple<Ts>", "Tuple<int...>"})
			{
				FScopedTypeUse Use;
				Use.Name = FallbackType;
				Use.Context = Ctx;
				const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
				if (!Expect(!Proof.bValid && !VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
				        FallbackType))
				{
					std::cerr << "  Expected conservative fallback for: " << FallbackType << "\n";
					return false;
				}
			}
		}

		// (d) Exceeding depth budget (> 32) abandons reuse cleanly, and valid syntax still compiles
		{
			FProgram Prog;
			std::string DeepType = "int";
			for (int I = 0; I < 36; ++I)
			{
				DeepType = "array<" + DeepType + ">";
			}
			FScopedTypeUse Use;
			Use.Name = DeepType;
			Use.ContextModule = "main.vs";
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, "main.vs", EmptyHosts);
			if (!Expect(!Proof.bValid && !VerifyScopedTypeUseProof(Proof, Prog, "main.vs", EmptyHosts),
			        "J3.2d depth > 32 abandons reuse cleanly"))
			{
				return false;
			}

			// Verify end-to-end that a valid deeply nested type (within compiler limits, e.g. 18 levels of optional/array)
			// still prepares and compiles cleanly even if a session is active.
			std::string ValidDeep = "int";
			for (int I = 0; I < 12; ++I)
			{
				ValidDeep = "array<" + ValidDeep + ">";
			}
			const std::string DeepSource = "int main() { " + ValidDeep + " x = " + ValidDeep + "(); return 0; }";
			auto Session = std::make_shared<FModuleAnalysisSession>();
			FModuleAnalysisScope Scope(Session);
			VeroScriptModuleLoader Loader("deep.vs");
			auto DeepProg = Loader.LoadSourceModule(DeepSource, "deep.vs");
			auto Prep = DeepProg ? VeroScriptProgramPreparation::Prepare(std::move(DeepProg)) : FProgramPreparationResult{};
			if (!Expect(Prep.Succeeded(),
			        "J3.2d valid nested type prepares without false errors"))
			{
				return false;
			}
		}

		// (e) Insufficient context (null Context, empty ModulePath, empty FileLabel)
		{
			FProgram Prog;
			FScopedTypeUse Use;
			Use.Name = "optional<int>";
			const auto Scope = CaptureScopedTypeUseScope(Use, nullptr);
			const auto Proof = CaptureScopedTypeUseProof(Use, nullptr, Prog, {}, EmptyHosts);
			if (!Expect(!Scope.bValid && !Proof.bValid && !VerifyScopedTypeUseProof(Proof, Prog, {}, EmptyHosts),
			        "J3.2e insufficient context abandons reuse cleanly"))
			{
				return false;
			}
		}

		return true;
	}
} // namespace

int main()
{
	if (!TestJ2CompoundTypesRepeatedPrepareReuse()) return 1;
	if (!TestJ2SharedLookupIndexGenerations()) return 1;
	if (!TestJ3StrictInvalidation()) return 1;
	if (!TestJ3SafeFallbackWithoutFalseErrors()) return 1;
	std::cout << "VeroScript081Up02Tests passed.\n";
	return 0;
}
