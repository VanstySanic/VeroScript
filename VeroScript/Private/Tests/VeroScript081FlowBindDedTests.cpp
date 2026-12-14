// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompile.h"
#include "VeroScriptTestEngine.h"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

namespace
{
	int GFailures = 0;

	bool RunExpectOutput(const std::string& Source, const std::string& Expected, const char* Label)
	{
		std::ostringstream Out;
		std::ostringstream Err;
		const VeroScript::FRunResult Res =
		    VeroScript::Test::FEngine::RunSource(Source, "<081-flow-bind-ded>", Out, Err, VeroScript::ERunMode::Script);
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

	void CompileExpectFail(
	    const std::string& Source,
	    const char* Label,
	    const char* ExpectedNeedle = nullptr,
	    const char* ForbiddenNeedle = "$sb_")
	{
		const VeroScript::FCompileResult Res =
		    VeroScript::VeroScriptCompile::CompileSource(Source, "flow_bind_ded_neg.vs");
		if (Res.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly compiled!\n";
			++GFailures;
			return;
		}
		if (ExpectedNeedle && Res.Error.Message.find(ExpectedNeedle) == std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: expected '" << ExpectedNeedle
			          << "', got: " << Res.Error.Message << '\n';
			++GFailures;
		}
		if (ForbiddenNeedle && Res.Error.Message.find(ForbiddenNeedle) != std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: leaked internal name '" << ForbiddenNeedle
			          << "' in diagnostic: " << Res.Error.Message << '\n';
			++GFailures;
		}
	}

	// =========================================================================
	// FLOW-01: S1-S6 + Appendix D.2 S01-S14
	// =========================================================================

	void TestFlowAppendixD2()
	{
		// S01-S07
		RunExpectOutput("void main(){if(int n=3;n>0){print(n);}else{print(0);}}", "3\n", "D2-S01");
		RunExpectOutput("void main(){if(auto n=3;n>0){print(n);}else{print(0);}}", "3\n", "D2-S02");
		RunExpectOutput("void main(){int x=0;if(x=3;x>0){print(x);}}", "3\n", "D2-S03");
		RunExpectOutput("void main(){switch(int n=2;n){case 2:print(n);break;default:break;}}", "2\n", "D2-S04");
		RunExpectOutput("void main(){switch(auto n=2;n){case 2:print(n);break;default:break;}}", "2\n", "D2-S05");
		RunExpectOutput("void main(){int x=0;switch(x=2;x){case 2:print(x);break;default:break;}}", "2\n", "D2-S06");
		RunExpectOutput("void main(){if constexpr(constexpr int n=3;n>0){print(n);}}", "3\n", "D2-S07");

		// S08-S11, S14
		RunExpectOutput("void main(){int n=3;if(n>0){print(n);}}", "3\n", "D2-S08");
		RunExpectOutput("void main(){int n=2;switch(n){case 2:print(n);break;default:break;}}", "2\n", "D2-S09");
		RunExpectOutput("void main(){if constexpr(true){print(3);}}", "3\n", "D2-S10");
		RunExpectOutput("void main(){int n=3;{int n=2;print(n);}print(n);}", "2\n3\n", "D2-S11");
		RunExpectOutput("void main(){int n=3;if(n>0){int n=2;print(n);}print(n);}", "2\n3\n", "D2-S14");

		// S12-S13
		CompileExpectFail("void main(){if(;true){print(3);}}", "D2-S12 empty init");
		CompileExpectFail("void main(){if(int n=3){print(n);}}", "D2-S13 condition decl without semicolon");
	}

	void TestFlowS1S2S3ScopeAndJoin()
	{
		// S1: evaluation count == 1, else-if chain visibility, switch case/default/no-match
		RunExpectOutput(R"(
int initCalls = 0;
int condCalls = 0;
int makeVal(int v) { initCalls += 1; return v; }
bool checkVal(int v, int target) { condCalls += 1; return v == target; }
void main() {
	if (auto v = makeVal(2); checkVal(v, 1)) {
		print(-1);
	} else if (checkVal(v, 2)) {
		print(v);
	} else {
		print(-2);
	}
	print(initCalls);
	print(condCalls);

	switch (auto k = makeVal(9); k) {
	case 1: print(-1); break;
	default: print(k); break;
	}
	switch (auto m = makeVal(5); m) {
	case 1: print(-1); break;
	}
	print(initCalls);
}
)",
		    "2\n1\n2\n9\n3\n",
		    "FLOW-S1 eval counts, else-if chain, switch default & no-match");

		// S2: inner shadowing preserves outer init variable, dangling else, definite assignment join
		RunExpectOutput(R"(
void main() {
	if (int n = 3; n > 0) {
		{ int n = 2; print(n); }
		print(n);
	}
	int assigned;
	if (int a = 1; a > 0) {
		assigned = 10;
	} else {
		assigned = 20;
	}
	print(assigned);
}
)",
		    "2\n3\n10\n",
		    "FLOW-S2 shadowing and definite assignment join");

