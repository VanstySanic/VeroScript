// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestTemporaryDirectory.h"
#include "VeroScriptTestVm.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptCompile.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptJitBackend.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptPath.h"
#include "VeroScriptVersion.h"
#include "VeroScriptVm.h"

#include <atomic>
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
	std::shared_ptr<const IJitBackendFactory> GJitFactory;

	bool Expect(const bool Cond, const char* Label, const std::string& Detail = {})
	{
		if (!Cond)
		{
			std::cerr << "FAIL [" << Label << "]";
			if (!Detail.empty())
			{
				std::cerr << ": " << Detail;
			}
			std::cerr << '\n';
			++GFailures;
			return false;
		}
		return true;
	}

	struct FBackendOutcome
	{
		bool bCompiled = false;
		bool bExecuted = false;
		bool bExitRequested = false;
		int ExitCode = 0;
		std::string Output;
		std::string Error;
	};

	const char* BackendName(const EExecutionBackend Backend)
	{
		switch (Backend)
		{
		case EExecutionBackend::Vm: return "VM";
		case EExecutionBackend::Mixed: return "Mixed";
		case EExecutionBackend::Jit: return "JIT";
		}
		return "Unknown";
	}

	FBackendOutcome RunOnceOnBackend(
	    const std::string& Source,
	    const char* FileLabel,
	    const EExecutionBackend Backend,
	    const std::shared_ptr<const IHostBindingCatalog>& HostBindings = nullptr,
	    const std::vector<std::string_view>& StdlibPaths = {})
	{
		FBackendOutcome Outcome;
		FCompileOptions CompileOpts = Test::MakeCompileOptions();
		CompileOpts.Bindings = HostBindings.get();
		if (!StdlibPaths.empty())
		{
			CompileOpts.StdlibSearchPaths = StdlibPaths;
		}
#ifdef VEROSCRIPT_TEST_STDLIB
		else
		{
			CompileOpts.StdlibSearchPaths = {VEROSCRIPT_TEST_STDLIB};
		}
#endif

		const FCompileResult Compiled = VeroScriptCompile::CompileSource(Source, FileLabel, CompileOpts);
		if (!Compiled.bSuccess || !Compiled.Module)
		{
			Outcome.bCompiled = false;
			Outcome.Error = Compiled.Error.Message;
			return Outcome;
		}
		Outcome.bCompiled = true;

		std::ostringstream Out;
		std::istringstream In;
		std::ostringstream Err;
		VeroScriptVm Vm(Out, In, Err);
		Test::Configure(Vm);
		Vm.SetExecutionBackend(Backend);
		if (Backend != EExecutionBackend::Vm && GJitFactory)
		{
			std::string JitErr;
			if (!Vm.SetJitBackendFactory(GJitFactory, JitErr))
			{
				Outcome.bExecuted = false;
				Outcome.Error = "SetJitBackendFactory failed: " + JitErr;
				return Outcome;
			}
		}

		const auto* Natives = HostBindings ? &HostBindings->GetNativeFunctions() : nullptr;
		const bool bOk = Vm.Execute(*Compiled.Module, ERunMode::Script, {}, Natives);
		Outcome.bExecuted = bOk;
		std::int32_t ReqExit = 0;
		Outcome.bExitRequested = Vm.TryGetRequestedExitCode(ReqExit);
		Outcome.ExitCode = Outcome.bExitRequested ? static_cast<int>(ReqExit) : 0;
		Outcome.Output = Out.str();
		if (!bOk)
		{
			Outcome.Error = Vm.HasError() ? Vm.GetError().Message : Err.str();
		}
		return Outcome;
	}

	bool RunDifferentialExpectOutput(
	    const char* Label,
	    const std::string& Source,
	    const std::string& ExpectedOutput,
	    const int ExpectedExitCode = 0,
	    const std::shared_ptr<const IHostBindingCatalog>& HostBindings = nullptr)
	{
		std::vector<EExecutionBackend> Backends = {EExecutionBackend::Vm, EExecutionBackend::Mixed};
		if (GJitFactory)
		{
			Backends.push_back(EExecutionBackend::Jit);
		}

		FBackendOutcome VmBaseline;
		bool bAllOk = true;
		for (std::size_t i = 0; i < Backends.size(); ++i)
		{
			const EExecutionBackend B = Backends[i];
			const FBackendOutcome Res = RunOnceOnBackend(Source, Label, B, HostBindings);
			const std::string Tag = std::string(Label) + "/" + BackendName(B);
			if (!Expect(Res.bCompiled, Tag.c_str(), "compile failed: " + Res.Error))
			{
				bAllOk = false;
				continue;
			}
			if (!Expect(Res.bExecuted, Tag.c_str(), "execution failed: " + Res.Error))
			{
				bAllOk = false;
				continue;
			}
			if (!Expect(Res.ExitCode == ExpectedExitCode, Tag.c_str(),
			        "exit code mismatch: expected " + std::to_string(ExpectedExitCode) +
			            ", got " + std::to_string(Res.ExitCode)))
			{
				bAllOk = false;
			}
			if (!Expect(Res.Output == ExpectedOutput, Tag.c_str(),
			        "output mismatch:\n  expected: [" + ExpectedOutput + "]\n  got:      [" + Res.Output + "]"))
			{
				bAllOk = false;
			}
			if (i == 0)
			{
				VmBaseline = Res;
			}
			else
			{
				bAllOk &= Expect(
				    Res.Output == VmBaseline.Output &&
				        Res.ExitCode == VmBaseline.ExitCode &&
				        Res.bExitRequested == VmBaseline.bExitRequested,
				    (Tag + "_matches_VM").c_str(),
				    "diverged from VM baseline");
			}
		}
		return bAllOk;
	}

	bool RunDifferentialExpectRuntimeError(
	    const char* Label,
	    const std::string& Source,
	    const char* ExpectedErrorNeedle = nullptr)
	{
		std::vector<EExecutionBackend> Backends = {EExecutionBackend::Vm, EExecutionBackend::Mixed};
		if (GJitFactory)
		{
			Backends.push_back(EExecutionBackend::Jit);
		}
		bool bAllOk = true;
		for (const EExecutionBackend B : Backends)
		{
			const FBackendOutcome Res = RunOnceOnBackend(Source, Label, B);
			const std::string Tag = std::string(Label) + "/" + BackendName(B);
			bAllOk &= Expect(Res.bCompiled, Tag.c_str(), "expected compile success, got: " + Res.Error);
			bAllOk &= Expect(!Res.bExecuted, Tag.c_str(), "expected runtime error, but succeeded");
			if (ExpectedErrorNeedle && *ExpectedErrorNeedle)
			{
				bAllOk &= Expect(Res.Error.find(ExpectedErrorNeedle) != std::string::npos,
				    Tag.c_str(),
				    std::string("expected error containing '") + ExpectedErrorNeedle + "', got: " + Res.Error);
			}
		}
		return bAllOk;
	}

	bool ExpectCompileFail(
	    const char* Label,
	    const std::string& Source,
	    const char* ExpectedNeedle = nullptr)
	{
		FCompileOptions Opts = Test::MakeCompileOptions();
#ifdef VEROSCRIPT_TEST_STDLIB
		Opts.StdlibSearchPaths = {VEROSCRIPT_TEST_STDLIB};
#endif
		const FCompileResult Res = VeroScriptCompile::CompileSource(Source, Label, Opts);
		bool bOk = Expect(!Res.bSuccess, Label, "expected compile failure, but succeeded");
		if (bOk && ExpectedNeedle && *ExpectedNeedle)
		{
			bOk &= Expect(Res.Error.Message.find(ExpectedNeedle) != std::string::npos,
			    Label,
			    std::string("expected diagnostic containing '") + ExpectedNeedle + "', got: " + Res.Error.Message);
		}
		return bOk;
	}

	// =========================================================================
	// 1. U3: StructMapFind & StructOrderedMapFind convergence verification
	// =========================================================================
	void TestU3StructKeyFindConvergence()
	{
		// Collision, equal-key overwrite, remove+reinsert, call counts, and ordered_map order.
		const std::string ConvergenceScript = R"VS(
int GHashCalls = 0;
int GEqCalls = 0;

struct CollKey {
    int id = 0;
    int tag = 0;
    CollKey(int i, int t) { id = i; tag = t; }
    uint64 hash() const {
        GHashCalls++;
        return cast<uint64>(id % 2);
    }
    bool operator==(const CollKey& other) const {
        GEqCalls++;
        return id == other.id;
    }
};

void main() {
    // 1) Unordered map<CollKey, int>
    GHashCalls = 0;
    GEqCalls = 0;
    map<CollKey, int> m = map<CollKey, int>();
    CollKey k1 = CollKey(1, 100);
    CollKey k3 = CollKey(3, 300); // collides with k1 (1%2 == 3%2 == 1)
    CollKey k5 = CollKey(5, 500); // collides with k1, k3
    CollKey k1_dup = CollKey(1, 999);

    m[k1] = 10;
    m[k3] = 30;
    m[k5] = 50;
    m[k1_dup] = 11; // overwrite equal key

    int hBefore = GHashCalls;
    int eBefore = GEqCalls;
    bool has3 = (k3 in m);
    int v1 = m[k1_dup];
    int v3 = m[k3];
    int v5 = m[k5];
    assert(has3);
    assert(v1 == 11 && v3 == 30 && v5 == 50);
    assert(len(m) == 3);
    assert(GHashCalls > hBefore && GEqCalls > eBefore);

    // Remove and reinsert
    assert(m.remove(k3));
    assert(!(k3 in m));
    assert(len(m) == 2);
    m[k3] = 33;
    assert(m[k3] == 33 && len(m) == 3);

    // 2) Ordered ordered_map<CollKey, int>
    int omHashStart = GHashCalls;
    int omEqStart = GEqCalls;
    ordered_map<CollKey, int> om = ordered_map<CollKey, int>();
    om[k1] = 10;
    om[k3] = 30;
    om[k5] = 50;
    om[k1_dup] = 11; // overwrite must preserve original insertion position (first)
    assert(len(om) == 3);
    assert(om[k1] == 11 && om[k3] == 30 && om[k5] == 50);
    assert(GHashCalls > omHashStart && GEqCalls > omEqStart);

    // Verify order before remove: 1, 3, 5
    string ord1 = "";
    for (const auto& [k, v] : om) {
        ord1 = ord1 + std::format("{}:{},", k.id, v);
    }

    // Remove k3 and reinsert -> k3 moves to tail: 1, 5, 3
    assert(om.remove(k3));
    assert(!(k3 in om));
    om[CollKey(3, 333)] = 33;
    string ord2 = "";
    for (const auto& [k, v] : om) {
        ord2 = ord2 + std::format("{}:{},", k.id, v);
    }
    print(ord1);
    print(ord2);
}
)VS";
		RunDifferentialExpectOutput("U3_convergence_and_order", ConvergenceScript,
		    "1:11,3:30,5:50,\n1:11,5:50,3:33,\n");

		// Expired element reference on map
		const std::string ExpiredMapRef = R"VS(
