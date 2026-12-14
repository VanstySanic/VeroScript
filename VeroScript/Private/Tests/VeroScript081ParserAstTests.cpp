// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptAst.h"
#include "VeroScriptAstClone.h"
#include "VeroScriptLexer.h"
#include "VeroScriptParser.h"
#include "VeroScriptTemplate.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

namespace
{
	int gFailures = 0;

	bool Expect(const bool Condition, const std::string& Message)
	{
		if (!Condition)
		{
			std::cerr << "[FAIL] " << Message << "\n";
			++gFailures;
			return false;
		}
		return true;
	}

	struct FParseOutcome
	{
		bool bSuccess = false;
		std::unique_ptr<VeroScript::FProgram> Program;
		std::string ErrorMessage;
		std::vector<VeroScript::FScriptError> Diagnostics;
	};

	FParseOutcome ParseSource(
	    const std::string_view Source,
	    const bool bDeclarationOutline = false,
	    const bool bCollectMultipleErrors = false)
	{
		FParseOutcome Out;
		VeroScript::VeroScriptLexer Lexer(Source, "<test>");
		const auto& Tokens = Lexer.Tokenize();
		if (Lexer.HasError())
		{
			Out.ErrorMessage = Lexer.GetErrorMessage();
			return Out;
		}
		VeroScript::VeroScriptParser Parser(Tokens, "<test>");
		Parser.SetSourceText(Source);
		Parser.SetDeclarationOutline(bDeclarationOutline, Source);
		Parser.SetCollectMultipleErrors(bCollectMultipleErrors, 32);
		Out.Program = Parser.ParseProgram();
		Out.Diagnostics = Parser.GetDiagnostics();
		if (Parser.HasError() || !Out.Program)
		{
			Out.ErrorMessage = Parser.GetError().Message;
			Out.bSuccess = false;
			return Out;
		}
		Out.bSuccess = true;
		return Out;
	}

	void ExpectParseOk(const std::string_view Source, const std::string& Label)
	{
		const auto Full = ParseSource(Source, false);
		Expect(Full.bSuccess, Label + " (full parse failed: " + Full.ErrorMessage + ")");
		const auto Outline = ParseSource(Source, true);
		Expect(Outline.bSuccess, Label + " (outline parse failed: " + Outline.ErrorMessage + ")");
		if (Full.bSuccess && Full.Program)
		{
			auto Cloned = VeroScript::CloneProgram(*Full.Program);
			Expect(Cloned != nullptr, Label + " (CloneProgram failed)");
		}
	}

	void ExpectParseFail(const std::string_view Source, const std::string& Label)
	{
		const auto Full = ParseSource(Source, false);
		Expect(!Full.bSuccess, Label + " (expected parse failure, but succeeded)");
	}

