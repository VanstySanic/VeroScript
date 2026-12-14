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
		    VeroScript::Test::FEngine::RunSource(Source, "<081-init>", Out, Err, VeroScript::ERunMode::Script);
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

	void CompileExpectFail(const std::string& Source, const char* Label, const char* ExpectedNeedle = nullptr)
	{
		const VeroScript::FCompileResult Res = VeroScript::VeroScriptCompile::CompileSource(Source, "init_neg.vs");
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
	}

	void TestI1I2UnifiedInit()
	{
		RunExpectOutput(
		    "struct Point {\n"
		    "    int x = 0;\n"
		    "    int y = 0;\n"
		    "    Point() {}\n"
		    "    Point(int a, int b) { x = a; y = b; }\n"
		    "};\n"
		    "using AliasPoint = Point;\n"
		    "Point gPoint{3, 4};\n"
		    "struct Holder {\n"
		    "    Point f1{3, 4};\n"
		    "    Point f2(1, 2);\n"
		    "    static Point sPoint{5, 6};\n"
		    "};\n"
		    "Point makePoint() { return {3, 4}; }\n"
		    "int sumPoint(Point p = {2, 5}) { return p.x + p.y; }\n"
		    "void main() {\n"
		    "    Point a(3, 4);\n"
		    "    Point b{3, 4};\n"
		    "    Point c = {3, 4};\n"
		    "    Point d{};\n"
		    "    Point e = {};\n"
		    "    AliasPoint ap{3, 4};\n"
		    "    Point tc = Point{3, 4,};\n"
		    "    auto ax{Point(3, 4)};\n"
		    "    c = {5, 6};\n"
		    "    Holder h{};\n"
		    "    int forSum = 0;\n"
		    "    for (Point fp{3, 4}; fp.x < 4; fp.x++) { forSum += fp.x + fp.y; }\n"
		    "    print(a.x + a.y);\n"
		    "    print(b.x + b.y);\n"
		    "    print(c.x + c.y);\n"
		    "    print(d.x + d.y + e.x + e.y);\n"
		    "    print(gPoint.x + gPoint.y);\n"
		    "    print(h.f1.x + h.f1.y + h.f2.x + h.f2.y);\n"
		    "    print(Holder::sPoint.x + Holder::sPoint.y);\n"
		    "    print(makePoint().x + makePoint().y);\n"
		    "    print(sumPoint({3, 4}));\n"
		    "    print(sumPoint());\n"
		    "    print(ap.x + ap.y);\n"
		    "    print(tc.x + tc.y);\n"
		    "    print(ax.x + ax.y);\n"
		    "    print(forSum);\n"
		    "}\n",
		    "7\n7\n11\n0\n7\n10\n11\n7\n7\n7\n7\n7\n7\n7\n",
		    "I1_I2_unified_init_all_contexts");

		CompileExpectFail("void main() { auto x{}; }", "I2_auto_empty_brace");
		CompileExpectFail("void main() { auto x{1, 2}; }", "I2_auto_multi_brace");
		CompileExpectFail("void main() { auto x = {1}; }", "I2_auto_copy_brace");
		CompileExpectFail("void main() { auto x({1}); }", "I2_auto_paren_brace");
		CompileExpectFail(
		    "struct Point { int x = 0; Point(){} };\n"
		    "void main() { Point p; print(p.x); }\n",
		    "I2_uninitialized_local_read");
		CompileExpectFail(
		    "template<typename T> struct Box { T x; Box(T v){x=v;} };\n"
		    "void main() { Box<int> b{}; }\n",
		    "I1_box_missing_default_ctor");
	}

	void TestI3ExplicitAndOverload()
	{
		// Explicit ctor succeeds in direct init, fails in implicit list init WITHOUT falling back.
		RunExpectOutput(
		    "struct E {\n"
		    "    int v = 0;\n"
		    "    explicit E(int x) { v = x; }\n"
		    "    E(double x) { v = 99; }\n"
		    "};\n"
		    "int take(E e) { return e.v; }\n"
		    "void main() {\n"
		    "    E a(7);\n"
		    "    E b{8};\n"
		    "    print(a.v);\n"
		    "    print(b.v);\n"
		    "    print(take(E{9}));\n"
		    "}\n",
		    "7\n8\n9\n",
		    "I3_explicit_direct_init");

		CompileExpectFail(
		    "struct E {\n"
		    "    int v = 0;\n"
		    "    explicit E(int x) { v = x; }\n"
		    "    E(double x) { v = 99; }\n"
		    "};\n"
		    "void main() { E e = {7}; }\n",
		    "I3_explicit_copy_brace_no_fallback",
		    "explicit");

		CompileExpectFail(
		    "struct E {\n"
		    "    int v = 0;\n"
		    "    explicit E(int x) { v = x; }\n"
		    "    E(double x) { v = 99; }\n"
		    "};\n"
		    "int take(E e) { return e.v; }\n"
		    "void main() { print(take({7})); }\n",
		    "I3_explicit_arg_list_no_fallback",
		    "explicit");

		// Empty `{}` ambiguity between two default-constructible targets.
		CompileExpectFail(
		    "struct A { int x = 1; };\n"
		    "struct B { int y = 2; };\n"
		    "int f(A a) { return a.x; }\n"
		    "int f(B b) { return b.y; }\n"
		    "void main() { print(f({})); }\n",
		    "I3_empty_list_ambiguous");

		// Disambiguated by another argument.
		RunExpectOutput(
		    "struct A { int x = 1; };\n"
		    "struct B { int y = 2; };\n"
		    "int f(A a, int k) { return a.x + k; }\n"
		    "int f(B b, string s) { return b.y; }\n"
		    "void main() { print(f({}, 10)); }\n",
		    "11\n",
		    "I3_empty_list_disambiguated_by_second_arg");

		// Bare-list Pareto comparison: incomparable elements -> ambiguous!
		CompileExpectFail(
		    "struct P1 { int a = 0; double b = 0.0; P1(int x, double y) { a = x; b = y; } };\n"
		    "struct P2 { double a = 0.0; int b = 0; P2(double x, int y) { a = x; b = y; } };\n"
		    "int pick(P1 p) { return 1; }\n"
		    "int pick(P2 p) { return 2; }\n"
		    "void main() { print(pick({1, 2})); }\n",
		    "I3_pareto_incomparable_ambiguous");
	}

	void TestI4NarrowingAndBaseline()
	{
		// Scalar init + exact constants + 0.7.1 baseline preserved.
		RunExpectOutput(
		    "struct P { int n = 0; P(int x) { n = x; } };\n"
		    "void main() {\n"
		    "    int z1 = int();\n"
		    "    int z2 = int{};\n"
		    "    int z3{};\n"
		    "    int v1 = int(7);\n"
		    "    int v2 = int{7};\n"
		    "    int v3{cast<int>(3.25)};\n"
		    "    float fExact{16777216};\n"
		    "    char cExact{100};\n"
		    "    P p1 = P{3.25};\n"
		    "    P p2{3.25};\n"
		    "    array<int> a1 = {3.25};\n"
		    "    array<int> a2{3.25};\n"
		    "    int b1[1] = {3.25};\n"
		    "    int b2[1]{3.25};\n"
		    "    double d = 3.25;\n"
		    "    P p3{d};\n"
		    "    array<int> a3{d};\n"
		    "    print(z1 + z2 + z3);\n"
		    "    print(v1);\n"
		    "    print(v2);\n"
		    "    print(v3);\n"
		    "    print(p1.n);\n"
		    "    print(p2.n);\n"
		    "    print(a1[0]);\n"
		    "    print(a2[0]);\n"
		    "    print(b1[0]);\n"
		    "    print(b2[0]);\n"
		    "    print(p3.n);\n"
		    "    print(a3[0]);\n"
		    "    print(cast<int>(cExact));\n"
		    "}\n",
		    "0\n7\n7\n3\n3\n3\n3\n3\n3\n3\n3\n3\n100\n",
		    "I4_scalar_and_071_baseline");

		// Narrowing rejections on new scalar list and aggregate fields.
		CompileExpectFail("void main() { int x = int{3.0}; }", "I4_scalar_float_3_0_narrowing", "narrowing");
		CompileExpectFail("void main() { int x = int{3.25}; }", "I4_scalar_float_3_25_narrowing", "narrowing");
		CompileExpectFail("void main() { int x{3.25}; }", "I4_var_direct_brace_narrowing", "narrowing");
		CompileExpectFail("void main() { int x = {3.25}; }", "I4_var_copy_brace_narrowing", "narrowing");
		CompileExpectFail("void main() { float f{16777217}; }", "I4_int_to_float_inexact_narrowing", "narrowing");
		CompileExpectFail("void main() { char c{200}; }", "I4_int_to_char_overflow_narrowing", "narrowing");
		CompileExpectFail(
		    "struct Agg { int n = 0; };\n"
		    "void main() { Agg a{3.25}; }\n",
		    "I4_aggregate_field_narrowing",
		    "narrowing");
		CompileExpectFail(
		    "struct Agg { int n = 0; };\n"
		    "void main() { Agg a{3.0}; }\n",
		    "I4_aggregate_field_3_0_narrowing",
		    "narrowing");
	}

	void TestI5Containers()
	{
		RunExpectOutput(
		    "struct Point { int x = 0; int y = 0; Point(){} Point(int a, int b){ x = a; y = b; } };\n"
		    "void main() {\n"
		    "    array<Point> a{{3, 4}, {5, 6}};\n"
		    "    int na[2]{3, 4};\n"
		    "    array<int> da{10, 20};\n"
		    "    map<string, int> em{};\n"
		    "    print(len(a));\n"
		    "    print(a[1].y);\n"
		    "    print(na[1]);\n"
		    "    print(len(da));\n"
		    "    print(len(em));\n"
		    "}\n",
		    "2\n6\n4\n2\n0\n",
		    "I5_containers_direct_brace");

		CompileExpectFail("void main() { array<int> a(3, 4); }", "I5_dynamic_array_paren_reject");
	}

	void TestI6I9I10AggregatesAndOrder()
	{
		// I6 & I9: positional brace + paren aggregate, overridden default 0x, omitted default 1x, next reads prev.
		RunExpectOutput(
		    "int gDefX = 0;\n"
		    "int gDefY = 0;\n"
		    "int makeX() { gDefX++; return 10; }\n"
		    "int makeY() { gDefY++; return 20; }\n"
		    "struct Pair { int x = makeX(); int y = makeY(); };\n"
		    "struct Dep { int a = 1; int b = a + 5; };\n"
		    "void main() {\n"
		    "    Pair p1{3, 4};\n"
		    "    Pair p2{3};\n"
		    "    Pair p3{};\n"
		    "    Pair p4(3, 4);\n"
		    "    Pair p5 = Pair(3, 4);\n"
		    "    Pair p6(3);\n"
		    "    Dep d{10};\n"
		    "    print(p1.x + p1.y);\n"
		    "    print(p2.x + p2.y);\n"
		    "    print(p3.x + p3.y);\n"
		    "    print(p4.x + p4.y);\n"
		    "    print(p5.x + p5.y);\n"
		    "    print(p6.x + p6.y);\n"
		    "    print(gDefX);\n"
		    "    print(gDefY);\n"
		    "    print(d.b);\n"
		    "}\n",
		    "7\n23\n30\n7\n7\n23\n1\n3\n15\n",
		    "I6_I9_aggregates_and_defaults");

		// I9: paren aggregate allows runtime int->float while brace aggregate rejects narrowing.
		RunExpectOutput(
		    "struct F { float v = 0.0; };\n"
		    "void main() {\n"
		    "    int n = 5;\n"
		    "    F f(n);\n"
		    "    print(cast<int>(f.v));\n"
		    "}\n",
		    "5\n",
		    "I9_paren_aggregate_allows_runtime_int_to_float");

		CompileExpectFail(
		    "struct F { float v = 0.0; };\n"
		    "void main() { int n = 5; F f{n}; }\n",
		    "I9_brace_aggregate_rejects_runtime_int_to_float",
		    "narrowing");

		CompileExpectFail(
		    "struct Pair { int x = 0; int y = 0; };\n"
		    "void main() { Pair p = (3, 4); }\n",
		    "I9_copy_paren_multi_reject");

		// Non-aggregate eligibility rejections.
		CompileExpectFail(
		    "struct Priv { private: int x = 0; public: int y = 0; };\n"
		    "void main() { Priv p{1, 2}; }\n",
		    "I6_private_field_not_aggregate");
		CompileExpectFail(
		    "class Cls { public: int x = 0; int y = 0; };\n"
		    "void main() { Cls c{1, 2}; }\n",
		    "I6_class_not_aggregate");
		CompileExpectFail(
		    "struct WithDtor { int x = 0; ~WithDtor() {} };\n"
		    "void main() { WithDtor w{1}; }\n",
		    "I6_user_dtor_not_aggregate");
		CompileExpectFail(
		    "struct Base { int a = 0; };\n"
		    "struct Derived : Base { int b = 0; };\n"
		    "void main() { Derived d{1}; }\n",
		    "I6_inherited_struct_not_aggregate");

		// I10: strict left-to-right evaluation order + exception reverse cleanup!
		RunExpectOutput(
		    "struct Pair { int x = 0; int y = 0; };\n"
		    "void main() {\n"
		    "    int i = 0;\n"
		    "    Pair p{++i, ++i};\n"
		    "    print(p.x);\n"
		    "    print(p.y);\n"
		    "    print(i);\n"
		    "}\n",
		    "1\n2\n2\n",
		    "I10_brace_left_to_right_eval");

		RunExpectOutput(
		    "string gLog = \"\";\n"
		    "struct Track {\n"
		    "    string tag = \"\";\n"
		    "    Track(string t) { tag = t; gLog += \"+\" + t; }\n"
		    "    ~Track() { gLog += \"-\" + tag; }\n"
		    "};\n"
		    "struct Three { Track a; Track b; Track c; };\n"
		    "Track boom() { throw \"fail\"; return Track(\"b\"); }\n"
		    "void main() {\n"
		    "    try {\n"
		    "        Three t{Track(\"a\"), boom(), Track(\"c\")};\n"
		    "    } catch (string e) {\n"
		    "        gLog += \"!\" + e;\n"
		    "    }\n"
		    "    print(gLog);\n"
		    "}\n",
		    "+a-a!fail\n",
		    "I10_aggregate_throw_cleanup");
	}

	void TestI8I11I12RefsAutoAndFieldOverride()
	{
		// I8: f({x}) with only ref writes back; with both by-value & ref selects by-value!
		RunExpectOutput(
		    "void onlyRef(int& v) { v = 8; }\n"
		    "int both(int v) { return 1; }\n"
		    "int both(int& v) { v = 99; return 2; }\n"
		    "void main() {\n"
		    "    int x = 3;\n"
		    "    onlyRef({x});\n"
		    "    print(x);\n"
		    "    int y = 5;\n"
		    "    int r = both({y});\n"
		    "    print(r);\n"
		    "    print(y);\n"
		    "}\n",
		    "8\n1\n5\n",
		    "I8_brace_list_ref_vs_value");

		CompileExpectFail(
		    "void onlyRef(int& v) { v = 8; }\n"
		    "void main() { onlyRef({1}); }\n",
		    "I8_mutable_ref_temp_list_reject");

		// I11: auto x(e), auto x{e}, for(auto i{0}; ...)
		RunExpectOutput(
		    "void main() {\n"
		    "    auto a(1);\n"
		    "    auto b{2};\n"
		    "    auto c = 3;\n"
		    "    int s = 0;\n"
		    "    for (auto i{0}; i < 3; i++) { s += i; }\n"
		    "    print(a + b + c);\n"
		    "    print(s);\n"
		    "}\n",
		    "6\n3\n",
		    "I11_auto_direct_init");

		// I12: constructor initializer overrides field default (including const, x{}, x(), 0-eval).
		RunExpectOutput(
		    "int gDefCalls = 0;\n"
		    "int makeDef() { gDefCalls++; return 1; }\n"
		    "struct S {\n"
		    "    const int x = makeDef();\n"
		    "    S() {}\n"
		    "    S(int n) : x(n) {}\n"
		    "    S(int n, bool b) : x{n} {}\n"
		    "    S(string tag) : x{} {}\n"
		    "    S(double d) : x() {}\n"
		    "};\n"
		    "void main() {\n"
		    "    S s0{};\n"
		    "    S s1(7);\n"
		    "    S s2(9, true);\n"
		    "    S s3(\"zero\");\n"
		    "    S s4(1.0);\n"
		    "    print(s0.x);\n"
		    "    print(s1.x);\n"
		    "    print(s2.x);\n"
		    "    print(s3.x);\n"
		    "    print(s4.x);\n"
		    "    print(gDefCalls);\n"
		    "}\n",
		    "1\n7\n9\n0\n0\n1\n",
		    "I12_ctor_field_default_override");

		CompileExpectFail(
		    "struct S { int x = 1; S() : x(2), x(3) {} };\n"
		    "void main() { S s; }\n",
		    "I12_duplicate_ctor_field_init_reject");
	}

	void TestC1ToC5CtadAndPair()
	{
		// C1, C2, C4, C5: Box CTAD, copy without double-wrap, generic aggregate Duo, builtin pair & std::pair.
		RunExpectOutput(
		    "template<T> struct Box {\n"
		    "    T value;\n"
		    "    Box(T x) { value = x; }\n"
		    "};\n"
		    "template<T> struct Duo {\n"
		    "    T x;\n"
		    "    T y;\n"
		    "};\n"
		    "void main() {\n"
		    "    Box a(42);\n"
		    "    Box b{42};\n"
		    "    Box c = {42};\n"
		    "    auto d = Box(42);\n"
		    "    auto e = Box{42};\n"
		    "    Box cp(a);\n"
		    "    Duo p1(3, 4);\n"
		    "    Duo p2{3, 4};\n"
		    "    auto p3 = Duo{10, 20};\n"
		    "    pair<int, string> ep(1, \"a\");\n"
		    "    auto bp1 = pair(2, \"b\");\n"
		    "    auto bp2 = pair{3, \"c\"};\n"
		    "    auto bp3 = std::pair(4, \"d\");\n"
		    "    pair bp4(5, 6);\n"
		    "    print(a.value + b.value + c.value + d.value + e.value);\n"
		    "    print(cp.value);\n"
		    "    print(p1.x + p1.y + p2.x + p2.y);\n"
		    "    print(p3.x + p3.y);\n"
		    "    print(ep.first);\n"
		    "    print(ep.second);\n"
		    "    print(bp1.first + bp2.first + bp3.first);\n"
		    "    print(bp4.first + bp4.second);\n"
		    "}\n",
		    "210\n42\n14\n30\n1\na\n9\n11\n",
		    "C1_C4_C5_ctad_and_pair");

		CompileExpectFail(
		    "template<T> struct Box { T value; Box(T x) { value = x; } };\n"
		    "void main() { Box<> b(42); }\n",
		    "C2_empty_angle_brackets_missing_required");

		CompileExpectFail(
		    "template<T> struct Duo { T x; T y; };\n"
		    "void main() { Duo d(1, 2.5); }\n",
		    "C2_conflicting_deduction_reject");

		// C5: builtin pair rejects designated initializer!
		CompileExpectFail(
		    "void main() { pair<int, int> p{.first = 1, .second = 2}; }\n",
		    "C5_builtin_pair_rejects_designated");
	}

	void TestI13ToI16DesignatedInitializers()
	{
		// I13: Section 3.5 Window example + all contexts + whole-value assign resets omitted fields.
		RunExpectOutput(
		    "struct Size { int width = 800; int height = 600; };\n"
		    "struct Window { Size size; bool fullscreen = false; };\n"
		    "Window makeWin() { return {.size = {.width = 1280}, .fullscreen = true}; }\n"
		    "int area(Window w) { return w.size.width * w.size.height; }\n"
		    "void main() {\n"
		    "    Window w{.size = {.height = 720}};\n"
		    "    Window other = makeWin();\n"
		    "    Window assign = {.size = {.width = 100, .height = 200}, .fullscreen = true};\n"
		    "    assign = {.size = {.width = 50}};\n"
		    "    array<Size> sizes{{.width = 10}, {.height = 20}};\n"
		    "    print(w.size.width);\n"
		    "    print(w.size.height);\n"
		    "    print(other.size.width);\n"
		    "    print(other.size.height);\n"
		    "    print(other.fullscreen);\n"
		    "    print(area({.size = {.width = 3, .height = 4}}));\n"
		    "    print(assign.size.width);\n"
		    "    print(assign.size.height);\n"
		    "    print(assign.fullscreen);\n"
		    "    print(sizes[0].width + sizes[0].height);\n"
		    "    print(sizes[1].width + sizes[1].height);\n"
		    "}\n",
		    "800\n720\n1280\n600\ntrue\n12\n50\n600\nfalse\n610\n820\n",
		    "I13_designated_all_contexts");

		// I14: skip first/middle/last + trailing comma + interleaved eval order + overridden default 0x!
		RunExpectOutput(
		    "string gSeq = \"\";\n"
		    "int dA() { gSeq += \"A\"; return 1; }\n"
		    "int dB() { gSeq += \"B\"; return 2; }\n"
		    "int dC() { gSeq += \"C\"; return 3; }\n"
		    "int eB() { gSeq += \"E\"; return 20; }\n"
		    "struct Tri { int a = dA(); int b = dB(); int c = dC(); };\n"
		    "void main() {\n"
		    "    Tri t{.b = eB(),};\n"
		    "    print(t.a + t.b + t.c);\n"
		    "    print(gSeq);\n"
		    "}\n",
		    "24\nAEC\n",
		    "I14_designated_interleaved_order_and_trailing_comma");

		// I16: designated overload resolution & generic aggregate CTAD.
		RunExpectOutput(
		    "struct Alpha { int x = 0; int y = 0; };\n"
		    "struct Beta { int y = 0; int z = 0; };\n"
		    "int which(Alpha a) { return 10 + a.x; }\n"
		    "int which(Beta b) { return 20 + b.z; }\n"
		    "template<T> struct PairT { int tag = 7; T val; };\n"
		    "void main() {\n"
		    "    print(which({.x = 3}));\n"
		    "    print(which({.z = 5}));\n"
		    "    auto pt = PairT{.val = 42};\n"
		    "    print(pt.tag + pt.val);\n"
		    "}\n",
		    "13\n25\n49\n",
		    "I16_designated_overload_and_ctad");

		// I15: rejections (out-of-order, duplicate, unknown, static, method, mixed, non-aggregate, narrowing).
		CompileExpectFail(
		    "struct P { int x = 0; int y = 0; };\n"
		    "void main() { P p{.y = 2, .x = 1}; }\n",
		    "I15_out_of_order_reject",
		    "out of declaration order");
		CompileExpectFail(
		    "struct P { int x = 0; int y = 0; };\n"
		    "void main() { P p{.x = 1, .x = 2}; }\n",
		    "I15_duplicate_reject");
		CompileExpectFail(
		    "struct P { int x = 0; int y = 0; };\n"
		    "void main() { P p{.nope = 1}; }\n",
		    "I15_unknown_field_reject",
		    "unknown field");
		CompileExpectFail(
		    "struct P { static int s = 0; int x = 0; };\n"
		    "void main() { P p{.s = 1}; }\n",
		    "I15_static_field_reject",
		    "static field");
		CompileExpectFail(
		    "struct P { int x = 0; void f() {} };\n"
		    "void main() { P p{.f = 1}; }\n",
		    "I15_method_reject",
		    "method");
		CompileExpectFail(
		    "struct P { int x = 0; int y = 0; };\n"
		    "void main() { P p{1, .y = 2}; }\n",
		    "I15_mixed_positional_designated_reject");
		CompileExpectFail(
		    "struct P { int x = 0; P() {} };\n"
		    "void main() { P p{.x = 1}; }\n",
		    "I15_user_ctor_designated_reject");
		CompileExpectFail(
		    "struct P { int x = 0; };\n"
		    "void main() { P p{.x = 3.25}; }\n",
		    "I15_designated_narrowing_reject",
		    "narrowing");
	}
}

int main()
{
	TestI1I2UnifiedInit();
	TestI3ExplicitAndOverload();
	TestI4NarrowingAndBaseline();
	TestI5Containers();
	TestI6I9I10AggregatesAndOrder();
	TestI8I11I12RefsAutoAndFieldOverride();
	TestC1ToC5CtadAndPair();
	TestI13ToI16DesignatedInitializers();
	if (GFailures != 0)
	{
		std::cerr << "VeroScript081InitTests: " << GFailures << " failure(s).\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript081InitTests: all tests passed.\n";
	return EXIT_SUCCESS;
}
