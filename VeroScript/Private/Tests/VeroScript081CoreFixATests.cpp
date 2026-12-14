// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestEngine.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptLexer.h"
#include "VeroScriptParser.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptTemplateQuery.h"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace VeroScript;

namespace
{
	int GFailures = 0;

	bool RunExpectOutput(const std::string& Source, const std::string& Expected, const char* Label)
	{
		std::ostringstream Out;
		std::ostringstream Err;
		const FRunResult Res =
		    Test::FEngine::RunSource(Source, "<081-core-fix-a>", Out, Err, ERunMode::Script);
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
		const FRunResult Res =
		    Test::FEngine::RunSource(Source, "<081-core-fix-a-neg>", Out, Err, ERunMode::Script);
		if (Res.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly succeeded! Output:\n" << Out.str() << '\n';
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
		return true;
	}

	void ExpectEq(const std::string& Actual, const std::string& Expected, const char* Label)
	{
		if (Actual != Expected)
		{
			std::cerr << "FAIL [" << Label << "]: expected '" << Expected << "', got '" << Actual << "'\n";
			++GFailures;
		}
	}

	void TestFix01ConstantEvaluationIdentity()
	{
		// cache.txt K0-K6
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){constexpr int k=f(1);print(k);}",
		    "1\n", "FIX01-K0");
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){constexpr int k=f<int>(1);print(k);}",
		    "2\n", "FIX01-K1");
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){constexpr int k=10*f(1)+f<int>(1);print(k);}",
		    "12\n", "FIX01-K2");
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){constexpr int k=10*f<int>(1)+f(1);print(k);}",
		    "21\n", "FIX01-K3");
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){constexpr int k=10*f(2)+f<int>(1);print(k);}",
		    "12\n", "FIX01-K4");
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){int k=10*f(1)+f<int>(1);print(k);}",
		    "12\n", "FIX01-K5");
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){int k=10*f<int>(1)+f(1);print(k);}",
		    "21\n", "FIX01-K6");

		// extra.txt EX9, EX7, EX8
		RunExpectOutput(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(int x){return 2;}void main(){print(f(1));print(f<int>(1));constexpr int n=10*f(1)+f<int>(1);print(n);}",
		    "1\n2\n12\n", "FIX01-EX9");
		CompileMustFail(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(T x,T y){if(x>0)return 2;else return missing();}void main(){constexpr int n=f(2)+f(2,2);print(n);}",
		    "FIX01-EX7");
		CompileMustFail(
		    "template<T> constexpr int f(T x){return 1;}template<T> constexpr int f(T x,T y){if(x>0)return 2;else return missing();}void main(){constexpr int n=f(2,2)+f(2);print(n);}",
		    "FIX01-EX8");

		// other.txt Z6, Z7
		RunExpectOutput(
		    "class X{public:static constexpr int f(int n){return 1;}static constexpr int f(int64 n){return 2;}};void main(){constexpr int a=10*X::f(1)+X::f(1i64);print(a);}",
		    "12\n", "FIX01-Z6");
		RunExpectOutput(
		    "class X{public:static constexpr int f(int n){return 1;}static constexpr int f(int64 n){return 2;}};void main(){int a=10*X::f(1)+X::f(1i64);print(a);}",
		    "12\n", "FIX01-Z7");

		// Same-name constexpr in distinct namespaces, legal recursion, cyclic rejection
		RunExpectOutput(R"vs(
namespace A { constexpr int f(int x) { return x + 1; } }
namespace B { constexpr int f(int x) { return x + 2; } }
constexpr int fact(int n) { if (n <= 1) return 1; return n * fact(n - 1); }
void main() {
    constexpr int v = 10 * A::f(1) + B::f(1);
    constexpr int f5 = fact(5);
    print(v);
    print(f5);
}
)vs",
		    "23\n120\n", "FIX01-NamespaceAndRecursion");

		CompileMustFail(R"vs(
constexpr int loop(int n) { return loop(n); }
void main() { constexpr int x = loop(1); print(x); }
)vs",
		    "FIX01-CyclicConstexpr");
	}

	void TestFix02TemplateArgumentValidation()
	{
		// extra.txt EX0-EX6
		CompileMustFail("template<T> using Ignore = int; void main(){Ignore<MissingType> n=1;print(n);}", "FIX02-EX0");
		CompileMustFail("template<int N> using Ignore = int; void main(){Ignore<string> n=1;print(n);}", "FIX02-EX1");
		CompileMustFail("template<T> using Ignore = int; void main(){Ignore<123> n=1;print(n);}", "FIX02-EX2");
		RunExpectOutput("template<T> using Ignore = int; void main(){Ignore<int> n=1;print(n);}", "1\n", "FIX02-EX3");
		RunExpectOutput("template<T> using Ignore = int; template<T> T id(T x){ Ignore<T> y=1; return x; } void main(){print(id(2));}", "2\n", "FIX02-EX4");
		CompileMustFail("template<T> int flag(){return 42;} void main(){print(flag<MissingType>());}", "FIX02-EX5");
		CompileMustFail("template<T> int flag(){return 42;} void main(){print(flag<123>());}", "FIX02-EX6");

		// other.txt Z2-Z5, Z8-Z9
		RunExpectOutput("template<T> int flag(){return 42;} void main(){print(flag<int>());}", "42\n", "FIX02-Z2");
		CompileMustFail("template<T> int flag(){return 42;} void main(){print(flag<1+2>());}", "FIX02-Z3");
		RunExpectOutput("template<T> int flag(){return 42;} void main(){print(flag<void>());}", "42\n", "FIX02-Z4-Void");
		RunExpectOutput("template<int N> using Ignore = int;void main(){Ignore<3> n=1;print(n);}", "1\n", "FIX02-Z5");
		CompileMustFail("template<T> int f(int x){return 2;}void main(){print(f<MissingType>(1));}", "FIX02-Z8");
		RunExpectOutput("template<T> int flag(){return 42;} void main(){print(flag<string>());}", "42\n", "FIX02-Z9");

		// bounds.txt B3-B5 & cache.txt K9
		CompileMustFail("template<T> struct Box{int value;};void main(){Box<MissingType> q=Box<MissingType>();print(1);}", "FIX02-B3");
		CompileMustFail("template<T> struct Box{int value;};void main(){Box<123> q=Box<123>();print(1);}", "FIX02-B4");
		RunExpectOutput("template<T> struct Box{int value;};void main(){Box<int> q=Box<int>();print(1);}", "1\n", "FIX02-B5");
		CompileMustFail("template<int N> int flag(){return 42;} void main(){print(flag<string>());}", "FIX02-K9");
	}

	void TestFix03OverloadResolutionAndQueries()
	{
		// cexpr.txt C1-C7, R00-R12
		CompileMustFail("constexpr int pick(int a,int64 b){return 1;} template<typename T> constexpr int pick(int64 a,T b){return 2;} void main(){constexpr int x=pick(1,2);print(x);}", "FIX03-C1");
		CompileMustFail("constexpr int pick(int a,int64 b){return 1;} template<typename T> constexpr int pick(int64 a,T b){return 2;} void main(){int x=pick(1,2);print(x);}", "FIX03-C2");
		CompileMustFail("constexpr int pick(int a,int64 b){return 1;} template<typename T> constexpr int pick(int64 a,T b){return 2;} void main(){if constexpr(pick(1,2)==2)print(2);else print(1);}", "FIX03-C3");
		CompileMustFail("constexpr int pick(int a,int64 b){return 1;} template<typename T> constexpr int pick(int64 a,T b){return 2;} constexpr int n=pick(1,2);void main(){print(n);}", "FIX03-C4");
		RunExpectOutput("constexpr int pick(int a,int64 b){return 1;} template<typename T> constexpr int pick(int64 a,T b){return 2;} void main(){constexpr int x=pick<int>(1,2);print(x);}", "2\n", "FIX03-C5");
		RunExpectOutput("constexpr int pick(int a,int64 b){return 1;} template<typename T> constexpr int pick(int64 a,T b){return 2;} void main(){constexpr int x=pick(1,2i64);print(x);}", "1\n", "FIX03-C6");
		RunExpectOutput("constexpr int pick(int a,int64 b){return 1;} template<typename T> constexpr int pick(int64 a,T b){return 2;} void main(){constexpr int x=pick(1i64,2);print(x);}", "2\n", "FIX03-C7");

		CompileMustFail("template<int N> constexpr int val() requires (N>0){return 42;} void main(){constexpr int x=val<0>();print(x);}", "FIX03-R00");
		RunExpectOutput("template<int N> constexpr int val() requires (N>0){return 42;} void main(){constexpr int x=val<1>();print(x);}", "42\n", "FIX03-R01");
		CompileMustFail("interface I{virtual int read()=0;}template<typename T> constexpr int val(T input) where T:I{return 42;} void main(){constexpr int x=val(1);print(x);}", "FIX03-R02");
		CompileMustFail("template<int N> constexpr int val() requires (N>0){return 42;} void main(){int x=val<0>();print(x);}", "FIX03-R10");
		RunExpectOutput("template<int N> constexpr int val() requires (N>0){return 42;} void main(){int x=val<1>();print(x);}", "42\n", "FIX03-R11");
		CompileMustFail("interface I{virtual int read()=0;}template<typename T> constexpr int val(T input) where T:I{return 42;} void main(){int x=val(1);print(x);}", "FIX03-R12");

		// concept.txt Q00-Q4
		CompileMustFail("concept Readable<T> = requires(T x) { x.read(); }; template<Readable T> constexpr int val(T x){return 42;} void main(){constexpr int n=val(1);print(n);}", "FIX03-Q00");
		CompileMustFail("concept Readable<T> = requires(T x) { x.read(); }; template<Readable T> constexpr int val(T x){return 42;} void main(){int n=val(1);print(n);}", "FIX03-Q01");
		CompileMustFail("concept Readable<T> = requires(T x) { x.read(); }; template<T> constexpr int val(T x) requires Readable<T>{return 42;} void main(){constexpr int n=val<int>(1);print(n);}", "FIX03-Q10");
		CompileMustFail("concept Readable<T> = requires(T x) { x.read(); }; template<T> constexpr int val(T x) requires Readable<T>{return 42;} void main(){int n=val<int>(1);print(n);}", "FIX03-Q11");
		RunExpectOutput("concept Readable<T> = requires(T x) { x.read(); }; template<Readable T> constexpr int val(T x){return 42;} constexpr int val(int64 x){return 3;} void main(){constexpr int n=val(1);print(n);}", "3\n", "FIX03-Q20");
		RunExpectOutput("concept Readable<T> = requires(T x) { x.read(); }; template<Readable T> constexpr int val(T x){return 42;} constexpr int val(int64 x){return 3;} void main(){int n=val(1);print(n);}", "3\n", "FIX03-Q21");
		CompileMustFail("template<int N> constexpr int val() requires (N>0){return 42;} template<int N> int run(){return N;} void main(){print(run<val<0>()>());}", "FIX03-Q4");

		// mixedConst.txt & mixed.txt & querycall.txt
		CompileMustFail("constexpr int pick(int a,int64 b){return 1;} template<T> constexpr int pick(int64 a,T b){return 2;} void main(){constexpr int x=pick(1,2);print(x);}", "FIX03-K00");
		CompileMustFail("constexpr int pick(int a,int64 b){return 1;} template<T> constexpr int pick(int64 a,T b){return 2;} void main(){int x=pick(1,2);print(x);}", "FIX03-K01");
		CompileMustFail("constexpr int pick(int a,long b){return 1;} template<T> constexpr int pick(long a,T b){return 2;} void main(){constexpr int x=pick(1,2);print(x);}", "FIX03-K10");
		CompileMustFail("constexpr int pick(int a,long b){return 1;} template<T> constexpr int pick(long a,T b){return 2;} void main(){int x=pick(1,2);print(x);}", "FIX03-K11");
		CompileMustFail("int pick(int a,double b){return 1;} template<T> int pick(double a,T b){return 2;} void main(){print(pick(1,2));}", "FIX03-M1");
		CompileMustFail("int pick(int a,double b){return 1;} int pick(double a,int b){return 2;} void main(){print(pick(1,2));}", "FIX03-M2");
		CompileMustFail("template<T> int pick(double a,T b){return 2;} int pick(int a,double b){return 1;} void main(){print(pick(1,2));}", "FIX03-M3");
		RunExpectOutput("int pick(int a,int b){return 1;} template<T> int pick(double a,T b){return 2;} void main(){print(pick(1,2));}", "1\n", "FIX03-M4");
		CompileMustFail("int pick(int a,int64 b){return 1;} template<typename T> string pick(int64 a,T b){return \"b\";} void main(){print(pick(1,2));}", "FIX03-QY0");
		RunExpectOutput("int pick(int a,int64 b){return 1;} template<typename T> string pick(int64 a,T b){return \"b\";} void main(){print(pick(1i64,2));}", "b\n", "FIX03-QY1");
		RunExpectOutput("int pick(int a,int64 b){return 1;} template<typename T> string pick(int64 a,T b){return \"b\";} void main(){print(pick(1,2i64));}", "1\n", "FIX03-QY2");

		// Y6: Query & QuerySame via FTemplateCallTypeQuery
		{
			auto C = VeroScriptCompile::CompileSource(R"vs(
concept Readable<T> = requires(T x) { x.read(); };
template<Readable T> int val(T x){return 42;}
int pick(int a,int64 b){return 1;} template<typename T> string pick(int64 a,T b){return "b";}
int foo(string x){return 1;}
template<T> T identity(T x){return x;}
void main(){}
)vs",
			    "query.vs");
			if (!C.bSuccess || !C.PreparedProgram)
			{
				std::cerr << "FAIL [FIX03-Query-Compile]: " << C.Error.Message << '\n';
				++GFailures;
			}
			else
			{
				auto& P = C.PreparedProgram->GetProgram();
				FTemplateCallTypeQuery Q(P, nullptr, P.EntryModulePath, {});
				ExpectEq(Q.ResolveReturnType({}, "pick", {"int64", "int"}), "string", "FIX03-Query-pick-int64-int");
				ExpectEq(Q.ResolveReturnType({}, "pick", {"int", "int64"}), "int", "FIX03-Query-pick-int-int64");
				ExpectEq(Q.ResolveReturnType({}, "pick", {"int", "int"}), "", "FIX03-Query-pick-ambiguous");
				ExpectEq(Q.ResolveReturnType({}, "val", {"int"}), "", "FIX03-Query-val-unsatisfied");
				ExpectEq(Q.ResolveReturnType({}, "foo", {"int"}), "", "FIX03-Query-foo-mismatch");
				ExpectEq(Q.ResolveReturnType({}, "identity", {"int"}), "int", "FIX03-Query-identity-after-fail");
			}
		}
		{
			auto C = VeroScriptCompile::CompileSource(R"vs(
concept Readable<T> = requires(T x) { x.read(); };
template<Readable T> int val(T x){return 42;}
int pick(int a,int64 b){return 1;} template<typename T> int pick(int64 a,T b){return 2;}
int foo(string x){return 1;}
template<T> T identity(T x){return x;}
void main(){}
)vs",
			    "query_same.vs");
			if (!C.bSuccess || !C.PreparedProgram)
			{
				std::cerr << "FAIL [FIX03-QuerySame-Compile]: " << C.Error.Message << '\n';
				++GFailures;
			}
			else
			{
				auto& P = C.PreparedProgram->GetProgram();
				FTemplateCallTypeQuery Q(P, nullptr, P.EntryModulePath, {});
				ExpectEq(Q.ResolveReturnType({}, "pick", {"int", "int"}), "", "FIX03-QuerySame-pick-ambiguous");
				ExpectEq(Q.ResolveReturnType({}, "val", {"int"}), "", "FIX03-QuerySame-val-unsatisfied");
				ExpectEq(Q.ResolveReturnType({}, "foo", {"int"}), "", "FIX03-QuerySame-foo-mismatch");
				ExpectEq(Q.ResolveReturnType({}, "identity", {"int"}), "int", "FIX03-QuerySame-identity-after-fail");
			}
		}

		// Z1: Pareto multi-arg ambiguity for constructors (both declaration orders)
		CompileMustFail(R"vs(
struct S {
    int tag = 0;
    S(int a, double b, double c) { tag = 1; }
    S(double a, int b, int c) { tag = 2; }
};
void main() { S s = S(1, 2, 3); print(s.tag); }
)vs",
		    "FIX03-Z1-Ctor-Order1");
		CompileMustFail(R"vs(
struct S {
    int tag = 0;
    S(double a, int b, int c) { tag = 2; }
    S(int a, double b, double c) { tag = 1; }
};
void main() { S s = S(1, 2, 3); print(s.tag); }
)vs",
		    "FIX03-Z1-Ctor-Order2");
		RunExpectOutput(R"vs(
struct S {
    int tag = 0;
    S(int a, double b, double c) { tag = 1; }
    S(double a, int b, int c) { tag = 2; }
};
void main() {
    S s1 = S(1, 2.0, 3.0);
    S s2 = S(1.0, 2, 3);
    print(s1.tag);
    print(s2.tag);
}
)vs",
		    "1\n2\n", "FIX03-Z1-Ctor-Exact");

		// Z2: Single-arg by-value preferred over ref, explicit &x picks mutable ref (free, method, ctor)
		RunExpectOutput(R"vs(
int f(int x) { return 1; }
int f(int& x) { x = 8; return 2; }
struct C {
    int tag = 0;
    C(int x) { tag = 1; }
    C(int& x) { x = 8; tag = 2; }
};
struct CRev {
    int tag = 0;
    CRev(int& x) { x = 8; tag = 2; }
    CRev(int x) { tag = 1; }
};
void main() {
    int x = 3;
    print(f(x));
    print(x);
    print(f(&x));
    print(x);

    int y = 3;
    C c1 = C(y);
    print(c1.tag);
    print(y);
    C c2 = C(&y);
    print(c2.tag);
    print(y);

    int z = 3;
    CRev r1 = CRev(z);
    print(r1.tag);
    print(z);
    CRev r2 = CRev(&z);
    print(r2.tag);
    print(z);
}
)vs",
		    "1\n3\n2\n8\n1\n3\n2\n8\n1\n3\n2\n8\n", "FIX03-Z2-ByValVsRef");

		// Z2: Multi-arg ref ambiguity for constructors
		CompileMustFail(R"vs(
struct P {
    int tag = 0;
    P(int a, int& b) { tag = 1; }
    P(int& a, int b) { tag = 2; }
};
void main() { int a = 1; int b = 2; P p = P(a, b); print(p.tag); }
)vs",
		    "FIX03-Z2-Ctor-MultiRef-Ambig");
		RunExpectOutput(R"vs(
struct P {
    int tag = 0;
    P(int a, int& b) { b = 10; tag = 1; }
    P(int& a, int b) { a = 20; tag = 2; }
};
void main() {
    int a = 1;
    int b = 2;
    P p1 = P(a, &b);
    P p2 = P(&a, b);
    print(p1.tag);
    print(p2.tag);
    print(a);
    print(b);
}
)vs",
		    "1\n2\n20\n10\n", "FIX03-Z2-Ctor-MultiRef-Explicit");
	}

	void TestFix08RefArgFailureAndRecovery()
	{
		// Z5: Reference argument failures must reject compilation, never emit partial module
		CompileMustFail(
		    "void pass(int& x){print(25);}void run(){int v=8;print(20);pass(missing);print(30);}void main(){print(10);run();print(40);}",
		    "FIX08-q000", "missing");
		RunExpectOutput(
		    "void pass(int& x){print(25);}void run(){int v=8;print(20);pass(v);print(30);}void main(){print(10);run();print(40);}",
		    "10\n20\n25\n30\n40\n", "FIX08-q001");
		CompileMustFail(
		    "void pass(const int& x){print(25);}void run(){int v=8;print(20);pass(missing);print(30);}void main(){print(10);run();print(40);}",
		    "FIX08-q100", "missing");
		CompileMustFail(
		    "void pass(int& x){print(25);}void run(){int v=8;print(20);pass(&missing);print(30);}void main(){print(10);run();print(40);}",
		    "FIX08-q003", "missing");
		CompileMustFail(
		    "struct S{S(int& x){print(25);}};void run(){int v=8;print(20);S s=S(missing);print(30);}void main(){print(10);run();print(40);}",
		    "FIX08-q030", "missing");

		// Z6: SetCollectMultipleErrors modes (first-error, max 1, max 2) + compiler reuse recovery
		const std::string TwoErrorsSource = R"vs(
void pass(int& x) { print(x); }
void f1() { pass(missing1); }
void f2() { pass(missing2); }
void ok() { print(42); }
void main() { ok(); }
)vs";
		const std::string FixedSource = R"vs(
