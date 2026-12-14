// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptBytecode.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompiler.h"
#include "Compiler/VeroScriptEmissionCache.h"
#include "VeroScriptLexer.h"
#include "VeroScriptParser.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptVm.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace VeroScript
{
	struct FUp03LayoutIndexTestAccess
	{
		static void SetModule(VeroScriptCompiler& Compiler, std::unique_ptr<FBytecodeModule> Module)
		{
			Compiler.Module = std::move(Module);
			Compiler.LayoutFingerprintIndex.reset();
			Compiler.LayoutMutationGeneration = 0;
			Compiler.LayoutAndMethodIndexStats = {};
		}

		static FBytecodeModule& Module(VeroScriptCompiler& Compiler)
		{
			return *Compiler.Module;
		}

		static std::uint64_t HotFingerprint(const VeroScriptCompiler& Compiler, const std::uint16_t TypeIndex)
		{
			return Compiler.ComputeTypeLayoutFingerprint(TypeIndex);
		}

		static std::uint64_t ColdFingerprint(const VeroScriptCompiler& Compiler, const std::uint16_t TypeIndex)
		{
			return Compiler.ComputeTypeLayoutFingerprintUncached(TypeIndex);
		}

		static void EnsureIndex(const VeroScriptCompiler& Compiler)
		{
			Compiler.EnsureLayoutFingerprintIndex();
		}

		static void NotifyTypeMutated(VeroScriptCompiler& Compiler, const std::uint16_t TypeIndex)
		{
			Compiler.NotifyTypeLayoutMutated(TypeIndex);
		}

		static void NotifyInterfaceMutated(VeroScriptCompiler& Compiler, const std::uint16_t InterfaceIndex)
		{
			Compiler.NotifyInterfaceLayoutMutated(InterfaceIndex);
		}

		static void NotifyFunctionMutated(VeroScriptCompiler& Compiler, const std::size_t FunctionIndex)
		{
			Compiler.NotifyFunctionLayoutMutated(FunctionIndex);
		}

		static void Invalidate(VeroScriptCompiler& Compiler)
		{
			Compiler.InvalidateLayoutIndex();
		}

		static std::size_t ValidatedMethodCacheSize(const VeroScriptCompiler& Compiler)
		{
			return Compiler.ValidatedMethodMetadataCache.size();
		}
	};
} // namespace VeroScript

namespace
{
	using namespace VeroScript;

