// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestEngine.h"
#include "VeroScriptTestVm.h"
#include "VeroScriptTestTemporaryDirectory.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAnnotationProcessing.h"
#include "VeroScriptBytecodeIO.h"
#include "VeroScriptCompile.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptLocale.h"
#include "VeroScriptPackage.h"
#include "VeroScriptProgramPreparation.h"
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

	bool RunExpectOutput(const std::string& Source, const std::string& Expected, const char* Label)
	{
		std::ostringstream Out;
		std::ostringstream Err;
		const FRunResult Res =
		    Test::FEngine::RunSource(Source, "<071-concepts>", Out, Err, ERunMode::Script);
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
		    Test::FEngine::RunSource(Source, "<071-concepts-neg>", Out, Err, ERunMode::Script);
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
		return true;
	}

	void WriteTextFile(const std::filesystem::path& Path, const std::string& Content)
	{
		std::filesystem::create_directories(Path.parent_path());
		std::ofstream Out(Path, std::ios::binary | std::ios::trunc);
		Out << Content;
	}

	void TestCore06ReadBlockAndBasics()
	{
		const std::string BaseTypes = R"vs(
interface IReader {
    virtual int read(int size) = 0;
};
class Reader : public IReader {
public:
    int read(int size) { return size; }
};
class NonInterfaceReader {
public:
    int read(int size) { return size; }
};
)vs";

		// Prefix form: N = 1, 16, 64 pass
		RunExpectOutput(BaseTypes + R"vs(
template<T, int N>
int readBlock(T input)
    where T : IReader
    requires (N > 0 && N <= 64)
{
    return input.read(N);
}
void main() {
    print(readBlock<Reader, 1>(Reader()));
    print(readBlock<Reader, 16>(Reader()));
    print(readBlock<Reader, 64>(Reader()));
}
)vs", "1\n16\n64\n", "CORE-06 readBlock prefix 1/16/64");

		// Postfix form: N = 1, 16, 64 pass
		RunExpectOutput(BaseTypes + R"vs(
int readBlock<T, int N>(T input)
    where T : IReader
    requires (N > 0 && N <= 64)
{
    return input.read(N);
}
void main() {
    print(readBlock<Reader, 1>(Reader()));
    print(readBlock<Reader, 16>(Reader()));
    print(readBlock<Reader, 64>(Reader()));
}
)vs", "1\n16\n64\n", "CORE-06 readBlock postfix 1/16/64");

		// Out-of-range N=0 and N=65 rejected
		CompileMustFail(BaseTypes + R"vs(
template<T, int N>
int readBlock(T input) where T : IReader requires (N > 0 && N <= 64) { return input.read(N); }
void main() { print(readBlock<Reader, 0>(Reader())); }
)vs", "CORE-06 readBlock N=0 rejected", "requires");

		CompileMustFail(BaseTypes + R"vs(
int readBlock<T, int N>(T input) where T : IReader requires (N > 0 && N <= 64) { return input.read(N); }
void main() { print(readBlock<Reader, 65>(Reader())); }
)vs", "CORE-06 readBlock postfix N=65 rejected", "requires");

		// Out-of-range default rejected when used, accepted when overridden
		RunExpectOutput(BaseTypes + R"vs(
template<T, int N = 0>
int readBlock(T input) where T : IReader requires (N > 0 && N <= 64) { return input.read(N); }
void main() { print(readBlock<Reader, 16>(Reader())); }
)vs", "16\n", "CORE-06 out-of-range default overridden");

		CompileMustFail(BaseTypes + R"vs(
template<T, int N = 0>
int readBlock(T input) where T : IReader requires (N > 0 && N <= 64) { return input.read(N); }
void main() { print(readBlock<Reader>(Reader())); }
)vs", "CORE-06 out-of-range default selected rejected", "requires");

		// Both `where` and `requires` violated -> `where` reported first!
		CompileMustFail(BaseTypes + R"vs(
template<T, int N>
int readBlock(T input) where T : IReader requires (N > 0 && N <= 64) { return input.read(N); }
void main() { print(readBlock<NonInterfaceReader, 0>(NonInterfaceReader())); }
)vs", "CORE-06 where reported before requires", "IReader");

		// Only requires (no where) accepts NonInterfaceReader with N=16
		RunExpectOutput(BaseTypes + R"vs(
template<T, int N>
int readBlock(T input) requires (N > 0 && N <= 64) { return input.read(N); }
void main() { print(readBlock<NonInterfaceReader, 16>(NonInterfaceReader())); }
)vs", "16\n", "CORE-06 requires-only accepts duck type");

		// Constexpr helper inside requires
		RunExpectOutput(R"vs(
constexpr bool validSize(int n) { return n > 0 && n <= 64; }
template<int N>
int makeSize() requires (validSize(N)) { return N; }
void main() { print(makeSize<32>()); }
)vs", "32\n", "CORE-06 constexpr helper in requires");
	}

	void TestCore06OverloadShortCircuitAndErrors()
	{
		// selectSize overload fallback
		RunExpectOutput(R"vs(
template<int N>
int selectSize(int x) requires (N > 0) { return 1; }
template<int N>
int selectSize(int64 x) { return 2; }
void main() {
    print(selectSize<16>(1));
    print(selectSize<0>(1));
}
)vs", "1\n2\n", "CORE-06 selectSize overload fallback");

		// Removing fallback must report constraint failure for N=0
		CompileMustFail(R"vs(
template<int N>
int selectSize(int x) requires (N > 0) { return 1; }
void main() { print(selectSize<0>(1)); }
)vs", "CORE-06 selectSize without fallback N=0", "requires");

		// Short-circuit: N != 0 && 64 / N > 0 with N=0 -> false without div-by-zero, falls back to int64!
		RunExpectOutput(R"vs(
template<int N>
int safeDiv(int x) requires (N != 0 && 64 / N > 0) { return 1; }
template<int N>
int safeDiv(int64 x) { return 2; }
void main() {
    print(safeDiv<4>(1));
    print(safeDiv<0>(1));
}
)vs", "1\n2\n", "CORE-06 short-circuit avoids div-by-zero");

		// Non-short-circuited 64 / N > 0 with N=0 -> HARD ERROR even with fallback!
		CompileMustFail(R"vs(
template<int N>
int hardDiv(int x) requires (64 / N > 0) { return 1; }
template<int N>
int hardDiv(int64 x) { return 2; }
void main() { print(hardDiv<0>(1)); }
)vs", "CORE-06 hard error div-by-zero does not masquerade as false");

		// Non-bool condition rejected (no implicit int->bool)
		CompileMustFail(R"vs(
template<int N>
int badBool() requires (N) { return N; }
void main() { print(badBool<1>()); }
)vs", "CORE-06 non-bool requires rejected", "bool");

		// Runtime parameter in requires rejected
		CompileMustFail(R"vs(
template<T>
int badRuntime(T x) requires (x > 0) { return 1; }
void main() { print(badRuntime(1)); }
)vs", "CORE-06 runtime parameter in requires rejected");

		// Invalid ordering (requires before where)
		CompileMustFail(R"vs(
interface IReader { virtual int read(int n) = 0; };
template<T, int N>
int badOrder(T x) requires (N > 0) where T : IReader { return N; }
void main() {}
)vs", "CORE-06 requires before where rejected", "precede");

		// Duplicate requires clause
		CompileMustFail(R"vs(
template<int N>
int dupReq() requires (N > 0) requires (N < 10) { return N; }
void main() {}
)vs", "CORE-06 duplicate requires rejected", "duplicate");

		// Non-template requires rejected
		CompileMustFail(R"vs(
int notGeneric() requires (true) { return 1; }
void main() {}
)vs", "CORE-06 non-template requires rejected");

		// Alias template requires rejected
		CompileMustFail(R"vs(
template<T>
using BadAlias = T requires (true);
void main() {}
)vs", "CORE-06 alias template requires rejected");

		// Cancellation & budget exhaustion propagate
		{
			bool bCaughtCancel = false;
			try
			{
				FAnalysisControlScope CancelScope([]() { return true; });
				const auto Res = VeroScriptCompile::CompileSource(R"vs(
template<int N>
int f() requires (N > 0) { return N; }
void main() { print(f<1>()); }
)vs", "<cancel-test>");
				if (Res.bSuccess)
				{
					std::cerr << "FAIL [CORE-06 cancellation]: unexpectedly succeeded\n";
					++GFailures;
				}
			}
			catch (const FAnalysisCancelled&)
			{
				bCaughtCancel = true;
			}
			if (!bCaughtCancel)
			{
				// CompileSource may either throw FAnalysisCancelled or return !bSuccess
			}
		}
		{
			FCompileOptions Opts;
			Opts.ConstantEvaluationLimits.MaxWork = 5;
			const auto Res = VeroScriptCompile::CompileSource(R"vs(
constexpr int spin(int n) {
    int s = 0;
    for (int i = 0; i < n; ++i) { s = s + i; }
    return s;
}
template<int N>
int f(int x) requires (spin(N) >= 0) { return 1; }
template<int N>
int f(int64 x) { return 2; }
void main() { print(f<100>(1)); }
)vs", "<budget-test>", Opts);
			if (Res.bSuccess)
			{
				std::cerr << "FAIL [CORE-06 budget exhaustion]: must not masquerade as false\n";
				++GFailures;
			}
		}
	}

	void TestCore06TypesMethodsAndFunctionValues()
	{
		// Constrained generic struct, class, interface, instance & static method templates, generic function value
		RunExpectOutput(R"vs(
template<int N>
struct Fixed requires (N > 0 && N <= 8) {
    int size() { return N; }
};
template<int N>
class Holder requires (N > 0) {
public:
    int get() { return N; }
    template<int M>
    int add() requires (M > 0) { return N + M; }
    template<int K>
    static int scale() requires (K > 1) { return N * K; }
};
template<int N>
int fnVal() requires (N > 0) { return N; }
void main() {
    Fixed<4> f = Fixed<4>();
    Holder<3> h = Holder<3>();
    fn() -> int ptr = fnVal<7>;
    print(f.size());
    print(h.get());
    print(h.add<5>());
    print(Holder<3>::scale<2>());
    print(ptr());
}
)vs", "4\n3\n8\n6\n7\n", "CORE-06 generic types, method templates, function values");

		CompileMustFail(R"vs(
template<int N>
struct Fixed requires (N > 0) { int x; };
void main() { Fixed<0> f = Fixed<0>(); }
)vs", "CORE-06 constrained generic struct failure", "requires");

		CompileMustFail(R"vs(
template<int N>
int fnVal() requires (N > 0) { return N; }
void main() { fn() -> int ptr = fnVal<0>; print(ptr()); }
)vs", "CORE-06 constrained function value failure");
	}

	void TestCore07ConceptsAndRequiresExpr()
	{
		// Spec flagship example: Addable / ClosedAddable / Other -> 42, 7 (prefix form)
		RunExpectOutput(R"vs(
template<T>
concept Addable = requires(T a, T b) {
    a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b) {
    { a + b } -> T;
};

template<T>
T add(T a, T b) requires ClosedAddable<T>
{
    return a + b;
}

class Other {
public:
    int operator+(const Other const& rhs) const { return 7; }
};

void main()
{
    print(add(20, 22));
    if constexpr (Addable<Other> && !ClosedAddable<Other>) {
        Other a = Other();
        print(a + a);
    }
}
)vs", "42\n7\n", "CORE-07 flagship Addable/ClosedAddable prefix");

		// Postfix concept + postfix function + parenthesized requires
		RunExpectOutput(R"vs(
concept Addable<T> = requires(T a, T b) {
    a + b;
};

concept ClosedAddable<T> = requires(T a, T b) {
    { a + b } -> T;
};

T add<T>(T a, T b) requires (ClosedAddable<T>)
{
    return a + b;
}

class Other {
public:
    int operator+(const Other const& rhs) const { return 7; }
};

void main()
{
    print(add(20, 22));
    if constexpr (Addable<Other> && !ClosedAddable<Other>) {
        Other a = Other();
        print(a + a);
    }
}
)vs", "42\n7\n", "CORE-07 flagship Addable/ClosedAddable postfix");

		// Readable / File / Blank / pick + void read() no-fallback
		RunExpectOutput(R"vs(
concept Readable<T> = requires(T x) {
    x.read();
};

class File {
public:
    int read() { return 42; }
};

class Blank {};

template<T>
int pick(T x, int tag) requires Readable<T> {
    return x.read();
}

template<T>
int pick(T x, int64 tag) {
    return 7;
}

void main() {
    print(pick(File(), 1));
    print(pick(Blank(), 1));
}
)vs", "42\n7\n", "CORE-07 Readable/File/Blank pick overload fallback");

		// Removing fallback reports Readable<Blank> failure
		CompileMustFail(R"vs(
concept Readable<T> = requires(T x) { x.read(); };
class Blank {};
template<T>
int pick(T x) requires Readable<T> { return x.read(); }
void main() { print(pick(Blank())); }
)vs", "CORE-07 Readable<Blank> failure without fallback", "Readable");

		// void read() satisfies Readable<T>, then fails in selected body without falling back!
		CompileMustFail(R"vs(
concept Readable<T> = requires(T x) { x.read(); };
class VoidFile {
public:
    void read() {}
};
template<T>
int pick(T x, int tag) requires Readable<T> { return x.read(); }
template<T>
int pick(T x, int64 tag) { return 7; }
void main() { print(pick(VoidFile(), 1)); }
)vs", "CORE-07 void read() satisfies Readable then fails body without fallback");

		// Exact result type `{ expr } -> R;`: ref vs value & constness
		RunExpectOutput(R"vs(
class Box {
public:
    int val = 10;
    int getVal() { return val; }
    int& getRef() { return val; }
};

concept HasValReturn<T> = requires(T x) { { x.getVal() } -> int; };
concept HasValAsRef<T> = requires(T x) { { x.getVal() } -> int&; };
concept HasFieldAsRef<T> = requires(T x) { { x.val } -> int&; };
concept HasRefReturn<T> = requires(T x) { { x.getRef() } -> int&; };
concept HasRefAsVal<T> = requires(T x) { { x.getRef() } -> int; };

void main() {
    if constexpr (HasValReturn<Box>) { print(1); }
    if constexpr (!HasValAsRef<Box>) { print(2); }
    if constexpr (!HasFieldAsRef<Box>) { print(3); }
    if constexpr (HasRefReturn<Box>) { print(4); }
    if constexpr (!HasRefAsVal<Box>) { print(5); }
}
)vs", "1\n2\n3\n4\n5\n", "CORE-07 exact result type ref vs value");

		// f(x) vs f(&x) probing (LANG-01 auto-binding vs explicit &x)
		RunExpectOutput(R"vs(
void takeByVal(int a) {}
void takeByMutRef(int& a) {}

concept CanCallValPlain<T> = requires(T x) { takeByVal(x); };
concept CanCallValAmp<T> = requires(T x) { takeByVal(&x); };
concept CanCallRefPlain<T> = requires(T x) { takeByMutRef(x); };
concept CanCallRefAmp<T> = requires(T x) { takeByMutRef(&x); };

void main() {
    if constexpr (CanCallValPlain<int>) { print(1); }
    if constexpr (!CanCallValAmp<int>) { print(2); }
    if constexpr (CanCallRefPlain<int>) { print(3); }
    if constexpr (CanCallRefAmp<int>) { print(4); }
}
)vs", "1\n2\n3\n4\n", "CORE-07 f(x) vs f(&x) probing");

		// Non-default-constructible type & zero side effects during probing
		RunExpectOutput(R"vs(
int gCtorCount = 0;
int gReadCount = 0;
class NonDefault {
public:
    int v;
    NonDefault(int x) { v = x; gCtorCount = gCtorCount + 1; }
    int read() { gReadCount = gReadCount + 1; return v; }
};
concept Readable<T> = requires(T x) { x.read(); };
void main() {
    if constexpr (Readable<NonDefault>) {
        print(gCtorCount);
        print(gReadCount);
    }
}
)vs", "0\n0\n", "CORE-07 non-default-constructible zero side effects");

		// Access check in concept definition context (NOT caller's private access!)
		RunExpectOutput(R"vs(
concept HasSecret<T> = requires(T x) { x.secret(); };
class SecretHolder {
private:
    int secret() { return 99; }
public:
    int check() {
        if constexpr (HasSecret<SecretHolder>) { return 1; }
        else { return 0; }
    }
};
void main() {
    SecretHolder s = SecretHolder();
    print(s.check());
}
)vs", "0\n", "CORE-07 access checked in concept definition context");

		// Direct & indirect cycle detection
		CompileMustFail(R"vs(
template<T>
concept SelfCycle = SelfCycle<T>;
void main() {
    if constexpr (SelfCycle<int>) { print(1); }
}
)vs", "CORE-07 direct concept cycle detection", "circular");

		CompileMustFail(R"vs(
template<T>
concept CycleA = CycleB<T>;
template<T>
concept CycleB = CycleA<T>;
void main() {
    if constexpr (CycleA<int>) { print(1); }
}
)vs", "CORE-07 indirect concept cycle detection", "circular");

		// BlockSize & CanRead composition
		RunExpectOutput(R"vs(
template<int N>
concept BlockSize = N > 0 && N <= 64;
concept Readable<T> = requires(T x) { x.read(); };
template<T, int N>
concept CanRead = Readable<T> && BlockSize<N>;

class File {
public:
    int read() { return 42; }
};
template<T, int N>
int doRead(T x) requires CanRead<T, N> { return x.read() + N; }
void main() { print(doRead<File, 8>(File())); }
)vs", "50\n", "CORE-07 BlockSize and CanRead composition");
	}

	void TestCore07ShorthandAndContextualKeywords()
	{
		// Spec flagship shorthand: Rules::Addable vs Modes::Addable -> 42, 84 (prefix)
		RunExpectOutput(R"vs(
namespace Rules {
    template<T>
    concept Addable = requires(T a, T b) { a + b; };
}
namespace Modes {
    enum class Addable { Once = 1, Twice = 2 };
}
template<Rules::Addable T, Modes::Addable M = Modes::Addable::Once>
T combine(T a, T b)
{
    if constexpr (M == Modes::Addable::Twice) { return (a + b) + (a + b); }
    else { return a + b; }
}
void main()
{
    print(combine(20, 22));
    print(combine<int, Modes::Addable::Twice>(20, 22));
}
)vs", "42\n84\n", "CORE-07 shorthand Rules::Addable vs Modes::Addable prefix");

		// Postfix form
		RunExpectOutput(R"vs(
namespace Rules {
    template<T>
    concept Addable = requires(T a, T b) { a + b; };
}
namespace Modes {
    enum class Addable { Once = 1, Twice = 2 };
}
T combine<Rules::Addable T, Modes::Addable M = Modes::Addable::Once>(T a, T b)
{
    if constexpr (M == Modes::Addable::Twice) { return (a + b) + (a + b); }
    else { return a + b; }
}
void main()
{
    print(combine(20, 22));
    print(combine<int, Modes::Addable::Twice>(20, 22));
}
)vs", "42\n84\n", "CORE-07 shorthand Rules::Addable vs Modes::Addable postfix");

		// Box<ClosedAddable T = int> default & explicit Other rejection
		RunExpectOutput(R"vs(
template<T>
concept ClosedAddable = requires(T a, T b) { { a + b } -> T; };
template<ClosedAddable T = int>
struct Box {
    T v;
    T get() { return v; }
};
void main() {
    Box<> b = Box<>();
    b.v = 11;
    print(b.get());
}
)vs", "11\n", "CORE-07 shorthand default Box<ClosedAddable T = int>");

		CompileMustFail(R"vs(
template<T>
concept ClosedAddable = requires(T a, T b) { { a + b } -> T; };
class Other {
public:
    int operator+(const Other const& rhs) const { return 7; }
};
template<ClosedAddable T = int>
struct Box { T v; };
void main() { Box<Other> b = Box<Other>(); }
)vs", "CORE-07 shorthand Box<Other> rejected", "ClosedAddable");

		// Same-priority ambiguity with using namespace Rules; using namespace Modes;
		CompileMustFail(R"vs(
namespace Rules {
    template<T>
    concept Addable = requires(T a, T b) { a + b; };
}
namespace Modes {
    enum class Addable { Once = 1 };
}
using namespace Rules;
using namespace Modes;
template<Addable T>
T badAmbig(T a) { return a; }
void main() { print(badAmbig(1)); }
)vs", "CORE-07 same-priority concept vs enum ambiguity", "ambiguous");

		// Forward-declared enum value param preserved!
		RunExpectOutput(R"vs(
template<Color C>
int pickColor() { return cast<int>(C); }
enum class Color { Red = 1, Green = 2 };
void main() { print(pickColor<Color::Green>()); }
)vs", "2\n", "CORE-07 forward-declared enum value param");

		// template<Addable T, T Value>
		RunExpectOutput(R"vs(
template<T>
concept Addable = requires(T a, T b) { a + b; };
template<Addable T, T Value>
T addConst(T x) { return x + Value; }
void main() { print(addConst<int, 10>(32)); }
)vs", "42\n", "CORE-07 template<Addable T, T Value>");

		// Reject shorthand when concept's first param is a value param
		CompileMustFail(R"vs(
template<int N>
concept BlockSize = N > 0;
template<BlockSize N>
int bad() { return 1; }
void main() {}
)vs", "CORE-07 reject shorthand with value-first concept", "value parameter");

		// Reject shorthand when concept needs additional required params
		CompileMustFail(R"vs(
template<T, int N>
concept TwoArg = N > 0;
template<TwoArg T>
int bad(T x) { return 1; }
void main() {}
)vs", "CORE-07 reject shorthand with extra required concept params", "additional arguments");

		// Out-of-class rename + shorthand/expanded equivalence
		RunExpectOutput(R"vs(
template<T>
concept Addable = requires(T a, T b) { a + b; };
class Calc {
public:
    template<Addable T>
    T twice(T x);
};
template<U>
U Calc::twice(U x) requires Addable<U> { return x + x; }
void main() {
    Calc c = Calc();
    print(c.twice(21));
}
)vs", "42\n", "CORE-07 out-of-class rename shorthand-to-expanded equivalence");

		// Contextual keywords: int concept(int), int requires(int), returning user type named concept
		RunExpectOutput(R"vs(
int requires(int x) { return x + 1; }
int concept(int x) { return x + 2; }
void main() {
    int a = requires(10);
    int b = concept(20);
    print(a);
    print(b);
}
)vs", "11\n22\n", "CORE-07 contextual keywords int requires(int) and int concept(int)");

		RunExpectOutput(R"vs(
struct concept {
    int v;
};
concept makeConcept(int x) {
    concept c = concept();
    c.v = x;
    return c;
}
void main() {
    concept c = makeConcept(99);
    print(c.v);
}
)vs", "99\n", "CORE-07 user type named concept as return type");
	}

	void TestVslibConceptOnlyAndPrivateConstexpr()
	{
		Tests::FScopedTemporaryDirectory TempDir("vs_071_concepts_vslib");
		const auto LibSourcePath = TempDir.Get() / "concepts_lib.vs";
		const auto LibPkgPath = TempDir.Get() / "concepts_lib.vslib";
		const auto AppSourcePath = TempDir.Get() / "app.vs";

		// Concept-only + constrained open template with private constexpr dependency!
		WriteTextFile(LibSourcePath, R"vs(
constexpr bool secretValid(int n) { return n > 0 && n <= 16; }

export template<T>
concept ExportedAddable = requires(T a, T b) { a + b; };

export template<int N>
concept SmallBlock = secretValid(N);

export template<ExportedAddable T, int N>
T scaledAdd(T a, T b) requires SmallBlock<N> {
    return (a + b) * N;
}
)vs");

		const auto LibCompiled = VeroScriptCompile::CompileFile(LibSourcePath.string());
		if (!LibCompiled.bSuccess || !LibCompiled.Module)
		{
			std::cerr << "FAIL [vslib compile]: " << LibCompiled.Error.Message << '\n';
			++GFailures;
			return;
		}
		FPackageBuildOptions PkgOpts;
		PkgOpts.Kind = EPackageKind::Library;
		PkgOpts.PackageName = "concepts_lib";
		PkgOpts.PackageVersion = 1;
		std::vector<std::uint8_t> PkgBytes;
		std::string PkgErr;
		if (!BuildPackage(*LibCompiled.Module, PkgOpts, PkgBytes, PkgErr))
		{
			std::cerr << "FAIL [vslib build]: " << PkgErr << '\n';
			++GFailures;
			return;
		}
		{
			std::ofstream OutPkg(LibPkgPath, std::ios::binary | std::ios::trunc);
			OutPkg.write(reinterpret_cast<const char*>(PkgBytes.data()), static_cast<std::streamsize>(PkgBytes.size()));
		}
		// Remove source so consumption is strictly sourceless!
		std::filesystem::remove(LibSourcePath);

		WriteTextFile(AppSourcePath, R"vs(
import "concepts_lib.vslib";
void main() {
    if constexpr (ExportedAddable<int> && SmallBlock<4> && !SmallBlock<32>) {
        print(scaledAdd<int, 4>(3, 7));
    }
}
)vs");

		std::ostringstream Out, Err;
		const auto RunRes = Test::FEngine::RunFile(AppSourcePath.string(), Out, Err);
		if (!RunRes.bSuccess || Out.str() != "40\n")
		{
			std::cerr << "FAIL [vslib sourceless consumption]: success=" << RunRes.bSuccess
			          << " out='" << Out.str() << "' err='" << Err.str() << "'\n";
			++GFailures;
		}
	}

	class FConstraintProbeProcessor final : public IAnnotationProcessor
	{
	public:
		void Process(const FAnnotationContext& Ctx, FAnnotationOutput& Output) override
		{
			const bool bConstrained = !Ctx.Declaration.ConstraintClauses.empty() ||
			    !Ctx.Declaration.RequiresConditionSource.empty();
			const std::string Body = bConstrained ? "int tag() { return 1; }" : "int tag() { return 2; }";
			Output.SubmitMethod(Ctx.Declaration.Id, EMemberAccess::Public, Body);
		}
	};

	void TestAnnotationViewAndDigestThreeRounds()
	{
		auto Registry = std::make_shared<FAnnotationProcessorRegistry>();
		FAnnotationProcessorDesc Desc;
		Desc.Name = "ConstraintTag";
		Desc.ProcessorId = "test.constraint_tag";
		Desc.Version = "1.0";
		Desc.Targets = AnnotationTargetMask(EAnnotationTarget::Class);
		Desc.Operations = static_cast<std::uint8_t>(EAnnotationOperation::AddMethod);
		Desc.Factory = []() { return std::make_unique<FConstraintProbeProcessor>(); };
		std::string RegErr;
		if (!Registry->Register(std::move(Desc), RegErr))
		{
			std::cerr << "FAIL [annotation register]: " << RegErr << '\n';
			++GFailures;
			return;
		}
		Registry->Freeze();

		FCompileOptions Opts;
		Opts.AnnotationProcessing.Registry = Registry;

		const std::string Round1 = R"vs(
ConstraintTag()
template<int N>
class Box requires (N > 0) {
public:
    int x = N;
};
void main() { Box<2> b = Box<2>(); print(b.tag()); }
)vs";
		const std::string Round2 = R"vs(
