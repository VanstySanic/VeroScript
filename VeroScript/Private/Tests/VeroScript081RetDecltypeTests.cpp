// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptAst.h"
#include "VeroScriptCompile.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptTemplateQuery.h"
#include "VeroScriptVm.h"

#include <iostream>
#include <sstream>
#include <string>

using namespace VeroScript;

namespace
{
	int GFailures = 0;

	bool RunExpectOutput(const std::string& Source, const std::string& Expected, const char* Label)
	{
		const FCompileResult Compiled = VeroScriptCompile::CompileSource(Source, "<081-ret-decltype>");
		if (!Compiled.bSuccess || !Compiled.Module)
		{
			std::cerr << "FAIL [" << Label << "]: compile failed: " << Compiled.Error.Message
			          << " at " << Compiled.Error.Location.Line << ':' << Compiled.Error.Location.Column << '\n';
			++GFailures;
			return false;
		}
		std::ostringstream Out;
		std::istringstream In;
		std::ostringstream Err;
		VeroScriptVm Vm(Out, In, Err);
		Test::Configure(Vm);
		if (!Vm.Execute(*Compiled.Module, ERunMode::Script))
		{
			std::cerr << "FAIL [" << Label << "]: runtime failed: " << Vm.GetError().Message << '\n';
			++GFailures;
			return false;
		}
		if (Out.str() != Expected)
		{
			std::cerr << "FAIL [" << Label << "]: expected:\n" << Expected << "got:\n" << Out.str() << '\n';
			++GFailures;
			return false;
		}
		return true;
	}

	bool CompileMustFail(const std::string& Source, const char* Label, const char* ExpectedSubstring = nullptr)
	{
		const FCompileResult Compiled = VeroScriptCompile::CompileSource(Source, "<081-ret-decltype-neg>");
		if (Compiled.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly compiled!\n";
			++GFailures;
			return false;
		}
		if (ExpectedSubstring && Compiled.Error.Message.find(ExpectedSubstring) == std::string::npos)
		{
			bool bFoundInAny = false;
			for (const auto& D : Compiled.Diagnostics)
			{
				if (D.Message.find(ExpectedSubstring) != std::string::npos)
				{
					bFoundInAny = true;
					break;
				}
			}
			if (!bFoundInAny)
			{
				std::cerr << "FAIL [" << Label << "]: error '" << Compiled.Error.Message
				          << "' does not contain '" << ExpectedSubstring << "'\n";
				++GFailures;
				return false;
			}
		}
		return true;
	}

	void TestD1AndD2Regressions()
	{
		// D1: all four const-auto by-value scalar forms normalize to `int` and bind `fn() -> int`.
		RunExpectOutput(R"(
auto f1() { return 7; }
auto const f2() { return 7; }
const auto f3() { return 7; }
const auto const f4() { return 7; }

void main() {
    int a = f1();
    int b = f2();
    int c = f3();
    int d = f4();
    auto x1 = f1();
    auto x2 = f2();
    auto x3 = f3();
    auto x4 = f4();
    fn() -> int p1 = f1;
    fn() -> int p2 = f2;
    fn() -> int p3 = f3;
    fn() -> int p4 = f4;
    print(a + 1);
    print(b + 1);
    print(c + 1);
    print(d + 1);
    print(x1 + x2 + x3 + x4);
    print(p1() + p2() + p3() + p4());
}
)", "8\n8\n8\n8\n28\n28\n", "D1-four-scalar-const-auto");

		// D2: Appendix B #39/#69 heterogeneous branches rejected even with constant arg.
		CompileMustFail(R"(
const auto pick(bool b) {
    if (b) { return 1; }
    return "x";
}
void main() { print(pick(true)); }
)", "D2-heterogeneous-const-auto-branches");

		CompileMustFail(R"(
auto pick(bool b) {
    if (b) { return 1; }
    return 2.0;
}
void main() { double d = pick(true); print(d); }
)", "D2-heterogeneous-int-double-even-with-double-target");

		// D2: Appendix B #41 qualified void rejected.
		CompileMustFail(R"(
const auto emptyQualified() { return; }
void main() { emptyQualified(); }
)", "D2-qualified-bare-return-void");

		CompileMustFail(R"(
auto const emptyQualified2() {}
void main() { emptyQualified2(); }
)", "D2-qualified-empty-body");
	}