	bool Expect(const bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "FAIL: " << Message << '\n';
		}
		return Condition;
	}

	bool AssertAllHotEqualCold(const VeroScriptCompiler& Compiler, const char* Phase)
	{
		const auto& Mod = FUp03LayoutIndexTestAccess::Module(const_cast<VeroScriptCompiler&>(Compiler));
		for (std::size_t I = 0; I < Mod.Types.size(); ++I)
		{
			const std::uint64_t Hot = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, static_cast<std::uint16_t>(I));
			const std::uint64_t Cold = FUp03LayoutIndexTestAccess::ColdFingerprint(Compiler, static_cast<std::uint16_t>(I));
			if (Hot != Cold)
			{
				std::cerr << "FAIL [" << Phase << "]: layout fingerprint mismatch for type #" << I
				          << " (" << Mod.Types[I].Name << ") hot=" << Hot << " cold=" << Cold << '\n';
				return false;
			}
		}
		return true;
	}

	FBytecodeFieldDesc MakeField(const char* Name, const char* TypeName)
	{
		FBytecodeFieldDesc Field;
		Field.Name = Name;
		Field.TypeName = TypeName;
		Field.DeclaredTypeName = TypeName;
		return Field;
	}

	FBytecodeFunction MakeMethod(
	    const char* Name,
	    const std::uint16_t OwnerIdx,
	    const bool bIsVirtual,
	    const char* ClosureType = "fn()->int")
	{
		FBytecodeFunction Fn;
		Fn.Name = Name;
		Fn.ClosureTypeName = ClosureType;
		Fn.bIsMethod = true;
		Fn.bIsVirtual = bIsVirtual;
		Fn.OwnerTypeIndex = OwnerIdx;
		return Fn;
	}

	FBytecodeFunction MakeClosure(const char* Name)
	{
		FBytecodeFunction Fn;
		Fn.Name = Name;
		Fn.ClosureTypeName = "fn(int)->int";
		Fn.bIsMethod = false;
		Fn.bIsVirtual = false;
		Fn.OwnerTypeIndex = 0;
		return Fn;
	}

	bool TestLayoutIncrementalWatermarkAndPropagation()
	{
		auto Mod = std::make_unique<FBytecodeModule>();

		// Interfaces: IfaceBase (0), IfaceSub (1) : IfaceBase
		FBytecodeInterfaceDesc IfaceBase;
		IfaceBase.Name = "IfaceBase";
		IfaceBase.Fields.push_back(MakeField("tag", "int"));
		Mod->Interfaces.push_back(std::move(IfaceBase));

		FBytecodeInterfaceDesc IfaceSub;
		IfaceSub.Name = "IfaceSub";
		IfaceSub.BaseInterfaceIndices.push_back(0);
		Mod->Interfaces.push_back(std::move(IfaceSub));

		// Types: Base (0), Derived (1) : Base, GrandDerived (2) : Derived, Unrelated (3)
		FBytecodeTypeDesc Base;
		Base.Name = "Base";
		Base.Fields.push_back(MakeField("a", "int"));
		Base.Fields.push_back(MakeField("b", "int"));
		Base.ImplementedInterfaceIndices.push_back(1);
		Mod->Types.push_back(std::move(Base));

		FBytecodeTypeDesc Derived;
		Derived.Name = "Derived";
		Derived.BaseTypeIndices.push_back(0);
		Derived.Fields.push_back(MakeField("c", "int"));
		Mod->Types.push_back(std::move(Derived));

		FBytecodeTypeDesc GrandDerived;
		GrandDerived.Name = "GrandDerived";
		GrandDerived.BaseTypeIndices.push_back(1);
		GrandDerived.Fields.push_back(MakeField("d", "int"));
		Mod->Types.push_back(std::move(GrandDerived));

		FBytecodeTypeDesc Unrelated;
		Unrelated.Name = "Unrelated";
		Unrelated.Fields.push_back(MakeField("u", "int"));
		Mod->Types.push_back(std::move(Unrelated));

		// Initial functions: 1 virtual on Base, 1 virtual override on Derived, 1 free function
		Mod->Functions.push_back(MakeMethod("Base::Ping()", 0, true));
		Mod->Functions.push_back(MakeMethod("Derived::Ping()", 1, true));
		Mod->Functions.push_back(MakeClosure("main"));

		VeroScriptCompiler Compiler;
		FUp03LayoutIndexTestAccess::SetModule(Compiler, std::move(Mod));
		FUp03LayoutIndexTestAccess::EnsureIndex(Compiler);

		if (!AssertAllHotEqualCold(Compiler, "initial"))
		{
			return false;
		}
		auto Stats0 = Compiler.GetLayoutAndMethodIndexStats();
		if (!Expect(Stats0.LayoutFullRebuilds == 1, "initial build triggers exactly 1 full rebuild"))
		{
			return false;
		}

		const std::uint64_t BaseFp0 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		const std::uint64_t DerivedFp0 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 1);
		const std::uint64_t GrandFp0 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 2);
		const std::uint64_t UnrelatedFp0 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 3);

		// 1. Append ordinary non-virtual method -> must scan ONLY 1 new slot, 0 rebuilds, 0 dirty types.
		FUp03LayoutIndexTestAccess::Module(Compiler).Functions.push_back(MakeMethod("Base::Helper()", 0, false));
		if (!AssertAllHotEqualCold(Compiler, "append_ordinary_method"))
		{
			return false;
		}
		auto Stats1 = Compiler.GetLayoutAndMethodIndexStats();
		if (!Expect(Stats1.LayoutFullRebuilds == 1, "ordinary method append must NOT trigger full rebuild") ||
		    !Expect(Stats1.LayoutIncrementalSyncs == 1, "ordinary method append uses incremental sync") ||
		    !Expect(Stats1.LayoutIncrementalFunctionSlotsScanned == 1, "ordinary method append scans only 1 new slot") ||
		    !Expect(Stats1.LayoutDirtyTypesRecomputed == 0, "ordinary method append marks 0 types dirty") ||
		    !Expect(Stats1.LayoutDerivedTypesPropagated == 0, "ordinary method append propagates to 0 derived types") ||
		    !Expect(FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0) == BaseFp0, "ordinary method preserves Base fp") ||
		    !Expect(FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 1) == DerivedFp0, "ordinary method preserves Derived fp"))
		{
			return false;
		}

		// 2. Append closure -> must scan ONLY 1 new slot, 0 rebuilds, 0 dirty types, unrelated layouts untouched.
		FUp03LayoutIndexTestAccess::Module(Compiler).Functions.push_back(MakeClosure("__lambda_0"));
		if (!AssertAllHotEqualCold(Compiler, "append_closure"))
		{
			return false;
		}
		auto Stats2 = Compiler.GetLayoutAndMethodIndexStats();
		if (!Expect(Stats2.LayoutFullRebuilds == 1, "closure append must NOT trigger full rebuild") ||
		    !Expect(Stats2.LayoutIncrementalSyncs == 2, "closure append uses incremental sync") ||
		    !Expect(Stats2.LayoutIncrementalFunctionSlotsScanned == 2, "closure append scans only 1 additional slot") ||
		    !Expect(Stats2.LayoutDirtyTypesRecomputed == 0, "closure append invalidates 0 types") ||
		    !Expect(FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 3) == UnrelatedFp0, "closure preserves Unrelated fp"))
		{
			return false;
		}

		// 3. Mutate base field -> Base, Derived, GrandDerived update; Unrelated unchanged; still 1 full rebuild.
		FUp03LayoutIndexTestAccess::Module(Compiler).Types[0].Fields.push_back(MakeField("extra", "double"));
		FUp03LayoutIndexTestAccess::NotifyTypeMutated(Compiler, 0);
		if (!AssertAllHotEqualCold(Compiler, "mutate_base_field"))
		{
			return false;
		}
		auto Stats3 = Compiler.GetLayoutAndMethodIndexStats();
		const std::uint64_t BaseFp3 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		const std::uint64_t DerivedFp3 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 1);
		const std::uint64_t GrandFp3 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 2);
		const std::uint64_t UnrelatedFp3 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 3);
		if (!Expect(Stats3.LayoutFullRebuilds == 1, "base field mutation uses incremental propagation") ||
		    !Expect(Stats3.LayoutDirtyTypesRecomputed == 1, "only Base own layout recomputed") ||
		    !Expect(Stats3.LayoutDerivedTypesPropagated == 2, "propagated to Derived and GrandDerived") ||
		    !Expect(BaseFp3 != BaseFp0, "Base fp changed after field add") ||
		    !Expect(DerivedFp3 != DerivedFp0, "Derived fp changed via base propagation") ||
		    !Expect(GrandFp3 != GrandFp0, "GrandDerived fp changed via transitive base propagation") ||
		    !Expect(UnrelatedFp3 == UnrelatedFp0, "Unrelated fp unchanged after base field add"))
		{
			return false;
		}

		// 4. Mutate IfaceBase -> propagates through IfaceSub -> Base -> Derived -> GrandDerived; Unrelated unchanged.
		FUp03LayoutIndexTestAccess::Module(Compiler).Interfaces[0].Fields.push_back(MakeField("tag2", "str"));
		FUp03LayoutIndexTestAccess::NotifyInterfaceMutated(Compiler, 0);
		if (!AssertAllHotEqualCold(Compiler, "mutate_interface"))
		{
			return false;
		}
		const std::uint64_t BaseFp4 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		const std::uint64_t DerivedFp4 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 1);
		const std::uint64_t GrandFp4 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 2);
		const std::uint64_t UnrelatedFp4 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 3);
		if (!Expect(BaseFp4 != BaseFp3, "Base fp changed after base interface mutation") ||
		    !Expect(DerivedFp4 != DerivedFp3, "Derived fp changed after base interface mutation") ||
		    !Expect(GrandFp4 != GrandFp3, "GrandDerived fp changed after base interface mutation") ||
		    !Expect(UnrelatedFp4 == UnrelatedFp0, "Unrelated fp unchanged after interface mutation"))
		{
			return false;
		}

		// 5. Append virtual method to Base -> scans 1 new slot, updates Base/Derived/GrandDerived, Unrelated unchanged.
		const auto BeforeVirtualSlots = Compiler.GetLayoutAndMethodIndexStats().LayoutIncrementalFunctionSlotsScanned;
		FUp03LayoutIndexTestAccess::Module(Compiler).Functions.push_back(MakeMethod("Base::V2()", 0, true));
		if (!AssertAllHotEqualCold(Compiler, "append_virtual_method"))
		{
			return false;
		}
		auto Stats5 = Compiler.GetLayoutAndMethodIndexStats();
		const std::uint64_t BaseFp5 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		const std::uint64_t DerivedFp5 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 1);
		const std::uint64_t GrandFp5 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 2);
		if (!Expect(Stats5.LayoutFullRebuilds == 1, "virtual method append does not full-rebuild") ||
		    !Expect(Stats5.LayoutIncrementalFunctionSlotsScanned == BeforeVirtualSlots + 1, "virtual append scans 1 slot") ||
		    !Expect(BaseFp5 != BaseFp4, "Base fp changed after virtual append") ||
		    !Expect(DerivedFp5 != DerivedFp4, "Derived fp changed after Base virtual append") ||
		    !Expect(GrandFp5 != GrandFp4, "GrandDerived fp changed after Base virtual append") ||
		    !Expect(FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 3) == UnrelatedFp0, "Unrelated fp still unchanged"))
		{
			return false;
		}

		// 6. Reorder fields on Base -> must update Base, Derived, GrandDerived.
		std::swap(
		    FUp03LayoutIndexTestAccess::Module(Compiler).Types[0].Fields[0],
		    FUp03LayoutIndexTestAccess::Module(Compiler).Types[0].Fields[1]);
		FUp03LayoutIndexTestAccess::NotifyTypeMutated(Compiler, 0);
		if (!AssertAllHotEqualCold(Compiler, "reorder_base_fields"))
		{
			return false;
		}
		const std::uint64_t BaseFp6 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		const std::uint64_t DerivedFp6 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 1);
		const std::uint64_t GrandFp6 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 2);
		if (!Expect(BaseFp6 != BaseFp5 && DerivedFp6 != DerivedFp5 && GrandFp6 != GrandFp5,
		        "field reorder updates Base, Derived, and GrandDerived"))
		{
			return false;
		}

		// 7. Equal-length field type replacement ("int" -> "str", same 3 bytes, same table sizes!).
		FUp03LayoutIndexTestAccess::Module(Compiler).Types[0].Fields[0].TypeName = "str";
		FUp03LayoutIndexTestAccess::NotifyTypeMutated(Compiler, 0);
		if (!AssertAllHotEqualCold(Compiler, "equal_length_type_replace"))
		{
			return false;
		}
		const std::uint64_t BaseFp7 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		const std::uint64_t DerivedFp7 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 1);
		const std::uint64_t GrandFp7 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 2);
		if (!Expect(BaseFp7 != BaseFp6, "equal-length field type replacement updates Base") ||
		    !Expect(DerivedFp7 != DerivedFp6, "equal-length field type replacement propagates to Derived") ||
		    !Expect(GrandFp7 != GrandFp6, "equal-length field type replacement propagates to GrandDerived"))
		{
			return false;
		}

		// 8. Rollback & shrink (shrink Functions without explicit Invalidate -> auto shrink rebuild).
		const std::size_t CountBeforeShrink = FUp03LayoutIndexTestAccess::Module(Compiler).Functions.size();
		FUp03LayoutIndexTestAccess::Module(Compiler).Functions.pop_back(); // removes Base::V2()
		if (!AssertAllHotEqualCold(Compiler, "shrink_functions"))
		{
			return false;
		}
		auto Stats8 = Compiler.GetLayoutAndMethodIndexStats();
		const std::uint64_t BaseFp8 = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		if (!Expect(Stats8.LayoutShrinkRebuilds == 1, "shrink triggers LayoutShrinkRebuilds") ||
		    !Expect(Stats8.LayoutFullRebuilds == 2, "shrink triggers full rebuild") ||
		    !Expect(BaseFp8 != BaseFp7, "shrunk virtual slot is no longer present in Base fp"))
		{
			return false;
		}

		// 9. Rollback + re-push back to exact same count with generation guard -> must NOT serve stale slot!
		FUp03LayoutIndexTestAccess::Module(Compiler).Functions.push_back(MakeMethod("Base::V3()", 0, true));
		if (!AssertAllHotEqualCold(Compiler, "append_v3"))
		{
			return false;
		}
		const std::uint64_t BaseFp9a = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		// Simulate transaction rollback + replacement returning to exact CountBeforeShrink:
		FUp03LayoutIndexTestAccess::Module(Compiler).Functions.pop_back();
		FUp03LayoutIndexTestAccess::Invalidate(Compiler);
		FUp03LayoutIndexTestAccess::Module(Compiler).Functions.push_back(MakeMethod("Base::V4()", 0, true));
		if (!Expect(FUp03LayoutIndexTestAccess::Module(Compiler).Functions.size() == CountBeforeShrink,
		        "function count returned to exact same size after rollback+replacement") ||
		    !AssertAllHotEqualCold(Compiler, "rollback_same_size_replacement"))
		{
			return false;
		}
		auto Stats9 = Compiler.GetLayoutAndMethodIndexStats();
		const std::uint64_t BaseFp9b = FUp03LayoutIndexTestAccess::HotFingerprint(Compiler, 0);
		if (!Expect(Stats9.LayoutGenerationInvalidations >= 1, "generation guard invalidation recorded") ||
		    !Expect(Stats9.LayoutFullRebuilds == 3, "generation guard triggers full rebuild even at equal count") ||
		    !Expect(BaseFp9b != BaseFp9a, "replaced virtual method produces distinct fingerprint"))
		{
			return false;
		}

		return true;
	}

	bool CompareModulesLayoutAndSignatures(
	    const FBytecodeModule& Cold,
	    const FBytecodeModule& Hot,
	    const char* Label)
	{
		if (!Expect(Cold.Types.size() == Hot.Types.size(), Label))
		{
			std::cerr << "  type count mismatch: cold=" << Cold.Types.size() << " hot=" << Hot.Types.size() << '\n';
			return false;
		}
		for (std::size_t I = 0; I < Cold.Types.size(); ++I)
		{
			const auto& A = Cold.Types[I];
			const auto& B = Hot.Types[I];
			if (A.Name != B.Name || A.Kind != B.Kind || A.BaseTypeIndices != B.BaseTypeIndices ||
			    A.ImplementedInterfaceIndices != B.ImplementedInterfaceIndices ||
			    A.Fields.size() != B.Fields.size())
			{
				std::cerr << "FAIL [" << Label << "]: type #" << I << " mismatch: " << A.Name << " vs " << B.Name << '\n';
				return false;
			}
			for (std::size_t F = 0; F < A.Fields.size(); ++F)
			{
				if (A.Fields[F].Name != B.Fields[F].Name || A.Fields[F].TypeName != B.Fields[F].TypeName)
				{
					std::cerr << "FAIL [" << Label << "]: field mismatch on " << A.Name << "." << A.Fields[F].Name << '\n';
					return false;
				}
			}
		}

		if (!Expect(Cold.Functions.size() == Hot.Functions.size(), Label))
		{
			std::cerr << "  function count mismatch: cold=" << Cold.Functions.size() << " hot=" << Hot.Functions.size() << '\n';
			return false;
		}
		for (std::size_t I = 0; I < Cold.Functions.size(); ++I)
		{
			const auto& A = Cold.Functions[I];
			const auto& B = Hot.Functions[I];
			if (A.Name != B.Name ||
			    A.bIsMethod != B.bIsMethod ||
			    A.bIsVirtual != B.bIsVirtual ||
			    A.bIsConstMethod != B.bIsConstMethod ||
			    A.OwnerTypeIndex != B.OwnerTypeIndex ||
			    A.ClosureTypeName != B.ClosureTypeName ||
			    A.ParamFlags != B.ParamFlags ||
			    A.Code != B.Code)
			{
				std::cerr << "FAIL [" << Label << "]: function #" << I << " mismatch: " << A.Name << " vs " << B.Name << '\n';
				return false;
			}
		}
		return true;
	}

	bool CompileAndRun(
	    const std::string& Source,
	    const bool bHot,
	    std::unique_ptr<FBytecodeModule>& OutModule,
	    VeroScriptCompiler::FLayoutAndMethodIndexStats& OutStats,
	    std::string& OutStdout,
	    VeroScriptCompiler* ReusableCompiler = nullptr,
	    std::shared_ptr<FCompileEmissionCache> EmissionCache = nullptr)
	{
		VeroScriptLexer Lexer(Source, "up03.vs");
		const auto& Tokens = Lexer.Tokenize();
		if (Lexer.HasError())
		{
			std::cerr << "Lexer error\n";
			return false;
		}
		VeroScriptParser Parser(Tokens, "up03.vs");
		auto Program = Parser.ParseProgram();
		if (!Program || Parser.HasError())
		{
			std::cerr << "Parser error at line " << Parser.GetError().Location.Line
			          << ":" << Parser.GetError().Location.Column
			          << ": " << Parser.GetError().Message << '\n';
			return false;
		}

		VeroScriptCompiler LocalCompiler;
		VeroScriptCompiler& Compiler = ReusableCompiler ? *ReusableCompiler : LocalCompiler;
		Compiler.SetEnableIncrementalLayoutIndex(bHot);
		Compiler.SetEnableMethodMetadataCache(bHot);

		std::unique_ptr<FCompileEmissionScope> EmissionScope;
		if (EmissionCache)
		{
			EmissionScope = std::make_unique<FCompileEmissionScope>(std::move(EmissionCache));
		}

		OutModule = Compiler.Compile(*Program);
		if (!OutModule || Compiler.HasError())
		{
			std::cerr << "Compile error: " << Compiler.GetError().Message << '\n';
			return false;
		}
		OutStats = Compiler.GetLayoutAndMethodIndexStats();
		if (!Expect(FUp03LayoutIndexTestAccess::ValidatedMethodCacheSize(Compiler) == 0,
		        "method metadata cache must be cleared upon Compile exit"))
		{
			return false;
		}

		std::ostringstream Capture;
		std::istringstream In;
		std::ostringstream Errors;
		VeroScriptVm Vm(Capture, In, Errors);
		VeroScript::Test::Configure(Vm);
		if (!Vm.Execute(*OutModule, ERunMode::Script))
		{
			std::cerr << "VM error: " << Vm.GetError().Message << '\n';
			return false;
		}
		OutStdout = Capture.str();
		return true;
	}

	bool TestColdVsHotCompileAndDispatchEquivalence()
	{
		const std::string Source = R"vs(
interface IBase {
    virtual int score() const = 0;
}

interface ISub : IBase {
    virtual int bonus() const = 0;
}

struct Metric {
public:
    int base = 3;
    int compute(int x) const { return base + x; }
    int compute(int x, int y) const { return base + x * y; }
}

class Base : public ISub {
public:
    int a = 10;
    virtual int score() const override { return a; }
    virtual int bonus() const override { return 1; }
    int helper(int x) const { return a + x; }
}

class Derived : public Base {
public:
    int b = 20;
    int score() const override { return a + b; }
    int bonus() const override { return 2; }
    int withClosure(int k) const {
        auto addK = [k](int v) -> int { return v + k; };
        return addK(score() + bonus());
    }
}

class GrandDerived : public Derived {
public:
    int c = 30;
    int score() const override final { return a + b + c; }
}

int main() {
    Metric m = Metric();
    Base b = Base();
    Derived d = Derived();
    GrandDerived g = GrandDerived();
    Base rb = d;
    Base rg = g;
    print(m.compute(4));
    print(m.compute(4, 5));
    print(b.score());
    print(b.helper(7));
    print(rb.score());
    print(rg.score());
    print(d.withClosure(5));
    return 0;
}
)vs";

		std::unique_ptr<FBytecodeModule> ColdMod;
		std::unique_ptr<FBytecodeModule> HotMod;
		VeroScriptCompiler::FLayoutAndMethodIndexStats ColdStats;
		VeroScriptCompiler::FLayoutAndMethodIndexStats HotStats;
		std::string ColdOut;
		std::string HotOut;

		auto ColdCache = std::make_shared<FCompileEmissionCache>();
		auto HotCache = std::make_shared<FCompileEmissionCache>();

		if (!CompileAndRun(Source, false, ColdMod, ColdStats, ColdOut, nullptr, ColdCache) ||
		    !CompileAndRun(Source, true, HotMod, HotStats, HotOut, nullptr, HotCache))
		{
			return false;
		}

		if (!CompareModulesLayoutAndSignatures(*ColdMod, *HotMod, "cold_vs_hot_dispatch") ||
		    !Expect(ColdOut == HotOut, "cold and hot VM dispatch outputs must be 100% identical") ||
		    !Expect(HotStats.MethodMetadataStubRecords > 0, "hot compile records stub-validated method metadata") ||
		    !Expect(HotStats.MethodMetadataLinkageHits > 0, "hot compile reuses method linkage & virtual metadata") ||
		    !Expect(ColdStats.MethodMetadataLinkageHits == 0, "cold compile has 0 method metadata hits") ||
		    !Expect(ColdStats.MethodParamCanonHits == 0, "cold compile has 0 param canon hits"))
		{
			return false;
		}

		// Verify single-Compile scope isolation when reusing the same VeroScriptCompiler instance.
		VeroScriptCompiler SharedCompiler;
		const std::string ProgramA = R"vs(