	void TestInit01AndInit05()
	{
		const std::string Source = R"(
struct Point {
	int x = 0;
	int y = 0;
	Point() {}
	Point(int a, int b) : x{a}, y(b) {}
};
struct OverrideField {
	const int x = 1;
	OverrideField() {}
	OverrideField(int n) : x{n,} {}
};
struct MemberDisambig {
	Point fieldDirect(3, 4);
	Point fieldBrace{3, 4};
	Point fieldCopy = {3, 4};
	Point methodEmpty();
	Point methodParam(int a);
};
Point g1{1, 2};
Point g2 = {3, 4,};
Point makePoint() { return {3, 4}; }
Point makeDesignated() { return {.x = 10, .y = 20,}; }
int sumPoint(Point p = {1, 2}) { return p.x + p.y; }
void main() {
	Point a(3, 4);
	Point b{3, 4};
	Point c = {3, 4};
	Point d{.x = 5, .y = 6};
	Point e = {.x = 7};
	array<Point> pts{{1, 2}, {3, 4,}};
	int arr[2]{1, 2};
	c = {5, 6};
	c = {.x = 8, .y = 9};
	sumPoint({3, 4});
	auto x(42);
	auto y{99};
	auto z = Point{1, 2,};
	auto w = Point{.x = 1, .y = 2};
	for (Point it{1, 2}; it.x > 0; it.x = 0) {}
}
)";
		const auto Full = ParseSource(Source, false);
		Expect(Full.bSuccess, "INIT-01/05 full parse: " + Full.ErrorMessage);
		const auto Outline = ParseSource(Source, true);
		Expect(Outline.bSuccess, "INIT-01/05 outline parse: " + Outline.ErrorMessage);
		if (Full.bSuccess && Full.Program)
		{
			Expect(Full.Program->Structs.size() == 3, "INIT-01 struct count == 3");
			const auto& Disambig = Full.Program->Structs[2];
			Expect(Disambig.Fields.size() == 3, "MemberDisambig should have 3 fields (Point(3,4), Point{3,4}, Point={3,4})");
			Expect(Disambig.Methods.size() == 2, "MemberDisambig should have 2 methods (methodEmpty, methodParam)");
			if (Disambig.Fields.size() == 3)
			{
				Expect(Disambig.Fields[0].InitializerKind == VeroScript::EInitializerKind::DirectParen, "fieldDirect is DirectParen");
				Expect(Disambig.Fields[1].InitializerKind == VeroScript::EInitializerKind::DirectBrace, "fieldBrace is DirectBrace");
				Expect(Disambig.Fields[2].InitializerKind == VeroScript::EInitializerKind::CopyBrace, "fieldCopy is CopyBrace");
			}
			const auto& Override = Full.Program->Structs[1];
			Expect(Override.Constructors.size() == 2, "OverrideField has 2 constructors");
			if (Override.Constructors.size() == 2 && !Override.Constructors[1].FieldInits.empty())
			{
				const auto& FI = Override.Constructors[1].FieldInits[0];
				Expect(FI.FieldName == "x", "OverrideField ctor FieldInit name == x");
				Expect(FI.Delimiter == VeroScript::EBraceInitDelimiter::Brace, "OverrideField ctor FieldInit delimiter == Brace");
				Expect(FI.bHasTrailingComma, "OverrideField ctor FieldInit trailing comma preserved");
			}
			auto Cloned = VeroScript::CloneProgram(*Full.Program);
			Expect(Cloned != nullptr, "INIT-01 CloneProgram succeeded");
		}

