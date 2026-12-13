// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompile.h"
#include "VeroScriptTestVm.h"
#include "VeroScriptVm.h"

#include <iostream>
#include <sstream>
#include <string>

namespace
{
	int Failures = 0;

	void Expect(const bool Condition, const std::string& Message)
	{
		if (!Condition)
		{
			std::cerr << "FAIL: " << Message << "\n";
			++Failures;
		}
	}

	void ExpectCompileError(
		const std::string& Label,
		const std::string& Source,
		const std::string& ExpectedFragment)
	{
		const auto Compiled = VeroScript::VeroScriptCompile::CompileSource(
			Source, "definite-assignment.vs", VeroScript::Test::MakeCompileOptions());
		if (Compiled.bSuccess)
		{
			std::cerr << "FAIL [" << Label << "]: expected compile error containing '"
			          << ExpectedFragment << "', but compilation succeeded\n";
			++Failures;
			return;
		}
		if (Compiled.Error.Message.find(ExpectedFragment) == std::string::npos)
		{
			std::cerr << "FAIL [" << Label << "]: expected error containing '"
			          << ExpectedFragment << "', got '" << Compiled.Error.Message << "'\n";
			++Failures;
		}
	}

	void ExpectRun(
		const std::string& Label,
		const std::string& Source,
		const std::string& ExpectedOutput)
	{
		const auto Compiled = VeroScript::VeroScriptCompile::CompileSource(
			Source, "definite-assignment.vs", VeroScript::Test::MakeCompileOptions());
		if (!Compiled.bSuccess || !Compiled.Module)
		{
			std::cerr << "FAIL [" << Label << "]: compile failed: " << Compiled.Error.Message
			          << " at " << Compiled.Error.Location.Line << ":" << Compiled.Error.Location.Column << "\n";
			++Failures;
			return;
		}
		for (const auto Backend : {VeroScript::EExecutionBackend::Vm, VeroScript::EExecutionBackend::Mixed})
		{
			std::ostringstream Out;
			std::ostringstream Err;
			std::istringstream In;
			VeroScript::VeroScriptVm Vm(Out, In, Err);
			VeroScript::Test::Configure(Vm);
			Vm.SetExecutionBackend(Backend);
			const bool Executed = Vm.Execute(*Compiled.Module, VeroScript::ERunMode::Script);
			if (!Executed)
			{
				std::cerr << "FAIL [" << Label << "] backend=" << static_cast<int>(Backend)
				          << ": runtime error: " << Vm.GetError().Message << "\n";
				++Failures;
				continue;
			}
			if (Out.str() != ExpectedOutput)
			{
				std::cerr << "FAIL [" << Label << "] backend=" << static_cast<int>(Backend)
				          << ": expected [" << ExpectedOutput << "] got [" << Out.str() << "]\n";
				++Failures;
			}
		}
	}

	void TestBasicAndPreservedInitRules()
	{
		ExpectRun("basic-declare-then-assign", R"(
			void main()
			{
				int x;
				x = 42;
				string s;
				s = "ok";
				print(x);
				print(s);
			}
		)", "42\nok\n");

		ExpectRun("default-init-containers-preserved", R"(
			void main()
			{
				array<int> items;
				items.push(7);
				map<string, int> table;
				table["a"] = 3;
				print(items[0]);
				print(table["a"]);
			}
		)", "7\n3\n");

		ExpectCompileError("const-still-requires-init", R"(
			void main()
			{
				const int x;
				x = 1;
			}
		)", "must be initialized");

		ExpectCompileError("auto-still-requires-init", R"(
			void main()
			{
				auto x;
				x = 1;
			}
		)", "auto");

		ExpectCompileError("ref-still-requires-init", R"(
			void main()
			{
				int& r;
			}
		)", "initializer");
	}