class Item {
public:
    virtual int tag(int x) const { return x + 1; }
}
int main() {
    Item i = Item();
    print(i.tag(10));
    return 0;
}
)vs";
		const std::string ProgramB = R"vs(
class Item {
public:
    int tag(string s) const { return 99; }
}
int main() {
    Item i = Item();
    print(i.tag("hi"));
    return 0;
}
)vs";
		std::unique_ptr<FBytecodeModule> ModA;
		std::unique_ptr<FBytecodeModule> ModB;
		VeroScriptCompiler::FLayoutAndMethodIndexStats StatsA;
		VeroScriptCompiler::FLayoutAndMethodIndexStats StatsB;
		std::string OutA;
		std::string OutB;
		if (!CompileAndRun(ProgramA, true, ModA, StatsA, OutA, &SharedCompiler) ||
		    !CompileAndRun(ProgramB, true, ModB, StatsB, OutB, &SharedCompiler))
		{
			return false;
		}
		if (!Expect(OutA == "11\n", "ProgramA output") ||
		    !Expect(OutB == "99\n", "ProgramB output after compiler reuse must not leak ProgramA metadata"))
		{
			return false;
		}

		return true;
	}

	bool TestGenericBindingIsolationColdVsHot()
	{
		const std::string Source = R"vs(
class Box<T> {
public:
    T value;
    Box(T v) { value = v; }
    T get() const { return value; }
    T echo(T x) const { return x; }
    template<typename U>
    U forward(U u) const { return u; }
}

struct PairBox<T, U> {
public:
    T first;
    U second;
    T getFirst() const { return first; }
    U getSecond() const { return second; }
}

class NonGeneric {
public:
    virtual int id(int x) const { return x * 2; }
}

int main() {
    Box<int> bi = Box<int>(42);
    Box<string> bs = Box<string>("ok");
    Box<double> bd = Box<double>(3.5);
    PairBox<int, string> p1 = PairBox<int, string>();
    p1.first = 7;
    p1.second = "seven";
    PairBox<string, int> p2 = PairBox<string, int>();
    p2.first = "eight";
    p2.second = 8;
    NonGeneric ng = NonGeneric();
    print(bi.get());
    print(bi.echo(5));
    print(bi.forward<string>("fwd"));
    print(bs.get());
    print(bs.echo("yes"));
    print(bs.forward<int>(123));
    print(bd.get());
    print(p1.getFirst());
    print(p1.getSecond());
    print(p2.getFirst());
    print(p2.getSecond());
    print(ng.id(9));
    return 0;
}
)vs";

		std::unique_ptr<FBytecodeModule> ColdMod;
		std::unique_ptr<FBytecodeModule> HotMod;
		VeroScriptCompiler::FLayoutAndMethodIndexStats ColdStats;
		VeroScriptCompiler::FLayoutAndMethodIndexStats HotStats;
		std::string ColdOut;
		std::string HotOut;

		if (!CompileAndRun(Source, false, ColdMod, ColdStats, ColdOut) ||
		    !CompileAndRun(Source, true, HotMod, HotStats, HotOut))
		{
			return false;
		}

		if (!CompareModulesLayoutAndSignatures(*ColdMod, *HotMod, "generic_binding_isolation") ||
		    !Expect(ColdOut == HotOut, "generic cold vs hot outputs must match 100%") ||
		    !Expect(HotStats.MethodMetadataNonEmptyBindingBypasses > 0,
		        "non-empty generic bindings must bypass method metadata cache") ||
		    !Expect(HotStats.MethodMetadataLinkageHits > 0,
		        "non-generic methods in same program still reuse method metadata"))
		{
			return false;
		}

		return true;
	}

	bool TestEmissionReplayDerivedLayoutInvalidation()
	{
		const std::string SourceV1 = R"vs(
class Base {
public:
    int payload = 10;
    virtual int value() const { return payload; }
}
class Derived : public Base {
public:
    int extra = 5;
    int sum() const { return value() + extra; }
}
int unrelated(int x) { return x + 100; }
int main() {
    Derived d = Derived();
    print(d.sum());
    print(unrelated(23));
    return 0;
}
)vs";

		// Equal-length field type replacement in Base: "int" -> "f64" (both 3 bytes!)
		const std::string SourceV2 = R"vs(