	void TestR1ToR4BasicControlFlowAndContextless()
	{
		// R1: free, namespace, static method, const instance method, operator, void deduction.
		RunExpectOutput(R"(
namespace Math {
    auto square(int x) { return x * x; }
}
struct Counter {
    int value = 0;
    static auto make(int v) { Counter c = Counter(); c.value = v; return c; }
    auto get() const { return value; }
    auto operator+(const Counter& other) const {
        Counter r = Counter();
        r.value = value + other.value;
        return r;
    }
};
auto doNothing() {}
auto bareReturn() { return; }
auto forwardCaller() { return laterDef(20); }
auto laterDef(int x) { return x + 22; }

void main() {
    doNothing();
    bareReturn();
    auto c1 = Counter::make(3);
    auto c2 = Counter::make(4);
    auto c3 = c1 + c2;
    print(Math::square(5));
    print(c3.get());
    print(forwardCaller());
}
)", "25\n7\n42\n", "R1-R3-free-ns-methods-ops-forward");

		// R1 rejections: auto main, virtual, interface, missing body, nested auto.
		CompileMustFail("auto main() { return 0; }\n", "R1-reject-auto-main");
		CompileMustFail(R"(
class Base {
    virtual auto f() { return 1; }
};
void main() {}
)", "R1-reject-virtual-auto");
		CompileMustFail(R"(
interface I {
    auto f();
};
void main() {}
)", "R1-reject-interface-auto");
		CompileMustFail(R"(
array<auto> bad() { return array<int>(); }
void main() {}
)", "R1-reject-nested-auto");

		// R3: mixed void and value rejected; non-void missing return rejected.
		CompileMustFail(R"(
auto mixed(bool b) {
    if (b) { return 1; }
    return;
}
void main() {}
)", "R3-mixed-value-and-void");

		// R4: contextless bare list & bare null rejected; explicit Point make(){return {3,4};} still works!
		CompileMustFail(R"(
auto badList() { return {1, 2}; }
void main() {}
)", "R4-reject-bare-list");
		CompileMustFail(R"(
auto badNull() { return null; }
void main() {}
)", "R4-reject-bare-null");
		CompileMustFail(R"(
auto badNullptr() { return nullptr; }
void main() {}
)", "R4-reject-bare-nullptr");

		RunExpectOutput(R"(
struct Point {
    int x = 0;
    int y = 0;
    Point() {}
    Point(int a, int b) { x = a; y = b; }
};
Point makePoint() { return {3, 4}; }
auto makePointTyped() { return Point{5, 6}; }
void main() {
    auto p1 = makePoint();
    auto p2 = makePointTyped();
    print(p1.x + p1.y);
    print(p2.x + p2.y);
}
)", "7\n11\n", "R4-explicit-list-still-works");
	}

	void TestR5ToR7QualifiersAndReferenceLifetime()
	{
		// R5: counterRef() writes back, counterValue() returns independent copy; no double evaluation.
		RunExpectOutput(R"(
int counter = 1;
int evals = 0;
int& bumpAndRef() { evals += 1; return counter; }
auto& counterRef() { return bumpAndRef(); }
auto counterValue() { return counterRef(); }

void main() {
    auto saved = counterValue();
    counterRef() = 7;
    print(saved);
    print(counter);
    print(evals);
}
)", "1\n7\n2\n", "R5-ref-vs-value-and-single-eval");

		// R6: 4x4 class handle qualifier matrix (by-value & by-ref).
		RunExpectOutput(R"(
class Box {
public:
    int n = 1;
    void set(int v) { n = v; }
    int get() const { return n; }
};
Box gMut = Box();
Box const gSlotConst = Box();
const Box gObjConst = Box();
const Box const gBothConst = Box();

auto valFromMut() { return gMut; }
const auto objConstFromMut() { return gMut; }
auto valFromSlotConst() { return gSlotConst; }
auto valFromObjConst() { return gObjConst; }
auto& refMut() { return gMut; }
auto const& refSlotConstFromMut() { return gMut; }
auto& refFromObjConst() { return gObjConst; }
const auto& constRefFromObjConst() { return gObjConst; }
const auto const& bothConstRefFromBoth() { return gBothConst; }

void main() {
    valFromMut().set(10);
    valFromSlotConst().set(20);
    refSlotConstFromMut().set(30);
    print(gMut.get());
    print(gSlotConst.get());
    print(objConstFromMut().get());
    print(valFromObjConst().get());
    print(refFromObjConst().get());
    print(constRefFromObjConst().get());
    print(bothConstRefFromBoth().get());
}
)", "30\n20\n30\n1\n1\n1\n1\n", "R6-class-handle-qualifier-matrix-valid");

		// R6 negative: widening `C` -> `const C&` or `const C const&` requires temp conversion slot -> reject!
		CompileMustFail(R"(
class Box { public: int n = 1; };
Box gMut = Box();
const auto& badWiden() { return gMut; }
void main() {}
)", "R6-reject-widen-C-to-const-auto-ref");

		CompileMustFail(R"(
class Box { public: int n = 1; };
Box gMut = Box();
const auto const& badWiden2() { return gMut; }
void main() {}
)", "R6-reject-widen-C-to-const-auto-const-ref");

		// R6 negative: object-const returned by `const auto` cannot be mutated.
		CompileMustFail(R"(
class Box { public: int n = 1; void set(int v) { n = v; } };
Box gMut = Box();
const auto roView() { return gMut; }
void main() { roView().set(5); }
)", "R6-reject-mutate-const-auto-handle");

		// R7 negative: local, by-value param, temporary, temporary-owner field reference returns rejected.
		CompileMustFail(R"(
auto& badLocal() { int x = 1; return x; }
void main() {}
)", "R7-reject-local-ref");

		CompileMustFail(R"(
auto& badParam(int x) { return x; }
void main() {}
)", "R7-reject-byval-param-ref");

		CompileMustFail(R"(
auto& badTemp() { return 1 + 2; }
void main() {}
)", "R7-reject-temp-ref");

		CompileMustFail(R"(
struct P { int x = 1; };
P makeP() { return P(); }
auto& badTempField() { return makeP().x; }
void main() {}
)", "R7-reject-temp-owner-field-ref");
	}

