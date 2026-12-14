// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptCompile.h"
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
		const FCompileResult Compiled = VeroScriptCompile::CompileSource(Source, "<081-pack-fold>");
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

	bool CompileMustFail(const std::string& Source, const char* Label)
	{
		const FCompileResult Compiled = VeroScriptCompile::CompileSource(Source, "<081-pack-fold-neg>");
		if (Compiled.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly compiled!\n";
			++GFailures;
			return false;
		}
		return true;
	}

	void TestP1HomogeneousVariadicPreservation()
	{
		RunExpectOutput(R"(
template<typename T>
int sameCount(T... values) { return len(values); }
void main() {
    print(sameCount(1, 2, 3));
    print(sameCount<int>());
    fn(array<int>) -> int f = sameCount<int>;
    array<int> a = {10, 20};
    print(f(a));
}
)", "3\n0\n2\n", "P1-homogeneous-positive");

		CompileMustFail(R"(
template<typename T>
int sameCount(T... values) { return len(values); }
void main() { print(sameCount()); }
)", "P1-empty-uninferrable");

		CompileMustFail(R"(
template<typename T>
int sameCount(T... values) { return len(values); }
void main() { print(sameCount(1, "abc", true)); }
)", "P1-mixed-rejected");

		CompileMustFail(R"(
template<T> int f(T... xs) { return len(xs); }
template<T> int g(T... xs) { return f(xs...); }
void main() { print(g(1, 2)); }
)", "P1-no-pack-expand-on-variadic");

		CompileMustFail(R"(
template<T> int f(T... xs) { return sizeof...(xs); }
void main() { print(f(1, 2)); }
)", "P1-no-sizeof-pack-on-variadic");
	}

	void TestP2Declarations()
	{
		RunExpectOutput(R"(
template<typename... Ts> int64 c1(Ts... args) { return sizeof...(args); }
template<class... Ts> int64 c2(Ts... args) { return sizeof...(Ts); }
template<...Ts> int64 c3(Ts... args) { return sizeof...(args); }
int64 c4<...Ts>(Ts... args) { return sizeof...(args); }
template<int... Ns> int64 c5() { return sizeof...(Ns); }
template<typename T, T... Ns> int64 c6() { return sizeof...(Ns); }
void main() {
    print(c1(1, "a", true));
    print(c2(1, 2));
    print(c3());
    print(c4("x"));
    print(c5<1, 2, 3, 4>());
    print(c6<bool, true, false>());
}
)", "3\n2\n0\n1\n4\n2\n", "P2-decl-forms");

		CompileMustFail(R"(
template<Ts...> struct Pack {};
void main() {}
)", "P2-reject-Ts-ellipsis-decl");

		CompileMustFail(R"(
template<typename... Ts, typename U> struct Bad {};
void main() {}
)", "P2-reject-fixed-after-pack");

		CompileMustFail(R"(
template<typename T = int, typename... Ts> struct Bad {};
void main() {}
)", "P2-reject-default-before-pack");

		CompileMustFail(R"(
template<typename... Ts> void bad(int x = 1, Ts... args) {}
void main() {}
)", "P2-reject-default-param-before-pack");
	}

	void TestP3InferenceAndSizeofPack()
	{
		RunExpectOutput(R"(
template<typename... Ts>
int64 count(Ts... args) {
    return sizeof...(args);
}
template<typename... Ts>
int64 branchCount(Ts... args) {
    if constexpr (sizeof...(Ts) == 0) {
        return 100;
    } else {
        int arr[sizeof...(Ts)];
        return len(arr);
    }
}
void main() {
    print(count(1, "a", true));
    print(count());
    print(count<int>(1, "a"));
    print(branchCount());
    print(branchCount(1, 2, 3));
}
)", "3\n0\n2\n100\n3\n", "P3-inference-and-sizeof");

		CompileMustFail(R"(
template<typename... Ts>
int64 count(Ts... args) { return sizeof...(args); }
void main() { print(count<int>()); }
)", "P3-explicit-prefix-missing-arg");
	}

	void TestP4ValuePacksAndInstanceIdentity()
	{
		RunExpectOutput(R"(
enum class Mode { A = 1, B = 2, C = 4 };
template<int... Ns>
int total() { return (0 + ... + Ns); }
template<bool... Bs>
bool allTrue() { return (Bs && ...); }
template<typename T, T... Ns>
int64 countTyped() { return sizeof...(Ns); }
template<Mode... Ms>
int64 countModes() { return sizeof...(Ms); }
template<typename... Ts>
struct Tag {
    static int counter = 0;
};
using IntAlias = int;
void main() {
    print(total<1, 2, 3>());
    print(total<>());
    print(allTrue<true, true>());
    print(allTrue<true, false>());
    print(allTrue<>());
    print(countTyped<int64, 10, 20>());
    print(countModes<Mode::A, Mode::C>());
    Tag<int, string>::counter = 7;
    Tag<string, int>::counter = 9;
    Tag<>::counter = 3;
    print(Tag<IntAlias, string>::counter);
    print(Tag<string, int>::counter);
    print(Tag<>::counter);
}
)", "6\n0\ntrue\nfalse\ntrue\n2\n2\n7\n9\n3\n", "P4-value-packs-and-identity");

		CompileMustFail(R"(
template<int... Ns> int total() { return (0 + ... + Ns); }
void main() { int x = 3; print(total<x>()); }
)", "P4-reject-runtime-value");

		CompileMustFail(R"(
template<typename T, T... Ns> int64 c() { return sizeof...(Ns); }
void main() { print(c<string>()); }
)", "P4-reject-invalid-dependent-value-type");
	}

	void TestP5PackExpansionAndTwoLevelPairing()
	{
		RunExpectOutput(R"(
struct Point {
    int x = 0;
    int y = 0;
    Point() {}
    Point(int a, int b) { x = a; y = b; }
};
int wrap(int v) { return v * 10; }
int sumAll(int a, int b, int c) { return a + b + c; }
int sumTwo(int a, int b) { return a + b; }
template<typename... Ts>
int forwardWrap(Ts... args) {
    return sumAll(1, wrap(args)...);
}
template<typename... Ts>
int forwardEmptySafe(Ts... args) {
    return sumTwo(10, 20, args...);
}
template<int... Xs>
struct Grid {
    template<int... Ys>
    static array<Point> pairs() {
        return array<Point>{Point{Xs, Ys}...};
    }
    static array<Point> diag() {
        return array<Point>{Point{Xs, Xs}...};
    }
};
template<typename... Ts>
using MyPack = Grid<>;
void main() {
    print(forwardWrap(2, 3));
    print(forwardEmptySafe());
    array<Point> ps = Grid<1, 2>::pairs<3, 4>();
    print(len(ps));
    print(ps[0].x * 10 + ps[0].y);
    print(ps[1].x * 10 + ps[1].y);
    array<Point> emptyPs = Grid<>::pairs<>();
    print(len(emptyPs));
    array<Point> ds = Grid<5, 6>::diag();
    print(ds[0].x * 10 + ds[0].y);
    print(ds[1].x * 10 + ds[1].y);
}
)", "51\n30\n2\n13\n24\n0\n55\n66\n", "P5-expansion-and-two-level-pairing");

		CompileMustFail(R"(
struct Point { int x = 0; int y = 0; Point(){} Point(int a, int b){x=a;y=b;} };
template<int... Xs>
struct Grid {
    template<int... Ys>
    static array<Point> pairs() {
        return array<Point>{Point{Xs, Ys}...};
    }
};
void main() {
    auto ps = Grid<1, 2>::pairs<3>();
}
)", "P5-reject-mismatched-pack-lengths");

		CompileMustFail(R"(
template<typename... Ts>
int bad(Ts... args) {
    return args;
}
void main() { print(bad(1, 2)); }
)", "P5-reject-unexpanded-pack");
	}

	void TestP6ReferencePacks()
	{
		RunExpectOutput(R"(
void incOne(int& v) { v += 1; }
void incTwo(int& a, int& b) { a += 1; b += 1; }
template<typename... Ts>
void bump(Ts&... refs) {
    incTwo(&refs...);
}
void main() {
    int a = 1;
    int b = 10;
    bump(a, b);
    bump(&a, &b);
    bump<int, int>(a, b);
    print(a);
    print(b);
}
)", "4\n13\n", "P6-ref-pack-writeback");

		CompileMustFail(R"(
void incTwo(int& a, int& b) { a += 1; b += 1; }
template<typename... Ts>
void bump(Ts&... refs) { incTwo(&refs...); }
void main() {
    int a = 1;
    bump<int, int>(a, 5);
}
)", "P6-reject-temp-to-ref-pack");

		CompileMustFail(R"(
void incTwo(int& a, int& b) { a += 1; b += 1; }
template<typename... Ts>
void bump(Ts&... refs) { incTwo(&refs...); }
void main() {
    const int a = 1;
    int b = 2;
    bump<int, int>(a, b);
}
)", "P6-reject-const-to-ref-pack");
	}

	void TestP7Constraints()
	{
		RunExpectOutput(R"(
interface IReader {
    virtual int read() = 0;
};
class ReaderA : IReader {
    int read() override { return 1; }
};
class PlainB {
    int x = 0;
};
concept Addable<T> = requires(T a, T b) { a + b; };

template<typename T, typename... Ts>
int pickReader(T head, Ts... xs) where T : IReader, Ts : IReader { return 10; }
template<typename... Ts>
int pickReader(Ts... xs) { return 20; }

template<typename... Ts>
int onlyReaders(Ts... xs) where Ts : IReader { return 11; }

template<Addable T, Addable... Ts>
int pickAddable(T head, Ts... xs) requires (sizeof...(Ts) >= 0) { return 30; }
template<typename... Ts>
int pickAddable(Ts... xs) { return 40; }

template<typename... Ts>
int onlyAddableNonEmpty(Ts... xs) requires (sizeof...(Ts) > 0 && ((Addable<Ts> && ...))) { return 31; }

template<typename T, typename... Ts>
int pickFoldReq(T head, Ts... xs) requires (Addable<T> && ((Addable<Ts> && ...))) { return 50; }
template<typename... Ts>
int pickFoldReq(Ts... xs) { return 60; }

template<typename... Ts>
int onlyFoldReq(Ts... xs) requires ((Addable<Ts> && ...)) { return 51; }

void main() {
    ReaderA r = ReaderA();
    PlainB b = PlainB();
    print(pickReader(r, r));
    print(pickReader(r, b));
    print(onlyReaders());
    print(pickAddable(1, 2));
    print(pickAddable());
    print(pickAddable(1, b));
    print(onlyAddableNonEmpty(1, 2));
    print(pickFoldReq(1, 2.0));
    print(onlyFoldReq());
    print(pickFoldReq(1, b));
}
)", "10\n20\n11\n30\n40\n40\n31\n50\n51\n60\n", "P7-constraints-where-concept-requires");

		CompileMustFail(R"(
concept Addable<T> = requires(T a, T b) { a + b; };
template<Addable... Ts>
int nonEmpty(Ts... xs) requires (sizeof...(Ts) > 0) { return 1; }
void main() { print(nonEmpty()); }
)", "P7-reject-empty-with-sizeof-gt-0");
	}

	void TestP8OverloadPriority()
	{
		RunExpectOutput(R"(
int f(int x) { return 1; }
template<typename T> int f(T... xs) { return 2; }
template<typename... Ts> int f(Ts... xs) { return 3; }

template<typename T, typename... Ts> int g(T head, Ts... tail) { return 10; }
template<typename... Ts> int g(Ts... all) { return 20; }

void main() {
    print(f(7));
    print(f<>(7));
    print(f(1, 2, 3));
    print(f(1, "a", true));
    print(f());
    print(g(1, "a"));
    print(g());
}
)", "1\n2\n2\n3\n3\n10\n20\n", "P8-overload-priority");
	}

	void TestP9AndX1TypesMethodsForwarding()
	{
		RunExpectOutput(R"(
struct Point {
    int x = 0;
    int y = 0;
    Point() {}
    Point(int a, int b) { x = a; y = b; }
};
template<typename Out, typename... Args>
Out build(Args... args) {
    return Out{args...};
}
template<typename... Ts>
int64 countPack(Ts... xs) { return sizeof...(Ts); }
template<typename... Ts>
struct Pack {
    int n = 0;
    Pack() { n = cast<int>(sizeof...(Ts)); }
    int count() { return cast<int>(sizeof...(Ts)); }
    template<typename... Us>
    int64 combineCount(Us... us) { return sizeof...(Ts) + sizeof...(Us); }
};
template<typename... Ts>
using PackAlias = Pack<Ts...>;

void main() {
    Point p = build<Point>(3, 4);
    print(p.x + p.y);
    Point p0 = build<Point>();
    print(p0.x + p0.y);
    Pack<int, string> pk = Pack<int, string>();
    print(pk.n);
    print(pk.count());
    print(pk.combineCount(1, 2, 3));
    Pack<> pk0 = Pack<>();
    print(pk0.n);
    print(pk0.count());
    PackAlias<int, string> pa = PackAlias<int, string>();
    print(pa.count());
}
)", "7\n0\n2\n2\n5\n0\n0\n2\n", "P9-X1-outer-pack-and-build-forward");
	}

	void TestF1F2F3F4FoldExpressions()
	{
		// F1: associativity
		RunExpectOutput(R"(
template<typename... Ts> int ul(Ts... xs) { return (... - xs); }
template<typename... Ts> int ur(Ts... xs) { return (xs - ...); }
template<typename... Ts> int bl(Ts... xs) { return (20 - ... - xs); }
template<typename... Ts> int br(Ts... xs) { return (xs - ... - 20); }
void main() {
    print(ul(10, 3, 2));
    print(ur(10, 3, 2));
    print(bl(10, 3, 2));
    print(br(10, 3, 2));
}
)", "5\n9\n5\n-11\n", "F1-associativity");

		// F2: empty pack & single element
		RunExpectOutput(R"(
int initCalls = 0;
int getInit() { initCalls += 1; return 42; }
template<typename... Ts> bool allAnd(Ts... xs) { return (xs && ...); }
template<typename... Ts> bool anyOr(Ts... xs) { return (xs || ...); }
template<typename... Ts> int withInitL(Ts... xs) { return (getInit() + ... + xs); }
template<typename... Ts> int withInitR(Ts... xs) { return (xs + ... + getInit()); }
template<typename... Ts> int singleU(Ts... xs) { return (xs + ...); }
void main() {
    print(allAnd());
    print(anyOr());
    print(withInitL());
    print(withInitR());
    print(initCalls);
    print(singleU(77));
}
)", "true\nfalse\n42\n42\n2\n77\n", "F2-empty-and-single");

		CompileMustFail(R"(
template<typename... Ts> int sum(Ts... xs) { return (xs + ...); }
void main() { print(sum()); }
)", "F2-reject-empty-unary-add");

		CompileMustFail(R"(
template<typename... Ts> int diff(Ts... xs) { return (... - xs); }
void main() { print(diff()); }
)", "F2-reject-empty-unary-sub");

		// F3: short-circuit, member access, mixed numeric, custom operator
		RunExpectOutput(R"(
int calls = 0;
bool checkPos(int x) { calls += 1; return x > 0; }
struct Box {
    int n = 0;
    Box() {}
    Box(int v) { n = v; }
    Box operator+(Box other) { return Box(n + other.n); }
};
template<typename... Ts> bool allPos(Ts... xs) { return (checkPos(xs) && ...); }
template<typename... Ts> bool anyPos(Ts... xs) { return (checkPos(xs) || ...); }
template<typename... Ts> int sumFields(Ts... xs) { return (xs.n + ...); }
template<typename... Ts> Box sumBoxes(Ts... xs) { return (xs + ...); }
template<typename... Ts> double sumMix(Ts... xs) { return (xs + ...); }
void main() {
    calls = 0;
    print(allPos(1, -2, 3));
    print(calls);
    calls = 0;
    print(anyPos(-1, 5, 3));
    print(calls);
    print(sumFields(Box(2), Box(3)));
    print(sumBoxes(Box(4), Box(6), Box(5)).n);
    print(sumMix(1, 2.5));
}
)", "false\n2\ntrue\n2\n5\n15\n3.5\n", "F3-shortcircuit-member-custom-op");

		// F4: all supported operators + constexpr fold + error rejections
		RunExpectOutput(R"(
template<int... Ns> constexpr int cAdd() { return (0 + ... + Ns); }
template<int... Ns> constexpr int cMul() { return (1 * ... * Ns); }
template<int... Ns> constexpr int cDiv() { return (... / Ns); }
template<int... Ns> constexpr int cMod() { return (... % Ns); }
template<int... Ns> constexpr int cBitAnd() { return (... & Ns); }
template<int... Ns> constexpr int cBitOr() { return (... | Ns); }
template<int... Ns> constexpr int cBitXor() { return (... ^ Ns); }
template<int... Ns> constexpr int cShl() { return (... << Ns); }
template<int... Ns> constexpr int cShr() { return (... >> Ns); }
template<int... Ns> constexpr bool cEq() { return (... == Ns); }
template<int... Ns> constexpr bool cNe() { return (... != Ns); }
template<int... Ns> constexpr bool cLt() { return (... < Ns); }
template<int... Ns> constexpr bool cLe() { return (... <= Ns); }
template<int... Ns> constexpr bool cGt() { return (... > Ns); }
template<int... Ns> constexpr bool cGe() { return (... >= Ns); }
void main() {
    constexpr int a = cAdd<1, 2, 3>();
    constexpr int m = cMul<2, 3, 4>();
    constexpr int d = cDiv<24, 3, 2>();
    constexpr int r = cMod<25, 7, 3>();
    constexpr int ba = cBitAnd<7, 3, 6>();
    constexpr int bo = cBitOr<1, 2, 4>();
    constexpr int bx = cBitXor<5, 3, 1>();
    constexpr int sl = cShl<1, 2, 1>();
    constexpr int sr = cShr<32, 2, 1>();
    print(a);
    print(m);
    print(d);
    print(r);
    print(ba);
    print(bo);
    print(bx);
    print(sl);
    print(sr);
    print(cEq<2, 2>());
    print(cNe<2, 3>());
    print(cLt<1, 2>());
    print(cLe<2, 2>());
    print(cGt<3, 2>());
    print(cGe<2, 2>());
}
)", "6\n24\n4\n1\n2\n7\n7\n8\n4\ntrue\ntrue\ntrue\ntrue\ntrue\ntrue\n", "F4-all-ops-and-constexpr");

		CompileMustFail(R"(
template<int... Ns> constexpr int badDiv() { return (... / Ns); }
void main() { constexpr int x = badDiv<10, 0>(); print(x); }
)", "F4-reject-constexpr-div-zero");

		CompileMustFail(R"(
template<typename... Ts> bool badAdd(Ts... xs) { return (xs + ...); }
void main() { print(badAdd(true, false)); }
)", "F4-reject-invalid-bool-add-step");
	}

	void TestAppendixAPackProbesAndEdgeCases()
	{
		// Appendix A line 80 (reject), 82 (1), 83 (reject), 84-86 (ok empty), 99 (reject), 102 (1), 103-104 (reject)
		CompileMustFail(
		    "struct Point{ int x=0; int y=0; Point(){} Point(int a,int b){x=a;y=b;} }; template<typename T> int count(T... xs){return len(xs);} void main(){print(count(1,\"abc\",true));}",
		    "AppendixA-80-templ-mixed");
		RunExpectOutput(
		    "struct Point{ int x=0; int y=0; Point(){} Point(int a,int b){x=a;y=b;} }; template<typename... Ts> int count(Ts... xs){return 1;} void main(){print(count(1,\"abc\",true));}",
		    "1\n", "AppendixA-82-templ-pack");
		CompileMustFail(
		    "struct Point{ int x=0; int y=0; Point(){} Point(int a,int b){x=a;y=b;} }; template<Ts...> struct Pack{}; void main(){}",
		    "AppendixA-83-templ-pack2");
		RunExpectOutput(
		    "struct Point{ int x=0; int y=0; Point(){} Point(int a,int b){x=a;y=b;} }; template<class... Ts> struct Pack{}; void main(){}",
		    "", "AppendixA-84-templ-pack3");
		RunExpectOutput(
		    "struct Point{ int x=0; int y=0; Point(){} Point(int a,int b){x=a;y=b;} }; template<int... Ns> struct Pack{}; void main(){}",
		    "", "AppendixA-85-templ-pack4");
		RunExpectOutput(
		    "struct Point{ int x=0; int y=0; Point(){} Point(int a,int b){x=a;y=b;} }; template<...Ts> struct Pack{}; void main(){}",
		    "", "AppendixA-86-templ-pack5");
		CompileMustFail(
		    "template<T> int count(T... xs){return len(xs);} void main(){print(count());}",
		    "AppendixA-99-templ-infer-empty");
		RunExpectOutput(
		    "template<... Ts> int count(Ts... xs){return 1;} void main(){print(count(1,2,3));}",
		    "1\n", "AppendixA-102-templ-shorthand-pack");
		CompileMustFail(
		    "template<T> int f(T... xs){return len(xs);} template<T> int g(T... xs){return f(xs...);} void main(){print(g(1,2));}",
		    "AppendixA-103-templ-args-expand");
		CompileMustFail(
		    "template<T> int f(T... xs){return sizeof...(xs);} void main(){print(f(1,2));}",
		    "AppendixA-104-templ-args-sizeof");

		// Non-pack subexpression evaluated K times (0 for empty pack, 3 for 3-elem pack)
		RunExpectOutput(R"(
int ticks = 0;
int tick() { ticks += 1; return 10; }
int sink() { return 0; }
int sink(int a, int b, int c) { return a + b + c; }
template<typename... Ts>
int runTicks(Ts... xs) {
    return sink((tick() + xs)...);
}
void main() {
    print(runTicks());
    print(ticks);
    print(runTicks(1, 2, 3));
    print(ticks);
}
)", "0\n0\n36\n3\n", "P5-nonpack-subexpr-eval-count");
	}
}

int main()
{
	TestP1HomogeneousVariadicPreservation();
	TestP2Declarations();
	TestP3InferenceAndSizeofPack();
	TestP4ValuePacksAndInstanceIdentity();
	TestP5PackExpansionAndTwoLevelPairing();
	TestP6ReferencePacks();
	TestP7Constraints();
	TestP8OverloadPriority();
	TestP9AndX1TypesMethodsForwarding();
	TestF1F2F3F4FoldExpressions();
	TestAppendixAPackProbesAndEdgeCases();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081PackFoldTests FAILED: " << GFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "VeroScript081PackFoldTests PASSED.\n";
	return 0;
}
