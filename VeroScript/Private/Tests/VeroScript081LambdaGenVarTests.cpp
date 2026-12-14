// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptCompile.h"
#include "VeroScriptPackage.h"
#include "VeroScriptVm.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>

using namespace VeroScript;

namespace
{
	int GFailures = 0;

	bool RunExpectOutput(const std::string& Source, const std::string& Expected, const char* Label,
	    const std::unordered_map<std::string, std::string>* VirtualModules = nullptr)
	{
		FCompileOptions Opts;
		Opts.StdlibSearchPaths.push_back(VEROSCRIPT_TEST_STDLIB);
		FCompileResult Compiled;
		if (VirtualModules && !VirtualModules->empty())
		{
			const auto TempDir = std::filesystem::temp_directory_path() / "vs081_lam_gen_var_modtest";
			std::error_code Ec;
			std::filesystem::create_directories(TempDir, Ec);
			for (const auto& [Name, Text] : *VirtualModules)
			{
				std::ofstream F(TempDir / Name, std::ios::binary);
				F << Text;
			}
			const auto MainPath = TempDir / "main.vs";
			{
				std::ofstream F(MainPath, std::ios::binary);
				F << Source;
			}
			Compiled = VeroScriptCompile::CompileFile(MainPath.string(), Opts);
			std::filesystem::remove_all(TempDir, Ec);
		}
		else
		{
			Compiled = VeroScriptCompile::CompileSource(Source, "<081-lam-gen-var>", Opts);
		}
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

	bool CompileMustFail(const std::string& Source, const char* Label,
	    const char* ExpectedSubstring = nullptr, bool bForbidUnitSep = true)
	{
		const FCompileResult Compiled = VeroScriptCompile::CompileSource(Source, "<081-lam-gen-var-neg>");
		if (Compiled.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly compiled!\n";
			++GFailures;
			return false;
		}
		if (bForbidUnitSep)
		{
			if (Compiled.Error.Message.find('\x1F') != std::string::npos)
			{
				std::cerr << "FAIL [" << Label << "]: leaked U+001F in diagnostic: " << Compiled.Error.Message << '\n';
				++GFailures;
				return false;
			}
			for (const auto& D : Compiled.Diagnostics)
			{
				if (D.Message.find('\x1F') != std::string::npos)
				{
					std::cerr << "FAIL [" << Label << "]: leaked U+001F in diagnostic: " << D.Message << '\n';
					++GFailures;
					return false;
				}
			}
		}
		if (ExpectedSubstring)
		{
			bool bFound = Compiled.Error.Message.find(ExpectedSubstring) != std::string::npos;
			for (const auto& D : Compiled.Diagnostics)
			{
				if (D.Message.find(ExpectedSubstring) != std::string::npos)
				{
					bFound = true;
					break;
				}
			}
			if (!bFound)
			{
				std::cerr << "FAIL [" << Label << "]: expected substring '" << ExpectedSubstring
				          << "', got: " << Compiled.Error.Message << '\n';
				++GFailures;
				return false;
			}
		}
		return true;
	}

	void TestLam01AndY7()
	{
		// L1: Block & expression bodies with [], fn, function; omitted arrow, explicit arrow, contextual.
		RunExpectOutput(R"vs(
void main() {
	auto twice = [](int x) { return x + x; };
	auto inc = function(int x) => x + 1;
	auto f1 = fn(int x) => x * 2;
	auto f2 = fn(int x) { return x * 3; };
	auto zeroVoid = []() {};
	int hits = 0;
	auto side = [&hits]() { hits += 1; };
	zeroVoid();
	side();
	print(twice(3));
	print(inc(3));
	print(f1(4));
	print(f2(4));
	print(hits);
}
)vs",
		    "6\n4\n8\n12\n1\n", "L1: [], fn, function expr/block body return deduction");

		// L2: Rejections (mismatched return branches, missing return, untyped list/null, untyped param without context, -> auto).
		CompileMustFail("void main() { auto f = [](bool b) { if (b) return 1; return \"s\"; }; }",
		    "L2: mismatched return branches");
		CompileMustFail("void main() { auto f = [](bool b) { if (b) return 1; }; }",
		    "L2: missing return path");
		CompileMustFail("void main() { auto f = []() { return null; }; }",
		    "L2: bare null return");
		CompileMustFail("void main() { auto f = []() { return {1, 2}; }; }",
		    "L2: bare brace list return");
		CompileMustFail("void main() { auto f = [](x) { return x + 1; }; }",
		    "L2: untyped param without context");
		CompileMustFail("void main() { auto f = [](int x) -> auto { return x; }; }",
		    "L2: -> auto rejected");
		CompileMustFail("void main() { auto f = [](int x) -> const auto { return x; }; }",
		    "L2: -> const auto rejected");

		// L3: Value vs reference return paths.
		RunExpectOutput(R"vs(
int v = 5;
int& refValue() { return v; }
void main() {
	auto copy = []() { return refValue(); };
	fn()->int& f = []() { return refValue(); };
	fn()->int g = []() { return refValue(); };
	int c = copy();
	int x = g();
	f() = 9;
	print(c);
	print(x);
	print(v);
}
)vs",
		    "5\n5\n9\n", "L3: by-value default vs contextual ref return");
		CompileMustFail(R"vs(
int v = 5;
int& refValue() { return v; }
void main() {
	auto copy = []() { return refValue(); };
	copy() = 9;
}
)vs",
		    "L3: deduced by-value lambda result is not assignable");
		CompileMustFail(R"vs(
void main() {
	auto bad = []() -> int& { int local = 1; return local; };
}
)vs",
		    "L3: explicit ref return to local rejected");

		// L4: Init capture evaluated once; mutable copies share state; fresh closures independent.
		RunExpectOutput(R"vs(
int inits = 0;
int nextInit() { inits += 1; return 10; }
void main() {
	auto c1 = [n = nextInit()]() mutable { n += 1; return n; };
	auto c1Copy = c1;
	auto c2 = [n = nextInit()]() mutable { n += 1; return n; };
	print(inits);
	print(c1());
	print(c1Copy());
	print(c2());
}
)vs",
		    "2\n11\n12\n11\n", "L4: init capture once, mutable copy shares, fresh independent");

		// L5: Lambda as generic argument, return value, and in if constexpr.
		RunExpectOutput(R"vs(
template<typename F>
auto runWith(F f, int v) { return f(v); }
auto makeAdder(int k) { return [=](int x) { return x + k; }; }
void main() {
	auto add5 = makeAdder(5);
	print(runWith([](int x) { return x * 10; }, 3));
	print(add5(7));
}
)vs",
		    "30\n12\n", "L5: lambda as generic arg and return value");

		// Y7: Readable function type diagnostics (L1, L2, L3, L5) with no U+001F.
		CompileMustFail(
		    "class B{public:int n=1;};class D:public B{public:int m=2;};void main(){fn(B)->int f=[](D x){return 7;};}",
		    "Y7 L1: readable fn(D)->int vs fn(B)->int", "fn(D)->int");
		CompileMustFail(
		    "class B{public:int n=1;};class D:public B{public:int m=2;};void main(){fn(B)->int f=[](D x)->int{return 7;};}",
		    "Y7 L2: readable param D vs B", "D");
		CompileMustFail(
		    "class B{public:int n=1;};class D:public B{public:int m=2;};void main(){fn(int)->D f=[](int x)->B{return B();};}",
		    "Y7 L5: readable return B vs D", "B");
	}

	void TestLam02GenericLambdas()
	{
		// G1: Generic lambda called with multiple types, multiple independent auto params, auto& writeback.
		RunExpectOutput(R"vs(
void main() {
	auto identity = [](auto x) { return x; };
	auto add = [](auto a, auto b) { return a + b; };
	auto bump = [](auto& x) { x += 1; };
	int n = 4;
	bump(n);
	print(identity(7));
	print(identity("ok"));
	print(add(1, 2));
	print(add(1, 2.5));
	print(n);
}
)vs",
		    "7\nok\n3\n3.5\n5\n", "G1: generic lambda multi-type & auto& writeback");

		// G2: Copy, conversion to concrete fn/function, ambiguity on overload tie, reject variant leakage.
		RunExpectOutput(R"vs(
int applyInt(fn(int)->int f, int v) { return f(v); }
void main() {
	auto identity = [](auto x) { return x; };
	auto copy = identity;
	fn(int)->int asInt = identity;
	function(string)->string asStr = copy;
	print(asInt(7));
	print(asStr("hi"));
	print(applyInt([](auto x) { return x + 2; }, 5));
	print(applyInt(identity, 9));
}
)vs",
		    "7\nhi\n7\n9\n", "G2: generic lambda copy and fn/function conversion");

		CompileMustFail(R"vs(
int pick(fn(int)->int f) { return f(1); }
string pick(fn(int)->string f) { return f(1); }
void main() {
	pick([](auto x) { return x; });
}
)vs",
		    "G2: generic lambda overload ambiguity without body probing");

		CompileMustFail(R"vs(
void main() {
	auto id = [](auto x) { return x; };
	variant v = id;
}
)vs",
		    "G2: generic lambda cannot implicitly convert to variant");

		CompileMustFail(R"vs(
void main() {
	auto id = [](auto x) { return x; };
	fn(int)->string bad = id;
}
)vs",
		    "G2: generic lambda target return mismatch rejected");

		// G3: Stateful generic closure shares captures across types, copies, and closed fn; independent closures don't share; static isolated per specialization.
		RunExpectOutput(R"vs(
void main() {
	auto counter = [count = 0](auto x) mutable {
		count += 1;
		return count;
	};
	auto alias = counter;
	fn(int)->int asInt = counter;
	auto other = [count = 0](auto x) mutable {
		count += 1;
		return count;
	};
	print(counter(1));
	print(counter("a"));
	print(alias(2.5));
	print(asInt(9));
	print(other(1));

	auto perTypeStatic = [](auto x) {
		static int calls = 0;
		calls += 1;
		return calls;
	};
	print(perTypeStatic(1));
	print(perTypeStatic(2));
	print(perTypeStatic("x"));
}
)vs",
		    "1\n2\n3\n4\n1\n1\n2\n1\n", "G3: shared captures across instantiations/copies & isolated per-type static");

		// G4: if constexpr inside generic lambda differentiates per closed instance.
		RunExpectOutput(R"vs(
import "traits.vs";
void main() {
	auto classify = []<typename T>(T x) {
		if constexpr (std::traits::is_integral<T>()) {
			return x + 1;
		} else {
			return "other";
		}
	};
	print(classify(41));
	print(classify(3.14));
}
)vs",
		    "42\nother\n", "G4: if constexpr inside generic lambda with std::traits");
	}

	void TestLam03ExplicitTemplateLambdas()
	{
		// G5: []<typename T>, []<class T>, []<T> same-type enforcement; reject fn/function template header & empty [].
		RunExpectOutput(R"vs(
void main() {
	auto same1 = []<typename T>(T a, T b) { return a + b; };
	auto same2 = []<class T>(T a, T b) { return a + b; };
	auto same3 = []<T>(T a, T b) { return a + b; };
	print(same1(1, 2));
	print(same2(1, 2));
	print(same3(1, 2));
}
)vs",
		    "3\n3\n3\n", "G5: []<typename T>, []<class T>, []<T>");

		CompileMustFail(R"vs(
void main() {
	auto same = []<typename T>(T a, T b) { return a + b; };
	same(1, 2.5);
}
)vs",
		    "G5: same-type T rejects mixed int and double");
		CompileMustFail("void main() { auto f = []<>(int x) { return x; }; }",
		    "G5: empty template header on lambda rejected");
		CompileMustFail("void main() { auto f = fn<typename T>(T x) { return x; }; }",
		    "G5: fn with template header rejected");
		CompileMustFail("void main() { auto f = function<typename T>(T x) { return x; }; }",
		    "G5: function with template header rejected");

		// G6: Value params, defaults, mixed explicit + auto, requires constraints, missing deduction source.
		RunExpectOutput(R"vs(
void main() {
	auto scaled = []<typename T, int K = 3>(T x) { return x * K; };
	auto mixed = []<typename T>(T a, auto b) { return a + b; };
	auto constrained = []<typename T, int K = 2>(T x) requires (K > 0) { return x + K; };
	print(scaled(4));
	print(mixed(1, 2.5));
	print(constrained(8));
}
)vs",
		    "12\n3.5\n10\n", "G6: value default, mixed explicit+auto, requires clause");

		CompileMustFail(R"vs(
void main() {
	auto undeduced = []<typename R, typename T>(T x) { return x; };
	undeduced(1);
}
)vs",
		    "G6: undeduced template parameter reports name", "R");

		// G7: Parameter packs & fold expressions + ref pack writeback.
		RunExpectOutput(R"vs(
int bumpAndRead(int& v) { v += 1; return v; }
void main() {
	auto sum = []<typename... Ts>(Ts... xs) { return (0 + ... + xs); };
	auto bumpSum = []<typename... Ts>(Ts&... xs) { return (0 + ... + bumpAndRead(xs)); };
	int a = 1;
	int b = 4;
	print(sum());
	print(sum(1, 2, 3));
	print(sum(1, 2.5));
	print(bumpSum(a, b));
	print(a);
	print(b);
}
)vs",
		    "0\n6\n3.5\n7\n2\n5\n", "G7: parameter pack & fold expression + ref pack writeback in template lambda");

		// G8: -> decltype(expr), -> decltype(auto), lifetime rejection, shared mutable captures.
		RunExpectOutput(R"vs(
int gVal = 10;
void main() {
	auto addTrail = []<typename T, typename U>(T a, U b) -> decltype(a + b) { return a + b; };
	auto borrow = []<typename T>(T& x) -> decltype(auto) { return x; };
	auto copyVal = []<typename T>(T x) -> decltype(auto) { return x; };
	borrow(gVal) = 25;
	print(addTrail(1, 2.5));
	print(gVal);
	print(copyVal(gVal));
}
)vs",
		    "3.5\n25\n25\n", "G8: -> decltype(expr) and -> decltype(auto) on template lambda");

		CompileMustFail(R"vs(
void main() {
	auto badRef = []<typename T>(T x) -> decltype(auto) {
		T local = x;
		return (local);
	};
	badRef(1);
}
)vs",
		    "G8: -> decltype(auto) rejects returning reference to local");

		// G9: Closed explicit template lambda exported as concrete fn across modules.
		{
			std::unordered_map<std::string, std::string> Mods;
			Mods["lam_provider.vs"] = R"vs(
export fn(int)->int makeCounterAdder(int step) {
	auto gen = [acc = 0, step]<typename T>(T x) mutable {
		acc += step;
		return acc + x;
	};
	fn(int)->int closed = gen;
	return closed;
}
)vs";
			RunExpectOutput(R"vs(
import "lam_provider.vs";
void main() {
	fn(int)->int f = makeCounterAdder(10);
	print(f(1));
	print(f(2));
}
)vs",
			    "11\n22\n", "G9: closed template lambda returned and called across modules", &Mods);
		}
	}

	void TestGen01ShorthandGenerics()
	{
		// H1 & H2: Section 5.10 full example, methods, namespaces, static, constexpr, &n writeback.
		RunExpectOutput(R"vs(
auto add(auto a, auto b) { return a + b; }
void increment(auto& value) { value += 1; }
auto identity(auto x) { return x; }

namespace Math {
	auto mul(auto a, auto b) { return a * b; }
}

class Box {
public:
	int base = 10;
	auto addTo(auto x) { return base + x; }
	static auto passthrough(auto x) { return x; }
};

void main() {
	int n = 2;
	increment(n);
	increment(&n);
	Box b = Box();
	print(n);
	print(add(1, 2));
	print(add(1, 2.5));
	print(Math::mul(3, 4));
	print(b.addTo(5));
	print(Box::passthrough("hi"));
	fn(int)->int id = identity<>;
	auto id2 = identity<int>;
	print(id(7));
	print(id2(8));
}
)vs",
		    "4\n3\n3.5\n12\n15\nhi\n7\n8\n", "H1/H2/H5: shorthand auto free/namespace/method & identity<>/identity<int>");

		// H3: Mixed explicit + shorthand, trailing defaults rejection, array suffix rejection, nested auto rejection.
		RunExpectOutput(R"vs(
template<typename T>
auto pick(T a, auto b) { return b; }
void main() {
	print(pick<int>(1, 2.5));
	print(pick(1, "ok"));
}
)vs",
		    "2.5\nok\n", "H3: mixed explicit template header + shorthand auto");

		CompileMustFail("template<typename T = int> void bad(T a, auto b) {} void main() {}",
		    "H3: shorthand auto after defaulted template param rejected");
		CompileMustFail("void bad(auto a[2]) {} void main() {}",
		    "H3: shorthand auto array suffix rejected");
		CompileMustFail("void bad(auto... xs) {} void main() {}",
		    "H3: auto... rejected");
		CompileMustFail("void bad(array<auto> xs) {} void main() {}",
		    "H3: nested array<auto> rejected");

		// H4: Overload tie-breaker: f(int) wins for int, f<>(1) forces template, f(2.5) picks f(auto) over narrowing f(int).
		RunExpectOutput(R"vs(
int tag(int x) { return 1; }
int tag(auto x) { return 2; }
void main() {
	print(tag(1));
	print(tag<>(1));
	print(tag(2.5));
}
)vs",
		    "1\n2\n2\n", "H4: ordinary wins on equal conversion, f<> forces template, exact template beats narrowing");

		// H4: Equivalent explicit template + shorthand template duplicate definition rejected.
		CompileMustFail(R"vs(
template<typename T> int dup(T x) { return 1; }
int dup(auto x) { return 2; }
void main() {}
)vs",
		    "H4: equivalent explicit template and shorthand template redefinition rejected");

		// H5: Bare template name and untargeted identity<> rejected.
		CompileMustFail("auto identity(auto x) { return x; } void main() { auto f = identity<>; }",
		    "H5: untargeted auto f = identity<> rejected");
	}

	void TestVar01CtorAndLambdaVarargs()
	{
		// V1: S(int... xs) with () and {}, 0/1/3 args, fixed overload priority.
		RunExpectOutput(R"vs(
struct S {
	int count = -1;
	int tag = 0;
	S(int... xs) { count = len(xs); tag = 2; }
};
struct Over {
	int which = 0;
	Over() { which = 1; }
	Over(int x) { which = 2; }
	Over(int... xs) { which = 10 + len(xs); }
};
void main() {
	S a();
	S b(1);
	S c(1, 2, 3);
	S d{};
	S e{10, 20};
	Over o0();
	Over o1(7);
	Over o2(7, 8);
	print(a.count);
	print(b.count);
	print(c.count);
	print(d.count);
	print(e.count);
	print(o0.which);
	print(o1.which);
	print(o2.which);
}
)vs",
		    "0\n1\n3\n0\n2\n1\n2\n12\n", "V1: variadic ctor ()/{} 0/1/3 args and fixed overload priority");

		// V2: Variadic lambda direct call, auto copy, fn(array<int>)->int conversion with shared capture.
		RunExpectOutput(R"vs(
void main() {
	auto n = [](int... xs) { return len(xs); };
	auto fnExpr = function(int... xs) => len(xs);
	auto nCopy = n;
	print(n());
	print(n(1, 2));
	print(nCopy(1, 2, 3));
	print(fnExpr(4, 5));

	auto stateful = [total = 0](int... xs) mutable -> int {
		total += len(xs);
		return total;
	};
	fn(array<int>)->int asArr = stateful;
	array<int> arr = {10, 20};
	print(stateful(1));
	print(asArr(arr));
	print(stateful(1, 2, 3));
}
)vs",
		    "0\n2\n3\n2\n1\n3\n6\n", "V2: variadic lambda direct call, copy, and fn(array<int>) conversion");

		// V2 & V3: Rejections.
		CompileMustFail(R"vs(
void main() {
	auto n = [](int... xs) { return len(xs); };
	array<int> arr = {1, 2};
	n(arr);
}
)vs",
		    "V2: direct variadic lambda call does not implicitly unpack array");
		CompileMustFail(R"vs(
void main() {
	auto n = [](int... xs) -> int { return len(xs); };
	fn(array<int>)->int asArr = n;
	asArr(1, 2);
}
)vs",
		    "V2: plain fn(array<int>) does not accept variadic args");
		CompileMustFail("void main() { auto bad = [](int... xs, int y) { return y; }; }",
		    "V3: non-trailing variadic lambda rejected");
		CompileMustFail("void main() { auto bad = [](int&... xs) { return 0; }; }",
		    "V3: ref variadic lambda rejected");
		CompileMustFail("interface I { void f(int... xs); }; void main() {}",
		    "V3: interface variadic rejected");
		CompileMustFail("struct Bad { Bad(int... xs, int y) {} }; void main() {}",
		    "V3: non-trailing variadic ctor rejected");
		CompileMustFail(R"vs(
void main() {
	auto n = [](int... xs) { return len(xs); };
	n(1, "bad");
}
)vs",
		    "V3: incompatible element in variadic lambda rejected");
	}

	void TestB01DeterministicGenericLambdaBuild()
	{
		const std::string Source = R"vs(
export int main() {
	int bias = 5;
	auto add = [bias](auto x) { return x + bias; };
	auto same = []<typename T>(T a, T b) { return a + b; };
	int imm = ([](auto a, auto b) { return a + b; })(10, 20);
	return add(2) + same(3, 4) + imm;
}
)vs";
		FCompileOptions Opts;
		Opts.StdlibSearchPaths.push_back(VEROSCRIPT_TEST_STDLIB);
		const FCompileResult First = VeroScriptCompile::CompileSource(Source, "<b01-deterministic>", Opts);
		const FCompileResult Second = VeroScriptCompile::CompileSource(Source, "<b01-deterministic>", Opts);
		if (!First.bSuccess || !Second.bSuccess || !First.Module || !Second.Module)
		{
			std::cerr << "FAIL [B01 deterministic generic lambda compile]\n";
			++GFailures;
			return;
		}
		if (First.Module->Functions.size() != Second.Module->Functions.size())
		{
			std::cerr << "FAIL [B01 function count mismatch]\n";
			++GFailures;
			return;
		}
		for (std::size_t I = 0; I < First.Module->Functions.size(); ++I)
		{
			if (First.Module->Functions[I].Name != Second.Module->Functions[I].Name)
			{
				std::cerr << "FAIL [B01 non-deterministic function name]: '"
				          << First.Module->Functions[I].Name << "' vs '"
				          << Second.Module->Functions[I].Name << "'\n";
				++GFailures;
				return;
			}
		}
		FPackageBuildOptions PkgOpts;
		PkgOpts.PackageName = "b01_deterministic";
		PkgOpts.PackageVersion = 1;
		std::vector<std::uint8_t> Bytes1;
		std::vector<std::uint8_t> Bytes2;
		std::string Err1;
		std::string Err2;
		if (!BuildPackage(*First.Module, PkgOpts, Bytes1, Err1) ||
		    !BuildPackage(*Second.Module, PkgOpts, Bytes2, Err2) ||
		    Bytes1 != Bytes2)
		{
			std::cerr << "FAIL [B01 deterministic BuildPackage bytes mismatch]: "
			          << Err1 << " / " << Err2 << "\n";
			++GFailures;
		}

		// B-S1A-02 regression: two distinct immediate generic lambdas expanded at the same
		// macro call-site location must not collide on SpecKey.
		RunExpectOutput(
		    "#define APPLY_BOTH(a, b) (([](auto x) { return x + 1; })(a) + ([](auto x) { return x + 2; })(b))\n"
		    "void main() { print(APPLY_BOTH(10, 20)); }\n",
		    "33\n",
		    "B-S1A-02 macro dual immediate generic lambdas");
	}
}

int main()
{
	TestLam01AndY7();
	TestLam02GenericLambdas();
	TestLam03ExplicitTemplateLambdas();
	TestGen01ShorthandGenerics();
	TestVar01CtorAndLambdaVarargs();
	TestB01DeterministicGenericLambdaBuild();
	if (GFailures != 0)
	{
		std::cerr << "VeroScript081LambdaGenVarTests FAILED with " << GFailures << " failure(s)\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript081LambdaGenVarTests passed\n";
	return EXIT_SUCCESS;
}