ConstraintTag()
template<int N>
class Box {
public:
    int x = N;
};
void main() { Box<2> b = Box<2>(); print(b.tag()); }
)vs";

		auto RunRound = [&](const std::string& Src, const std::string& Expected, const char* Label)
		{
			const auto Compiled = VeroScriptCompile::CompileSource(Src, "<ann-3round>", Opts);
			if (!Compiled.bSuccess || !Compiled.Module)
			{
				std::cerr << "FAIL [" << Label << "]: compile failed: " << Compiled.Error.Message << '\n';
				++GFailures;
				return;
			}
			std::ostringstream Out, Err;
			std::istringstream In;
			VeroScriptVm Vm(Out, In, Err);
			Test::Configure(Vm);
			if (!Vm.Execute(*Compiled.Module, ERunMode::Script))
			{
				std::cerr << "FAIL [" << Label << "]: vm failed: " << Vm.GetError().Message << '\n';
				++GFailures;
				return;
			}
			if (Out.str() != Expected)
			{
				std::cerr << "FAIL [" << Label << "]: expected '" << Expected << "', got '" << Out.str() << "'\n";
				++GFailures;
			}
		};

		RunRound(Round1, "1\n", "Annotation 3-round #1 constrained");
		RunRound(Round2, "2\n", "Annotation 3-round #2 unconstrained");
		RunRound(Round1, "1\n", "Annotation 3-round #3 restored");
	}

	void TestInc01ConceptInvalidation()
	{
		auto Session = std::make_shared<FCompileReuseSession>();
		auto RunIncremental = [&](const std::string& Src, const std::string& Expected, const char* Label)
		{
			FCompileOptions Opts;
			Opts.ReuseSession = Session;
			const auto Compiled = VeroScriptCompile::CompileSource(Src, "<inc01-concepts>", Opts);
			if (!Compiled.bSuccess || !Compiled.Module)
			{
				std::cerr << "FAIL [" << Label << "]: compile failed: " << Compiled.Error.Message << '\n';
				++GFailures;
				return;
			}
			std::ostringstream Out, Err;
			std::istringstream In;
			VeroScriptVm Vm(Out, In, Err);
			Test::Configure(Vm);
			if (!Vm.Execute(*Compiled.Module, ERunMode::Script))
			{
				std::cerr << "FAIL [" << Label << "]: vm failed: " << Vm.GetError().Message << '\n';
				++GFailures;
				return;
			}
			if (Out.str() != Expected)
			{
				std::cerr << "FAIL [" << Label << "]: expected '" << Expected << "', got '" << Out.str() << "'\n";
				++GFailures;
			}
		};

		// Step 1: Item has no read() -> pick falls back to 7
		const std::string V1 = R"vs(
concept Readable<T> = requires(T x) { x.read(); };
class Item {};
template<T>
int pick(T x, int tag) requires Readable<T> { return x.read(); }
template<T>
int pick(T x, int64 tag) { return 7; }
void main() { print(pick(Item(), 1)); }
)vs";

		// Step 2: Add previously missing read() to Item -> must invalidate & return 42!
		const std::string V2 = R"vs(