	void TestR8ToR11GenericsFoldsIfConstexprAndRecursion()
	{
		// R8 & R9: Section 5.1 complete example (add, sum, sumOrZero, if constexpr, constexpr auto).
		RunExpectOutput(R"(
auto add(int a, int b) { return a + b; }

template<typename... Args>
auto sum(Args... args) requires (sizeof...(Args) > 0) {
    return (args + ...);
}

template<typename... Args>
auto sumOrZero(Args... args) {
    if constexpr (sizeof...(Args) == 0) { return 0; }
    else { return sum(args...); }
}

auto identity<T>(T x) { return x; }

constexpr auto cdouble(int n) { return n * 2; }

void main() {
    int arr[cdouble(2)] = {1, 2, 3, 4};
    print(add(1, 2));
    print(sum(1, 2, 3));
    print(sum(1, 2.0));
    print(sumOrZero());
    print(sumOrZero(1, 2));
    print(identity(99));
    print(len(arr));
}
)", "3\n6\n3\n0\n3\n99\n4\n", "R8-R9-generics-folds-if-constexpr-constexpr-auto");

		// R11: direct recursion after independent base-case return.
		RunExpectOutput(R"(
auto fact(int n) {
    if (n <= 1) { return 1; }
    return n * fact(n - 1);
}
void main() {
    print(fact(5));
}
)", "120\n", "R11-direct-recursion-after-base-case");

		// R11 negative: recursion before independent return, and mutual recursion cycle.
		CompileMustFail(R"(
auto badRec(int n) {
    if (n > 1) { return n * badRec(n - 1); }
    return 1;
}
void main() { print(badRec(5)); }
)", "R11-reject-recursion-before-base");

		CompileMustFail(R"(
auto a(int n) { return b(n); }
auto b(int n) { return a(n); }
void main() { print(a(1)); }
)", "R11-reject-mutual-recursion-cycle");
	}