struct K {
    int id = 0;
    K(int n) { id = n; }
    uint64 hash() const { return cast<uint64>(id); }
    bool operator==(const K& o) const { return id == o.id; }
};
void main() {
    map<K, int> m = map<K, int>();
    K k = K(1);
    m[k] = 42;
    int& r = m[k];
    m.remove(k);
    print(r);
}
)VS";
		RunDifferentialExpectRuntimeError("U3_expired_ref_map", ExpiredMapRef);

		// Expired element reference on ordered_map
		const std::string ExpiredOrderedMapRef = R"VS(
struct K {
    int id = 0;
    K(int n) { id = n; }
    uint64 hash() const { return cast<uint64>(id); }
    bool operator==(const K& o) const { return id == o.id; }
};
void main() {
    ordered_map<K, int> om = ordered_map<K, int>();
    K k = K(1);
    om[k] = 42;
    int& r = om[k];
    om.remove(k);
    print(r);
}
)VS";
		RunDifferentialExpectRuntimeError("U3_expired_ref_ordered_map", ExpiredOrderedMapRef);

		// Reentrancy during hash() on map and ordered_map + recovery
		const std::string ReentrantMapHash = R"VS(
map<ReKey, int> GM = map<ReKey, int>();
bool GTrigger = false;
struct ReKey {
    int id = 0;
    ReKey(int n) { id = n; }
    uint64 hash() const {
        if (GTrigger) {
            bool b = (ReKey(2) in GM);
            if (b) { return 99u64; }
        }
        return cast<uint64>(id);
    }
    bool operator==(const ReKey& o) const { return id == o.id; }
};
void main() {
    GM[ReKey(1)] = 10;
    GTrigger = true;
    print(ReKey(1) in GM);
}
)VS";
		RunDifferentialExpectRuntimeError("U3_reentrant_map_hash", ReentrantMapHash, "reentrant");

		const std::string ReentrantOrderedMapHash = R"VS(