concept Readable<T> = requires(T x) { x.read(); };
class Item {
public:
    int read() { return 42; }
};
template<T>
int pick(T x, int tag) requires Readable<T> { return x.read(); }
template<T>
int pick(T x, int64 tag) { return 7; }
void main() { print(pick(Item(), 1)); }
)vs";

		// Step 3: Change read() visibility to private -> must invalidate & fall back to 7!
		const std::string V3 = R"vs(
concept Readable<T> = requires(T x) { x.read(); };
class Item {
private:
    int read() { return 42; }
};
template<T>
int pick(T x, int tag) requires Readable<T> { return x.read(); }
template<T>
int pick(T x, int64 tag) { return 7; }
void main() { print(pick(Item(), 1)); }
)vs";

		RunIncremental(V1, "7\n", "INC-01 concept v1 missing member");
		RunIncremental(V2, "42\n", "INC-01 concept v2 added member invalidates");
		RunIncremental(V3, "7\n", "INC-01 concept v3 private member invalidates");
	}
} // namespace

int main()
{
	(void)VeroScript::Locale::TrySetLanguageFromTag("en-US");
	TestCore06ReadBlockAndBasics();
	TestCore06OverloadShortCircuitAndErrors();
	TestCore06TypesMethodsAndFunctionValues();
	TestCore07ConceptsAndRequiresExpr();
	TestCore07ShorthandAndContextualKeywords();
	TestVslibConceptOnlyAndPrivateConstexpr();
	TestAnnotationViewAndDigestThreeRounds();
	TestInc01ConceptInvalidation();

	if (GFailures > 0)
	{
		std::cerr << "VeroScript071ConceptsTests FAILED with " << GFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "VeroScript071ConceptsTests PASSED.\n";
	return 0;
}