class Base {
public:
    double payload = 1.5;
    virtual int value() const { return 77; }
}
class Derived : public Base {
public:
    int extra = 5;
    int sum() const { return value() + extra; }
}
int unrelated(int x) { return x + 100; }
int main() {
    Derived d = Derived();
    print(d.sum());
    print(unrelated(23));
    return 0;
}
)vs";

		auto SharedCache = std::make_shared<FCompileEmissionCache>();
		std::unique_ptr<FBytecodeModule> ModV1;
		std::unique_ptr<FBytecodeModule> ModV2Hot;
		std::unique_ptr<FBytecodeModule> ModV2Cold;
		VeroScriptCompiler::FLayoutAndMethodIndexStats StatsV1;
		VeroScriptCompiler::FLayoutAndMethodIndexStats StatsV2Hot;
		VeroScriptCompiler::FLayoutAndMethodIndexStats StatsV2Cold;
		std::string OutV1;
		std::string OutV2Hot;
		std::string OutV2Cold;

		if (!CompileAndRun(SourceV1, true, ModV1, StatsV1, OutV1, nullptr, SharedCache) ||
		    !CompileAndRun(SourceV2, true, ModV2Hot, StatsV2Hot, OutV2Hot, nullptr, SharedCache) ||
		    !CompileAndRun(SourceV2, false, ModV2Cold, StatsV2Cold, OutV2Cold))
		{
			return false;
		}

		if (!Expect(OutV1 == "15\n123\n", "v1 output") ||
		    !Expect(OutV2Hot == "82\n123\n", "v2 hot output must reflect equal-length Base field change") ||
		    !Expect(OutV2Hot == OutV2Cold, "v2 hot and cold outputs must match 100%") ||
		    !CompareModulesLayoutAndSignatures(*ModV2Cold, *ModV2Hot, "emission_replay_v2"))
		{
			return false;
		}

		return true;
	}
} // namespace

int main()
{
	if (!TestLayoutIncrementalWatermarkAndPropagation())
	{
		return 1;
	}
	if (!TestColdVsHotCompileAndDispatchEquivalence())
	{
		return 1;
	}
	if (!TestGenericBindingIsolationColdVsHot())
	{
		return 1;
	}
	if (!TestEmissionReplayDerivedLayoutInvalidation())
	{
		return 1;
	}
	std::cout << "PASS: VeroScript081Up03Tests\n";
	return 0;
}