void pass(int& x) { x = 9; }
void main() { int v = 1; pass(v); print(v); }
)vs";

		auto ParseProg = [](const std::string& Source) -> std::unique_ptr<FProgram>
		{
			VeroScriptLexer Lexer(Source);
			const auto Tokens = Lexer.Tokenize();
			if (Lexer.HasError()) return nullptr;
			VeroScriptParser Parser(Tokens, "z6.vs");
			auto Program = Parser.ParseProgram();
			return Parser.HasError() ? nullptr : std::move(Program);
		};

		VeroScriptCompiler Compiler;
		{
			auto Prog = ParseProg(TwoErrorsSource);
			Compiler.SetCollectMultipleErrors(false, 1);
			auto Mod = Compiler.Compile(*Prog);
			if (Mod != nullptr || !Compiler.HasError() || Compiler.GetDiagnostics().size() != 1 ||
			    Compiler.GetDiagnostics()[0].Message.find("missing1") == std::string::npos)
			{
				std::cerr << "FAIL [FIX08-Z6-FirstError]: unexpected result (mod=" << (Mod != nullptr)
				          << ", hasErr=" << Compiler.HasError() << ", count=" << Compiler.GetDiagnostics().size() << ")\n";
				++GFailures;
			}
		}
		{
			auto Prog = ParseProg(TwoErrorsSource);
			Compiler.SetCollectMultipleErrors(true, 1);
			auto Mod = Compiler.Compile(*Prog);
			if (Mod != nullptr || !Compiler.HasError() || Compiler.GetDiagnostics().size() != 1 ||
			    Compiler.GetDiagnostics()[0].Message.find("missing1") == std::string::npos)
			{
				std::cerr << "FAIL [FIX08-Z6-Max1]: unexpected result (mod=" << (Mod != nullptr)
				          << ", hasErr=" << Compiler.HasError() << ", count=" << Compiler.GetDiagnostics().size() << ")\n";
				++GFailures;
			}
		}
		{
			auto Prog = ParseProg(TwoErrorsSource);
			Compiler.SetCollectMultipleErrors(true, 2);
			auto Mod = Compiler.Compile(*Prog);
			if (Mod != nullptr || !Compiler.HasError() || Compiler.GetDiagnostics().size() != 2 ||
			    Compiler.GetDiagnostics()[0].Message.find("missing1") == std::string::npos ||
			    Compiler.GetDiagnostics()[1].Message.find("missing2") == std::string::npos)
			{
				std::cerr << "FAIL [FIX08-Z6-Max2]: unexpected result (mod=" << (Mod != nullptr)
				          << ", hasErr=" << Compiler.HasError() << ", count=" << Compiler.GetDiagnostics().size() << ")\n";
				for (std::size_t I = 0; I < Compiler.GetDiagnostics().size(); ++I)
				{
					std::cerr << "  diag[" << I << "]: " << Compiler.GetDiagnostics()[I].Message << "\n";
				}
				++GFailures;
			}
		}
		{
			// Recovery on the same compiler instance
			auto Prog = ParseProg(FixedSource);
			Compiler.SetCollectMultipleErrors(true, 8);
			auto Mod = Compiler.Compile(*Prog);
			if (Mod == nullptr || Compiler.HasError() || !Compiler.GetDiagnostics().empty())
			{
				std::cerr << "FAIL [FIX08-Z6-Recover]: recompile on same compiler failed: "
				          << Compiler.GetError().Message << '\n';
				++GFailures;
			}
		}

		// Z7: Unviable ref candidate + viable value candidate succeeds cleanly without leaking errors
		RunExpectOutput(R"vs(
int choose(int& x) { x = 9; return 1; }
int choose(double x) { return 2; }
void main() {
    print(choose(3.5));
    print(choose(1 + 2));
}
)vs",
		    "2\n2\n", "FIX08-Z7-SpeculativeRefFallback");
	}
} // namespace

int main()
{
	TestFix01ConstantEvaluationIdentity();
	TestFix02TemplateArgumentValidation();
	TestFix03OverloadResolutionAndQueries();
	TestFix08RefArgFailureAndRecovery();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081CoreFixATests FAILED with " << GFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "VeroScript081CoreFixATests PASSED.\n";
	return 0;
}
