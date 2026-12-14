// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptAnalyzer.h"
#include "VeroScriptCallHelp.h"
#include "VeroScriptComplete.h"
#include "VeroScriptFormat.h"
#include "VeroScriptHover.h"
#include "VeroScriptLocale.h"
#include "VeroScriptNavigation.h"
#include "VeroScriptRename.h"
#include "VeroScriptWorkspace.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	using namespace VeroScript::Tooling;

	int Failures = 0;

	bool Expect(const bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "[FAIL] " << Message << '\n';
			++Failures;
			return false;
		}
		return true;
	}

	bool Contains(const std::string_view Haystack, const std::string_view Needle)
	{
		return Haystack.find(Needle) != std::string_view::npos;
	}

	bool FindPos(const std::string_view Source, const std::string_view Needle, FTextPosition& Out, const std::size_t StartOffset = 0)
	{
		const std::size_t Found = Source.find(Needle, StartOffset);
		if (Found == std::string_view::npos)
		{
			return false;
		}
		std::uint32_t Line = 1;
		std::uint32_t Column = 1;
		for (std::size_t I = 0; I < Found; ++I)
		{
			if (Source[I] == '\n')
			{
				++Line;
				Column = 1;
			}
			else
			{
				++Column;
			}
		}
		Out = {Line, Column};
		return true;
	}

	bool HasDiagCode(const std::vector<FDiagnostic>& Diags, const std::string_view Code, const EDiagnosticSeverity* Severity = nullptr)
	{
		for (const auto& D : Diags)
		{
			if (D.Code == Code && (!Severity || D.Severity == *Severity))
			{
				return true;
			}
		}
		return false;
	}

	std::size_t CountDiagCode(const std::vector<FDiagnostic>& Diags, const std::string_view Code)
	{
		std::size_t Count = 0;
		for (const auto& D : Diags)
		{
			if (D.Code == Code) ++Count;
		}
		return Count;
	}

	bool HasCompletionLabel(const std::vector<FCompletionItem>& Items, const std::string_view Label)
	{
		return std::any_of(Items.begin(), Items.end(), [&](const FCompletionItem& Item)
		{
			return Item.Label == Label;
		});
	}

	void TestW1TemporaryFieldWriteHints()
	{
		const EDiagnosticSeverity HintSev = EDiagnosticSeverity::Hint;

		// Positive 1: value-returning function make().n = 4
		{
			const std::string Src =
			    "struct Box { int n = 0; };\n"
			    "Box make() { return Box{1}; }\n"
			    "void main() {\n"
			    "    make().n = 4;\n"
			    "}\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w1_pos_fn.vs");
			Expect(Res.bSuccess, "W1: make().n = 4 still compiles cleanly (non-blocking)");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.temporary_field_write") == 1,
			    "W1: make().n = 4 emits exactly 1 temporary_field_write hint");
			Expect(HasDiagCode(Res.Diagnostics, "tooling.hint.temporary_field_write", &HintSev),
			    "W1: temporary_field_write severity is Hint");
		}

		// Positive 2: optional<Box>::value_or(...).n = 4
		{
			const std::string Src =
			    "struct Box { int n = 0; };\n"
			    "void main() {\n"
			    "    optional<Box> opt = optional<Box>(Box{1});\n"
			    "    opt.value_or(Box{0}).n = 4;\n"
			    "}\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w1_pos_opt.vs");
			Expect(Res.bSuccess, "W1: opt.value_or(Box{0}).n = 4 compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.temporary_field_write") == 1,
			    "W1: opt.value_or(Box{0}).n = 4 emits 1 temporary_field_write hint");
		}

		// Negative 1: reference return Box& -> NO hint
		{
			const std::string Src =
			    "struct Box { int n = 0; };\n"
			    "Box g = Box{1};\n"
			    "Box& refMake() { return g; }\n"
			    "void main() {\n"
			    "    refMake().n = 4;\n"
			    "}\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w1_neg_ref.vs");
			Expect(Res.bSuccess, "W1 neg ref: compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.temporary_field_write") == 0,
			    "W1 neg ref: reference return never emits temporary_field_write hint");
		}

		// Negative 2: class handle -> NO hint
		{
			const std::string Src =
			    "class Node { public: int n = 0; };\n"
			    "Node makeNode() { return Node(); }\n"
			    "void main() {\n"
			    "    makeNode().n = 4;\n"
			    "}\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w1_neg_class.vs");
			Expect(Res.bSuccess, "W1 neg class: compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.temporary_field_write") == 0,
			    "W1 neg class: class handle never emits temporary_field_write hint");
		}

		// Negative 3: observable destructor -> NO hint
		{
			const std::string Src =
			    "struct Guard { int n = 0; ~Guard() {} };\n"
			    "Guard makeGuard() { return Guard{}; }\n"
			    "void main() {\n"
			    "    makeGuard().n = 4;\n"
			    "}\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w1_neg_dtor.vs");
			Expect(Res.bSuccess, "W1 neg dtor: compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.temporary_field_write") == 0,
			    "W1 neg dtor: struct with destructor never emits temporary_field_write hint");
		}

		// Negative 4: unmappable macro expansion -> NO hint
		{
			const std::string Src =
			    "#define WRITE_TMP make().n = 4\n"
			    "struct Box { int n = 0; };\n"
			    "Box make() { return Box{1}; }\n"
			    "void main() {\n"
			    "    WRITE_TMP;\n"
			    "}\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w1_neg_macro.vs");
			Expect(Res.bSuccess, "W1 neg macro: compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.temporary_field_write") == 0,
			    "W1 neg macro: unmappable macro expansion never emits temporary_field_write hint");
		}
	}

	void TestW2HoverPermissionsAndFieldSuggestions()
	{
		// Hover permissions on shared / handle / double-layer const
		{
			const std::string Src =
			    "class C { public: int n = 1; void ping() {} };\n"
			    "void demo(\n"
			    "    const shared<int> a,\n"
			    "    const shared<C> b,\n"
			    "    shared<const C> c,\n"
			    "    const handle<C> d,\n"
			    "    const C e,\n"
			    "    C const f,\n"
			    "    const C const g) {\n"
			    "    print(a); print(b); print(c); print(d); print(e); print(f); print(g);\n"
			    "}\n";

			auto HoverAtUse = [&](const std::string_view UseNeedle) -> std::string
			{
				FTextPosition Pos;
				Expect(FindPos(Src, UseNeedle, Pos), "W2: locate hover use");
				Pos.Column += static_cast<std::uint32_t>(std::string_view("print(").size());
				const auto H = VeroScriptHover::HoverAtSource(Src, Pos, "w2_hover.vs");
				Expect(H.bSuccess, "W2: hover query succeeded");
				return H.Contents;
			};

			const std::string Ha = HoverAtUse("print(a)");
			Expect(Contains(Ha, "wrapper slot: read-only") && Contains(Ha, "cannot mutate value"),
			    "W2: const shared<int> hover distinguishes read-only wrapper and non-mutable value payload");

			const std::string Hb = HoverAtUse("print(b)");
			Expect(Contains(Hb, "wrapper slot: read-only") && Contains(Hb, "pointed object (C): mutable"),
			    "W2: const shared<C> hover distinguishes read-only wrapper and mutable pointed object");

			const std::string Hc = HoverAtUse("print(c)");
			Expect(Contains(Hc, "wrapper slot: mutable") && Contains(Hc, "pointed object (C): read-only"),
			    "W2: shared<const C> hover distinguishes mutable wrapper and read-only pointed object");

			const std::string Hd = HoverAtUse("print(d)");
			Expect(Contains(Hd, "handle<C>") && Contains(Hd, "wrapper slot: read-only") && Contains(Hd, "pointed object (C): mutable"),
			    "W2: const handle<C> hover matches shared<C> permissions");

			const std::string He = HoverAtUse("print(e)");
			Expect(Contains(He, "handle slot: mutable") && Contains(He, "pointed object (C): read-only"),
			    "W2: const C hover shows mutable slot + read-only object");

			const std::string Hf = HoverAtUse("print(f)");
			Expect(Contains(Hf, "handle slot: read-only") && Contains(Hf, "pointed object (C): mutable"),
			    "W2: C const hover shows read-only slot + mutable object");

			const std::string Hg = HoverAtUse("print(g)");
			Expect(Contains(Hg, "handle slot: read-only") && Contains(Hg, "pointed object (C): read-only"),
			    "W2: const C const hover shows read-only slot + read-only object");
		}

		// Valid method forwarding works without error; invalid field suggests .value.n / .get().n ONLY when field exists
		{
			const std::string ValidSrc =
			    "class C { public: int n = 7; int getN() { return n; } };\n"
			    "void main() {\n"
			    "    shared<C> p = shared<C>(C());\n"
			    "    int v = p.getN();\n"
			    "    print(v);\n"
			    "}\n";
			const auto ValidRes = VeroScriptAnalyzer::AnalyzeSource(ValidSrc, "w2_valid_fwd.vs");
			Expect(ValidRes.bSuccess, "W2: valid method forwarding on shared<C> compiles cleanly");

			const std::string BadFieldSrc =
			    "struct S { int n = 7; };\n"
			    "void main() {\n"
			    "    shared<S> p = shared<S>(S{7});\n"
			    "    print(p.n);\n"
			    "}\n";
			const auto BadFieldRes = VeroScriptAnalyzer::AnalyzeSource(BadFieldSrc, "w2_bad_field.vs");
			Expect(!BadFieldRes.bSuccess, "W2: p.n on shared<S> remains a compile error (no implicit field forwarding)");
			Expect(HasDiagCode(BadFieldRes.Diagnostics, "tooling.hint.wrapper_field_access"),
			    "W2: p.n on shared<S> emits wrapper_field_access suggestion");
			bool bSuggestedValueOrGet = false;
			for (const auto& D : BadFieldRes.Diagnostics)
			{
				if (D.Code == "tooling.hint.wrapper_field_access" &&
				    Contains(D.Message, ".value.n") && Contains(D.Message, ".get().n"))
				{
					bSuggestedValueOrGet = true;
				}
			}
			Expect(bSuggestedValueOrGet, "W2: suggestion mentions .value.n and .get().n");

			const std::string MissingFieldSrc =
			    "struct S { int n = 7; };\n"
			    "void main() {\n"
			    "    shared<S> p = shared<S>(S{7});\n"
			    "    print(p.does_not_exist);\n"
			    "}\n";
			const auto MissingRes = VeroScriptAnalyzer::AnalyzeSource(MissingFieldSrc, "w2_missing_field.vs");
			Expect(!MissingRes.bSuccess, "W2: p.does_not_exist fails to compile");
			Expect(!HasDiagCode(MissingRes.Diagnostics, "tooling.hint.wrapper_field_access"),
			    "W2: nonexistent payload field never fabricates wrapper_field_access suggestion");
		}
	}

	void TestW3MixedEqualityRelationalHints()
	{
		const EDiagnosticSeverity HintSev = EDiagnosticSeverity::Hint;

		// Positive 1: 1 < 2 == true -> compiles cleanly + 1 Hint
		{
			const std::string Src = "void main() { bool b = 1 < 2 == true; print(b); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w3_pos.vs");
			Expect(Res.bSuccess, "W3: 1 < 2 == true compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.mixed_equality_relational_grouping") == 1,
			    "W3: 1 < 2 == true emits exactly 1 grouping hint");
			Expect(HasDiagCode(Res.Diagnostics, "tooling.hint.mixed_equality_relational_grouping", &HintSev),
			    "W3: grouping hint has Hint severity");
		}

		// Positive 2: true == 1 < 2 -> keeps type error AND attaches grouping hint
		{
			const std::string Src = "void main() { bool b = true == 1 < 2; print(b); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w3_type_err.vs");
			Expect(!Res.bSuccess, "W3: true == 1 < 2 preserves compile type error");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.mixed_equality_relational_grouping") == 1,
			    "W3: true == 1 < 2 attaches 1 readable grouping hint alongside type error");
		}

		// Negative 1: explicit parens true == (1 < 2) -> NO hint
		{
			const std::string Src = "void main() { bool b = true == (1 < 2); print(b); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w3_neg_paren.vs");
			Expect(Res.bSuccess, "W3 neg paren: true == (1 < 2) compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.mixed_equality_relational_grouping") == 0,
			    "W3 neg paren: explicit parentheses never emit grouping hint");
		}

		// Negative 2: single comparison 1 < 2 -> NO hint
		{
			const std::string Src = "void main() { bool b = 1 < 2; print(b); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w3_neg_single.vs");
			Expect(Res.bSuccess, "W3 neg single: compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.mixed_equality_relational_grouping") == 0,
			    "W3 neg single: single comparison never emits grouping hint");
		}

		// Negative 3: unmappable macro expansion -> NO hint
		{
			const std::string Src =
			    "#define MIXED_CMP 1 < 2 == true\n"
			    "void main() { bool b = MIXED_CMP; print(b); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w3_neg_macro.vs");
			Expect(Res.bSuccess, "W3 neg macro: compiles cleanly");
			Expect(CountDiagCode(Res.Diagnostics, "tooling.hint.mixed_equality_relational_grouping") == 0,
			    "W3 neg macro: macro expansion never emits grouping hint");
		}
	}

	void TestW4OverloadDiagnosticsAndLocalization()
	{
		VeroScript::Locale::InitializeFromEnvironment();
		const std::string SavedLocale = VeroScript::Locale::GetLanguageTag();
		VeroScript::Locale::TrySetLanguageFromTag("en-US");

		// Z1: (int, double, double) vs (double, int, int) + order invariance
		{
			const std::string OrderA =
			    "int f(int a, double b, double c) { return 1; }\n"
			    "int f(double a, int b, int c) { return 2; }\n"
			    "void main() { f(1, 2, 3); }\n";
			const std::string OrderB =
			    "int f(double a, int b, int c) { return 2; }\n"
			    "int f(int a, double b, double c) { return 1; }\n"
			    "void main() { f(1, 2, 3); }\n";
			const auto ResA = VeroScriptAnalyzer::AnalyzeSource(OrderA, "w4_z1_a.vs");
			const auto ResB = VeroScriptAnalyzer::AnalyzeSource(OrderB, "w4_z1_b.vs");
			Expect(!ResA.bSuccess && !ResB.bSuccess, "W4 Z1: both candidate orders fail with ambiguity");
			Expect(!ResA.Diagnostics.empty() && !ResB.Diagnostics.empty(), "W4 Z1: diagnostics present");
			if (!ResA.Diagnostics.empty() && !ResB.Diagnostics.empty())
			{
				const auto& MsgA = ResA.Diagnostics.front().Message;
				const auto& MsgB = ResB.Diagnostics.front().Message;
				Expect(MsgA == MsgB, "W4 Z1: reversing candidate declaration order yields identical diagnostic");
				Expect(Contains(MsgA, "f(int, double, double)") && Contains(MsgA, "f(double, int, int)"),
				    "W4 Z1: ambiguity lists both tied candidate signatures");
				Expect(Contains(MsgA, "better at arg 1") && Contains(MsgA, "better at arg 2, 3"),
				    "W4 Z1: ambiguity lists each candidate's better argument positions");
			}
		}

		// Z2: (int, int&) vs (int&, int)
		{
			const std::string Src =
			    "int g(int a, int& b) { return 1; }\n"
			    "int g(int& a, int b) { return 2; }\n"
			    "void main() { int x = 1; int y = 2; g(x, y); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w4_z2.vs");
			Expect(!Res.bSuccess && !Res.Diagnostics.empty(), "W4 Z2: ambiguity reported");
			if (!Res.Diagnostics.empty())
			{
				const auto& Msg = Res.Diagnostics.front().Message;
				Expect(Contains(Msg, "better at arg 1") && Contains(Msg, "better at arg 2"),
				    "W4 Z2: ambiguity shows arg 1 vs arg 2 winners");
			}
		}

		// Indistinguishable tie: h(int64) vs h(double) called with int (equal numeric conversion rank)
		{
			const std::string Src =
			    "int h(int64 x) { return 1; }\n"
			    "int h(double x) { return 2; }\n"
			    "void main() { h(1); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w4_indist.vs");
			Expect(!Res.bSuccess && !Res.Diagnostics.empty(), "W4 indistinguishable: ambiguity reported");
			if (!Res.Diagnostics.empty())
			{
				Expect(Res.Diagnostics.front().Code == "diag.ambiguous_call_to_indistinguishable" ||
				       Contains(Res.Diagnostics.front().Message, "no distinguishing argument"),
				    "W4 indistinguishable: reports identical conversion quality with no distinguishing argument");
			}
		}

		// No matching overload with failed arg position & expected/actual types
		{
			const std::string Src =
			    "int k(int a, string b) { return 1; }\n"
			    "int k(string a, int b) { return 2; }\n"
			    "void main() { k(1, 2); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w4_nomatch.vs");
			Expect(!Res.bSuccess && !Res.Diagnostics.empty(), "W4 no-match: error reported");
			if (!Res.Diagnostics.empty())
			{
				const auto& Msg = Res.Diagnostics.front().Message;
				Expect(Contains(Msg, "arg #1") && Contains(Msg, "arg #2") &&
				       Contains(Msg, "expected") && Contains(Msg, "got"),
				    "W4 no-match: reports failed arg positions and expected vs actual types");
			}
		}

		// Localization check (zh-CN)
		{
			VeroScript::Locale::TrySetLanguageFromTag("zh-CN");
			const std::string Src =
			    "int f(int a, double b, double c) { return 1; }\n"
			    "int f(double a, int b, int c) { return 2; }\n"
			    "void main() { f(1, 2, 3); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "w4_zh.vs");
			Expect(!Res.bSuccess && !Res.Diagnostics.empty(), "W4 zh-CN: ambiguity reported");
			if (!Res.Diagnostics.empty())
			{
				Expect(Contains(Res.Diagnostics.front().Message, "歧义"),
				    "W4 zh-CN: localized Chinese ambiguity message rendered");
			}
		}
		VeroScript::Locale::TrySetLanguageFromTag(SavedLocale.empty() ? "en-US" : SavedLocale);
	}

	void TestI17DesignatedInitTooling()
	{
		const std::string Base =
		    "struct Point { int x = 0; int y = 0; int z = 0; };\n"
		    "void main() {\n"
		    "    Point p = Point{.x = 1, .y = 2};\n"
		    "    print(p.x);\n"
		    "}\n";

		// Hover & Go-to-def on `.x`
		{
			FTextPosition DotXPos;
			Expect(FindPos(Base, ".x = 1", DotXPos), "I17: locate .x");
			DotXPos.Column += 1; // on 'x'
			const auto Hover = VeroScriptHover::HoverAtSource(Base, DotXPos, "i17.vs");
			Expect(Hover.bSuccess && Contains(Hover.Contents, "Point.x"),
			    "I17: hover on designated .x resolves to Point.x");
			const auto Nav = VeroScriptNavigation::QueryAtSource(Base, DotXPos, "i17.vs");
			Expect(Nav.bSuccess && !Nav.Definitions.empty() && Nav.Definitions.front().DefinitionRange.StartLine == 1,
			    "I17: go-to-definition on designated .x jumps to struct Point field x");
		}

		// Completion excludes already-used and out-of-order fields
		{
			const std::string Comp1 =
			    "struct Point { int x = 0; int y = 0; int z = 0; };\n"
			    "void main() { Point p = Point{.x = 1, .";
			const auto R1 = VeroScriptComplete::CompleteAtSource(
			    Comp1, {2, static_cast<std::uint32_t>(std::string_view("void main() { Point p = Point{.x = 1, .").size() + 1)}, "i17_c1.vs");
			Expect(R1.bSuccess && !HasCompletionLabel(R1.Items, "x") &&
			       HasCompletionLabel(R1.Items, "y") && HasCompletionLabel(R1.Items, "z"),
			    "I17: completion after {.x = 1, . excludes x and includes y, z");

			const std::string Comp2 =
			    "struct Point { int x = 0; int y = 0; int z = 0; };\n"
			    "void main() { Point p = Point{.y = 2, .";
			const auto R2 = VeroScriptComplete::CompleteAtSource(
			    Comp2, {2, static_cast<std::uint32_t>(std::string_view("void main() { Point p = Point{.y = 2, .").size() + 1)}, "i17_c2.vs");
			Expect(R2.bSuccess && !HasCompletionLabel(R2.Items, "x") &&
			       !HasCompletionLabel(R2.Items, "y") && HasCompletionLabel(R2.Items, "z"),
			    "I17: completion after {.y = 2, . excludes used y and out-of-order x, includes only z");
		}
	}

	void TestB4StructuredBindingNoSbLeak()
	{
		const std::string Src =
		    "struct Pair { int first = 1; string second = \"hi\"; };\n"
		    "void main() {\n"
		    "    Pair p = Pair{1, \"hi\"};\n"
		    "    auto [a, b] = p;\n"
		    "    print(a);\n"
		    "    print(b);\n"
		    "}\n";
		FTextPosition PosA, PosB;
		Expect(FindPos(Src, "print(a)", PosA), "B4: locate print(a)");
		PosA.Column += 6;
		Expect(FindPos(Src, "print(b)", PosB), "B4: locate print(b)");
		PosB.Column += 6;
		const auto HoverA = VeroScriptHover::HoverAtSource(Src, PosA, "b4.vs");
		const auto HoverB = VeroScriptHover::HoverAtSource(Src, PosB, "b4.vs");
		Expect(HoverA.bSuccess && Contains(HoverA.Contents, "int") && !Contains(HoverA.Contents, "$sb_"),
		    "B4: hover on structured binding a resolves to int and never leaks $sb_");
		Expect(HoverB.bSuccess && Contains(HoverB.Contents, "string") && !Contains(HoverB.Contents, "$sb_"),
		    "B4: hover on structured binding b resolves to string and never leaks $sb_");
	}

	void TestG9T10T15S6FormatterAndRename()
	{
		// T15: decltype((x)) preserves inner parens + idempotent
		{
			const std::string Src =
			    "void main() {\n"
			    "    int x = 1;\n"
			    "    decltype((x)) r = x;\n"
			    "    r = 5;\n"
			    "}\n";
			const auto F1 = VeroScriptFormat::FormatSource(Src);
			const auto F2 = VeroScriptFormat::FormatSource(F1.FormattedSource);
			Expect(F1.bSuccess && Contains(F1.FormattedSource, "decltype((x))"),
			    "T15: formatter preserves inner parentheses in decltype((x))");
			Expect(F2.bSuccess && F1.FormattedSource == F2.FormattedSource,
			    "T15: formatter is 100% idempotent on decltype((x))");
		}

		// G9: explicit template lambda with nested >> and requires + idempotent
		{
			const std::string Src =
			    "void main() {\n"
			    "    auto fn1 = []<typename T>(T a) -> decltype(auto) requires (true) { return a; };\n"
			    "    auto fn2 = []<typename T>(array<array<T>> xs) { return len(xs); };\n"
			    "    print(fn1(3));\n"
			    "}\n";
			const auto F1 = VeroScriptFormat::FormatSource(Src);
			const auto F2 = VeroScriptFormat::FormatSource(F1.FormattedSource);
			Expect(F1.bSuccess && Contains(F1.FormattedSource, "[]<typename T>(T a) -> decltype(auto)"),
			    "G9: formatter preserves explicit template lambda header and trailing decltype(auto)");
			Expect(F2.bSuccess && F1.FormattedSource == F2.FormattedSource,
			    "G9: formatter is 100% idempotent on explicit template lambda with nested >>");
		}

		// T10: trailing return arrow preserved + parameter rename syncs trailing return
		{
			const std::string Src =
			    "auto addOne(int a) -> decltype(a + 1) {\n"
			    "    return a + 1;\n"
			    "}\n"
			    "void main() { print(addOne(4)); }\n";
			const auto F1 = VeroScriptFormat::FormatSource(Src);
			const auto F2 = VeroScriptFormat::FormatSource(F1.FormattedSource);
			Expect(F1.bSuccess && Contains(F1.FormattedSource, "-> decltype(a + 1)"),
			    "T10: formatter preserves trailing return arrow");
			Expect(F2.bSuccess && F1.FormattedSource == F2.FormattedSource,
			    "T10: formatter idempotent on trailing return");

			VeroScriptWorkspace Ws;
			Ws.OpenDocument("t10.vs", Src);
			FTextPosition ParamPos;
			Expect(FindPos(Src, "int a)", ParamPos), "T10: locate param a");
			ParamPos.Column += 4;
			const auto Ren = Ws.RenameDocument("t10.vs", ParamPos, "val");
			Expect(Ren.bSuccess && Ren.Edits.size() >= 3,
			    "T10: renaming parameter 'a' updates declaration, trailing decltype(a + 1), and body");
		}

		// S6: condition-init scope + formatting idempotence
		{
			const std::string Src =
			    "void main() {\n"
			    "    if (auto n = 3; n > 0) {\n"
			    "        print(n);\n"
			    "    }\n"
			    "    switch (int k = 2; k) {\n"
			    "        case 2:\n"
			    "            print(k);\n"
			    "            break;\n"
			    "    }\n"
			    "}\n";
			const auto F1 = VeroScriptFormat::FormatSource(Src);
			const auto F2 = VeroScriptFormat::FormatSource(F1.FormattedSource);
			Expect(F1.bSuccess && Contains(F1.FormattedSource, "if (auto n = 3; n > 0)") &&
			       Contains(F1.FormattedSource, "switch (int k = 2; k)"),
			    "S6: formatter preserves if/switch condition-init syntax");
			Expect(F2.bSuccess && F1.FormattedSource == F2.FormattedSource,
			    "S6: formatter idempotent on condition-init");

			FTextPosition NPos, KPos;
			Expect(FindPos(Src, "print(n)", NPos), "S6: locate print(n)");
			NPos.Column += 6;
			Expect(FindPos(Src, "print(k)", KPos), "S6: locate print(k)");
			KPos.Column += 6;
			const auto Hn = VeroScriptHover::HoverAtSource(Src, NPos, "s6.vs");
			const auto Hk = VeroScriptHover::HoverAtSource(Src, KPos, "s6.vs");
			Expect(Hn.bSuccess && Contains(Hn.Contents, "int"), "S6: hover on if-init local n resolves to int");
			Expect(Hk.bSuccess && Contains(Hk.Contents, "int"), "S6: hover on switch-init local k resolves to int");
		}

		// X7: incomplete input recovery (missing ')' or '>') does not crash
		{
			for (const std::string& Broken : {
			         std::string("void f(int a"),
			         std::string("template<typename T"),
			         std::string("void main() { auto f = []<typename T(T x) { return x; };")})
			{
				const auto Res = VeroScriptFormat::FormatSource(Broken);
				Expect(Res.bSuccess || !Res.Diagnostics.empty(),
				    "X7: formatter handles incomplete input gracefully without crashing");
			}
		}
	}

	void TestR12Z10Q7N8Y7X10()
	{
		// R12 & Z10: Workspace live edit -> invalid -> recovery
		{
			VeroScriptWorkspace Ws;
			const std::string Valid =
			    "void inc(int& v) { v++; }\n"
			    "void main() { array<int> a = {7}; inc(a[0]); print(a[0]); }\n";
			Ws.OpenDocument("z10.vs", Valid);
			const auto R1 = Ws.AnalyzeDocument("z10.vs");
			Expect(R1.bSuccess, "Z10: initial valid script analyzes cleanly");

			const std::string Broken =
			    "void inc(int& v) { v++; }\n"
			    "void main() { array<int> a = {7}; inc(a[\"x\"]); print(a[0]); }\n";
			Ws.UpdateDocument("z10.vs", Broken);
			const auto R2 = Ws.AnalyzeDocument("z10.vs");
			Expect(!R2.bSuccess && !R2.Diagnostics.empty(), "Z10: invalid a[\"x\"] reports error");

			Ws.UpdateDocument("z10.vs", Valid);
			const auto R3 = Ws.AnalyzeDocument("z10.vs");
			Expect(R3.bSuccess, "Z10: restoring valid script recovers cleanly");
		}

		// R12: deduced return body edit int -> string updates cleanly
		{
			VeroScriptWorkspace Ws;
			Ws.OpenDocument("r12.vs", "auto g() { return 1; }\nvoid main() { auto x = g(); print(x); }\n");
			Expect(Ws.AnalyzeDocument("r12.vs").bSuccess, "R12: initial int return analyzes cleanly");
			Ws.UpdateDocument("r12.vs", "auto g() { return \"hi\"; }\nvoid main() { auto x = g(); print(x); }\n");
			Expect(Ws.AnalyzeDocument("r12.vs").bSuccess, "R12: updated string return analyzes cleanly");
		}

		// Q7: std::traits and std::i18n hover/completion
		{
			const std::string Src = "void main() { std::";
			const auto C = VeroScriptComplete::CompleteAtSource(
			    Src, {1, static_cast<std::uint32_t>(Src.size() + 1)}, "q7.vs");
			Expect(C.bSuccess && HasCompletionLabel(C.Items, "traits") && HasCompletionLabel(C.Items, "i18n"),
			    "Q7: std:: completion offers both traits and i18n");
		}

		// N8: #export define completion
		{
			const auto Ex = VeroScriptComplete::CompleteAtSource("#ex", {1, 4}, "n8_ex.vs");
			Expect(Ex.bSuccess && HasCompletionLabel(Ex.Items, "export define") &&
			       !HasCompletionLabel(Ex.Items, "define_export"),
			    "N8: #ex completes to 'export define' and never suggests 'define_export'");
			const auto ExpD = VeroScriptComplete::CompleteAtSource("#export d", {1, 10}, "n8_expd.vs");
			Expect(ExpD.bSuccess && HasCompletionLabel(ExpD.Items, "define") &&
			       !HasCompletionLabel(ExpD.Items, "export define"),
			    "N8: #export d replaces only second word with 'define'");
		}

		// Y7: No U+001F leaked in function type / operator diagnostics
		{
			const std::string Src =
			    "enum class E1 { A };\n"
			    "enum class E2 { B };\n"
			    "void main() { bool r = (E1::A == E2::B); }\n";
			const auto Res = VeroScriptAnalyzer::AnalyzeSource(Src, "y7.vs");
			Expect(!Res.bSuccess && !Res.Diagnostics.empty(), "Y7: cross-enum comparison fails");
			for (const auto& D : Res.Diagnostics)
			{
				Expect(D.Message.find('\x1f') == std::string::npos,
				    "Y7: diagnostic message contains no U+001F separator");
			}
		}

		// X10: Signature help + omitted-return lambda formatting
		{
			const std::string Src =
			    "void main() {\n"
			    "    auto add = [](int x, int y) { return x + y; };\n"
			    "    print(add(1, 2));\n"
			    "}\n";
			const auto F1 = VeroScriptFormat::FormatSource(Src);
			const auto F2 = VeroScriptFormat::FormatSource(F1.FormattedSource);
			Expect(F1.bSuccess && F2.bSuccess && F1.FormattedSource == F2.FormattedSource,
			    "X10: omitted-return lambda formats idempotently");
		}

		// B-S1A-01 regression: EntryModuleMatchCache owns std::string keys so vector reallocation
		// of Result.Diagnostics when appending many hints cannot dangle short-path keys.
		{
			VeroScriptWorkspace Ws;
			Ws.OpenDocument("a.vs", "void broken() { unknown_sym = 1; }\n");
			std::string MainSrc = "import \"a.vs\";\nvoid main() {\n";
			for (int I = 0; I < 32; ++I)
			{
				MainSrc += "    bool b" + std::to_string(I) + " = 1 < 2 == true;\n";
			}
			MainSrc += "}\n";
			Ws.OpenDocument("m.vs", MainSrc);
			const auto Res = Ws.AnalyzeDocument("m.vs");
			Expect(!Res.bSuccess && Res.Diagnostics.size() >= 32u,
			    "B-S1A-01: analyzing imported error + 32 editing hints survives diagnostics reallocation");
		}
	}
}

int main()
{
	TestW1TemporaryFieldWriteHints();
	TestW2HoverPermissionsAndFieldSuggestions();
	TestW3MixedEqualityRelationalHints();
	TestW4OverloadDiagnosticsAndLocalization();
	TestI17DesignatedInitTooling();
	TestB4StructuredBindingNoSbLeak();
	TestG9T10T15S6FormatterAndRename();
	TestR12Z10Q7N8Y7X10();

	if (Failures > 0)
	{
		std::cerr << "VeroScript081ToolingLspTests FAILED with " << Failures << " failure(s).\n";
		return EXIT_FAILURE;
	}
	std::cout << "VeroScript081ToolingLspTests passed.\n";
	return EXIT_SUCCESS;
}
