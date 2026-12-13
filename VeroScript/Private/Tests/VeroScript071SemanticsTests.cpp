// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompile.h"
#include "VeroScriptCompiledExecution.h"
#include "VeroScriptLocale.h"
#include "VeroScriptTestEngine.h"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int GFailures = 0;

	void Check(const bool Condition, const char* Label)
	{
		if (!Condition)
		{
			std::cerr << "FAIL [" << Label << "]\n";
			++GFailures;
		}
	}

	bool RunExpectOutput(const std::string& Source, const std::string& Expected, const char* Label)
	{
		std::ostringstream Out;
		std::ostringstream Err;
		const VeroScript::FRunResult Res =
		    VeroScript::Test::FEngine::RunSource(Source, "<071-test>", Out, Err, VeroScript::ERunMode::Script);
		if (!Res.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: compile/run failed:\n" << Err.str() << '\n';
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

	bool CompileMustFail(const std::string& Source, const char* Label, const char* ExpectedNeedle = nullptr)
	{
		std::ostringstream Out;
		std::ostringstream Err;
		const VeroScript::FRunResult Res =
		    VeroScript::Test::FEngine::RunSource(Source, "<071-neg>", Out, Err, VeroScript::ERunMode::Script);
		if (Res.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly succeeded!\n";
			++GFailures;
			return false;
		}
		if (ExpectedNeedle && Err.str().find(ExpectedNeedle) == std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: expected needle '" << ExpectedNeedle
			          << "', got:\n" << Err.str() << '\n';
			++GFailures;
			return false;
		}
		if (Err.str().find('\x1f') != std::string::npos || Err.str().find("#fn#") != std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: internal encoding leaked in diagnostic:\n" << Err.str() << '\n';
			++GFailures;
			return false;
		}
		return true;
	}

	void TestCore02()
	{
		// Positive: static-via-instance, single-eval receiver, null-handle static access, local named Super, :: for types/namespaces/enums/Super.
		RunExpectOutput(R"vs(
namespace Outer::Inner {
    enum class State { Ready = 7 };
    int helper() { return 10; }
}
class C {
public:
    static int total = 3;
    int v = 0;
    C() {}
    C(int x) { v = x; }
    static int count() { total += 1; return total; }
    int read() { return v; }
};
int evals = 0;
C make_c() { evals += 1; return C(5); }
using namespace Outer::Inner;
void main() {
    C c = C(1);
    print(c.count());
    print(c.total);
    print(make_c().count());
    print(evals);
    C empty = nullptr;
    print(empty.total);
    print(empty.count());
    C Super = C(9);
    print(Super.read());
    print(C::total);
    print(Outer::Inner::helper());
    print(Outer::Inner::State::Ready);
    std::print(12);
    ::std::print(13);
}
)vs",
		    "4\n4\n5\n1\n5\n6\n9\n6\n10\nOuter.Inner.State(7)\n12\n13\n",
		    "CORE-02 positive matrix");

		// Negative: every forbidden separator combination from plan L50-57.
		CompileMustFail("class C{public:int x=1;}; void main(){ C obj = C(); print(obj::x); }", "CORE-02 reject obj::x");
		CompileMustFail("class C{public:int f(){return 1;}}; void main(){ C obj = C(); print(obj::f()); }", "CORE-02 reject obj::f()");
		CompileMustFail("class C{public:int f(){return 1;} int g(){return this::f();}}; void main(){}", "CORE-02 reject this::f()");
		CompileMustFail("void main(){ std.print(42); }", "CORE-02 reject std.print");
		CompileMustFail("namespace VS { namespace Gui { int x = 1; } } void main(){ print(VS.Gui::x); }", "CORE-02 reject VS.Gui");
		CompileMustFail("class Outer{public: class Inner{};}; void main(){ Outer.Inner x = Outer::Inner(); }", "CORE-02 reject Outer.Inner");
		CompileMustFail("class C{public: static int count(){return 1;}}; void main(){ print(C.count()); }", "CORE-02 reject C.count()");
		CompileMustFail("class C{public: static int total = 1;}; void main(){ print(C.total); }", "CORE-02 reject C.total");
		CompileMustFail("enum class State { Ready = 1 }; void main(){ print(State.Ready); }", "CORE-02 reject State.Ready");
		CompileMustFail("class A{public: int f(){return 1;}}; class B : public A {public: int g(){return Super.f();}}; void main(){}", "CORE-02 reject Super.f()");
		CompileMustFail("namespace X { namespace Y { int z = 1; } } using namespace X.Y; void main(){}", "CORE-02 reject using namespace X.Y");
		CompileMustFail("void main(){ std.shared<int> p = std::shared<int>(1); }", "CORE-02 reject std.shared");
	}

	void TestCore01()
	{
		// Exact plan L83-111 acceptance program.
		RunExpectOutput(R"vs(
class A {
public:
    virtual int value() { return 1; }
    int viaThis() { return this.value(); }
};
class B : public A {
public:
    int value() override { return 2; }
};
class C : public B {
public:
    int value() override { return 3; }
    void callParents() {
        print(B::value());
        print(A::value());
    }
};
void main() {
    C c = C();
    print(c.value());
    print(c.B::value());
    print(c.A::value());
    c.callParents();
    print(c.A::viaThis());
}
)vs",
		    "3\n2\n1\n2\n1\n3\n",
		    "CORE-01 plan L83-111 acceptance");

		// Multiple inheritance, qualified generic ancestor, interface default body, lambda capturing this.
		RunExpectOutput(R"vs(
namespace N {
    class Base<T> {
    public:
        virtual T tag() { return 10; }
    };
}
interface IBase {
    virtual int defMethod() { return 42; }
};
class Left {
public:
    virtual int f() { return 4; }
};
class Right {
public:
    virtual int f() { return 7; }
};
class Multi : public Left, public Right, public N::Base<int>, public IBase {
public:
    int f() override { return 99; }
    int tag() override { return 20; }
    int defMethod() override { return 100; }
    int combined() { return Left::f() * 10 + Right::f(); }
    int viaLambda() {
        auto fn1 = [&]() -> int { return Left::f() + Right::f(); };
        auto fn2 = [=]() -> int { return N::Base<int>::tag() + IBase::defMethod(); };
        return fn1() + fn2();
    }
};
void main() {
    Multi m = Multi();
    print(m.combined());
    print(m.Left::f());
    print(m.Right::f());
    print(m.N::Base<int>::tag());
    print(m.IBase::defMethod());
    print(m.viaLambda());
}
)vs",
		    "47\n4\n7\n10\n42\n63\n",
		    "CORE-01 multi-inheritance, generic ancestor, interface default, lambda this");

		// Field vs ancestor type conflict: d.A.value() == 7, d.A::value() rejected, alias d.ParentA::value() == 1.
		RunExpectOutput(R"vs(
class Helper {
public:
    int value() { return 7; }
};
class A {
public:
    virtual int value() { return 1; }
};
using ParentA = A;
class D : public A {
public:
    Helper A = Helper();
    int value() override { return 2; }
};
void main() {
    D d = D();
    print(d.A.value());
    print(d.ParentA::value());
}
)vs",
		    "7\n1\n",
		    "CORE-01 field stays dot, alias bypasses conflict");

		CompileMustFail(R"vs(
class Helper { public: int value() { return 7; } };
class A { public: virtual int value() { return 1; } };
class D : public A { public: Helper A = Helper(); int value() override { return 2; } };
void main() { D d = D(); print(d.A::value()); }
)vs",
		    "CORE-01 field-vs-ancestor conflict rejected");

		// Negative: pure virtual, non-ancestor, reverse-cast, inaccessible, const object mutating.
		CompileMustFail(R"vs(
interface I { virtual int pure() = 0; };
class D : public I { public: int pure() override { return 1; } };
void main() { D d = D(); print(d.I::pure()); }
)vs",
		    "CORE-01 reject pure virtual ancestor call");

		CompileMustFail(R"vs(
class U { public: int f() { return 1; } };
class D { public: int f() { return 2; } };
void main() { D d = D(); print(d.U::f()); }
)vs",
		    "CORE-01 reject non-ancestor");

		CompileMustFail(R"vs(
class A { public: virtual int value() { return 1; } };
class B : public A { public: int value() override { return 2; } };
void main() { A a = B(); print(a.B::value()); }
)vs",
		    "CORE-01 reject reverse cast a.B::value()");

		CompileMustFail(R"vs(
class A { private: int secret() { return 1; } };
class B : public A { public: int callSecret() { return A::secret(); } };
void main() { B b = B(); print(b.callSecret()); }
)vs",
		    "CORE-01 reject inaccessible private ancestor method");

		CompileMustFail(R"vs(
class A { public: int x = 1; void mutate() { x = 2; } };
class B : public A {};
void main() { const B b = B(); b.A::mutate(); }
)vs",
		    "CORE-01 reject non-const ancestor method on const object");
	}

	void TestCore03()
	{
		// User shadows pair, handle, and print; std:: and ::std:: stay isolated.
		RunExpectOutput(R"vs(
class pair<K, V> {
public:
    int tag = 67;
};
class handle<T> {
public:
    int tag = 89;
};
struct P {
    int x = 5;
};
void print(int x) {
    // user shadow swallows output
}
void main() {
    pair<int, int> up = pair<int, int>();
    std::pair<int, int> sp = std::pair<int, int>();
    sp.first = 3;
    sp.second = 4;
    ::std::pair<int, int> gsp = ::std::pair<int, int>();
    gsp.first = 8;
    gsp.second = 9;
    handle<P> uh = handle<P>();
    P p = P();
    std::shared<P> sh = std::shared<P>(p);
    std::handle<P> hh = sh;
    std::print(up.tag);
    std::print(sp.first);
    std::print(sp.second);
    ::std::print(gsp.first + gsp.second);
    std::print(uh.tag);
    std::print(hh.value.x);
}
)vs",
		    "67\n3\n4\n17\n89\n5\n",
		    "CORE-03 std:: and ::std:: isolation");

		// std::pair must NOT expose user pair's .tag field.
		CompileMustFail(R"vs(
class pair<K, V> { public: int tag = 67; };
void main() { std::pair<int, int> sp = std::pair<int, int>(); std::print(sp.tag); }
)vs",
		    "CORE-03 std::pair rejects user .tag");

		// Missing delegate.vs import must reject std::delegate<int> even if user defines delegate<T>.
		CompileMustFail(R"vs(
class delegate<T> { public: int tag = 1; };
void main() { std::delegate<int> d = std::delegate<int>(); }
)vs",
		    "CORE-03 std::delegate requires delegate.vs even with user delegate");
	}

	void TestCore05()
	{
		// Clean source display names in missing-return and conditional-mismatch diagnostics (no \x1f or #fn#).
		CompileMustFail(R"vs(
namespace Demo {
    int missingReturn(int x) {
        if (x > 0) return x;
    }
}
void main() { Demo::missingReturn(1); }
)vs",
		    "CORE-05 missing return clean display name");

		CompileMustFail(R"vs(
class Alpha {};
class Beta {};
void main() {
    bool c = true;
    auto x = c ? Alpha() : Beta();
}
)vs",
		    "CORE-05 conditional mismatch clean display name");
	}

	void TestLang01ConversionBorrow()
	{
		// Conversion-borrow (C -> const C const&) prints 7, 7 for BOTH unmarked and explicit &x, matching local_case().
		// Direct borrow (C -> C const&) prints 7, 22 for BOTH unmarked and explicit &x.
		RunExpectOutput(R"vs(
class C {
public:
    int v = 0;
    C(int x) { v = x; }
    int read() const { return v; }
};
void local_case() {
    C src = C(7);
    const C const& a = src;
    print(a.read());
    src = C(22);
    print(a.read());
}
void watch_const(const C const& a, C& b) {
    print(a.read());
    b = C(22);
    print(a.read());
}
void watch_direct(C const& a, C& b) {
    print(a.read());
    b = C(22);
    print(a.read());
}
void main() {
    local_case();
    C s1 = C(7);
    watch_const(s1, s1);
    C s2 = C(7);
    watch_const(&s2, &s2);
    C s3 = C(7);
    watch_direct(s3, s3);
    C s4 = C(7);
    watch_direct(&s4, &s4);
}
)vs",
		    "7\n7\n7\n7\n7\n7\n7\n22\n7\n22\n",
		    "LANG-01 conversion-borrow 7,7 vs direct 7,22");
	}

	void TestLang01TwoLevelConstMatrix48()
	{
		// 4 source types x 4 target ref types x 3 binding sites = 48 cells.
		// Index: 0 = C, 1 = C const, 2 = const C, 3 = const C const
		const char* SourceDecls[4] = {
		    "C src = C(5);",
		    "C const src = C(5);",
		    "const C src = C(5);",
		    "const C const src = C(5);",
		};
		const char* TargetTypes[4] = {
		    "C&",
		    "C const&",
		    "const C&",
		    "const C const&",
		};
		// Allowed matrix [SrcIdx][TgtIdx]:
		// 0 (C)            -> C& (Y), C const& (Y), const C& (N), const C const& (Y - TempBorrow)
		// 1 (C const)      -> C& (N), C const& (Y), const C& (N), const C const& (Y - TempBorrow)
		// 2 (const C)      -> C& (N), C const& (N), const C& (Y), const C const& (Y - Direct)
		// 3 (const C const)-> C& (N), C const& (N), const C& (N), const C const& (Y - Direct)
		const bool Allowed[4][4] = {
		    {true,  true,  false, true},
		    {false, true,  false, true},
		    {false, false, true,  true},
		    {false, false, false, true},
		};
		const std::string Preamble =
		    "class C { public: int v = 0; C(int x) { v = x; } int read() const { return v; } };\n";
		for (int S = 0; S < 4; ++S)
		{
			for (int T = 0; T < 4; ++T)
			{
				const bool Expected = Allowed[S][T];
				// Site 0: local reference binding
				{
					const std::string Src = Preamble +
					    "void main() { " + SourceDecls[S] + " " + TargetTypes[T] + " r = src; print(r.read()); }\n";
					const std::string Label = "48-matrix local S=" + std::to_string(S) + " T=" + std::to_string(T);
					if (Expected) RunExpectOutput(Src, "5\n", Label.c_str());
					else CompileMustFail(Src, Label.c_str());
				}
				// Site 1: unmarked call f(src)
				{
					const std::string Src = Preamble +
					    "int f(" + TargetTypes[T] + " r) { return r.read(); }\n" +
					    "void main() { " + SourceDecls[S] + " print(f(src)); }\n";
					const std::string Label = "48-matrix call(src) S=" + std::to_string(S) + " T=" + std::to_string(T);
					if (Expected) RunExpectOutput(Src, "5\n", Label.c_str());
					else CompileMustFail(Src, Label.c_str());
				}
				// Site 2: explicit ref call f(&src)
				{
					const std::string Src = Preamble +
					    "int f(" + TargetTypes[T] + " r) { return r.read(); }\n" +
					    "void main() { " + SourceDecls[S] + " print(f(&src)); }\n";
					const std::string Label = "48-matrix call(&src) S=" + std::to_string(S) + " T=" + std::to_string(T);
					if (Expected) RunExpectOutput(Src, "5\n", Label.c_str());
					else CompileMustFail(Src, Label.c_str());
				}
			}
		}
	}

	void TestLang01ParetoOverloads()
	{
		// Test BOTH declaration orders for every pair in plan L235-245.
		for (int Order = 0; Order < 2; ++Order)
		{
			const std::string Suffix = Order == 0 ? " (order A)" : " (order B)";
			// f(double) vs f(int&)
			{
				const std::string Fns = Order == 0
				    ? "int f(double x){return 1;} int f(int& x){x+=1; return 2;}\n"
				    : "int f(int& x){x+=1; return 2;} int f(double x){return 1;}\n";
				RunExpectOutput(Fns + "void main(){ int a=10; print(f(a)); print(a); print(f(&a)); print(a); print(f(1)); }",
				    "2\n11\n2\n12\n1\n", ("LANG-01 Pareto f(double) vs f(int&)" + Suffix).c_str());
			}
			// f(int) vs f(int&)
			{
				const std::string Fns = Order == 0
				    ? "int f(int x){return 1;} int f(int& x){x+=1; return 2;}\n"
				    : "int f(int& x){x+=1; return 2;} int f(int x){return 1;}\n";
				RunExpectOutput(Fns + "void main(){ int a=10; print(f(a)); print(a); print(f(&a)); print(a); }",
				    "1\n10\n2\n11\n", ("LANG-01 Pareto f(int) vs f(int&)" + Suffix).c_str());
			}
			// f(int) vs f(const int&)
			{
				const std::string Fns = Order == 0
				    ? "int f(int x){return 1;} int f(const int& x){return 2;}\n"
				    : "int f(const int& x){return 2;} int f(int x){return 1;}\n";
				RunExpectOutput(Fns + "void main(){ int a=10; const int c=20; print(f(a)); print(f(&a)); print(f(c)); print(f(&c)); }",
				    "1\n2\n1\n2\n", ("LANG-01 Pareto f(int) vs f(const int&)" + Suffix).c_str());
			}
			// f(int&) vs f(const int&)
			{
				const std::string Fns = Order == 0
				    ? "int f(int& x){return 1;} int f(const int& x){return 2;}\n"
				    : "int f(const int& x){return 2;} int f(int& x){return 1;}\n";
				RunExpectOutput(Fns + "void main(){ int a=10; const int c=20; print(f(a)); print(f(&a)); print(f(c)); print(f(&c)); }",
				    "1\n1\n2\n2\n", ("LANG-01 Pareto f(int&) vs f(const int&)" + Suffix).c_str());
			}
			// (int, int&) vs (int&, int)
			{
				const std::string Fns = Order == 0
				    ? "int f(int x, int& y){return 1;} int f(int& x, int y){return 2;}\n"
				    : "int f(int& x, int y){return 2;} int f(int x, int& y){return 1;}\n";
				RunExpectOutput(Fns + "void main(){ int a=1; int b=2; print(f(a, &b)); print(f(&a, b)); }",
				    "1\n2\n", ("LANG-01 Pareto (int,int&) vs (int&,int) disambiguated" + Suffix).c_str());
				CompileMustFail(Fns + "void main(){ int a=1; int b=2; print(f(a, b)); }",
				    ("LANG-01 Pareto (int,int&) vs (int&,int) ambiguous f(a,b)" + Suffix).c_str());
				CompileMustFail(Fns + "void main(){ int a=1; int b=2; print(f(&a, &b)); }",
				    ("LANG-01 Pareto (int,int&) vs (int&,int) reject f(&a,&b)" + Suffix).c_str());
			}
		}

		// Explicit &a never falls back to by-value f(int).
		CompileMustFail("int f(int x){return x;} void main(){ int a=1; print(f(&a)); }",
		    "LANG-01 explicit &a never falls back to by-value");
	}

	void TestLang01RefIdentifierAndRemovedSyntax()
	{
		// `ref` is now a normal identifier (variable, function, class name).
		RunExpectOutput(R"vs(
void bump(int& v) { v += 1; }
class ref {
public:
    int v = 4;
};
void main() {
    int ref_v = 7;
    bump(&ref_v);
    bump(ref_v);
    print(ref_v);
    ref obj = ref();
    print(obj.v);
}
)vs",
		    "9\n4\n",
		    "LANG-01 ref as class name");

		RunExpectOutput(R"vs(
void bump(int& v) { v += 1; }
void main() {
    int ref = 7;
    bump(&ref);
    bump(ref);
    print(ref);
}
)vs",
		    "9\n",
		    "LANG-01 ref as variable name");

		// Removed legacy forms must all fail to parse/compile.
		CompileMustFail("void main(){ int a=1; ref int x = a; }", "LANG-01 reject local ref int");
		CompileMustFail("void main(){ int a=1; const ref int x = a; }", "LANG-01 reject local const ref int");
		CompileMustFail("void main(){ int a=1; & int x = a; }", "LANG-01 reject local & int");
		CompileMustFail("void f(ref int x){} void main(){}", "LANG-01 reject param ref int");
		CompileMustFail("void f(& int x){} void main(){}", "LANG-01 reject param & int");
		CompileMustFail("void f(int& x){} void main(){ int a=1; f(ref a); }", "LANG-01 reject call f(ref a)");
		CompileMustFail("void main(){ auto g = [](ref x) -> int { return x; }; }", "LANG-01 reject lambda [](ref x)");
		CompileMustFail("void main(){ auto g = [](&x) -> int { return x; }; }", "LANG-01 reject lambda [](&x)");
	}

	void TestPartAPolishRegressions()
	{
		// 1. Infinite-loop / unreachable-exit branch target must stay within Function.Code.size()
		//    so BuildCompiledFunctionPlan succeeds while CORE-04 missing-return stays intact.
		{
			const auto Compiled = VeroScript::VeroScriptCompile::CompileSource(R"vs(
class Runner {
public:
    void Burn() { while (true) {} }
};
int spin() { while (true) {} }
int branch_ret(bool c) { if (c) { return 1; } else { return 2; } }
void main() { print(branch_ret(true)); }
)vs",
			    "parta-infinite-loop.vs");
			Check(Compiled.bSuccess && Compiled.Module, "PartA infinite-loop compiles cleanly");
			if (Compiled.bSuccess && Compiled.Module)
			{
				for (const auto& Fn : Compiled.Module->Functions)
				{
					if (Fn.Name.find("Burn") != std::string::npos ||
					    Fn.Name == "spin" ||
					    Fn.Name == "branch_ret")
					{
						std::vector<VeroScript::FCompiledInstruction> Plan;
						std::string Reason;
						Check(VeroScript::BuildCompiledFunctionPlan(Fn, Plan, Reason),
						    ("PartA BuildCompiledFunctionPlan succeeds for " + Fn.Name + " (" + Reason + ")").c_str());
					}
				}
			}
			CompileMustFail("int missing(bool c) { if (c) { return 1; } } void main() {}",
			    "PartA CORE-04 missing-return diagnostic preserved");
		}

		// 2. Global variable named `shared` must not be rewritten to builtin type `handle`
		//    when accessed via `.` (`shared.value`), while `shared<T>` / `std::shared<T>` still work.
		RunExpectOutput(R"vs(
import "concurrent.vs";
class Box { public: int value = 7; };
Box shared = Box();
optional<Box> held = optional<Box>(shared);
export void check_alias(channel<int> output) {
    held.get().value = 9;
    output.send(shared.value);
}
void main() {
    channel<int> output = channel<int>();
    int id = std::concurrent::spawn("check_alias", output);
    std::concurrent::join_task(id);
    print(output.recv());
    print(shared.value);
    std::shared<Box> h = std::shared<Box>(shared);
    print(h.get().value);
}
)vs",
		    "9\n7\n7\n",
		    "PartA global variable named shared with concurrent.vs and std::shared<Box>");
	}
} // namespace

int main()
{
	(void)VeroScript::Locale::TrySetLanguageFromTag("en-US");
	TestCore02();
	TestCore01();
	TestCore03();
	TestCore05();
	TestLang01ConversionBorrow();
	TestLang01TwoLevelConstMatrix48();
	TestLang01ParetoOverloads();
	TestLang01RefIdentifierAndRemovedSyntax();
	TestPartAPolishRegressions();

	if (GFailures != 0)
	{
		std::cerr << GFailures << " VeroScript071SemanticsTests failure(s)\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript071SemanticsTests passed\n";
	return EXIT_SUCCESS;
}