		// Rejection cases for INIT-01 & INIT-05
		ExpectParseFail("void main() { int a[2] = {,}; }", "reject {,}");
		ExpectParseFail("void main() { int a[2] = {1,,2}; }", "reject double comma");
		ExpectParseFail("void main() { int a[2] = {1, ,}; }", "reject trailing double comma");
		ExpectParseFail("struct P { int x; int y; }; void main() { P p = (1, 2); }", "reject T x = (a, b)");
		ExpectParseFail("void main() { auto x{}; }", "reject auto x{}");
		ExpectParseFail("void main() { auto x{1, 2}; }", "reject auto x{1, 2}");
		ExpectParseFail("void main() { auto x{{1}}; }", "reject auto x{{1}}");
		ExpectParseFail("void main() { auto x({1}); }", "reject auto x({1})");
		ExpectParseFail("void main() { auto x = {1}; }", "reject auto x = {1}");
		ExpectParseFail("struct P { int x; int y; }; void main() { P p{.x = 1, 2}; }", "reject mixed designated/positional");
		ExpectParseFail("struct P { int x; int y; }; void main() { P p{1, .y = 2}; }", "reject mixed positional/designated");
		ExpectParseFail("struct P { int x; int y; }; void main() { P p{.x = 1, .x = 2}; }", "reject duplicate designated field");
		ExpectParseFail("struct P { int x; }; void main() { P p{.x 1}; }", "reject designated without '='");
		ExpectParseFail("struct P { int x; }; void main() { P p(.x = 1); }", "reject paren designated");
		ExpectParseFail("struct P { int x; }; void main() { P p{.a.b = 1}; }", "reject nested designated path");
		ExpectParseFail("struct S { int x; S() : x(1), x{2} {} };", "reject duplicate field in same ctor init list");
	}

	void TestPack01()
	{
		const std::string Source = R"(
template<typename T>
concept Addable = requires(T a, T b) { a + b; };

template<typename T>
int sameCount(T... values) { return len(values); }

template<typename... Ts>
int64 count1(Ts... args) { return sizeof...(args); }

template<class... Ts>
int64 count2(const Ts&... xs) { return sizeof...(Ts); }

template<...Ts>
int64 count3(Ts&... refs) { return sizeof...(refs); }

int64 countSuffix<...Ts>(Ts... args) { return sizeof...(args); }

template<int... Ns>
int totalLeft() { return (0 + ... + Ns); }

template<int... Ns>
int totalRight() { return (Ns - ... - 20); }

template<typename T, T... Ns>
int64 countVals() { return sizeof...(Ns); }

template<Addable... Ts>
int unaryFolds(Ts... xs) {
	int a = (... + xs);
	int b = (xs - ...);
	bool c = (xs < ...);
	int d = (xs << ...);
	int e = (xs >> ...);
	return a + b + d + e;
}

template<typename... Ts>
struct Pack {
	Pack(Ts... xs) {}
};

struct Holder {
	template<typename... Args>
	Holder(Args... args) {}
};

template<typename Out, typename... Args>
Out build(Args... args) { return Out{args...}; }

template<typename... Ts>
void forwardRefs(Ts&... refs) {
	count3(&refs...);
}
)";
		const auto Full = ParseSource(Source, false);
		Expect(Full.bSuccess, "PACK-01 full parse: " + Full.ErrorMessage);
		const auto Outline = ParseSource(Source, true);
		Expect(Outline.bSuccess, "PACK-01 outline parse: " + Outline.ErrorMessage);
		if (Full.bSuccess && Full.Program)
		{
			// Verify homogeneous variadic vs parameter pack isolation
			const auto& SameCount = Full.Program->Functions[0];
			Expect(SameCount.Parameters.size() == 1 && SameCount.Parameters[0].bIsVariadic && !SameCount.Parameters[0].bIsParameterPack,
			    "sameCount(T... values) must be bIsVariadic=true, bIsParameterPack=false");

			const auto& Count1 = Full.Program->Functions[1];
			Expect(Count1.TemplateParameters.HasOwnParameterPack(), "count1 has template parameter pack");
			Expect(Count1.Parameters.size() == 1 && !Count1.Parameters[0].bIsVariadic && Count1.Parameters[0].bIsParameterPack,
			    "count1(Ts... args) must be bIsParameterPack=true, bIsVariadic=false");

			const auto& Count2 = Full.Program->Functions[2];
			Expect(Count2.Parameters.size() == 1 && Count2.Parameters[0].bIsRef && Count2.Parameters[0].bIsParameterPack,
			    "count2(const Ts&... xs) preserves ref + pack");

			const auto& Holder = Full.Program->Structs[1];
			Expect(Holder.Constructors.size() == 1 && Holder.Constructors[0].TemplateParameters.HasOwnParameterPack(),
			    "Holder template constructor has own parameter pack");
		}

		// Rejection cases for PACK-01
		ExpectParseFail("template<Ts...> void f() {}", "reject template<Ts...>");
		ExpectParseFail("template<typename... As, typename... Bs> void f() {}", "reject double pack");
		ExpectParseFail("template<typename... Ts, typename U> void f() {}", "reject fixed param after pack");
		ExpectParseFail("template<typename... Ts = int> void f() {}", "reject pack default");
		ExpectParseFail("template<typename T = int, typename... Ts> void f() {}", "reject default before pack");
		ExpectParseFail("template<typename... Ts> void f(int a = 1, Ts... xs) {}", "reject default func param before pack");
		ExpectParseFail("template<typename... Ts> void f(int... a, Ts... b) {}", "reject homogeneous variadic + param pack");
		ExpectParseFail("template<typename... Ts> int f(Ts... xs) { return ... + xs; }", "reject unparenthesized fold");
		ExpectParseFail("template<typename... Ts> int f(Ts... xs) { return (0 + ... - xs); }", "reject mixed fold operators");
		ExpectParseFail("template<typename... Ts> int f(Ts... xs) { return (xs = ...); }", "reject assignment fold");
		ExpectParseFail("template<typename... Ts> int f(Ts... xs) { return (xs , ...); }", "reject comma fold");
		ExpectParseFail("template<typename... Ts> int f(Ts... xs) { return (xs + ... + xs); }", "reject both sides pack in binary fold");
		ExpectParseFail("template<typename... Ts> int64 f() { return sizeof...(); }", "reject empty sizeof...");
		ExpectParseFail("template<typename... Ts> int64 f() { return sizeof...(1 + 2); }", "reject non-ident sizeof...");
	}

	void TestRet01AndWave4Syntax()
	{
		const std::string Source = R"(
int g = 1;
auto r1() { return 1; }
const auto r2() { return 1; }
auto const r3() { return 1; }
const auto const r4() { return 1; }
auto& r5() { return g; }
const auto& r6() { return g; }
auto const& r7() { return g; }
const auto const& r8() { return g; }
decltype(auto) r9() { return (g); }

auto trailingConcrete(int n) -> double { return n; }
auto trailingRef(int& x) -> int& { return x; }
template<typename T, typename U>
auto trailingDecltype(T a, U b) -> decltype(a + b) { return a + b; }

auto shortAdd(auto a, auto b) { return a + b; }
void shortInc(const auto& x) {}
template<typename T>
auto shortMix(T a, auto b) { return b; }

struct S {
	int v = 0;
	S(int... xs) {}
	auto getVal() const -> int { return v; }
	auto getAuto() const { return v; }
	auto addShort(auto x) { return v + x; }
};

void main() {
	int a = 1;
	decltype(auto) v = a;
	decltype(auto) r = (a);
	auto g1 = 1, g2(2), g3{3};
	const auto cg1 = 1, cg2 = 2;
	auto [p1, p2] = a;
	auto& [r1b, r2b] = a;
	const auto& [cr1, cr2] = a;

	auto l1 = [](int... xs) { return len(xs); };
	auto l2 = function(int... xs) => len(xs);
	auto l3 = []<typename T>(T x, T y) { return x + y; };
	auto l4 = []<typename... Ts>(Ts... xs) mutable -> decltype(auto) requires (sizeof...(Ts) > 0) { return (0 + ... + xs); };

	if (auto n = 3; n > 0) { n = 1; } else { n = 2; }
	if (auto f = []() { return 1; }; f() > 0) {}
	switch (int k = 2; k) { case 2: break; default: break; }
	if constexpr (constexpr int cn = 3; cn > 0) {}
	for (auto i = 0, lim = 10; i < lim; ++i) {}
}
)";
		const auto Full = ParseSource(Source, false);
		Expect(Full.bSuccess, "RET-01/Wave4 full parse: " + Full.ErrorMessage);
		const auto Outline = ParseSource(Source, true);
		Expect(Outline.bSuccess, "RET-01/Wave4 outline parse: " + Outline.ErrorMessage);
		if (Full.bSuccess && Full.Program)
		{
			Expect(Full.Program->Functions[0].ReturnPlaceholder.Kind == VeroScript::EPlaceholderKind::Auto, "r1 is Auto");
			Expect(Full.Program->Functions[1].ReturnPlaceholder.bLeadingConst && !Full.Program->Functions[1].ReturnPlaceholder.bTrailingConst, "r2 is const auto");
			Expect(!Full.Program->Functions[2].ReturnPlaceholder.bLeadingConst && Full.Program->Functions[2].ReturnPlaceholder.bTrailingConst, "r3 is auto const");
			Expect(Full.Program->Functions[3].ReturnPlaceholder.bLeadingConst && Full.Program->Functions[3].ReturnPlaceholder.bTrailingConst, "r4 is const auto const");
			Expect(Full.Program->Functions[4].ReturnPlaceholder.bIsRef, "r5 is auto&");
			Expect(Full.Program->Functions[8].ReturnPlaceholder.Kind == VeroScript::EPlaceholderKind::DecltypeAuto, "r9 is decltype(auto)");
			Expect(Full.Program->Functions[9].bHasTrailingReturn && Full.Program->Functions[9].ReturnType == "double", "trailingConcrete has trailing return double");
			Expect(Full.Program->Functions[12].Parameters.size() == 2 && Full.Program->Functions[12].Parameters[0].bIsShorthandAuto, "shortAdd has shorthand auto params");
			Expect(Full.Program->Structs[0].Constructors[0].Parameters[0].bIsVariadic, "S(int... xs) is homogeneous variadic");
		}

		// Rejection cases for RET-01 & Wave 4
		ExpectParseFail("auto main() { return 0; }", "reject auto main()");
		ExpectParseFail("decltype(auto) main() { return 0; }", "reject decltype(auto) main()");
		ExpectParseFail("auto& f() -> int { return 1; }", "reject auto& f() -> int");
		ExpectParseFail("auto f() -> auto { return 1; }", "reject -> auto");
		ExpectParseFail("auto f() -> decltype(auto) { return 1; }", "reject named fn -> decltype(auto)");
		ExpectParseFail("auto f() -> int -> double { return 1; }", "reject double ->");
		ExpectParseFail("void f(auto... xs) {}", "reject auto... xs");
		ExpectParseFail("template<typename... Ts> void f(Ts... xs, auto y) {}", "reject auto param after pack");
		ExpectParseFail("void main() { auto f = fn<T>(T x) => x; }", "reject fn<T>");
		ExpectParseFail("void main() { auto f = function<T>(T x) => x; }", "reject function<T>");
		ExpectParseFail("void main() { auto f = []<>(int x) => x; }", "reject empty []<>");
		ExpectParseFail("void main() { auto [] = 1; }", "reject empty structured binding");
		ExpectParseFail("void main() { auto [a, a] = 1; }", "reject duplicate structured binding");
		ExpectParseFail("void main() { auto [a, [b, c]] = 1; }", "reject nested structured binding");
		ExpectParseFail("void main() { auto [a, b]; }", "reject uninitialized structured binding");
		ExpectParseFail("void main() { auto& a = 1, b = 2; }", "reject ref auto decl group");
		ExpectParseFail("void main() { decltype(auto) a = 1, b = 2; }", "reject decltype(auto) group");
		ExpectParseFail("void main() { const decltype(auto) a = 1; }", "reject const decltype(auto)");
		ExpectParseFail("void main() { decltype(auto) a{1}; }", "reject decltype(auto) a{1}");
		ExpectParseFail("void main() { if (; true) {} }", "reject empty if init");
		ExpectParseFail("void main() { if (int a = 1;) {} }", "reject empty if cond");
		ExpectParseFail("void main() { if (int a = 1; a > 0; a < 5) {} }", "reject multiple ; in if");
		ExpectParseFail("void main() { if (return; true) {} }", "reject jump in if init");
		ExpectParseFail("void main() { if constexpr (int a = 1; a > 0) {} }", "reject non-constexpr init in if constexpr");
		ExpectParseFail("void main() { switch (; 1) {} }", "reject empty switch init");
	}

	void TestType01Decltype()
	{
		const std::string Source = R"(
int decltype(int a) { return a + 1; }
int decltype2(int a, int b) { return a + b; }
void main() {
	int x = 7;
	decltype(x) copy = x;
	decltype((x)) alias = x;
	using Sum = decltype(x + 2);
	Sum total = copy + x;
	int r = decltype(3);
	decltype(3);
	int decltype = 5;
	int y = decltype;
}
)";
		const auto Full = ParseSource(Source, false);
		Expect(Full.bSuccess, "TYPE-01 full parse: " + Full.ErrorMessage);
		const auto Outline = ParseSource(Source, true);
		Expect(Outline.bSuccess, "TYPE-01 outline parse: " + Outline.ErrorMessage);
		if (Full.bSuccess && Full.Program)
		{
			Expect(Full.Program->DecltypeSpecs.size() >= 3, "TYPE-01 recorded >= 3 decltype specs");
			if (Full.Program->DecltypeSpecs.size() >= 3)
			{
				Expect(!Full.Program->DecltypeSpecs[0].bInnerParenthesized, "decltype(x) has bInnerParenthesized=false");
				Expect(Full.Program->DecltypeSpecs[1].bInnerParenthesized, "decltype((x)) has bInnerParenthesized=true");
				Expect(Full.Program->DecltypeSpecs[1].TypeText == "decltype((x))", "decltype((x)) preserves inner parens");
			}
		}

		ExpectParseFail("void main() { decltype() x = 1; }", "reject empty decltype()");
		ExpectParseFail("using Bad = decltype(auto);", "reject decltype(auto) in type alias");
	}

	void TestDeferredFragments()
	{
		// 1. ParseFunctionFragment with trailing return + decltype
		{
			const std::string Source = "auto add(int a, int b) -> decltype(a + b) { return a + b; }";
			VeroScript::VeroScriptLexer Lexer(Source, "<frag>");
			VeroScript::VeroScriptParser Parser(Lexer.Tokenize(), "<frag>");
			Parser.SetSourceText(Source);
			VeroScript::FFunctionDecl Fn;
			Expect(Parser.ParseFunctionFragment("", {}, Fn), "ParseFunctionFragment trailing return + decltype: " + Parser.GetError().Message);
			Expect(Fn.bHasTrailingReturn && Fn.ReturnType == "decltype(a + b)", "Fragment preserved trailing decltype return");
		}
		// 2. ParseMethodFragment with auto return + shorthand auto param
		{
			const std::string Source = "auto compute(const auto& x) const { return x; }";
			VeroScript::VeroScriptLexer Lexer(Source, "<frag>");
			VeroScript::VeroScriptParser Parser(Lexer.Tokenize(), "<frag>");
			Parser.SetSourceText(Source);
			VeroScript::FMethodDecl Method;
			Expect(Parser.ParseMethodFragment("", {}, VeroScript::EMemberAccess::Public, Method),
			    "ParseMethodFragment auto return + shorthand auto param: " + Parser.GetError().Message);
			Expect(Method.ReturnPlaceholder.Kind == VeroScript::EPlaceholderKind::Auto, "Method fragment preserved auto return");
			Expect(Method.Parameters.size() == 1 && Method.Parameters[0].bIsShorthandAuto, "Method fragment preserved shorthand auto param");
		}
		// 3. ParseBodyFragment with INIT-01/05, FLOW-01, BIND-01, DED-02
		{
			const std::string Source = R"({
				auto a = 1, b(2), c{3};
				auto [x, y] = a;
				if (auto n = 3; n > 0) { n = 4; }
				switch (int k = 1; k) { case 1: break; }
			})";
			VeroScript::VeroScriptLexer Lexer(Source, "<frag>");
			VeroScript::VeroScriptParser Parser(Lexer.Tokenize(), "<frag>");
			Parser.SetSourceText(Source);
			auto Body = Parser.ParseBodyFragment("", {});
			Expect(Body != nullptr && !Parser.HasError(), "ParseBodyFragment 0.8.1 statements: " + Parser.GetError().Message);
			if (Body)
			{
				Expect(Body->Statements.size() == 4, "Body fragment parsed 4 statements");
			}
		}
		// 4. ParseExpressionFragment with fold expression & sizeof...
		{
			const std::string Source = "(0 + ... + xs) + sizeof...(xs)";
			VeroScript::VeroScriptLexer Lexer(Source, "<frag>");
			VeroScript::VeroScriptParser Parser(Lexer.Tokenize(), "<frag>");
			Parser.SetSourceText(Source);
			auto Expr = Parser.ParseExpressionFragment("", {});
			Expect(Expr != nullptr && !Parser.HasError(), "ParseExpressionFragment fold + sizeof...: " + Parser.GetError().Message);
		}
	}

	void TestErrorRecovery()
	{
		const std::string Source = R"(
auto bad1() -> auto { return 1; }
int goodAfterBad1() { return 42; }
template<Ts...> void bad2() {}
int goodAfterBad2() { return 99; }
auto bad3() -> int -> double { return 1; }
int goodAfterBad3() { return 7; }
)";
		const auto Outcome = ParseSource(Source, false, true);
		Expect(!Outcome.bSuccess, "ErrorRecovery should report errors");
		Expect(Outcome.Diagnostics.size() >= 3,
		    "ErrorRecovery should recover across valid declarations and report all 3 independent errors (got " +
		        std::to_string(Outcome.Diagnostics.size()) + ")");
		for (const auto& Diag : Outcome.Diagnostics)
		{
			Expect(Diag.Location.Line != 3 && Diag.Location.Line != 5 && Diag.Location.Line != 7,
			    "ErrorRecovery should not emit spurious errors on valid declarations (line " +
			        std::to_string(Diag.Location.Line) + ": " + Diag.Message + ")");
		}
	}
} // namespace

int main()
{
	TestInit01AndInit05();
	TestPack01();
	TestRet01AndWave4Syntax();
	TestType01Decltype();
	TestDeferredFragments();
	TestErrorRecovery();

	if (gFailures != 0)
	{
		std::cerr << "VeroScript081ParserAstTests FAILED (" << gFailures << " failures)\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript081ParserAstTests PASSED\n";
	return EXIT_SUCCESS;
}