	void TestT1ToT6DecltypeSemantics()
	{
		// T1: Section 5.11 example + decltype as variable & function name.
		RunExpectOutput(R"(
int decltype(int v) { return v + 10; }
void main() {
    int x = 7;
    decltype(x) copy = x;
    decltype((x)) alias = x;
    alias = 9;
    using Sum = decltype(x + 2);
    Sum total = copy + x;
    print(copy);
    print(x);
    print(total);
    print(decltype(3));
}
)", "7\n9\n16\n13\n", "T1-decltype-basic-and-compat-call");

		// T2: field declared type vs parenthesized const-receiver field reference.
		RunExpectOutput(R"(
struct Pair {
    int a = 1;
    int b = 2;
};
void main() {
    const Pair cp = Pair();
    decltype(cp.a) val = cp.a;
    val = 10;
    Pair mp = Pair();
    decltype((mp.a)) refA = mp.a;
    refA = 42;
    print(val);
    print(mp.a);
}
)", "10\n42\n", "T2-field-declared-vs-parenthesized-ref");

		// T2 negative: decltype((cp.a)) is `const int&`, cannot mutate!
		CompileMustFail(R"(
struct Pair { int a = 1; };
void main() {
    const Pair cp = Pair();
    decltype((cp.a)) r = cp.a;
    r = 5;
}
)", "T2-reject-write-const-receiver-parenthesized-field");

		// T3: strictly unevaluated (side effects == 0, declared unassigned var allowed in decltype).
		RunExpectOutput(R"(
int calls = 0;
int bump() { calls += 1; return 5; }
void main() {
    int x = 1;
    int unassigned;
    decltype(bump()) a = 10;
    decltype(++x) b = 20;
    decltype(unassigned) c = 30;
    print(calls);
    print(x);
    print(a + b + c);
}
)", "0\n1\n60\n", "T3-unevaluated-no-side-effects");

		// T3 negative: invalid member, invalid op, invalid index inside decltype still rejected.
		CompileMustFail(R"(
struct S { int x = 1; };
void main() {
    S s = S();
    decltype(s.missing) y = 0;
}
)", "T3-reject-unknown-member-in-decltype");

		CompileMustFail(R"(
void main() {
    array<int> a = {1, 2};
    decltype(a["bad"]) y = 0;
}
)", "T3-reject-invalid-index-in-decltype");

		// T4 negative: double ref, bare list, bare null.
		CompileMustFail(R"(
void main() {
    int x = 1;
    decltype((x))& bad = x;
}
)", "T4-reject-double-reference");

		CompileMustFail(R"(
void main() {
    decltype(null) bad = 0;
}
)", "T4-reject-bare-null-in-decltype");
	}

	void TestT7ToT10TrailingReturnTypes()
	{
		// T7: Section 5.12 example + const method + explicit recursion.
		RunExpectOutput(R"(
template<T, U>
auto add(T a, U b) -> decltype(a + b) { return a + b; }
auto scale(int n) -> double { return n; }
auto borrow(int& x) -> int& { return x; }
auto fib(int n) -> int {
    if (n <= 1) { return n; }
    return fib(n - 1) + fib(n - 2);
}

struct Calc {
    int base = 10;
    auto plus(int k) const -> decltype(base + k) { return base + k; }
};

void main() {
    int v = 3;
    borrow(v) = 8;
    fn(int) -> double sf = scale;
    Calc c = Calc();
    print(add(1, 2));
    print(add(1, 2.5));
    print(sf(4));
    print(v);
    print(fib(6));
    print(c.plus(5));
}
)", "3\n3.5\n4\n8\n8\n15\n", "T7-trailing-return-types");

		// T9: SFINAE on dependent trailing return type eliminates invalid candidate.
		RunExpectOutput(R"(
struct NoAdd { int v = 1; };
template<typename T>
auto tryAdd(T a, T b) -> decltype(a + b) { return a + b; }
int tryAdd(NoAdd a, NoAdd b) { return a.v + b.v + 100; }

void main() {
    NoAdd x = NoAdd();
    NoAdd y = NoAdd();
    print(tryAdd(3, 4));
    print(tryAdd(x, y));
}
)", "7\n102\n", "T9-trailing-return-sfinae");

		// T8 negative: `auto& f() -> int`, `auto f() -> auto`.
		CompileMustFail("auto& f() -> int { return 1; } void main() {}\n", "T8-reject-ref-leading-auto-trailing");
		CompileMustFail("auto f() -> auto { return 1; } void main() {}\n", "T8-reject-trailing-auto");
	}

	void TestT11ToT15DecltypeAuto()
	{
		// T11 & T12: Section 5.14 example + direct paren init `x(a)` vs `x((a))` + single eval.
		RunExpectOutput(R"(
int evals = 0;
int g = 5;
int& getRef() { evals += 1; return g; }

decltype(auto) borrow(int& x) { return x; }
decltype(auto) copy(int x) { return x; }
decltype(auto) forwardRef() { return getRef(); }

void main() {
    int a = 1;
    decltype(auto) v = a;
    decltype(auto) r = (a);
    decltype(auto) dv(a);
    decltype(auto) dr((a));
    borrow(r) = 4;
    dr = 9;
    forwardRef() = 77;
    print(v);
    print(dv);
    print(a);
    print(copy(a));
    print(g);
    print(evals);
}
)", "1\n1\n9\n9\n77\n1\n", "T11-T12-decltype-auto-vars-and-returns");

		// T13 negative: `return (local);` yields `int&` to stack local -> rejected!
		CompileMustFail(R"(
decltype(auto) badParenLocal() {
    int local = 5;
    return (local);
}
void main() {}
)", "T13-reject-decltype-auto-paren-local-ref");

		// T14 negative: mixed value and ref branches in decltype(auto) rejected; const/ref modifiers rejected.
		CompileMustFail(R"(
int g = 1;
decltype(auto) mixedValRef(bool b) {
    if (b) { return g; }
    return (g);
}
void main() {}
)", "T14-reject-decltype-auto-mixed-val-ref");

		CompileMustFail(R"(
void main() {
    int a = 1;
    const decltype(auto) x = a;
}
)", "T14-reject-const-decltype-auto");

		CompileMustFail(R"(
void main() {
    int a = 1;
    decltype(auto) x = {a};
}
)", "T14-reject-braced-decltype-auto");
	}

