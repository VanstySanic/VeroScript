// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompile.h"
#include "VeroScriptCompiledExecution.h"
#include "VeroScriptTestEngine.h"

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
		    VeroScript::Test::FEngine::RunSource(Source, "<081-core-fix-b>", Out, Err, VeroScript::ERunMode::Script);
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

	VeroScript::FCompileResult CompileExpectFail(
	    const std::string& Source,
	    const char* Label,
	    const char* ExpectedNeedle = nullptr,
	    const char* ForbiddenNeedle = nullptr)
	{
		VeroScript::FCompileResult Res = VeroScript::VeroScriptCompile::CompileSource(Source, "check.vs");
		if (Res.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: unexpectedly compiled!\n";
			++GFailures;
			return Res;
		}
		const std::string& Msg = Res.Error.Message;
		if (Msg.find('\x1F') != std::string::npos || Msg.find("#fn#") != std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: internal separator leaked in diagnostic: " << Msg << '\n';
			++GFailures;
		}
		if (ExpectedNeedle && Msg.find(ExpectedNeedle) == std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: expected '" << ExpectedNeedle << "', got: " << Msg << '\n';
			++GFailures;
		}
		if (ForbiddenNeedle && Msg.find(ForbiddenNeedle) != std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: forbidden '" << ForbiddenNeedle << "' found in: " << Msg << '\n';
			++GFailures;
		}
		return Res;
	}

	void TestFix06MemberAssignment()
	{
		// Z3: static unknown member / method / scalar / nested index / shared<P> in taken & untaken branches.
		{
			const auto Res = CompileExpectFail(
			    "struct P{int n=0;};\nvoid check(P p,bool b){if(b)p.missing=42;}\nvoid main(){check(P(),false);print(1);}",
			    "FIX06_untaken_struct_unknown_field",
			    "unknown field 'missing'");
			Check(Res.Error.Location.Line == 2, "FIX06_untaken_struct_unknown_field_line");
		}
		CompileExpectFail(
		    "class C{public:void f(){} };void main(){C c=C();c.f=7;}",
		    "FIX06_assign_to_method_name",
		    "unknown field 'f'");
		CompileExpectFail(
		    "void main(){int i=1;i.nope=2;}",
		    "FIX06_assign_to_scalar_member",
		    "unknown field 'nope'");
		CompileExpectFail(
		    "struct P{int n=0;};void main(){array<P> a={P()};a[0].bad=2;}",
		    "FIX06_assign_to_indexed_unknown_field",
		    "unknown field 'bad'");
		CompileExpectFail(
		    "struct P{int n=0;};void main(){P p=P();p.missing+=1;}",
		    "FIX06_compound_assign_unknown_field",
		    "unknown field 'missing'");
		CompileExpectFail(
		    "struct P{int n=0;};void main(){P p=P();p.missing++;}",
		    "FIX06_inc_unknown_field",
		    "unknown field 'missing'");
		CompileExpectFail(
		    "struct P{int n=1;};void main(){shared<P> v=shared<P>(P());v.n=4;}",
		    "FIX06_shared_wrapper_no_implicit_field_forward",
		    "unknown field 'n'");
		CompileExpectFail(
		    "class C{private:int secret=1;};void main(){C c=C();c.secret=2;}",
		    "FIX06_private_field_write");

		// Positive: legal writes and single-evaluation of receiver, index, RHS.
		RunExpectOutput(R"vs(
struct P { int n = 0; };
int evals = 0;
int nextIdx() { evals += 1; return 0; }
int nextVal() { evals += 10; return 42; }
void main() {
    array<P> a = {P()};
    a[nextIdx()].n = nextVal();
    print(a[0].n);
    print(evals);
}
)vs",
		    "42\n11\n",
		    "FIX06_single_eval_receiver_index_rhs");

		// Discarded if constexpr branch stays legal.
		RunExpectOutput(R"vs(
struct P { int n = 1; };
void main() {
    P p = P();
    if constexpr (false) { p.missing = 9; }
    p.n = 7;
    print(p.n);
}
)vs",
		    "7\n",
		    "FIX06_discarded_if_constexpr");
	}

	void TestFix07BuiltinOpsAndL4()
	{
		// Z4 + L4: scoped enum arithmetic/compound/ordering rejected with readable names and accurate op.
		CompileExpectFail(
		    "enum class E{A=1};void main(){print(E::A+1);}",
		    "FIX07_enum_add_int",
		    "operator '+'",
		    "cannot compare");
		CompileExpectFail(
		    "enum class E{A=1};void main(){print(1+E::A);}",
		    "FIX07_int_add_enum",
		    "operator '+'",
		    "cannot compare");
		CompileExpectFail(
		    "enum class E{A=1};enum class F{B=2};void main(){print(E::A-F::B);}",
		    "FIX07_enum_sub_enum",
		    "operator '-'",
		    "cannot compare");
		CompileExpectFail(
		    "enum class E{A=1};void main(){E x=E::A;x+=E::A;}",
		    "FIX07_enum_compound_add",
		    "operator '+='",
		    "cannot compare");
		CompileExpectFail(
		    "enum class E{A=1};void main(){E x=E::A;x%=E::A;}",
		    "FIX07_enum_compound_mod",
		    "operator '%='",
		    "cannot compare");
		CompileExpectFail(
		    "enum class E{A=1};enum class F{A=1};void main(){print(E::A==F::A);}",
		    "FIX07_enum_eq_diff",
		    "cannot compare E and F");

		// Bool arithmetic/ordering, float modulo, null + 1, untaken branches.
		CompileExpectFail(
		    "void main(){if(false){print(true+false);}}",
		    "FIX07_bool_add_untaken",
		    "operator '+'");
		CompileExpectFail(
		    "void main(){bool x=true,y=false;print(x<y);}",
		    "FIX07_bool_less",
		    "operator '<'");
		CompileExpectFail(
		    "void main(){bool x=true,y=false;x+=y;}",
		    "FIX07_bool_compound_add",
		    "operator '+='");
		CompileExpectFail(
		    "void main(){if(false){print(1.5%1.0);}}",
		    "FIX07_float_mod_untaken",
		    "operator '%'");
		CompileExpectFail(
		    "void main(){print(null+1);}",
		    "FIX07_null_add_int",
		    "operator '+'");

		// Positive controls: cast enum, same-enum ==, bool ==, string concat, user overload, short-circuit.
		RunExpectOutput(R"vs(
enum class E { A = 1 };
struct Vec {
    int x = 0;
    Vec operator+(const Vec& o) const { Vec r = Vec(); r.x = x + o.x; return r; }
    void operator+=(const Vec& o) { x += o.x; }
};
void main() {
    print(cast<int>(E::A) + 1);
    print(E::A == E::A);
    print(true == false);
    print("a" + 1);
    Vec v = Vec(); v.x = 3;
    Vec w = Vec(); w.x = 4;
    v += w;
    print(v.x);
}
)vs",
		    "2\ntrue\nfalse\na1\n7\n",
		    "FIX07_positive_controls");
	}

	void TestFix09SubscriptChecks()
	{
		// Z8: non-subscriptable receivers (int, string) in taken & untaken branches.
		CompileExpectFail(
		    "void main(){int a=1;if(false){print(a[0]);}}",
		    "FIX09_int_read_untaken",
		    "not subscriptable");
		CompileExpectFail(
		    "void main(){int a=1;if(false){a[0]=3;}}",
		    "FIX09_int_assign_untaken",
		    "not subscriptable");
		CompileExpectFail(
		    "void inc(int& x){x++;}void main(){int a=1;inc(a[0]);}",
		    "FIX09_int_ref_arg",
		    "not subscriptable");
		CompileExpectFail(
		    "void main(){string s=\"hi\";if(false){print(s[0]);}}",
		    "FIX09_string_read_untaken",
		    "not subscriptable");

		// Linear container non-integer indices.
		CompileExpectFail(
		    "void main(){array<int> a={1};if(false){print(a[\"x\"]);}}",
		    "FIX09_array_string_index",
		    "must be an integer");
		CompileExpectFail(
		    "void main(){array<int> a={1};if(false){a[true]=3;}}",
		    "FIX09_array_bool_index",
		    "must be an integer");
		CompileExpectFail(
		    "void main(){int a[2]={1,2};if(false){a[1.5]+=2;}}",
		    "FIX09_fixed_array_double_index",
		    "must be an integer");
		CompileExpectFail(
		    "void inc(int& x){x++;}void main(){array<int> a={7};inc(a[\"x\"]);}",
		    "FIX09_z10_ref_arg_invalid_index",
		    "must be an integer");
		CompileExpectFail(
		    "void inc(int& x){x++;}void main(){array<int> a={7};inc(&a[\"x\"]);}",
		    "FIX09_z10_explicit_ref_arg_invalid_index",
		    "must be an integer");

		// Map & ordered_map strict key type + alias normalization.
		CompileExpectFail(
		    "void main(){map<int,int> m={1:2};if(false){m[\"x\"]=3;}}",
		    "FIX09_map_string_key_for_int",
		    "expects int");
		CompileExpectFail(
		    "void main(){map<int64,int> m={1i64:2};if(false){print(m[1]);}}",
		    "FIX09_map_int_key_for_int64",
		    "expects int64");
		CompileExpectFail(
		    "void main(){map<int,int> m={1:2};if(false){print(m[1i64]);}}",
		    "FIX09_map_int64_key_for_int",
		    "expects int");
		CompileExpectFail(
		    "void main(){ordered_map<string,int> m={\"a\":1};print(m[0]);}",
		    "FIX09_ordered_map_int_key_for_string",
		    "expects string");

		// Z9 + Z10 positive: single eval, int64 linear index, alias key, map insert, user operator[], untaken OOB.
		RunExpectOutput(R"vs(
using Key = int;
struct S { int operator[](string key) { return 17; } };
void inc(int& x) { x++; }
void main() {
    int k = 0;
    array<int> a = {7};
    inc(a[k++]);
    print(a[0]);
    print(k);
    print(a[cast<int64>(0)]);
    if (false) { print(a[99]); }
    map<Key, int> m = {1: 2};
    m[2] = 9;
    print(m[2]);
    S s = S();
    print(s["k"]);
}
)vs",
		    "8\n1\n8\n9\n17\n",
		    "FIX09_z9_z10_positive");
	}

	void TestDed01U1D3D4D5()
	{
		// U1: block vs single-statement definite assignment equivalence.
		RunExpectOutput(R"vs(
int testSingle(bool c) {
    int x;
    if (c) x = 10; else x = 20;
    return x;
}
int testBlock(bool c) {
    int x;
    if (c) { x = 10; } else { x = 20; }
    return x;
}
void main() {
    print(testSingle(true));
    print(testBlock(true));
    print(testSingle(false));
    print(testBlock(false));
}
)vs",
		    "10\n10\n20\n20\n",
		    "DED01_U1_equivalence");

		CompileExpectFail(
		    "void main(){int x;if(false)x=1;print(x);}",
		    "DED01_U1_uninit_single_stmt");

		// D3: range-for const auto / auto const / const auto& / auto const& across 4 containers.
		RunExpectOutput(R"vs(
void main() {
    array<int> a = {1, 2};
    const array<int> ca = {1, 2};
    int fa[2] = {1, 2};
    map<string, int> mp = {"a": 1, "b": 2};
    int s1 = 0; for (const auto& v : a) { s1 += v; }
    int s2 = 0; for (const auto v : a) { s2 += v; }
    int s3 = 0; for (const auto& v : ca) { s3 += v; }
    int s4 = 0; for (const auto v : ca) { s4 += v; }
    int s5 = 0; for (const auto& v : fa) { s5 += v; }
    int s6 = 0; for (const auto v : fa) { s6 += v; }
    int s7 = 0; for (const auto& v : mp) { s7 += v; }
    int s8 = 0; for (const auto v : mp) { s8 += v; }
    print(s1); print(s2); print(s3); print(s4);
    print(s5); print(s6); print(s7); print(s8);
}
)vs",
		    "3\n3\n3\n3\n3\n3\n3\n3\n",
		    "DED01_D3_const_auto_ranges");

		// D3 negative: writing to const auto& must fail at write site, not range type mismatch.
		CompileExpectFail(
		    "void main(){array<int> arr={1,2};for(const auto& a:arr){a+=2;}}",
		    "DED01_D3_write_const_auto_ref",
		    "cannot assign to const");

		// D4: class handle dual-layer const in range-for.
		RunExpectOutput(R"vs(
class C { public: int n = 2; };
void main() {
    array<C> xs = {C()};
    int s1 = 0; for (const auto v : xs) { s1 += v.n; }
    int s2 = 0; for (const C v : xs) { s2 += v.n; }
    int s3 = 0; for (const C const& v : xs) { s3 += v.n; }
    int s4 = 0; for (auto const& v : xs) { s4 += v.n; }
    print(s1); print(s2); print(s3); print(s4);
}
)vs",
		    "2\n2\n2\n2\n",
		    "DED01_D4_class_ranges");

		CompileExpectFail(
		    "class C{public:int n=2;};void main(){array<C> xs={C()};for(const auto& v:xs){print(v.n);}}",
		    "DED01_D4_reject_const_auto_ref_from_mutable_C");
		CompileExpectFail(
		    "class C{public:int n=2;};void main(){array<C> xs={C()};for(const C& v:xs){print(v.n);}}",
		    "DED01_D4_reject_const_C_ref_from_mutable_C");
		CompileExpectFail(
		    "class C{public:int n=2;};void main(){array<C> xs={C()};for(const C const& v:xs){v.n=9;}}",
		    "DED01_D4_reject_mutate_const_C_const_ref",
		    "const");

		// D5: bare null / nullptr with auto must report cannot_infer_type_for_auto_variable, never unknown field type.
		CompileExpectFail(
		    "void main(){auto x=null;print(x);}",
		    "DED01_D5_local_auto_null",
		    "cannot infer type for 'auto' variable",
		    "unknown field type");
		CompileExpectFail(
		    "void main(){auto x=nullptr;print(x);}",
		    "DED01_D5_local_auto_nullptr",
		    "cannot infer type for 'auto' variable",
		    "unknown field type");
		CompileExpectFail(
		    "void main(){const auto x=null;print(x);}",
		    "DED01_D5_local_const_auto_null",
		    "cannot infer type for 'auto' variable",
		    "unknown field type");
		CompileExpectFail(
		    "auto g=null;void main(){print(1);}",
		    "DED01_D5_global_auto_null",
		    "cannot infer type for 'auto' variable",
		    "unknown field type");

		// Positive typed null handle copy with auto.
		RunExpectOutput(R"vs(
class C { public: int n = 1; };
void main() {
    C c = null;
    auto copy = c;
    print(copy == null);
}
)vs",
		    "true\n",
		    "DED01_D5_typed_null_handle_ok");
	}
}

int main()
{
	TestFix06MemberAssignment();
	TestFix07BuiltinOpsAndL4();
	TestFix09SubscriptChecks();
	TestDed01U1D3D4D5();
	if (GFailures > 0)
	{
		std::cerr << "VeroScript081CoreFixBTests failed with " << GFailures << " failure(s)\n";
		return 1;
	}
	std::cout << "VeroScript081CoreFixBTests passed!\n";
	return 0;
}