ordered_map<ReKey, int> GOM = ordered_map<ReKey, int>();
bool GTrigger = false;
struct ReKey {
    int id = 0;
    ReKey(int n) { id = n; }
    uint64 hash() const {
        if (GTrigger) {
            bool b = (ReKey(2) in GOM);
            if (b) { return 99u64; }
        }
        return cast<uint64>(id);
    }
    bool operator==(const ReKey& o) const { return id == o.id; }
};
void main() {
    GOM[ReKey(1)] = 10;
    GTrigger = true;
    print(ReKey(1) in GOM);
}
)VS";
		RunDifferentialExpectRuntimeError("U3_reentrant_ordered_map_hash", ReentrantOrderedMapHash, "reentrant");

		// Error recovery: subsequent clean lookup after reentrant failure succeeds
		RunDifferentialExpectOutput("U3_recovery_after_error", R"VS(
struct K {
    int id = 0;
    K(int n) { id = n; }
    uint64 hash() const { return cast<uint64>(id); }
    bool operator==(const K& o) const { return id == o.id; }
};
void main() {
    map<K, int> m = map<K, int>();
    ordered_map<K, int> om = ordered_map<K, int>();
    m[K(7)] = 70;
    om[K(8)] = 80;
    print(m[K(7)] + om[K(8)]);
}
)VS", "150\n");
	}

	// =========================================================================
	// 2. X1: Variadic template construction & forwarding + host constructor
	// =========================================================================
	void TestX1VariadicForwarding()
	{
		const std::string BraceAndParen = R"VS(
struct Point {
    int x = 0;
    int y = 0;
    Point(int a, int b) { x = a; y = b; }
};

struct Pair {
    int a;
    int b;
};

template<typename Out, typename... Args>
Out buildBrace(Args... args) {
    return Out{args...};
}

template<typename Out, typename... Args>
Out buildParen(Args... args) {
    return Out(args...);
}

void main() {
    Point p1 = buildBrace<Point>(3, 4);
    Pair pr1 = buildBrace<Pair>(3, 4);
    int z1 = buildBrace<int>();
    assert(p1.x == 3 && p1.y == 4);
    assert(pr1.a + pr1.b == 7);
    assert(z1 == 0);

    Point p2 = buildParen<Point>(3, 4);
    Pair pr2 = buildParen<Pair>(3, 4);
    int z2 = buildParen<int>();
    assert(p2.x == 3 && p2.y == 4);
    assert(pr2.a + pr2.b == 7);
    assert(z2 == 0);

    array<Point> arrDirect = array<Point>{Point{3, 4}, Point{5, 6}};
    assert(len(arrDirect) == 2);
    assert(arrDirect[0].x == 3 && arrDirect[0].y == 4 && arrDirect[1].x == 5 && arrDirect[1].y == 6);
    array<Point> arrForwarded = buildBrace<array<Point>>(Point{3, 4}, Point{5, 6});
    assert(len(arrForwarded) == 2);
    assert(arrForwarded[0].x == 3 && arrForwarded[0].y == 4 && arrForwarded[1].x == 5 && arrForwarded[1].y == 6);
    array<Point> arrEmpty = buildBrace<array<Point>>();
    assert(len(arrEmpty) == 0);
    print(p1.x + p1.y + pr2.a + pr2.b + len(arrForwarded));
}
)VS";
		RunDifferentialExpectOutput("X1_build_brace_and_paren", BraceAndParen, "16\n");

		// Paren form must NOT silently convert two elements into a dynamic array initializer list
		ExpectCompileFail("X1_reject_paren_array_list", R"VS(
struct Point { int x; int y; };
template<typename Out, typename... Args>
Out buildParen(Args... args) {
    return Out(args...);
}
void main() {
    array<Point> arr = buildParen<array<Point>>(Point{3, 4}, Point{5, 6});
    print(len(arr));
}
)VS");

		// Forwarding to a host-bound constructor with zero redundant argument evaluations
		auto Registry = std::make_shared<FHostBindingRegistry>();
		struct FHostPair
		{
			int Left = 0;
			int Right = 0;
		};
		FHostTypeId HostPairId;
		std::string RegErr;
		Expect(Registry->RegisterType("HostPair", EHostTypeKind::Class, HostPairId, RegErr),
		    "X1_register_HostPair", RegErr);
		FHostMemberDesc CtorDesc;
		CtorDesc.Kind = EHostMemberKind::Constructor;
		CtorDesc.Name = "HostPair";
		CtorDesc.ReturnType = ENativeType::HostObject;
		CtorDesc.ParamTypes = {ENativeType::Int, ENativeType::Int};
		CtorDesc.Callback = [](const FNativeCallContext& Ctx, FValue& OutResult, std::string&) {
			auto* Obj = new FHostPair{std::get<std::int32_t>(Ctx.Args[0]), std::get<std::int32_t>(Ctx.Args[1])};
			OutResult = MakeHostObject(101, "HostPair", Obj, [](void* P) { delete static_cast<FHostPair*>(P); });
			return true;
		};
		Expect(Registry->RegisterMember(HostPairId, CtorDesc, RegErr), "X1_register_HostPair_ctor", RegErr);

		FHostMemberDesc SumDesc;
		SumDesc.Kind = EHostMemberKind::Method;
		SumDesc.Name = "sum";
		SumDesc.ReturnType = ENativeType::Int;
		SumDesc.Callback = [](const FNativeCallContext& Ctx, FValue& OutResult, std::string&) {
			const auto* Ptr = static_cast<const FHostPair*>(Ctx.HostThis);
			OutResult = std::int32_t(Ptr->Left + Ptr->Right);
			return true;
		};
		Expect(Registry->RegisterMember(HostPairId, SumDesc, RegErr), "X1_register_HostPair_sum", RegErr);

		const std::string HostForwardScript = R"VS(