	void TestUnassignedReadDiagnostics()
	{
		ExpectCompileError("direct-read", R"(
			int f()
			{
				int x;
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("self-referencing-assign", R"(
			int f()
			{
				int x;
				x = x + 1;
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("compound-assign", R"(
			int f()
			{
				int x;
				x += 1;
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("prefix-inc", R"(
			int f()
			{
				int x;
				++x;
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("postfix-inc", R"(
			int f()
			{
				int x;
				x++;
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("lambda-by-value-capture", R"(
			int f()
			{
				int x;
				auto fn1 = [=]() -> int { return x; };
				return fn1();
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("lambda-explicit-capture", R"(
			int f()
			{
				int x;
				auto fn1 = [x]() -> int { return x; };
				return fn1();
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("ref-param-pass", R"(
			int readRef(int& v) { return v; }
			int f()
			{
				int x;
				return readRef(&x);
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("struct-member-write-unassigned", R"(
			struct Pair { int a; int b; };
			int f()
			{
				Pair p;
				p.a = 1;
				return p.a;
			}
		)", "use of unassigned local variable 'p'");
	}

	void TestControlFlowAndBranches()
	{
		ExpectRun("if-else-both-assign", R"(
			int pick(bool cond)
			{
				int x;
				if (cond) { x = 10; } else { x = 20; }
				return x;
			}
			void main() { print(pick(true)); print(pick(false)); }
		)", "10\n20\n");

		ExpectCompileError("if-only-one-branch", R"(
			int pick(bool cond)
			{
				int x;
				if (cond) { x = 10; }
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectRun("early-return-branch", R"(
			int pick(bool cond)
			{
				int x;
				if (!cond) { return -1; }
				x = 9;
				return x;
			}
			void main() { print(pick(false)); print(pick(true)); }
		)", "-1\n9\n");

		ExpectCompileError("while-zero-iterations", R"(
			int f(bool cond)
			{
				int x;
				while (cond)
				{
					x = 5;
					break;
				}
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectRun("do-while-at-least-once", R"(
			int f(bool cond)
			{
				int x;
				do
				{
					x = 12;
				} while (cond);
				return x;
			}
			void main() { print(f(false)); }
		)", "12\n");

		ExpectRun("switch-exhaustive-default", R"(
			int f(int k)
			{
				int x;
				switch (k)
				{
				case 1:
					x = 11;
					break;
				default:
					x = 22;
					break;
				}
				return x;
			}
			void main() { print(f(1)); print(f(2)); }
		)", "11\n22\n");

		ExpectCompileError("switch-non-exhaustive", R"(
			int f(int k)
			{
				int x;
				switch (k)
				{
				case 1:
					x = 11;
					break;
				case 2:
					x = 22;
					break;
				}
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectCompileError("try-rhs-throws-read-in-catch", R"(
			int fail() { throw "boom"; }
			int f()
			{
				int x;
				try
				{
					x = fail();
				}
				catch (...)
				{
					return x;
				}
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectRun("try-assign-before-throw-read-in-catch", R"(
			int fail() { throw "boom"; }
			int f()
			{
				int x;
				try
				{
					x = 77;
					fail();
				}
				catch (...)
				{
					return x;
				}
				return 0;
			}
			void main() { print(f()); }
		)", "77\n");

		ExpectRun("try-finally-assigns", R"(
			int f()
			{
				int x;
				try
				{
					int y = 1;
				}
				finally
				{
					x = 33;
				}
				return x;
			}
			void main() { print(f()); }
		)", "33\n");
	}

	void TestConstantBranches()
	{
		ExpectRun("constant-comparison-if-1-eq-1", R"(
			void main()
			{
				int x;
				if (1 == 1)
				{
					x = 41;
				}
				print(x);
			}
		)", "41\n");

		ExpectRun("constant-comparison-if-1-eq-0-else", R"(
			void main()
			{
				int x;
				if (1 == 0)
				{
					int unused = 0;
				}
				else
				{
					x = 42;
				}
				print(x);
			}
		)", "42\n");

		ExpectRun("module-constexpr-bool-branch", R"(
			constexpr bool kEnabled = true;
			void main()
			{
				int x;
				if (kEnabled)
				{
					x = 55;
				}
				print(x);
			}
		)", "55\n");

		ExpectRun("local-constexpr-bool-branch", R"(
			void main()
			{
				constexpr bool kLocal = true;
				int x;
				if (kLocal)
				{
					x = 66;
				}
				print(x);
			}
		)", "66\n");

		ExpectCompileError("shadowed-constexpr-by-runtime-local", R"(
			constexpr bool kFlag = true;
			int f(bool runtimeCond)
			{
				bool kFlag = runtimeCond;
				int x;
				if (kFlag)
				{
					x = 10;
				}
				return x;
			}
		)", "use of unassigned local variable 'x'");

		ExpectRun("constant-branch-still-evaluates-side-effects", R"(
			int hits = 0;
			bool bump() { hits = hits + 1; return true; }
			void main()
			{
				int x;
				if (bump() || true)
				{
					x = hits;
				}
				print(x);
			}
		)", "1\n");
	}

	void TestStructFirstAssignmentSemantics()
	{
		ExpectRun("struct-first-assign-basic", R"(
			struct Record
			{
				int v = 0;
				Record(int value) { v = value; }
			};
			void main()
			{
				Record b = Record(99);
				Record a;
				a = b;
				print(a.v);
			}
		)", "99\n");

		ExpectRun("struct-conditional-init-copy-ctor-vs-assign-vs-dtor", R"(
			string log = "";
			struct Tracked
			{
				int id = 0;
				Tracked(int v)
				{
					id = v;
					log = log + "ctor(" + to_string(id) + ");";
				}
				Tracked(const Tracked& other)
				{
					id = other.id;
					log = log + "copy(" + to_string(id) + ");";
				}
				void operator=(const Tracked& other)
				{
					log = log + "assign(" + to_string(id) + "->" + to_string(other.id) + ");";
					id = other.id;
				}
				~Tracked()
				{
					log = log + "dtor(" + to_string(id) + ");";
				}
			};
			void runInner(bool cond, const Tracked& b, const Tracked& c)
			{
				Tracked a;
				if (cond)
				{
					a = b;
				}
				a = c;
			}
			void runCase(bool cond)
			{
				Tracked b = Tracked(1);
				Tracked c = Tracked(2);
				log = "";
				runInner(cond, &b, &c);
				print(log);
			}
			void main()
			{
				runCase(false);
				runCase(true);
			}
		)", "copy(2);dtor(2);\ncopy(1);assign(1->2);dtor(2);\n");

		ExpectRun("struct-unassigned-never-runs-dtor", R"(
			string log = "";
			struct Guard
			{
				int id = 0;
				Guard(int v) { id = v; }
				~Guard() { log = log + "dtor(" + to_string(id) + ");"; }
			};
			void runInner(bool cond, const Guard& src)
			{
				Guard a;
				if (cond)
				{
					a = src;
				}
			}
			void runCase(bool cond)
			{
				Guard src = Guard(7);
				log = "";
				runInner(cond, &src);
				print(log == "" ? "none" : log);
			}
			void main()
			{
				runCase(false);
				runCase(true);
			}
		)", "none\ndtor(7);\n");

		ExpectRun("struct-failed-first-init-skips-dtor", R"(
			string log = "";
			struct Fragile
			{
				int id = 0;
				Fragile(int v) { id = v; }
				Fragile(const Fragile& other)
				{
					log = log + "copy-throw;";
					throw "copy-failed";
				}
				~Fragile()
				{
					log = log + "dtor(" + to_string(id) + ");";
				}
			};
			void main()
			{
				Fragile src = Fragile(5);
				log = "";
				try
				{
					Fragile a;
					a = src;
				}
				catch (...)
				{
					log = log + "caught;";
				}
				print(log);
			}
		)", "copy-throw;caught;\n");

		ExpectRun("struct-loop-first-init-then-assign", R"(
			string log = "";
			struct Item
			{
				int id = 0;
				Item(int v) { id = v; }
				Item(const Item& other)
				{
					id = other.id;
					log = log + "copy(" + to_string(id) + ");";
				}
				void operator=(const Item& other)
				{
					log = log + "assign(" + to_string(id) + "->" + to_string(other.id) + ");";
					id = other.id;
				}
				~Item()
				{
					log = log + "dtor(" + to_string(id) + ");";
				}
			};
			void runLoop(const Item& x, const Item& y)
			{
				Item a;
				for (int i = 0; i < 2; ++i)
				{
					if (i == 0) { a = x; } else { a = y; }
				}
			}
			void main()
			{
				Item x = Item(10);
				Item y = Item(20);
				log = "";
				runLoop(&x, &y);
				print(log);
			}
		)", "copy(10);assign(10->20);dtor(20);\n");

		ExpectRun("struct-deleted-assign-allows-first-init", R"(
			struct NonAssignable
			{
				int v = 0;
				NonAssignable(int value) { v = value; }
				NonAssignable(const NonAssignable& other) { v = other.v; }
				void operator=(const NonAssignable& other) = delete;
			};
			void main()
			{
				NonAssignable src = NonAssignable(88);
				NonAssignable a;
				a = src;
				print(a.v);
			}
		)", "88\n");

		ExpectCompileError("struct-deleted-assign-rejects-conditional-overwrite", R"(
			struct NonAssignable
			{
				int v = 0;
				NonAssignable(int value) { v = value; }
				NonAssignable(const NonAssignable& other) { v = other.v; }
				void operator=(const NonAssignable& other) = delete;
			};
			void f(bool cond)
			{
				NonAssignable b = NonAssignable(1);
				NonAssignable c = NonAssignable(2);
				NonAssignable a;
				if (cond) { a = b; }
				a = c;
			}
		)", "deleted");
	}

	void TestCompleteCfgExceptionFinallyAndGoto()
	{
		// CORE-01: overloaded binary operator+ throw edge must not bypass definite assignment.
		ExpectCompileError("overloaded-binary-plus-throw-edge", R"(
			struct X {
				int operator+(X other) { throw 4; }
			};
			void main() {
				X a();
				X b();
				int x;
				try {
					int ignored = a + b;
					x = 9;
				} catch (int _) {}
				print(x);
			}
		)", "use of unassigned local variable 'x'");

		// CORE-01: overloaded unary operator- throw edge must not bypass definite assignment.
		ExpectCompileError("overloaded-unary-minus-throw-edge", R"(
			struct X {
				int operator-() { throw 4; }
			};
			void main() {
				X a();
				int x;
				try {
					int ignored = -a;
					x = 9;
				} catch (int _) {}
				print(x);
			}
		)", "use of unassigned local variable 'x'");

		// CORE-01: built-in non-throwing int arithmetic must not produce false-positive throw edges.
		ExpectRun("builtin-int-arithmetic-no-false-throw", R"(
			void main() {
				int a = 3;
				int b = 4;
				int x;
				try {
					int c = -a + b;
					x = c + 41;
				} catch (int _) {}
				print(x);
			}
		)", "42\n");

		// CORE-01: typed catch dispatch order separates disjoint known throw types.
		ExpectRun("typed-catch-disjoint-known-types", R"(
			int f(bool failInt) {
				int x;
				try {
					if (failInt) { throw 1; }
					x = 42;
					throw "ok";
				} catch (string s) {
					print(x);
					return 0;
				} catch (int e) {
					return 0;
				}
			}
			void main() {
				print(f(false));
			}
		)", "42\n0\n");

		// CORE-01: unknown throw type from function call conservatively joins into typed catch.
		ExpectCompileError("unknown-throw-type-conservative-catch", R"(
			void mightThrow() { throw "oops"; }
			void main() {
				int x;
				try {
					mightThrow();
					x = 42;
				} catch (string s) {
					print(x);
				}
			}
		)", "use of unassigned local variable 'x'");

		// CORE-01: nested try/finally with return propagates inner finally assignment to outer finally.
		ExpectRun("nested-return-finally-assignment", R"(
			int f() {
				int x;
				try {
					try { return 1; }
					finally { x = 42; }
				} finally { print(x); }
				return 0;
			}
			void main() { print(f()); }
		)", "42\n1\n");

		// CORE-01: inner try/catch without finally must not block outer try/finally for break/continue.
		ExpectRun("through-nested-catch-break-and-continue", R"(
			void main() {
				int x;
				while (true) {
					try {
						try { break; } catch (int _) {}
					} finally { x = 42; }
				}
				print(x);
			}
		)", "42\n");

		// CORE-01: throw inside finally replaces pending return and propagates to outer catch.
		ExpectRun("finally-throw-replaces-return", R"(
			int f() {
				int x;
				try {
					try { return 1; }
					finally { x = 42; throw "boom"; }
				} catch (string s) {
					return x;
				}
			}
			void main() { print(f()); }
		)", "42\n");

		// CORE-01: 64, 65, and 72-level backward goto chains must converge completely.
		auto MakeReverseGotoChain = [](const int Depth, const bool bAssignBeforeJump) -> std::string
		{
			std::ostringstream Src;
			Src << "void main() {\n";
			Src << "  int x;\n";
			if (bAssignBeforeJump)
			{
				Src << "  x = 42;\n";
			}
			Src << "  goto L0;\n";
			Src << "  L" << Depth << ": print(x); return;\n";
			for (int I = Depth - 1; I >= 0; --I)
			{
				Src << "  L" << I << ": goto L" << (I + 1) << ";\n";
			}
			Src << "}\n";
			return Src.str();
		};
		ExpectCompileError("reverse-goto-chain-64-unassigned", MakeReverseGotoChain(64, false), "use of unassigned local variable 'x'");
		ExpectCompileError("reverse-goto-chain-65-unassigned", MakeReverseGotoChain(65, false), "use of unassigned local variable 'x'");
		ExpectCompileError("reverse-goto-chain-72-unassigned", MakeReverseGotoChain(72, false), "use of unassigned local variable 'x'");
		ExpectRun("reverse-goto-chain-72-assigned", MakeReverseGotoChain(72, true), "42\n");

		// CORE-01: deep nested finally (17 levels) must deduplicate identical input states cleanly.
		{
			std::ostringstream Src;
			Src << "void main() { int x; ";
			for (int I = 0; I < 17; ++I) { Src << "try { "; }
			Src << "x = 7; ";
			for (int I = 0; I < 17; ++I) { Src << "} finally { int t" << I << " = " << I << "; } "; }
			Src << "print(x); }\n";
			ExpectRun("deep-nested-finally-17", Src.str(), "7\n");
		}
	}

	void TestCore04ReturnReachability()
	{
		// Minimal case 1: conditional break in switch leaves normal exit reachable.
		ExpectCompileError("core04-switch-cond-break-missing-return", R"(
			int f(int n, bool skip) {
				switch (n) {
				case 1:
					if (skip) break;
					return 4;
				default:
					return 9;
				}
			}
			void main() { print(f(1, true)); }
		)", "return");

		ExpectRun("core04-switch-cond-break-with-fallback", R"(
			int f(int n, bool skip) {
				switch (n) {
				case 1:
					if (skip) break;
					return 4;
				default:
					return 9;
				}
				return 5;
			}
			void main() { print(f(1, true)); print(f(1, false)); print(f(2, false)); }
		)", "5\n4\n9\n");

		// Minimal case 2: forward goto past return to end of function.
		ExpectCompileError("core04-goto-past-return-nonmain", R"(
			int f() {
				goto done;
				return 4;
				done:
				print(7);
			}
			void main() { print(f()); }
		)", "return");

		ExpectRun("core04-goto-past-return-main-implicit-zero", R"(
			int main() {
				goto done;
				return 4;
				done:
				print(7);
			}
		)", "7\n");

		ExpectRun("core04-goto-past-return-void", R"(
			void f() {
				goto done;
				return;
				done:
				print(7);
			}
			void main() { f(); print(8); }
		)", "7\n8\n");

		ExpectRun("core04-switch-break-main-implicit-zero", R"(
			int main() {
				switch (1) {
				case 1:
					break;
				default:
					return 9;
				}
				print(3);
			}
		)", "3\n");

		// Minimal case 3: explicit fallthrough into returning case.
		ExpectRun("core04-switch-fallthrough-return", R"(
			int f(int n) {
				switch (n) {
				case 0: fallthrough;
				case 1: return 4;
				default: return 9;
				}
			}
			void main() { print(f(0)); print(f(1)); print(f(2)); }
		)", "4\n4\n9\n");

		// Illegal goto must not be masked by missing-return diagnostic.
		ExpectCompileError("core04-illegal-goto-not-masked", R"(
			int f() {
				goto nonexistent;
			}
			void main() { print(f()); }
		)", "nonexistent");

		// Backward goto loop that always returns when exiting.
		ExpectRun("core04-backward-goto-always-returns", R"(
			int f(int n) {
				int i = 0;
				again:
				if (i >= n) return i;
				i = i + 1;
				goto again;
			}
			void main() { print(f(3)); }
		)", "3\n");

		// Loops, do-while, try/catch/finally, if constexpr, and delayed init combinations.
		ExpectCompileError("core04-zero-trip-while-missing-return", R"(
			int f(bool c) {
				while (c) { return 1; }
			}
			void main() { print(f(true)); }
		)", "return");

		ExpectCompileError("core04-do-while-break-missing-return", R"(
			int f(bool skip) {
				do {
					if (skip) break;
					return 1;
				} while (false);
			}
			void main() { print(f(true)); }
		)", "return");

		ExpectRun("core04-do-while-always-returns", R"(
			int f() {
				do {
					return 11;
				} while (false);
			}
			void main() { print(f()); }
		)", "11\n");

		ExpectRun("core04-try-finally-returns", R"(
			int f() {
				int x;
				try {
					x = 12;
					return x;
				} finally {
					print(1);
				}
			}
			void main() { print(f()); }
		)", "1\n12\n");

		ExpectRun("core04-try-finally-throws", R"(
			int f() {
				int x;
				try {
					x = 12;
				} finally {
					throw x;
				}
			}
			void main() {
				try { print(f()); }
				catch (int e) { print(e); }
			}
		)", "12\n");

		ExpectCompileError("core04-try-catch-missing-return", R"(
			void boom() { throw "err"; }
			int f() {
				try {
					boom();
					return 1;
				} catch (string s) {
					print(s);
				}
			}
			void main() { print(f()); }
		)", "return");

		ExpectRun("core04-if-constexpr-pruned-branch", R"(
			int f() {
				if constexpr (true) {
					return 42;
				} else {
					print(0);
				}
			}
			void main() { print(f()); }
		)", "42\n");
	}
}

int main()
{
	TestBasicAndPreservedInitRules();
	TestUnassignedReadDiagnostics();
	TestControlFlowAndBranches();
	TestConstantBranches();
	TestStructFirstAssignmentSemantics();
	TestCompleteCfgExceptionFinallyAndGoto();
	TestCore04ReturnReachability();
	return Failures == 0 ? 0 : 1;
}