	void TestP9AndX1ConstructorTemplates()
	{
		// P9 & X1: outer-pack constructors `Pack(Ts... xs)` and own constructor templates `Holder(Args... args)`.
		RunExpectOutput(R"(
template<typename... Ts>
struct Pack {
    int count = 0;
    Pack(Ts... xs) { count = sizeof...(Ts); }
};

struct Holder {
    int count = 0;
    template<typename... Args>
    Holder(Args... args) { count = sizeof...(Args); }
};

struct Point {
    int x = 0;
    int y = 0;
    Point(int a, int b) { x = a; y = b; }
};

struct Pair {
    int x = 0;
    int y = 0;
};

template<typename Out, typename... Args>
Out build(Args... args) {
    return Out{args...};
}

void main() {
    Pack<int, string> p2(1, "hi");
    Pack<> p0();
    Holder h2(1, "hi");
    Holder h0();
    auto pt = build<Point>(3, 4);
    auto pr = build<Pair>(3, 4);
    auto zi = build<int>();
    print(p2.count);
    print(p0.count);
    print(h2.count);
    print(h0.count);
    print(pt.x);
    print(pt.y);
    print(pr.x + pr.y);
    print(zi);
}
)", "2\n0\n2\n0\n3\n4\n7\n0\n", "P9-X1-pack-and-template-constructors");
	}

	void TestPureSignatureQueryBoundary()
	{
		// FTemplateCallTypeQuery: unsettled `auto` returns empty string, explicit/trailing resolves cleanly!
		const std::string Source = R"(
auto deducedFn(int x) { return x + 1; }
auto trailingFn(int x) -> double { return x; }
template<typename T, typename U>
auto trailingAdd(T a, U b) -> decltype(a + b) { return a + b; }
void main() {}
)";
		const FCompileResult Compiled = VeroScriptCompile::CompileSource(Source, "query-test.vs");
		if (!Compiled.bSuccess || !Compiled.PreparedProgram)
		{
			std::cerr << "FAIL [PureQuery-compile]: compile failed: " << Compiled.Error.Message << '\n';
			++GFailures;
			return;
		}
		const auto& Program = Compiled.PreparedProgram->GetProgram();
		FTemplateCallTypeQuery Query(Program, nullptr, Program.EntryModulePath, {});
		const std::string AutoRet = Query.ResolveReturnType("", "deducedFn", {"int"});
		if (!AutoRet.empty())
		{
			std::cerr << "FAIL [PureQuery-unsettled-auto]: expected empty, got '" << AutoRet << "'\n";
			++GFailures;
		}
		const std::string TrailRet = Query.ResolveReturnType("", "trailingFn", {"int"});
		if (TrailRet != "double")
		{
			std::cerr << "FAIL [PureQuery-trailing]: expected 'double', got '" << TrailRet << "'\n";
			++GFailures;
		}
		const std::string DepTrailRet = Query.ResolveReturnType("", "trailingAdd", {"int", "double"});
		if (DepTrailRet != "double")
		{
			std::cerr << "FAIL [PureQuery-dependent-trailing]: expected 'double', got '" << DepTrailRet << "'\n";
			++GFailures;
		}
	}
}

int main()
{
	TestD1AndD2Regressions();
	TestR1ToR4BasicControlFlowAndContextless();
	TestR5ToR7QualifiersAndReferenceLifetime();
	TestR8ToR11GenericsFoldsIfConstexprAndRecursion();
	TestT1ToT6DecltypeSemantics();
	TestT7ToT10TrailingReturnTypes();
	TestT11ToT15DecltypeAuto();
	TestP9AndX1ConstructorTemplates();
	TestPureSignatureQueryBoundary();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081RetDecltypeTests: " << GFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "VeroScript081RetDecltypeTests: ALL PASSED\n";
	return 0;
}
