// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Included by VeroScriptAnalyzer.cpp to emit non-blocking 0.8.1 editing hints
// (W1 temporary value field write, W2 wrapper field access suggestion, W3 mixed
// equality/relational grouping hint).

#include "VeroScriptAst.h"
#include "VeroScriptAstTraversal.h"
#include "VeroScriptLexer.h"
#include "VeroScriptLocale.h"

#include <cctype>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace VeroScript::Tooling::Detail
{
	namespace EditingHints
	{
		struct FLineOffsets
		{
			std::vector<std::size_t> Starts;

			explicit FLineOffsets(const std::string_view Source)
			{
				Starts.push_back(0);
				for (std::size_t Index = 0; Index < Source.size(); ++Index)
				{
					if (Source[Index] == '\n')
					{
						Starts.push_back(Index + 1);
					}
				}
			}

			bool LineColumnToOffset(const std::uint32_t Line, const std::uint32_t Column, std::size_t& OutOffset) const
			{
				if (Line == 0 || Column == 0 || Line > Starts.size())
				{
					return false;
				}
				const std::size_t LineStart = Starts[Line - 1];
				const std::size_t Offset = LineStart + static_cast<std::size_t>(Column - 1);
				OutOffset = Offset;
				return true;
			}

			std::string_view LineText(const std::string_view Source, const std::uint32_t Line) const
			{
				if (Line == 0 || Line > Starts.size())
				{
					return {};
				}
				const std::size_t Start = Starts[Line - 1];
				const std::size_t End = Line < Starts.size() ? Starts[Line] : Source.size();
				std::string_view Slice = Source.substr(Start, End - Start);
				while (!Slice.empty() && (Slice.back() == '\n' || Slice.back() == '\r'))
				{
					Slice.remove_suffix(1);
				}
				return Slice;
			}
		};

		inline std::string TrimSpaces(std::string_view Text)
		{
			while (!Text.empty() && std::isspace(static_cast<unsigned char>(Text.front())))
			{
				Text.remove_prefix(1);
			}
			while (!Text.empty() && std::isspace(static_cast<unsigned char>(Text.back())))
			{
				Text.remove_suffix(1);
			}
			return std::string(Text);
		}

		inline std::string StripOuterConstQualifiers(std::string_view TypeText)
		{
			std::string Text = TrimSpaces(TypeText);
			bool bChanged = true;
			while (bChanged)
			{
				bChanged = false;
				if (Text.rfind("const ", 0) == 0)
				{
					Text = TrimSpaces(std::string_view(Text).substr(6));
					bChanged = true;
				}
				if (Text.size() > 6 && Text.compare(Text.size() - 6, 6, " const") == 0)
				{
					Text = TrimSpaces(std::string_view(Text).substr(0, Text.size() - 6));
					bChanged = true;
				}
			}
			return Text;
		}

		inline bool IsReferenceTypeSpelling(const std::string_view TypeText)
		{
			const std::string Trimmed = TrimSpaces(TypeText);
			if (Trimmed.empty())
			{
				return false;
			}
			if (Trimmed.back() == '&')
			{
				return true;
			}
			if (Trimmed.rfind("ref ", 0) == 0 || Trimmed.rfind("const ref ", 0) == 0)
			{
				return true;
			}
			return false;
		}

		inline bool ExtractTemplateSingleArg(
		    const std::string_view TypeText,
		    const std::string_view WrapperName,
		    std::string& OutInner)
		{
			std::string Base = StripOuterConstQualifiers(TypeText);
			if (Base.rfind("std::", 0) == 0)
			{
				Base.erase(0, 5);
			}
			else if (Base.rfind("std.", 0) == 0)
			{
				Base.erase(0, 4);
			}
			if (Base.rfind(WrapperName, 0) != 0)
			{
				return false;
			}
			std::size_t Pos = WrapperName.size();
			while (Pos < Base.size() && std::isspace(static_cast<unsigned char>(Base[Pos])))
			{
				++Pos;
			}
			if (Pos >= Base.size() || Base[Pos] != '<' || Base.back() != '>')
			{
				return false;
			}
			OutInner = TrimSpaces(std::string_view(Base).substr(Pos + 1, Base.size() - Pos - 2));
			return !OutInner.empty();
		}

		inline bool IsSharedOrHandleWrapperType(const std::string_view TypeText, std::string& OutPayload, std::string& OutWrapperKind)
		{
			if (ExtractTemplateSingleArg(TypeText, "shared", OutPayload))
			{
				OutWrapperKind = "shared";
				return true;
			}
			if (ExtractTemplateSingleArg(TypeText, "handle", OutPayload))
			{
				OutWrapperKind = "handle";
				return true;
			}
			return false;
		}

		inline bool IsEntryModulePath(const std::string_view ModulePath, const std::string_view EntryPath)
		{
			if (ModulePath.empty() || EntryPath.empty())
			{
				return true;
			}
			return PathUtil::Equal(std::string(ModulePath), std::string(EntryPath));
		}

		inline bool MapLocationToPhysical(
		    const VeroScript::FSourceLocation& Loc,
		    const VeroScript::FPreprocessLineMap* LineMap,
		    std::uint32_t& OutLine,
		    std::uint32_t& OutColumn)
		{
			if (Loc.Line == 0 || Loc.Column == 0)
			{
				return false;
			}
			if (!LineMap || LineMap->OutByteToPhysical.empty() || LineMap->PreprocessedSource.empty())
			{
				OutLine = Loc.Line;
				OutColumn = Loc.Column;
				return true;
			}
			std::uint32_t CurrentLine = 1;
			std::size_t Offset = 0;
			const std::string_view Pre = LineMap->PreprocessedSource;
			while (Offset < Pre.size() && CurrentLine < Loc.Line)
			{
				if (Pre[Offset] == '\n')
				{
					++CurrentLine;
				}
				++Offset;
			}
			if (CurrentLine != Loc.Line)
			{
				return false;
			}
			const std::size_t TargetOffset = Offset + static_cast<std::size_t>(Loc.Column - 1);
			if (TargetOffset >= LineMap->OutByteToPhysical.size())
			{
				return false;
			}
			const auto& Mapped = LineMap->OutByteToPhysical[TargetOffset];
			if (Mapped.Line == 0 || Mapped.Column == 0)
			{
				return false;
			}
			OutLine = Mapped.Line;
			OutColumn = Mapped.Column;
			return true;
		}

		inline std::string LeafTypeName(std::string_view TypeName)
		{
			std::string Clean = StripOuterConstQualifiers(TypeName);
			const std::size_t Angle = Clean.find('<');
			if (Angle != std::string::npos)
			{
				Clean.erase(Angle);
			}
			const std::size_t Sep = Clean.find_last_of(".:");
			if (Sep != std::string::npos)
			{
				Clean.erase(0, Sep + 1);
			}
			return TrimSpaces(Clean);
		}

		inline const VeroScript::FStructDecl* FindStructByName(
		    const VeroScript::FProgram& Program,
		    const std::string_view TypeName)
		{
			const std::string Clean = StripOuterConstQualifiers(TypeName);
			if (Clean.empty() || IsReferenceTypeSpelling(Clean))
			{
				return nullptr;
			}
			const std::string Leaf = LeafTypeName(Clean);
			const VeroScript::FStructDecl* Match = nullptr;
			for (const auto& Struct : Program.Structs)
			{
				if (Struct.Name == Clean || LeafTypeName(Struct.Name) == Leaf)
				{
					if (Match && Match != &Struct)
					{
						return nullptr; // Ambiguous -> conservative skip
					}
					Match = &Struct;
				}
			}
			return Match;
		}

		inline const VeroScript::FClassDecl* FindClassByName(
		    const VeroScript::FProgram& Program,
		    const std::string_view TypeName)
		{
			const std::string Clean = StripOuterConstQualifiers(TypeName);
			if (Clean.empty() || IsReferenceTypeSpelling(Clean))
			{
				return nullptr;
			}
			const std::string Leaf = LeafTypeName(Clean);
			const VeroScript::FClassDecl* Match = nullptr;
			for (const auto& Class : Program.Classes)
			{
				if (Class.Name == Clean || LeafTypeName(Class.Name) == Leaf)
				{
					if (Match && Match != &Class)
					{
						return nullptr;
					}
					Match = &Class;
				}
			}
			return Match;
		}

		inline bool HasObservableDestructorOrAssign(
		    const VeroScript::FProgram& Program,
		    const VeroScript::FStructDecl& Struct,
		    std::unordered_set<std::string>& Visited)
		{
			if (!Visited.insert(Struct.Name).second)
			{
				return true; // Cycle -> conservative
			}
			if (Struct.Destructor != nullptr)
			{
				return true;
			}
			for (const auto& Method : Struct.Methods)
			{
				if (Method.Name == "operator=" || Method.Name == "=")
				{
					return true;
				}
			}
			if (!Struct.BaseTypeName.empty())
			{
				const auto* Base = FindStructByName(Program, Struct.BaseTypeName);
				if (!Base || HasObservableDestructorOrAssign(Program, *Base, Visited))
				{
					return true;
				}
			}
			for (const auto& Field : Struct.Fields)
			{
				if (Field.bIsStatic)
				{
					continue;
				}
				if (const auto* FieldStruct = FindStructByName(Program, Field.TypeName))
				{
					if (HasObservableDestructorOrAssign(Program, *FieldStruct, Visited))
					{
						return true;
					}
				}
			}
			return false;
		}

		inline bool StructHasPlainField(
		    const VeroScript::FProgram& Program,
		    const VeroScript::FStructDecl& Struct,
		    const std::string_view FieldName,
		    std::string& OutFieldType)
		{
			for (const auto& Method : Struct.Methods)
			{
				if (Method.Name == FieldName || Method.Name == ("set_" + std::string(FieldName)))
				{
					return false; // Possible setter/method -> skip
				}
			}
			for (const auto& Field : Struct.Fields)
			{
				if (!Field.bIsStatic && Field.Name == FieldName)
				{
					if (Field.bIsConst)
					{
						return false;
					}
					OutFieldType = Field.TypeName;
					return true;
				}
			}
			if (!Struct.BaseTypeName.empty())
			{
				if (const auto* Base = FindStructByName(Program, Struct.BaseTypeName))
				{
					return StructHasPlainField(Program, *Base, FieldName, OutFieldType);
				}
			}
			return false;
		}

		inline bool TypeHasField(
		    const VeroScript::FProgram& Program,
		    const std::string_view PayloadTypeName,
		    const std::string_view FieldName,
		    std::unordered_set<std::string>& Visited)
		{
			const std::string Clean = StripOuterConstQualifiers(PayloadTypeName);
			if (Clean.empty() || !Visited.insert(Clean).second)
			{
				return false;
			}
			if (const auto* Struct = FindStructByName(Program, Clean))
			{
				for (const auto& Field : Struct->Fields)
				{
					if (!Field.bIsStatic && Field.Name == FieldName)
					{
						return true;
					}
				}
				if (!Struct->BaseTypeName.empty())
				{
					return TypeHasField(Program, Struct->BaseTypeName, FieldName, Visited);
				}
			}
			if (const auto* Class = FindClassByName(Program, Clean))
			{
				for (const auto& Field : Class->Fields)
				{
					if (!Field.bIsStatic && Field.Name == FieldName)
					{
						return true;
					}
				}
				for (const auto& BaseName : Class->BaseTypeNames)
				{
					if (TypeHasField(Program, BaseName, FieldName, Visited))
					{
						return true;
					}
				}
			}
			return false;
		}

		inline bool IsEqualityOp(const VeroScript::EBinaryOp Op)
		{
			return Op == VeroScript::EBinaryOp::Equal || Op == VeroScript::EBinaryOp::NotEqual;
		}

		inline bool IsRelationalOp(const VeroScript::EBinaryOp Op)
		{
			return Op == VeroScript::EBinaryOp::Less || Op == VeroScript::EBinaryOp::LessEqual ||
			       Op == VeroScript::EBinaryOp::Greater || Op == VeroScript::EBinaryOp::GreaterEqual;
		}

		inline const char* BinaryOpText(const VeroScript::EBinaryOp Op)
		{
			switch (Op)
			{
			case VeroScript::EBinaryOp::Equal: return "==";
			case VeroScript::EBinaryOp::NotEqual: return "!=";
			case VeroScript::EBinaryOp::Less: return "<";
			case VeroScript::EBinaryOp::LessEqual: return "<=";
			case VeroScript::EBinaryOp::Greater: return ">";
			case VeroScript::EBinaryOp::GreaterEqual: return ">=";
			default: return "";
			}
		}

		inline bool VerifyOperatorTokenAt(
		    const std::string_view Source,
		    const std::size_t Offset,
		    const std::string_view ExpectedOp)
		{
			if (ExpectedOp.empty() || Offset + ExpectedOp.size() > Source.size())
			{
				return false;
			}
			if (Source.substr(Offset, ExpectedOp.size()) != ExpectedOp)
			{
				return false;
			}
			// Guard against matching `<` inside `<=` or `<<`, or `=` inside `==`.
			if (ExpectedOp == "<" && Offset + 1 < Source.size() && (Source[Offset + 1] == '=' || Source[Offset + 1] == '<'))
			{
				return false;
			}
			if (ExpectedOp == ">" && Offset + 1 < Source.size() && (Source[Offset + 1] == '=' || Source[Offset + 1] == '>'))
			{
				return false;
			}
			return true;
		}

		inline bool AreOperatorsAtSameParenLevel(
		    const std::string_view Source,
		    const std::size_t OffsetA,
		    const std::size_t LenA,
		    const std::size_t OffsetB,
		    const std::size_t LenB)
		{
			const std::size_t FirstEnd = OffsetA < OffsetB ? (OffsetA + LenA) : (OffsetB + LenB);
			const std::size_t SecondStart = OffsetA < OffsetB ? OffsetB : OffsetA;
			if (FirstEnd > SecondStart || SecondStart > Source.size())
			{
				return false;
			}
			const std::string_view Between = Source.substr(FirstEnd, SecondStart - FirstEnd);
			VeroScriptLexer Lexer(Between);
			const auto& Tokens = Lexer.Tokenize();
			int Depth = 0;
			for (const auto& Token : Tokens)
			{
				if (Token.Kind != ETokenKind::Symbol)
				{
					continue;
				}
				if (Token.Lexeme == "(" || Token.Lexeme == "[" || Token.Lexeme == "{")
				{
					++Depth;
				}
				else if (Token.Lexeme == ")" || Token.Lexeme == "]" || Token.Lexeme == "}")
				{
					--Depth;
					if (Depth < 0)
					{
						return false;
					}
				}
			}
			return Depth == 0;
		}

		inline void CollectLocalTypesInBlock(
		    const VeroScript::FBlockStmt& Block,
		    std::unordered_map<std::string, std::string>& OutVarTypes)
		{
			VeroScript::VisitBlockNodes(
			    Block,
			    [](const VeroScript::FExpr&) {},
			    [&](const VeroScript::FStmt& Stmt)
			    {
				    if (Stmt.Kind == VeroScript::EStmtKind::VarDecl)
				    {
					    const auto& Var = static_cast<const VeroScript::FVarDeclStmt&>(Stmt);
					    if (!Var.Name.empty() && !Var.TypeName.empty())
					    {
						    OutVarTypes[Var.Name] = Var.TypeName;
					    }
				    }
			    });
		}

		inline std::string InferSimpleExprType(
		    const VeroScript::FProgram& Program,
		    const VeroScript::FExpr& Expr,
		    const std::unordered_map<std::string, std::string>& ScopeTypes,
		    bool& OutIsTemporary)
		{
			OutIsTemporary = false;
			if (Expr.Kind == VeroScript::EExprKind::Identifier)
			{
				const auto& Ident = static_cast<const VeroScript::FIdentifierExpr&>(Expr);
				const auto It = ScopeTypes.find(Ident.Name);
				if (It != ScopeTypes.end())
				{
					return It->second;
				}
				for (const auto& Stmt : Program.TopLevelStatements)
				{
					if (Stmt && Stmt->Kind == VeroScript::EStmtKind::VarDecl)
					{
						const auto& Global = static_cast<const VeroScript::FVarDeclStmt&>(*Stmt);
						if (Global.Name == Ident.Name && !Global.TypeName.empty())
						{
							return Global.TypeName;
						}
					}
				}
				return {};
			}
			if (Expr.Kind == VeroScript::EExprKind::Call)
			{
				const auto& Call = static_cast<const VeroScript::FCallExpr&>(Expr);
				if (Call.CalleeExpr || Call.Callee.empty())
				{
					return {};
				}
				// Direct struct constructor call: `Point{1, 2}` / `Point(1, 2)`
				if (const auto* Struct = FindStructByName(Program, Call.Callee))
				{
					OutIsTemporary = true;
					return Struct->Name;
				}
				// Free function call: `make()`
				std::string ReturnType;
				bool bFound = false;
				for (const auto& Func : Program.Functions)
				{
					if (Func.Name == Call.Callee || LeafTypeName(Func.Name) == Call.Callee)
					{
						if (Func.ReturnType.empty() || Func.ReturnType == "auto" ||
						    Func.ReturnType.find("decltype") != std::string::npos ||
						    IsReferenceTypeSpelling(Func.ReturnType))
						{
							return {}; // Conservative: ref or deduced return -> skip
						}
						if (bFound && ReturnType != Func.ReturnType)
						{
							return {}; // Overloaded with different return types -> skip
						}
						ReturnType = Func.ReturnType;
						bFound = true;
					}
				}
				if (bFound)
				{
					OutIsTemporary = true;
					return ReturnType;
				}
				return {};
			}
			if (Expr.Kind == VeroScript::EExprKind::MethodCall)
			{
				const auto& MethodCall = static_cast<const VeroScript::FMethodCallExpr&>(Expr);
				if (!MethodCall.Object)
				{
					return {};
				}
				bool bRecvTemp = false;
				const std::string RecvType = InferSimpleExprType(Program, *MethodCall.Object, ScopeTypes, bRecvTemp);
				if (RecvType.empty())
				{
					return {};
				}
				// `optional<T>::value()` / `optional<T>::value_or(...)` returns a value copy of T.
				std::string OptInner;
				if ((MethodCall.Method == "value" || MethodCall.Method == "value_or") &&
				    ExtractTemplateSingleArg(RecvType, "optional", OptInner))
				{
					OutIsTemporary = true;
					return OptInner;
				}
				// Script method on struct or class
				const auto CheckMethods = [&](const std::vector<VeroScript::FMethodDecl>& Methods) -> std::string
				{
					std::string Ret;
					bool bFound = false;
					for (const auto& M : Methods)
					{
						if (M.Name == MethodCall.Method)
						{
							if (M.ReturnType.empty() || M.ReturnType == "auto" ||
							    M.ReturnType.find("decltype") != std::string::npos ||
							    IsReferenceTypeSpelling(M.ReturnType))
							{
								return {};
							}
							if (bFound && Ret != M.ReturnType)
							{
								return {};
							}
							Ret = M.ReturnType;
							bFound = true;
						}
					}
					if (bFound)
					{
						OutIsTemporary = true;
						return Ret;
					}
					return {};
				};
				if (const auto* Struct = FindStructByName(Program, RecvType))
				{
					return CheckMethods(Struct->Methods);
				}
				if (const auto* Class = FindClassByName(Program, RecvType))
				{
					return CheckMethods(Class->Methods);
				}
				return {};
			}
			return {};
		}

		inline void AppendW3LexicalFallback(
		    const std::string_view Source,
		    const std::string_view FallbackFileLabel,
		    std::set<std::pair<std::uint32_t, std::uint32_t>>& EmittedW3,
		    FAnalyzeResult& Result)
		{
			VeroScriptLexer Lexer(Source, FallbackFileLabel);
			const auto& Tokens = Lexer.Tokenize();
			// Track same-expression-level equality and relational operators at each paren/bracket/brace depth.
			struct FLevelState
			{
				bool bHasEq = false;
				bool bHasRel = false;
				std::string EqText;
				std::string RelText;
				std::uint32_t EqLine = 0;
				std::uint32_t EqCol = 0;
				bool bEmitted = false;
			};
			std::vector<FLevelState> Stack(1);
			auto ResetTop = [&]()
			{
				Stack.back() = FLevelState{};
			};
			for (std::size_t I = 0; I < Tokens.size(); ++I)
			{
				const auto& Tok = Tokens[I];
				if (Tok.Kind == ETokenKind::EndOfFile) break;
				if (Tok.Kind != ETokenKind::Symbol) continue;
				const std::string_view Lex = Tok.Lexeme;
				if (Lex == "(" || Lex == "[" || Lex == "{")
				{
					Stack.emplace_back();
					continue;
				}
				if (Lex == ")" || Lex == "]" || Lex == "}")
				{
					if (Stack.size() > 1) Stack.pop_back();
					continue;
				}
				if (Lex == ";" || Lex == "," || Lex == "&&" || Lex == "||" || Lex == "?" || Lex == ":" || Lex == "=")
				{
					ResetTop();
					continue;
				}
				auto& Top = Stack.back();
				if (Lex == "==" || Lex == "!=")
				{
					Top.bHasEq = true;
					Top.EqText = std::string(Lex);
					Top.EqLine = Tok.Location.Line;
					Top.EqCol = Tok.Location.Column;
				}
				else if (Lex == "<" || Lex == "<=" || Lex == ">" || Lex == ">=")
				{
					// Skip obvious template argument angle brackets (`Type<T>`).
					if ((Lex == "<" || Lex == ">") && I > 0 && Tokens[I - 1].Kind == ETokenKind::Keyword &&
					    Tokens[I - 1].Lexeme == "template")
					{
						continue;
					}
					Top.bHasRel = true;
					Top.RelText = std::string(Lex);
				}
				if (Top.bHasEq && Top.bHasRel && !Top.bEmitted &&
				    EmittedW3.insert({Top.EqLine, Top.EqCol}).second)
				{
					Top.bEmitted = true;
					FDiagnostic Hint;
					Hint.Severity = EDiagnosticSeverity::Hint;
					Hint.Code = "tooling.hint.mixed_equality_relational_grouping";
					Hint.MessageArgs = {Top.RelText, Top.EqText, Top.RelText, Top.EqText};
					Hint.Message = Locale::FormatDiagnosticMessage(
					    Hint.Code,
					    Hint.MessageArgs,
					    "mixing '" + Top.RelText + "' and '" + Top.EqText +
					        "' without parentheses groups '" + Top.RelText +
					        "' tighter than '" + Top.EqText +
					        "'; add parentheses to make the intended grouping explicit");
					Hint.FileLabel = std::string(FallbackFileLabel);
					Hint.Range = {Top.EqLine, Top.EqCol, Top.EqLine, Top.EqCol + static_cast<std::uint32_t>(Top.EqText.size())};
					Hint.bPhysicalLocation = true;
					Result.Diagnostics.push_back(std::move(Hint));
				}
			}
		}

		inline void AppendEditingHints(
		    const VeroScript::FCompileResult& CompileResult,
		    const std::string_view Source,
		    const std::string_view FallbackFileLabel,
		    FAnalyzeResult& Result)
		{
			if (Source.empty())
			{
				return;
			}
			Locale::InitializeModuleFromEnvironment("VeroScriptTooling");
			std::set<std::pair<std::uint32_t, std::uint32_t>> EmittedW1;
			std::set<std::pair<std::uint32_t, std::uint32_t>> EmittedW2;
			std::set<std::pair<std::uint32_t, std::uint32_t>> EmittedW3;
			if (!CompileResult.PreparedProgram)
			{
				if (!CompileResult.bSuccess)
				{
					AppendW3LexicalFallback(Source, FallbackFileLabel, EmittedW3, Result);
				}
				return;
			}

			const VeroScript::FProgram& Program = CompileResult.PreparedProgram->GetProgram();
			const VeroScript::FPreprocessLineMap* EntryLineMap = nullptr;
			if (!FallbackFileLabel.empty())
			{
				const auto It = CompileResult.PreprocessLineMaps.find(
				    PathUtil::IdentityKey(std::string(FallbackFileLabel)));
				if (It != CompileResult.PreprocessLineMaps.end())
				{
					EntryLineMap = &It->second;
				}
			}

			const FLineOffsets Offsets(Source);

			const std::string EntryPathKey = FallbackFileLabel.empty()
			    ? std::string{}
			    : PathUtil::IdentityKey(std::string(FallbackFileLabel));
			std::unordered_map<std::string, bool> EntryModuleMatchCache;
			const auto IsCachedEntryModule = [&](const std::string_view ModPath) -> bool
			{
				if (ModPath.empty() || EntryPathKey.empty())
				{
					return true;
				}
				if (ModPath == FallbackFileLabel)
				{
					return true;
				}
				std::string ModKey(ModPath);
				const auto It = EntryModuleMatchCache.find(ModKey);
				if (It != EntryModuleMatchCache.end())
				{
					return It->second;
				}
				const bool bMatch = PathUtil::IdentityKey(ModKey) == EntryPathKey;
				EntryModuleMatchCache.emplace(std::move(ModKey), bMatch);
				return bMatch;
			};

			// Collect lines that already have compiler errors (for W2 suggestion & W1 suppression).
			std::unordered_set<std::uint32_t> ErrorLines;
			for (const auto& Diag : Result.Diagnostics)
			{
				if (Diag.Severity == EDiagnosticSeverity::Error &&
				    (Diag.FileLabel.empty() || IsCachedEntryModule(Diag.FileLabel)))
				{
					ErrorLines.insert(Diag.Range.StartLine);
				}
			}

			const auto AnalyzeExpr = [&](const VeroScript::FExpr& Expr,
			                             const std::unordered_map<std::string, std::string>& ScopeTypes)
			{
				// ---- W3: Same-level unparenthesized equality + relational mixing ----
				if (Expr.Kind == VeroScript::EExprKind::Binary)
				{
					const auto& Bin = static_cast<const VeroScript::FBinaryExpr&>(Expr);
					if (IsEqualityOp(Bin.Op))
					{
						const VeroScript::FBinaryExpr* RelChild = nullptr;
						if (Bin.Left && Bin.Left->Kind == VeroScript::EExprKind::Binary)
						{
							const auto& LeftBin = static_cast<const VeroScript::FBinaryExpr&>(*Bin.Left);
							if (IsRelationalOp(LeftBin.Op))
							{
								RelChild = &LeftBin;
							}
						}
						if (!RelChild && Bin.Right && Bin.Right->Kind == VeroScript::EExprKind::Binary)
						{
							const auto& RightBin = static_cast<const VeroScript::FBinaryExpr&>(*Bin.Right);
							if (IsRelationalOp(RightBin.Op))
							{
								RelChild = &RightBin;
							}
						}
						if (RelChild)
						{
							std::uint32_t EqLine = 0, EqCol = 0;
							std::uint32_t RelLine = 0, RelCol = 0;
							std::size_t EqOff = 0, RelOff = 0;
							const std::string_view EqText = BinaryOpText(Bin.Op);
							const std::string_view RelText = BinaryOpText(RelChild->Op);
							if (MapLocationToPhysical(Bin.Location, EntryLineMap, EqLine, EqCol) &&
							    MapLocationToPhysical(RelChild->Location, EntryLineMap, RelLine, RelCol) &&
							    Offsets.LineColumnToOffset(EqLine, EqCol, EqOff) &&
							    Offsets.LineColumnToOffset(RelLine, RelCol, RelOff) &&
							    VerifyOperatorTokenAt(Source, EqOff, EqText) &&
							    VerifyOperatorTokenAt(Source, RelOff, RelText) &&
							    AreOperatorsAtSameParenLevel(Source, EqOff, EqText.size(), RelOff, RelText.size()) &&
							    EmittedW3.insert({EqLine, EqCol}).second)
							{
								FDiagnostic Hint;
								Hint.Severity = EDiagnosticSeverity::Hint;
								Hint.Code = "tooling.hint.mixed_equality_relational_grouping";
								Hint.MessageArgs = {
								    std::string(RelText),
								    std::string(EqText),
								    std::string(RelText),
								    std::string(EqText)};
								Hint.Message = Locale::FormatDiagnosticMessage(
								    Hint.Code,
								    Hint.MessageArgs,
								    "mixing '" + std::string(RelText) + "' and '" + std::string(EqText) +
								        "' without parentheses groups '" + std::string(RelText) +
								        "' tighter than '" + std::string(EqText) +
								        "'; add parentheses to make the intended grouping explicit");
								Hint.FileLabel = std::string(FallbackFileLabel);
								Hint.Range = {EqLine, EqCol, EqLine, EqCol + static_cast<std::uint32_t>(EqText.size())};
								Hint.bPhysicalLocation = true;
								Result.Diagnostics.push_back(std::move(Hint));
							}
						}
					}
				}

				// ---- W1: Temporary value struct field simple assignment ----
				if (CompileResult.bSuccess && Expr.Kind == VeroScript::EExprKind::Assign)
				{
					const auto& Assign = static_cast<const VeroScript::FAssignExpr&>(Expr);
					if (!Assign.bIsCompound && Assign.Target &&
					    Assign.Target->Kind == VeroScript::EExprKind::MemberAccess)
					{
						// Peel dot-access chain back to root expression.
						std::vector<std::string> Chain;
						const VeroScript::FExpr* Cursor = Assign.Target.get();
						bool bAllDot = true;
						while (Cursor && Cursor->Kind == VeroScript::EExprKind::MemberAccess)
						{
							const auto& MA = static_cast<const VeroScript::FMemberAccessExpr&>(*Cursor);
							if (MA.Separator != VeroScript::EMemberAccessSeparator::Dot)
							{
								bAllDot = false;
								break;
							}
							Chain.push_back(MA.Member);
							Cursor = MA.Object.get();
						}
						if (bAllDot && Cursor && !Chain.empty())
						{
							bool bRootTemp = false;
							const std::string RootType = InferSimpleExprType(Program, *Cursor, ScopeTypes, bRootTemp);
							if (bRootTemp && !RootType.empty() && !IsReferenceTypeSpelling(RootType))
							{
								std::string DummyPayload, DummyKind;
								if (!IsSharedOrHandleWrapperType(RootType, DummyPayload, DummyKind) &&
								    !FindClassByName(Program, RootType))
								{
									const VeroScript::FStructDecl* CurrentStruct = FindStructByName(Program, RootType);
									std::string FinalFieldType;
									bool bValidChain = (CurrentStruct != nullptr);
									for (std::size_t RevIdx = Chain.size(); bValidChain && RevIdx > 0; --RevIdx)
									{
										const std::string& FieldName = Chain[RevIdx - 1];
										std::unordered_set<std::string> Visited;
										if (HasObservableDestructorOrAssign(Program, *CurrentStruct, Visited))
										{
											bValidChain = false;
											break;
										}
										std::string NextFieldType;
										if (!StructHasPlainField(Program, *CurrentStruct, FieldName, NextFieldType))
										{
											bValidChain = false;
											break;
										}
										if (RevIdx > 1)
										{
											if (IsReferenceTypeSpelling(NextFieldType) ||
											    IsSharedOrHandleWrapperType(NextFieldType, DummyPayload, DummyKind) ||
											    FindClassByName(Program, NextFieldType))
											{
												bValidChain = false;
												break;
											}
											CurrentStruct = FindStructByName(Program, NextFieldType);
											if (!CurrentStruct)
											{
												bValidChain = false;
												break;
											}
										}
										else
										{
											FinalFieldType = NextFieldType;
											if (const auto* FieldStruct = FindStructByName(Program, FinalFieldType))
											{
												std::unordered_set<std::string> FieldVisited;
												if (HasObservableDestructorOrAssign(Program, *FieldStruct, FieldVisited))
												{
													bValidChain = false;
												}
											}
										}
									}
									if (bValidChain && CurrentStruct)
									{
										std::uint32_t Line = 0, Col = 0;
										if (MapLocationToPhysical(Assign.Location, EntryLineMap, Line, Col) &&
										    ErrorLines.find(Line) == ErrorLines.end())
										{
											const std::string_view LineStr = Offsets.LineText(Source, Line);
											const std::string DotField = "." + Chain.front();
											const std::size_t DotPos = LineStr.find(DotField);
											if (DotPos != std::string_view::npos &&
											    LineStr.find('=', DotPos + DotField.size()) != std::string_view::npos &&
											    EmittedW1.insert({Line, Col}).second)
											{
												FDiagnostic Hint;
												Hint.Severity = EDiagnosticSeverity::Hint;
												Hint.Code = "tooling.hint.temporary_field_write";
												Hint.MessageArgs = {Chain.front(), LeafTypeName(CurrentStruct->Name)};
												Hint.Message = Locale::FormatDiagnosticMessage(
												    Hint.Code,
												    Hint.MessageArgs,
												    "assigning to field '" + Chain.front() + "' of a temporary '" +
												        LeafTypeName(CurrentStruct->Name) +
												        "' value modifies a discarded copy; save the value to a variable, modify it, and write it back if needed");
												Hint.FileLabel = std::string(FallbackFileLabel);
												Hint.Range = {Line, Col, Line, Col + 1};
												Hint.bPhysicalLocation = true;
												Result.Diagnostics.push_back(std::move(Hint));
											}
										}
									}
								}
							}
						}
					}
				}

				// ---- W2 Part 2: Wrapper invalid field access suggestion ----
				if (!CompileResult.bSuccess && Expr.Kind == VeroScript::EExprKind::MemberAccess)
				{
					const auto& MA = static_cast<const VeroScript::FMemberAccessExpr&>(Expr);
					if (MA.Separator == VeroScript::EMemberAccessSeparator::Dot && MA.Object &&
					    !MA.Member.empty() && MA.Member != "value" && MA.Member != "get")
					{
						std::uint32_t Line = 0, Col = 0;
						if (MapLocationToPhysical(MA.Location, EntryLineMap, Line, Col) &&
						    ErrorLines.find(Line) != ErrorLines.end())
						{
							bool bTemp = false;
							const std::string RecvType = InferSimpleExprType(Program, *MA.Object, ScopeTypes, bTemp);
							std::string PayloadType, WrapperKind;
							if (!RecvType.empty() && IsSharedOrHandleWrapperType(RecvType, PayloadType, WrapperKind))
							{
								std::unordered_set<std::string> Visited;
								if (TypeHasField(Program, PayloadType, MA.Member, Visited) &&
								    EmittedW2.insert({Line, Col}).second)
								{
									FDiagnostic Hint;
									Hint.Severity = EDiagnosticSeverity::Hint;
									Hint.Code = "tooling.hint.wrapper_field_access";
									Hint.MessageArgs = {MA.Member, StripOuterConstQualifiers(PayloadType), StripOuterConstQualifiers(RecvType)};
									Hint.Message = Locale::FormatDiagnosticMessage(
									    Hint.Code,
									    Hint.MessageArgs,
									    "'" + MA.Member + "' is a field on payload type '" +
									        StripOuterConstQualifiers(PayloadType) + "', not on '" +
									        StripOuterConstQualifiers(RecvType) + "'; use '.value." + MA.Member +
									        "' or '.get()." + MA.Member + "' to access it");
									Hint.FileLabel = std::string(FallbackFileLabel);
									Hint.Range = {Line, Col, Line, Col + static_cast<std::uint32_t>(MA.Member.size())};
									Hint.bPhysicalLocation = true;
									Result.Diagnostics.push_back(std::move(Hint));
								}
							}
						}
					}
				}
			};

			const auto AnalyzeBlock = [&](const VeroScript::FBlockStmt& Block,
			                              const std::unordered_map<std::string, std::string>& BaseTypes)
			{
				std::unordered_map<std::string, std::string> ScopeTypes = BaseTypes;
				CollectLocalTypesInBlock(Block, ScopeTypes);
				VeroScript::VisitBlockNodes(
				    Block,
				    [&](const VeroScript::FExpr& E) { AnalyzeExpr(E, ScopeTypes); },
				    [](const VeroScript::FStmt&) {});
			};

			for (const auto& Func : Program.Functions)
			{
				if (!Func.Body || !IsCachedEntryModule(Func.ModulePath))
				{
					continue;
				}
				std::unordered_map<std::string, std::string> BaseTypes;
				for (const auto& P : Func.Parameters)
				{
					BaseTypes[P.Name] = P.TypeName;
				}
				AnalyzeBlock(*Func.Body, BaseTypes);
			}

			for (const auto& Struct : Program.Structs)
			{
				if (!IsCachedEntryModule(Struct.ModulePath))
				{
					continue;
				}
				std::unordered_map<std::string, std::string> FieldTypes;
				for (const auto& F : Struct.Fields)
				{
					FieldTypes[F.Name] = F.TypeName;
				}
				for (const auto& M : Struct.Methods)
				{
					if (!M.Body)
					{
						continue;
					}
					auto BaseTypes = FieldTypes;
					for (const auto& P : M.Parameters)
					{
						BaseTypes[P.Name] = P.TypeName;
					}
					AnalyzeBlock(*M.Body, BaseTypes);
				}
			}

			for (const auto& Class : Program.Classes)
			{
				if (!IsCachedEntryModule(Class.ModulePath))
				{
					continue;
				}
				std::unordered_map<std::string, std::string> FieldTypes;
				for (const auto& F : Class.Fields)
				{
					FieldTypes[F.Name] = F.TypeName;
				}
				for (const auto& M : Class.Methods)
				{
					if (!M.Body)
					{
						continue;
					}
					auto BaseTypes = FieldTypes;
					for (const auto& P : M.Parameters)
					{
						BaseTypes[P.Name] = P.TypeName;
					}
					AnalyzeBlock(*M.Body, BaseTypes);
				}
			}

			if (!CompileResult.bSuccess && EmittedW3.empty())
			{
				AppendW3LexicalFallback(Source, FallbackFileLabel, EmittedW3, Result);
			}
		}
	}
}