		// S2 negative: init variable out of scope after if / switch
		CompileExpectFail(
		    "void main() { if (int n = 3; n > 0) { print(n); } print(n); }",
		    "FLOW-S2 if-init out of scope");
		CompileExpectFail(
		    "void main() { switch (int k = 2; k) { case 2: break; } print(k); }",
		    "FLOW-S2 switch-init out of scope");

		// S2 negative: definite assignment without else / without default
		CompileExpectFail(
		    "void main() { int x; if (int a = 1; a > 0) { x = 1; } print(x); }",
		    "FLOW-S2 unassigned without else",
		    "unassigned");
		CompileExpectFail(
		    "void main() { int x; switch (int k = 1; k) { case 1: x = 1; break; } print(x); }",
		    "FLOW-S2 unassigned without default",
		    "unassigned");

		// S3: ref, single-item list, auto decl group, structured binding, nested lambda with semicolons
		RunExpectOutput(R"(
struct Pair2 { int a = 0; int b = 0; };
void main() {
	int target = 1;
	if (int& r = target; r == 1) { r = 5; }
	print(target);

	if (auto a = 2, b = a + 3; b == 5) { print(a + b); }

	if (auto [x, y] = Pair2{4, 6}; x < y) { print(x + y); }

	switch (auto [u, v] = Pair2{3, 7}; u) {
	case 3: print(v); break;
	default: print(0); break;
	}

	if (auto fn1 = []() -> int { int t = 4; return t; }; fn1() == 4) {
		print(fn1());
	}
}
)",
		    "5\n7\n10\n7\n4\n",
		    "FLOW-S3 ref, auto group, structured binding, nested lambda init");

		// S3 negative: jump statement in init
		CompileExpectFail(
		    "void main() { if (return; true) {} }",
		    "FLOW-S3 jump init rejected");
		CompileExpectFail(
		    "void main() { switch (; 1) { default: break; } }",
		    "FLOW-S3 empty switch init rejected");
	}

	void TestFlowS4S5CleanupAndConstexpr()
	{
		// S4: destructor counts match equivalent outer-block semantics across normal exit,
		// break, outer continue, early return, and exception unwind.
		RunExpectOutput(R"(
int dtors = 0;
struct Guard {
	int id = 0;
	Guard(int v) { id = v; }
	~Guard() { dtors += 1; }
};
void normalIfInit() {
	if (Guard g = Guard(0); g.id == 0) {
		print(g.id);
	}
}
void normalIfBlock() {
	{
		Guard g = Guard(0);
		if (g.id == 0) {
			print(g.id);
		}
	}
}
int earlyReturnInit() {
	if (Guard g = Guard(1); g.id == 1) {
		return 7;
	}
	return 0;
}
void loopContinueBreakInit() {
	for (int i = 0; i < 2; i += 1) {
		if (Guard g = Guard(10 + i); g.id >= 10) {
			if (i == 0) continue;
			break;
		}
	}
}
void switchBreakInit() {
	switch (Guard g = Guard(3); g.id) {
	case 3: break;
	default: break;
	}
}
void throwPathInit() {
	if (Guard g = Guard(2); g.id == 2) {
		throw 99;
	}
}
void main() {
	normalIfInit();
	int d1 = dtors;
	dtors = 0;
	normalIfBlock();
	int d1Ref = dtors;
	assert(d1 == d1Ref && d1 == 1);

	dtors = 0;
	print(earlyReturnInit());
	loopContinueBreakInit();
	switchBreakInit();
	try {
		throwPathInit();
	} catch (int e) {
		print(e);
	}
	print(dtors);
}
)",
		    "0\n0\n7\n99\n5\n",
		    "FLOW-S4 destructor cleanup across all exit paths");

		// S5: if constexpr with constexpr init in template (true & false branches, discarded branch not emitted)
		RunExpectOutput(R"(
template<int N>
int pick() {
	if constexpr (constexpr int doubled = N * 2; doubled > 5) {
		return doubled;
	} else {
		return doubled + 100;
	}
}
void main() {
	print(pick<4>());
	print(pick<2>());
}
)",
		    "8\n104\n",
		    "FLOW-S5 template if constexpr with constexpr init");

		// S5 negative: runtime init in if constexpr
		CompileExpectFail(
		    "int side() { return 1; } void main() { if constexpr (int n = side(); n > 0) { print(n); } }",
		    "FLOW-S5 non-constexpr init rejected");
		CompileExpectFail(
		    "int side() { return 1; } void main() { if constexpr (constexpr int n = side(); n > 0) { print(n); } }",
		    "FLOW-S5 runtime constexpr initializer rejected");
	}

	// =========================================================================
	// BIND-01: B1-B4
	// =========================================================================

	void TestBindB1B2LocalStructuredBindings()
	{
		// B1: builtin pair, native array, generic aggregate struct with static field, class handle identity, eval-once
		RunExpectOutput(R"(
int evals = 0;
pair<int, int> makePair() { evals += 1; return pair<int, int>(1, 2); }

class Box { public: int val = 10; };

template<typename T>
struct GenAgg {
	static int ignored = 999;
	T first;
	int second;
	Box handle;
};

void main() {
	auto [p1, p2] = makePair();
	print(p1 + p2);
	print(evals);

	int nums[3] = {10, 20, 30};
	auto [n0, n1, n2] = nums;
	n0 = 99;
	print(nums[0]);
	print(n0 + n1 + n2);

	Box b = Box();
	GenAgg<string> g{"hi", 7, b};
	auto [gs, gi, gh] = g;
	gh.val = 42;
	gi = 100;
	print(gs);
	print(g.second);
	print(b.val);
}
)",
		    "3\n1\n10\n149\nhi\n7\n42\n",
		    "BIND-B1 pair, native array, generic aggregate, class handle identity, eval once");

		// B2: value vs ref writeback, const forms, const field inside mutable struct
		RunExpectOutput(R"(
struct Rec {
	const int id = 1;
	int score = 2;
};
pair<int, int> gPair = pair<int, int>(5, 6);
int& borrowGlobalFirst() {
	auto& [a, b] = gPair;
	return a;
}
int& borrowParamSecond(pair<int, int>& p) {
	auto& [a, b] = p;
	return b;
}
void main() {
	pair<int, int> p = pair<int, int>(1, 2);
	auto [v1, v2] = p;
	v1 = 10;
	print(p.first);

	auto& [r1, r2] = p;
	r1 = 20;
	print(p.first);

	const auto [c1, c2] = p;
	const auto& [cr1, cr2] = p;
	auto const& [acr1, acr2] = pair<int, int>(3, 4);
	print(c1 + cr2 + acr1 + acr2);

	Rec rec{7, 8};
	auto& [rid, rscore] = rec;
	rscore = 88;
	print(rid);
	print(rec.score);

	borrowGlobalFirst() = 50;
	print(gPair.first);
	borrowParamSecond(&p) = 22;
	print(p.second);
}
)",
		    "1\n20\n29\n7\n88\n50\n22\n",
		    "BIND-B2 value copy vs ref writeback, const forms, legal ref returns");

		// B2 negatives
		CompileExpectFail(
		    "void main() { auto& [a, b] = pair<int, int>(1, 2); }",
		    "BIND-B2 mutable ref to temporary rejected",
		    "temporary");
		CompileExpectFail(
		    "void main() { const pair<int, int> p = pair<int, int>(1, 2); auto& [a, b] = p; }",
		    "BIND-B2 mutable ref to const rejected",
		    "const");
		CompileExpectFail(
		    "void main() { pair<int, int> p = pair<int, int>(1, 2); const auto& [a, b] = p; a = 9; }",
		    "BIND-B2 write to const auto& binding rejected");
		CompileExpectFail(
		    "struct Rec { const int id = 1; int score = 2; }; void main() { Rec r{1, 2}; auto& [id, score] = r; id = 5; }",
		    "BIND-B2 write to const field binding rejected");
		CompileExpectFail(
		    "int& bad() { auto [a, b] = pair<int, int>(1, 2); return a; } void main() { bad(); }",
		    "BIND-B2 ref escape from hidden value storage rejected",
		    "ordinary stack local");
		CompileExpectFail(
		    "int& bad() { pair<int, int> p = pair<int, int>(1, 2); auto& [a, b] = p; return a; } void main() { bad(); }",
		    "BIND-B2 ref escape from local via auto& rejected",
		    "ordinary stack local");
		CompileExpectFail(
		    "void main() { auto [a, b, c] = pair<int, int>(1, 2); }",
		    "BIND-B2 arity mismatch rejected",
		    "expects 2");
		CompileExpectFail(
		    "void main() { auto [a, a] = pair<int, int>(1, 2); }",
		    "BIND-B2 duplicate name rejected",
		    "duplicate");
		CompileExpectFail(
		    "void main() { array<int> a = {1, 2}; auto [x, y] = a; }",
		    "BIND-B2 dynamic array rejected",
		    "dynamic array");
		CompileExpectFail(
		    "class C { public: int x = 1; int y = 2; }; void main() { C c = C(); auto [x, y] = c; }",
		    "BIND-B2 class handle rejected",
		    "class handle");
		CompileExpectFail(
		    "struct Priv { private: int x = 1; public: int y = 2; }; void main() { Priv p = Priv(); auto [x, y] = p; }",
		    "BIND-B2 private field struct rejected",
		    "not eligible");
		CompileExpectFail(
		    "struct NonAgg { int x = 1; int y = 2; NonAgg() {} }; void main() { NonAgg s = NonAgg(); auto [x, y] = s; }",
		    "BIND-B2 struct with user ctor rejected",
		    "not eligible");
		CompileExpectFail(
		    "void main() { auto [a, [b, c]] = pair<int, int>(1, 2); }",
		    "BIND-B2 nested structured binding rejected",
		    "nested");
	}

	void TestBindB3B4RangeForAndCaptures()
	{
		// B3: map legacy preservation + array of pairs + array of aggregate structs
		RunExpectOutput(R"(
struct Triple { int a = 0; int b = 0; int c = 0; };
void main() {
	map<string, int> m = {"a": 1, "b": 2};
	for (auto& [k, v] : m) {
		k = "mutated";
		v += 10;
	}
	print(m["a"]);
	print(m["b"]);

	for (auto [k, v] : m) {
		v += 100;
	}
	print(m["a"]);

	array<pair<int, int>> pairs = {pair<int, int>(1, 2), pair<int, int>(3, 4)};
	for (auto& [x, y] : pairs) {
		x += 10;
		y += 20;
	}
	print(pairs[0].first);
	print(pairs[1].second);

	array<Triple> triples = {Triple{1, 2, 3}, Triple{4, 5, 6}};
	int sum = 0;
	for (const auto& [a, b, c] : triples) {
		sum += a + b + c;
	}
	print(sum);
}
)",
		    "11\n12\n11\n11\n24\n21\n",
		    "BIND-B3 map preservation, array of pairs writeback, array of 3-field structs");

		// B3 negative: legacy typed (K, V&) on non-map array still rejected
		CompileExpectFail(
		    "void main() { array<pair<int, int>> ps = {pair<int, int>(1, 2)}; for ((int k, int& v) : ps) {} }",
		    "BIND-B3 legacy map destructure syntax on array rejected");
		// B3 negative: writing through const auto& in range-for
		CompileExpectFail(
		    "void main() { array<pair<int, int>> ps = {pair<int, int>(1, 2)}; for (const auto& [a, b] : ps) { a = 9; } }",
		    "BIND-B3 write to const auto& in range-for rejected");

		// B4: shadowing, lambda by-value and by-ref capture
		RunExpectOutput(R"(
void main() {
	pair<int, int> p = pair<int, int>(3, 4);
	auto& [a, b] = p;
	auto byVal = [a]() -> int { return a + 1; };
	auto byRef = [&b]() -> void { b = 40; };
	byRef();
	{
		auto [a, b] = pair<int, int>(100, 200);
		print(a + b);
	}
	print(byVal());
	print(p.second);
}
)",
		    "300\n4\n40\n",
		    "BIND-B4 shadowing and lambda value/ref captures");
	}

	// =========================================================================
	// DED-02: M1-M2 + I11 declaration groups
	// =========================================================================

	void TestDedM1M2I11()
	{
		// M1 + I11: =, (), {}, alias match, const auto, for-init, side-effect order, exception unwind
		RunExpectOutput(R"(
using MyInt = int;
int order = 0;
int nextVal() { order += 1; return order * 10; }
int dtors = 0;
struct Tracker {
	int id = 0;
	Tracker(int v) {
		if (v == 3) throw 77;
		id = v;
	}
	~Tracker() {
		print(id);
		dtors += 1;
	}
};
void failAutoGroup() {
	auto t1 = Tracker(1), t2 = Tracker(2), t3 = Tracker(3);
}
void main() {
	auto a = 1, b = a + 1;
	print(a);
	print(b);

	auto x(1), y{2}, z = x + y;
	print(z);

	MyInt mi = 5;
	auto m1 = 1, m2 = mi;
	print(m1 + m2);

	const auto ca = 3, cb = ca + 4;
	print(cb);

	int total = 0;
	for (auto i = 0, limit = 4; i < limit; i += 1) {
		total += i;
	}
	print(total);

	auto s1 = nextVal(), s2 = nextVal();
	print(s1);
	print(s2);

	try {
		failAutoGroup();
	} catch (int e) {
		print(e);
	}
	print(dtors);
}
)",
		    "1\n2\n3\n6\n7\n6\n10\n20\n2\n1\n77\n2\n",
		    "DED-M1/I11 homogeneous auto groups, alias, const, for-init, order, unwind");

		// M2 negatives
		CompileExpectFail(
		    "void main() { auto a = 1, b = 2.0; }",
		    "DED-M2 heterogeneous auto group rejected",
		    "inconsistent deduction");
		CompileExpectFail(
		    "void main() { auto a = 1, b; }",
		    "DED-M2 missing initializer rejected");
		CompileExpectFail(
		    "void main() { auto a = 1, a = 2; }",
		    "DED-M2 duplicate name rejected");
		CompileExpectFail(
		    "void main() { auto a = b, b = 1; }",
		    "DED-M2 forward reference rejected");
		CompileExpectFail(
		    "void main() { int x = 1; auto& a = x, b = x; }",
		    "DED-M2 reference in auto group rejected");
		CompileExpectFail(
		    "void main() { int x = 1; auto a = 1, &b = x; }",
		    "DED-M2 mixed reference in auto group rejected");
		CompileExpectFail(
		    "void main() { auto [a, b] = pair<int, int>(1, 2), c = 3; }",
		    "DED-M2 structured binding mixed with declarator rejected");
		CompileExpectFail(
		    "void main() { auto a = null, b = null; }",
		    "DED-M2 bare null rejected");
		CompileExpectFail(
		    "void main() { const auto a = 1, b = 2; b = 3; }",
		    "DED-M2 write to const auto group member rejected");
		CompileExpectFail(
		    "void main() { int a = 1; int b = 2; a, b; }",
		    "DED-M2 comma expression still rejected");
	}
}

int main()
{
	TestFlowAppendixD2();
	TestFlowS1S2S3ScopeAndJoin();
	TestFlowS4S5CleanupAndConstexpr();
	TestBindB1B2LocalStructuredBindings();
	TestBindB3B4RangeForAndCaptures();
	TestDedM1M2I11();

	if (GFailures != 0)
	{
		std::cerr << "VeroScript081FlowBindDedTests: " << GFailures << " failure(s)\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript081FlowBindDedTests: ALL PASSED\n";
	return EXIT_SUCCESS;
}