int GCount = 0;
int nextVal(int x) {
    GCount++;
    return x;
}
template<typename Out, typename... Args>
Out makeHost(Args... args) {
    return Out(args...);
}
void main() {
    HostPair hp = makeHost<HostPair>(nextVal(10), nextVal(25));
    print(hp.sum());
    print(GCount);
}
)VS";
		RunDifferentialExpectOutput("X1_host_ctor_zero_extra_eval", HostForwardScript, "35\n2\n", 0, Registry);
	}

	// =========================================================================
	// 3. X5: Multi-backend differential (I9-I13, H1/H2, T11, G7, Q6, S4)
	// =========================================================================
	void TestX5MultiBackendDifferential()
	{
		const std::string X5Combined = R"VS(
import "traits.vs";

string GLog = "";

int trace(string tag, int v) {
    GLog = GLog + tag;
    return v;
}

struct OrderedAgg {
    int a = 1;
    int b = 2;
    int c = 3;
};

struct CleanupGuard {
    int id = 0;
    CleanupGuard(int n) {
        id = n;
        GLog = GLog + std::format("+{}", id);
    }
    ~CleanupGuard() {
        GLog = GLog + std::format("-{}", id);
    }
};

// H1/H2: shorthand generic auto params + ref writeback
auto addAuto(auto a, auto b) { return a + b; }
void bumpAuto(auto& v) { v = v + 5; }

// T11: decltype(auto) ref writeback
int GTarget = 1;
decltype(auto) targetRef() { return (GTarget); }

// Q6: if constexpr with std::traits
template<typename T>
int kindTag(T x) {
    if constexpr (std::traits::is_integral<T>()) { return 10; }
    else { return 20; }
}

// S4: conditional init exit cleanup across normal/break/early-return/exception
int testCondCleanup(int mode) {
    if (CleanupGuard g = CleanupGuard(1); mode == 1) {
        return 11;
    } else if (CleanupGuard g2 = CleanupGuard(2); mode == 2) {
        throw "boom";
    }
    for (int i = 0; i < 3; i++) {
        if (CleanupGuard g3 = CleanupGuard(3 + i); i == 1) {
            break;
        }
    }
    return 99;
}

int testBlockCleanup(int mode) {
    {
        CleanupGuard g = CleanupGuard(1);
        if (mode == 1) {
            return 11;
        }
        {
            CleanupGuard g2 = CleanupGuard(2);
            if (mode == 2) {
                throw "boom";
            }
            for (int i = 0; i < 3; i++) {
                CleanupGuard g3 = CleanupGuard(3 + i);
                if (i == 1) {
                    break;
                }
            }
        }
    }
    return 99;
}

void main() {
    // I9-I13 evaluation order (declaration order required for designated initializers)
    OrderedAgg oa = OrderedAgg{.a = trace("A", 10), .c = trace("C", 30)};
    assert(oa.a == 10 && oa.b == 2 && oa.c == 30);

    // H1/H2
    assert(addAuto(2, 3) == 5);
    assert(addAuto(1.5, 2.5) == 4.0);
    int n = 7;
    bumpAuto(&n);
    assert(n == 12);

    // T11
    targetRef() = 4;
    decltype(auto) alias = targetRef();
    alias = 9;
    assert(GTarget == 9);

    // G7: explicit template lambda empty and non-empty fold
    auto sumFold = []<typename... Ts>(Ts... xs) { return (0 + ... + xs); };
    assert(sumFold() == 0);
    assert(sumFold(1, 2, 3, 4) == 10);

    // Q6
    assert(kindTag(42) == 10 && kindTag(3.5) == 20);

    // S4
    assert(testCondCleanup(1) == 11);
    bool caught = false;
    try {
        testCondCleanup(2);
    } catch (string e) {
        caught = (e == "boom");
    }
    assert(caught);
    assert(testCondCleanup(0) == 99);

    // Compare conditional-init cleanup trace directly against equivalent outer-block function
    string condLog = GLog;
    GLog = "";
    OrderedAgg oa2 = OrderedAgg{.a = trace("A", 10), .c = trace("C", 30)};
    assert(oa2.a == 10 && oa2.c == 30);
    assert(testBlockCleanup(1) == 11);
    bool caught2 = false;
    try {
        testBlockCleanup(2);
    } catch (string e) {
        caught2 = (e == "boom");
    }
    assert(caught2);
    assert(testBlockCleanup(0) == 99);
    assert(condLog == GLog);
    print(condLog);
}
)VS";
		RunDifferentialExpectOutput("X5_combined_semantics", X5Combined,
		    "AC+1-1+1+2-2-1+1+2+3+4-3-4-2-1\n");
	}

	// =========================================================================
	// 4. X6: Parameter pack sizes 0, 1, 8, 32 + budget overflow + cancel recovery
	// =========================================================================
	void TestX6PackSizesAndLimits()
	{
		const std::string PackSizesScript = R"VS(
template<typename... Ts>
int sumPack(Ts... xs) {
    return (0 + ... + xs);
}

int sumHand8(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7) {
    return a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7;
}

void main() {
    int s0 = sumPack();
    int s1 = sumPack(7);
    int s8 = sumPack(1, 2, 3, 4, 5, 6, 7, 8);
    int h8 = sumHand8(1, 2, 3, 4, 5, 6, 7, 8);
    int s32 = sumPack(
        1, 2, 3, 4, 5, 6, 7, 8,
        9, 10, 11, 12, 13, 14, 15, 16,
        17, 18, 19, 20, 21, 22, 23, 24,
        25, 26, 27, 28, 29, 30, 31, 32);
    assert(s0 == 0);
    assert(s1 == 7);
    assert(s8 == h8 && s8 == 36);
    assert(s32 == 528);
    print(s0 + s1 + s8 + s32);
}
)VS";
		RunDifferentialExpectOutput("X6_pack_sizes_0_1_8_32", PackSizesScript, "571\n");

		// Budget overflow diagnostic (infinite template recursion)
		ExpectCompileFail("X6_budget_overflow_diag", R"VS(
template<int N>
int boom() {
    return boom<N + 1>();
}
void main() {
    print(boom<0>());
}
)VS");

		// Cancellation followed by clean recovery compile
		{
			FCompileOptions CancelOpts = Test::MakeCompileOptions();
			bool bCaughtCancel = false;
			try
			{
				FAnalysisControlScope CancelScope([]() { return true; });
				const FCompileResult Cancelled = VeroScriptCompile::CompileSource(PackSizesScript, "X6_cancel_probe", CancelOpts);
				if (!Cancelled.bSuccess)
				{
					bCaughtCancel = true;
				}
			}
			catch (const FAnalysisCancelled&)
			{
				bCaughtCancel = true;
			}
			Expect(bCaughtCancel, "X6_cancel_aborts_compile", "expected pre-cancelled compile to cancel");

			const FCompileResult Recovered = VeroScriptCompile::CompileSource(PackSizesScript, "X6_cancel_recover", CancelOpts);
			Expect(Recovered.bSuccess && Recovered.Module != nullptr, "X6_recover_after_cancel",
			    "compile after clearing cancel flag failed: " + Recovered.Error.Message);
		}
	}

	// =========================================================================
	// 5. X10: Box + pair + readonly range-for + homogeneous varargs lambda +
	//         generic lambda + ctor varargs with CTAD
	// =========================================================================
	void TestX10CombinedAndCtorVarargsCtad()
	{
		const std::string X10Script = R"VS(
template<typename T>
struct Box {
    T value;
    Box(T v) { value = v; }
};

template<typename T>
struct TaggedList {
    T head;
    int count = 0;
    TaggedList(T h, T... rest) {
        head = h;
        count = len(rest);
    }
};

void main() {
    Box b(42);
    pair p(b.value, "ok");
    array<int> xs = {10, 20, 30};
    int total = 0;
    for (const auto& v : xs) {
        total = total + v;
    }

    int captured = 0;
    auto countVarargs = [&](int... args) {
        captured = captured + len(args);
        return len(args);
    };
    assert(countVarargs() == 0);
    assert(countVarargs(1, 2, 3) == 3);
    assert(captured == 3);

    auto id = [](auto x) { return x; };
    assert(id(p.first) == 42);
    assert(id(p.second) == "ok");

    // CTAD with fixed prefix determining T and empty varargs tail
    TaggedList tEmpty(99);
    TaggedList tFull(10, 20, 30);
    assert(tEmpty.head == 99 && tEmpty.count == 0);
    assert(tFull.head == 10 && tFull.count == 2);

    print(total + tEmpty.head + tFull.count + captured);
}
)VS";
		RunDifferentialExpectOutput("X10_combined_sample_and_ctad_varargs", X10Script, "164\n");

		// Empty varargs tail alone with no fixed prefix cannot deduce T -> must require explicit T
		ExpectCompileFail("X10_reject_empty_varargs_ctad", R"VS(
template<typename T>
struct OnlyVarargs {
    int count = 0;
    OnlyVarargs(T... xs) { count = len(xs); }
};
void main() {
    OnlyVarargs v();
    print(v.count);
}
)VS");
	}

	// =========================================================================
	// 6. R13: Deduced returns (value, ref, void, template) vs explicit handwritten
	// =========================================================================
	void TestR13DeducedReturnDifferential()
	{
		const std::string R13Script = R"VS(
int GSlot = 5;

auto getValDeduced() { return GSlot + 1; }
int getValExplicit() { return GSlot + 1; }

auto& getRefDeduced() { return GSlot; }
int& getRefExplicit() { return GSlot; }

auto doVoidDeduced() { GSlot = GSlot + 1; }
void doVoidExplicit() { GSlot = GSlot + 1; }

template<typename T>
auto tplDeduced(T a, T b) { return a + b; }
template<typename T>
T tplExplicit(T a, T b) { return a + b; }

void main() {
    assert(getValDeduced() == getValExplicit());
    getRefDeduced() = 10;
    assert(GSlot == 10);
    getRefExplicit() = 12;
    assert(GSlot == 12);
    doVoidDeduced();
    doVoidExplicit();
    assert(GSlot == 14);
    assert(tplDeduced(3, 4) == tplExplicit(3, 4));
    assert(tplDeduced(1.5, 2.5) == tplExplicit(1.5, 2.5));
    // Repeated instantiation reuse check
    assert(tplDeduced(10, 20) == 30);
    print(GSlot + tplDeduced(3, 4));
}
)VS";
		RunDifferentialExpectOutput("R13_deduced_vs_explicit_returns", R13Script, "21\n");
	}

	// =========================================================================
	// 7. Z9: Subscript side effects, OOB runtime error, map write & missing-key
	// =========================================================================
	void TestZ9SubscriptAndMapDifferential()
	{
		const std::string Z9Positive = R"VS(
int GIdxCalls = 0;
int GRhsCalls = 0;
array<int> GArr = {10, 20, 30};

int getIdx(int idx) {
    GIdxCalls++;
    return idx;
}

int getRhs(int v) {
    GRhsCalls++;
    return v;
}

void main() {
    int k = 0;
    GArr[k++] += 5;
    assert(k == 1 && GArr[0] == 15);

    int oldVal = GArr[getIdx(1)]++;
    assert(oldVal == 20 && GArr[1] == 21 && GIdxCalls == 1);

    GArr[getIdx(2)] += getRhs(7);
    assert(GArr[2] == 37 && GIdxCalls == 2 && GRhsCalls == 1);

    // Untaken OOB branch must compile and run cleanly
    if (false) {
        print(GArr[99]);
    } else {
        print(42);
    }

    // Map write then read
    map<int, int> m = {1: 2};
    m[2] = 9;
    assert(m[1] == 2 && m[2] == 9);
    print(m[2]);
}
)VS";
		RunDifferentialExpectOutput("Z9_subscript_side_effects_and_map", Z9Positive, "42\n9\n");

		// Taken OOB branch -> runtime error on VM, Mixed, JIT
		RunDifferentialExpectRuntimeError("Z9_oob_runtime_error", R"VS(
void main() {
    array<int> a = {1, 2};
    print(a[5]);
}
)VS");

		// Direct read of missing map key -> runtime error on VM, Mixed, JIT
		RunDifferentialExpectRuntimeError("Z9_map_missing_key_read", R"VS(
void main() {
    map<int, int> m = {1: 2};
    print(m[2]);
}
)VS");

		// Borrow ref of missing map key -> runtime error on VM, Mixed, JIT
		RunDifferentialExpectRuntimeError("Z9_map_missing_key_ref", R"VS(
void main() {
    map<int, int> m = {1: 2};
    int& r = m[2];
    print(r);
}
)VS");
	}

	// =========================================================================
	// 8. Q7: Isolated installation consumption + missing-file negative tests
	// =========================================================================
	void CopyStdlibTree(const std::filesystem::path& Src, const std::filesystem::path& Dst)
	{
		std::filesystem::create_directories(Dst);
		for (const auto& Entry : std::filesystem::directory_iterator(Src))
		{
			if (Entry.is_regular_file())
			{
				std::filesystem::copy_file(Entry.path(), Dst / Entry.path().filename(),
				    std::filesystem::copy_options::overwrite_existing);
			}
		}
	}

	std::shared_ptr<const FModuleEnvironment> MakeIsolatedStdlibEnv(
	    const std::filesystem::path& AppDir,
	    const std::filesystem::path& IsolatedStdlibDir,
	    std::string& OutError)
	{
		std::filesystem::create_directories(AppDir);
		FModuleEnvironmentDesc Desc;
		Desc.EntryOwnerId = "app";
		Desc.Scopes.push_back(FModuleScope{"app", {}, false});
		Desc.Scopes.push_back(FModuleScope{"stdlib", {}, true});
		const std::string AppUtf8 = PathUtil::ToUtf8(AppDir);
		const std::string StdlibUtf8 = PathUtil::ToUtf8(IsolatedStdlibDir);
		Desc.SourceRoots.push_back(FModuleSourceRoot{AppUtf8, "app"});
		Desc.SourceRoots.push_back(FModuleSourceRoot{StdlibUtf8, "stdlib"});
		Desc.StdlibSearchPaths = {StdlibUtf8};
		Desc.bStrictSources = true;
		Desc.bAllowAmbientSearch = false;
		return FModuleEnvironment::Create(std::move(Desc), OutError);
	}

	bool AllLoadedStdlibModulesAreUnder(
	    const std::vector<std::string>& LoadedPaths,
	    const std::filesystem::path& AppRoot,
	    const std::filesystem::path& ExpectedStdlibRoot)
	{
		const std::string AppNorm = PathUtil::ToUtf8(std::filesystem::weakly_canonical(AppRoot));
		const std::string StdlibNorm = PathUtil::ToUtf8(std::filesystem::weakly_canonical(ExpectedStdlibRoot));
		bool bSawStdlib = false;
		for (const std::string& P : LoadedPaths)
		{
			if (P.find(".vs") == std::string::npos)
			{
				continue;
			}
			const std::string Norm = PathUtil::ToUtf8(std::filesystem::weakly_canonical(PathUtil::FromUtf8(P)));
			if (Norm.find(StdlibNorm) == 0)
			{
				bSawStdlib = true;
			}
			else if (Norm.find(AppNorm) != 0)
			{
				std::cerr << "  Path escaped isolated root: " << Norm << " (stdlib: " << StdlibNorm << ")\n";
				return false;
			}
		}
		return bSawStdlib;
	}

	void TestQ7IsolatedInstallConsumption()
	{
#if defined(VEROSCRIPT_TEST_STDLIB) && defined(VEROSCRIPT_TEST_EXAMPLES)
		const std::filesystem::path SourceStdlib = PathUtil::FromUtf8(VEROSCRIPT_TEST_STDLIB);
		const std::filesystem::path ExamplesDir = PathUtil::FromUtf8(VEROSCRIPT_TEST_EXAMPLES);

		Tests::FScopedTemporaryDirectory TempRoot("vs081-q7-isolated");
		const std::filesystem::path AppDir = TempRoot.Get() / "app";
		const std::filesystem::path FullInstallStdlib = TempRoot.Get() / "install_full" / "stdlib";
		CopyStdlibTree(SourceStdlib, FullInstallStdlib);

		std::string EnvErr;
		auto FullEnv = MakeIsolatedStdlibEnv(AppDir, FullInstallStdlib, EnvErr);
		if (!Expect(FullEnv != nullptr, "Q7_create_isolated_env", EnvErr))
		{
			return;
		}
		auto AppLabel = [&](const char* Name) {
			return PathUtil::ToUtf8(AppDir / (std::string(Name) + ".vs"));
		};

		// 1) Re-run Q1's 3 positive import forms against the isolated layout
		const char* ImportForms[3] = {
		    "import \"traits.vs\";\n",
		    "import \"core.vs\";\n",
		    "import \"traits.vs\";\nimport \"core.vs\";\n"};
		const char* ImportLabels[3] = {
		    "Q7_only_traits",
		    "Q7_only_core",
		    "Q7_both_traits_and_core"};
		const std::string Q1Body = R"VS(
template<typename T>
int category(T x) {
    if constexpr (std::traits::is_integral<T>()) { return 1; }
    else { return 0; }
}
void main() {
    int n = 3;
    using V = std::traits::remove_reference_t<decltype((n))>;
    assert(std::traits::is_same<V, int>());
    assert(category(n) == 1 && category(2.5) == 0);
    print(category(n) * 10 + category(2.5));
}
)VS";

		for (int i = 0; i < 3; ++i)
		{
			FCompileOptions Opts = Test::MakeCompileOptions();
			Opts.ModuleEnvironment = FullEnv;
			const FCompileResult Compiled = VeroScriptCompile::CompileSource(std::string(ImportForms[i]) + Q1Body, AppLabel(ImportLabels[i]), Opts);
			if (!Expect(Compiled.bSuccess && Compiled.Module != nullptr, ImportLabels[i], Compiled.Error.Message))
			{
				continue;
			}
			Expect(AllLoadedStdlibModulesAreUnder(Compiled.LoadedModulePaths, AppDir, FullInstallStdlib),
			    (std::string(ImportLabels[i]) + "_strict_isolated_path").c_str());

			std::ostringstream Out;
			VeroScriptVm Vm(Out);
			Test::Configure(Vm);
			const bool bRun = Vm.Execute(*Compiled.Module, ERunMode::Script);
			Expect(bRun && Out.str() == "10\n", (std::string(ImportLabels[i]) + "_exec").c_str(), Out.str());
		}

		// 2) Run i18n_demo.vs from isolated layout
		{
			std::ifstream DemoIn(ExamplesDir / "i18n_demo.vs", std::ios::binary);
			std::ostringstream DemoBuf;
			DemoBuf << DemoIn.rdbuf();
			const std::string DemoSrc = DemoBuf.str();
			if (Expect(!DemoSrc.empty(), "Q7_load_i18n_demo_source"))
			{
				FCompileOptions Opts = Test::MakeCompileOptions();
				Opts.ModuleEnvironment = FullEnv;
				const FCompileResult Compiled = VeroScriptCompile::CompileSource(DemoSrc, AppLabel("Q7_i18n_demo"), Opts);
				if (Expect(Compiled.bSuccess && Compiled.Module != nullptr, "Q7_compile_i18n_demo", Compiled.Error.Message))
				{
					Expect(AllLoadedStdlibModulesAreUnder(Compiled.LoadedModulePaths, AppDir, FullInstallStdlib),
					    "Q7_i18n_demo_strict_isolated_path");
					std::ostringstream Out;
					VeroScriptVm Vm(Out);
					Test::Configure(Vm);
					const bool bRun = Vm.Execute(*Compiled.Module, ERunMode::Script);
					Expect(bRun && Out.str().find("Vero: 18446744073709551615") != std::string::npos &&
					        Out.str().find("Dynamic label") != std::string::npos,
					    "Q7_run_i18n_demo", Out.str());
				}
			}
		}

		// 3) Combined std::i18n + std::traits script in isolated layout
		{
			const std::string CombinedI18nTraits = R"VS(
import "core.vs";

void main() {
    std::i18n::configuration cfg = std::i18n::configuration();
    cfg.language = "en-US";
    std::i18n::context ctx = std::i18n::context(cfg);
    std::i18n::snapshot snapBefore = ctx.snapshot();
    ctx.set_language("zh-CN");
    assert(snapBefore.version() != ctx.version());
    assert(snapBefore.configuration().language == "en-US");
    assert(ctx.snapshot().configuration().language == "zh-CN");

    assert(std::traits::is_integral<int>());
    assert(!std::traits::is_integral<double>());
    assert(std::traits::is_same<std::traits::remove_const_t<const int>, int>());
    print(ctx.snapshot().configuration().language);
}
)VS";
			FCompileOptions Opts = Test::MakeCompileOptions();
			Opts.ModuleEnvironment = FullEnv;
			const FCompileResult Compiled = VeroScriptCompile::CompileSource(CombinedI18nTraits, AppLabel("Q7_i18n_plus_traits"), Opts);
			if (Expect(Compiled.bSuccess && Compiled.Module != nullptr, "Q7_compile_i18n_plus_traits", Compiled.Error.Message))
			{
				Expect(AllLoadedStdlibModulesAreUnder(Compiled.LoadedModulePaths, AppDir, FullInstallStdlib),
				    "Q7_i18n_plus_traits_strict_isolated_path");
				std::ostringstream Out;
				VeroScriptVm Vm(Out);
				Test::Configure(Vm);
				const bool bRun = Vm.Execute(*Compiled.Module, ERunMode::Script);
				Expect(bRun && Out.str() == "zh-CN\n", "Q7_run_i18n_plus_traits", Out.str());
			}
		}

		// 4) Negative case A: delete traits.vs from isolated copy -> core.vs import must pinpoint traits.vs
		{
			const std::filesystem::path NoTraitsStdlib = TempRoot.Get() / "install_no_traits" / "stdlib";
			CopyStdlibTree(SourceStdlib, NoTraitsStdlib);
			std::filesystem::remove(NoTraitsStdlib / "traits.vs");
			std::string Err;
			auto Env = MakeIsolatedStdlibEnv(AppDir, NoTraitsStdlib, Err);
			if (Expect(Env != nullptr, "Q7_env_no_traits", Err))
			{
				FCompileOptions Opts = Test::MakeCompileOptions();
				Opts.ModuleEnvironment = Env;
				const FCompileResult Res = VeroScriptCompile::CompileSource("import \"core.vs\";\nvoid main() {}\n", AppLabel("Q7_missing_traits"), Opts);
				Expect(!Res.bSuccess, "Q7_missing_traits_must_fail", "unexpectedly succeeded without traits.vs");
				Expect(Res.Error.Message.find("traits.vs") != std::string::npos,
				    "Q7_missing_traits_diagnostic_names_file", Res.Error.Message);
			}
		}

		// 5) Negative case B: delete i18n.vs from isolated copy -> core.vs import must pinpoint i18n.vs
		{
			const std::filesystem::path NoI18nStdlib = TempRoot.Get() / "install_no_i18n" / "stdlib";
			CopyStdlibTree(SourceStdlib, NoI18nStdlib);
			std::filesystem::remove(NoI18nStdlib / "i18n.vs");
			std::string Err;
			auto Env = MakeIsolatedStdlibEnv(AppDir, NoI18nStdlib, Err);
			if (Expect(Env != nullptr, "Q7_env_no_i18n", Err))
			{
				FCompileOptions Opts = Test::MakeCompileOptions();
				Opts.ModuleEnvironment = Env;
				const FCompileResult Res = VeroScriptCompile::CompileSource("import \"core.vs\";\nvoid main() {}\n", AppLabel("Q7_missing_i18n"), Opts);
				Expect(!Res.bSuccess, "Q7_missing_i18n_must_fail", "unexpectedly succeeded without i18n.vs");
				Expect(Res.Error.Message.find("i18n.vs") != std::string::npos,
				    "Q7_missing_i18n_diagnostic_names_file", Res.Error.Message);
			}
		}
#endif
	}
} // namespace

int main(int Argc, char** Argv)
{
	const char* BackendPath = Argc > 1 ? Argv[1] : std::getenv("VEROSCRIPT_TEST_JIT_BACKEND");
	if (BackendPath && *BackendPath)
	{
		std::string Err;
		GJitFactory = LoadJitBackend(BackendPath, Err);
		if (!GJitFactory)
		{
			std::cerr << "Failed to load JIT backend: " << Err << '\n';
			return 2;
		}
	}

	TestU3StructKeyFindConvergence();
	TestX1VariadicForwarding();
	TestX5MultiBackendDifferential();
	TestX6PackSizesAndLimits();
	TestX10CombinedAndCtorVarargsCtad();
	TestR13DeducedReturnDifferential();
	TestZ9SubscriptAndMapDifferential();
	TestQ7IsolatedInstallConsumption();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081Int02Tests: " << GFailures << " failure(s)\n";
		return 1;
	}
	std::cout << "VeroScript081Int02Tests: all checks passed"
	          << (GJitFactory ? " (VM + Mixed + AsmJit JIT)" : " (VM + Mixed)") << '\n';
	return 0;
}
