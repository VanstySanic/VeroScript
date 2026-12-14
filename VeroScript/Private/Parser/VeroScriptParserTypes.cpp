// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptParser.h"
#include "Compiler/VeroScriptCompilerStackGuard.h"
#include "VeroScriptParserLookup.h"

#include "VeroScriptAnalysisControl.h"

#include "VeroScriptAst.h"
#include "VeroScriptDiagnostics.h"
#include "VeroScriptLexer.h"
#include "VeroScriptParserDetail.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptStandardLibrary.h"
#include "TypeSupport/VeroScriptTypeMemberBinding.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <limits>
#include <string>

namespace VeroScript
{
	namespace
	{
		template <typename TDeclarations, typename TIndex>
		const typename TDeclarations::value_type* FindVisibleTypeDeclaration(
		    const TDeclarations& Declarations, const TIndex& Index, const std::string& Name,
		    const std::string_view FileLabel, const std::unordered_set<std::string>& VisibleModulePaths)
		{
			const auto Found = Index.find(Name);
			if (Found == Index.end()) return nullptr;
			for (const auto Position : Found->second)
			{
				const auto& Declaration = Declarations[Position];
				if (ParserDetail::IsDeclVisible(Declaration.ModulePath, Declaration.bExported,
				        FileLabel, &VisibleModulePaths))
				{
					return &Declaration;
				}
			}
			return nullptr;
		}
	}

	std::string VeroScriptParser::ParseReturnTypeName()
	{
		const bool bLeadingConst = Check(ETokenKind::Keyword) && Peek().Lexeme == "const";
		if (bLeadingConst)
		{
			Advance();
		}
		// Outlines contain `ref T`; ordinary source returns retain the `T&` grammar.
		const bool bCanonicalRef = bCanonicalTypeFragment && MatchOptionalRef();
		std::string TypeName = ParseTypeName();
		if (bHasError || TypeName.empty())
		{
			return {};
		}
		bool bSlotConst = false;
		FinalizeParsedDeclQualifiers(TypeName, bSlotConst, bLeadingConst, bCanonicalRef, false);
		const bool bRef = bCanonicalRef || MatchSymbol("&");
		if (bRef)
		{
			if (TypeName == "void" || TypeName == "const void")
			{
				ReportErrorAt(Previous(), "void reference return type is invalid");
				return {};
			}
			return bSlotConst ? "const ref " + TypeName : "ref " + TypeName;
		}
		// Outermost slot const on a by-value return is stripped; leading object-level
		// `const` (`const C`) is preserved and normalized by the compiler for value types.
		return TypeName;
	}

	std::string VeroScriptParser::ParseReturnTypeSpec(
	    FPlaceholderSpec& OutPlaceholder,
	    const bool bAllowAutoPlaceholder,
	    const bool bAllowDecltypeAuto)
	{
		OutPlaceholder = {};
		const std::size_t Begin = Current;
		const FSourceLocation StartLoc = Peek().Location;

		// Check `decltype(auto)` standalone placeholder (no leading/trailing const or `&`).
		const bool bLeadingConst = Check(ETokenKind::Keyword) && Peek().Lexeme == "const";
		if (!bLeadingConst && LooksLikeDecltypeTypeAt(Current) &&
		    Current + 3 < Tokens.size() &&
		    Tokens[Current + 2].Kind == ETokenKind::Keyword && Tokens[Current + 2].Lexeme == "auto" &&
		    Tokens[Current + 3].Lexeme == ")")
		{
			std::string Result = ParseDecltypeTypeName(bAllowDecltypeAuto, &OutPlaceholder);
			if (bHasError)
			{
				return {};
			}
			if ((Check(ETokenKind::Keyword) && Peek().Lexeme == "const") || CheckSymbol("&"))
			{
				ReportErrorAt(Peek(), "'decltype(auto)' cannot be combined with 'const' or '&'");
				return {};
			}
			return Result;
		}
		if (bLeadingConst && Current + 4 < Tokens.size() &&
		    LooksLikeDecltypeTypeAt(Current + 1) &&
		    Tokens[Current + 3].Kind == ETokenKind::Keyword && Tokens[Current + 3].Lexeme == "auto" &&
		    Tokens[Current + 4].Lexeme == ")")
		{
			ReportErrorAt(Peek(), "'decltype(auto)' cannot be combined with 'const' or '&'");
			return {};
		}

		// Check `auto` return placeholder variants:
		// `auto`, `const auto`, `auto const`, `const auto const`,
		// `auto&`, `const auto&`, `auto const&`, `const auto const&`.
		const std::size_t AutoIndex = bLeadingConst ? (Current + 1) : Current;
		if (AutoIndex < Tokens.size() &&
		    Tokens[AutoIndex].Kind == ETokenKind::Keyword &&
		    Tokens[AutoIndex].Lexeme == "auto")
		{
			if (bLeadingConst)
			{
				Advance();
			}
			const FSourceLocation AutoLoc = Peek().Location;
			Advance(); // consume `auto`
			bool bTrailingConst = false;
			if (Check(ETokenKind::Keyword) && Peek().Lexeme == "const")
			{
				bTrailingConst = true;
				Advance();
			}
			const bool bIsRef = MatchSymbol("&");
			if (!bAllowAutoPlaceholder)
			{
				ReportErrorAt(AutoLoc, "function return type cannot be 'auto'; use an explicit type");
				return {};
			}
			OutPlaceholder.Kind = EPlaceholderKind::Auto;
			OutPlaceholder.bLeadingConst = bLeadingConst;
			OutPlaceholder.bTrailingConst = bTrailingConst;
			OutPlaceholder.bIsRef = bIsRef;
			OutPlaceholder.Location = StartLoc;
			if (!SourceText.empty() && Current > Begin)
			{
				OutPlaceholder.SourceRange = CaptureSourceRange(Begin, Current);
			}
			std::string Base = bLeadingConst ? "const auto" : "auto";
			if (bIsRef)
			{
				return bTrailingConst ? ("const ref " + Base) : ("ref " + Base);
			}
			if (bTrailingConst)
			{
				return Base + " const";
			}
			return Base;
		}

		return ParseReturnTypeName();
	}

	bool VeroScriptParser::ParseOptionalTrailingReturnType(
	    FPlaceholderSpec& InOutPlaceholder,
	    std::string& InOutReturnType,
	    bool& OutHasTrailingReturn,
	    FSourceLocation& OutArrowLocation,
	    FSourceRange& OutTrailingRange,
	    const bool bAllowTrailingDecltypeAuto)
	{
		OutHasTrailingReturn = false;
		if (!CheckSymbol("->"))
		{
			return true;
		}
		OutArrowLocation = Peek().Location;
		if (InOutPlaceholder.Kind == EPlaceholderKind::None)
		{
			ReportErrorAt(Peek(), "trailing return type '->' requires leading 'auto' return type");
			return false;
		}
		if (InOutPlaceholder.Kind == EPlaceholderKind::DecltypeAuto)
		{
			ReportErrorAt(Peek(), "cannot combine 'decltype(auto)' with trailing return type '->'");
			return false;
		}
		if (InOutPlaceholder.bLeadingConst || InOutPlaceholder.bTrailingConst || InOutPlaceholder.bIsRef)
		{
			ReportErrorAt(Peek(), "trailing return type '->' requires unqualified leading 'auto'");
			return false;
		}
		Advance(); // consume `->`
		const std::size_t TypeBegin = Current;
		FPlaceholderSpec TrailingPlaceholder;
		std::string TrailingType = ParseReturnTypeSpec(
		    TrailingPlaceholder,
		    false /* `-> auto` is forbidden */,
		    bAllowTrailingDecltypeAuto);
		if (bHasError || TrailingType.empty())
		{
			if (!bHasError)
			{
				ReportErrorAt(Peek(), "expected explicit return type after '->'");
			}
			return false;
		}
		if (CheckSymbol("->"))
		{
			ReportErrorAt(Peek(), "duplicate trailing return type '->'");
			return false;
		}
		OutHasTrailingReturn = true;
		InOutReturnType = std::move(TrailingType);
		InOutPlaceholder = TrailingPlaceholder; // cleared for explicit type, or DecltypeAuto for lambda
		if (!SourceText.empty() && Current > TypeBegin)
		{
			OutTrailingRange = CaptureSourceRange(TypeBegin, Current);
		}
		return true;
	}

	bool VeroScriptParser::IsUserTypeName(const std::string_view Name, const std::size_t AliasDepth) const
	{
		// A dependent nested name is a valid type spelling before instantiation.
		const auto RootEnd = Name.find_first_of(".<");
		if (ActiveTypeParams.count(std::string(Name.substr(0, RootEnd)))) return true;
		if (Name == "variant" || Name == "std.variant" || Name == "std::variant") return true;
		// The current type is not added to Program until its body has been parsed.
		for (auto Frame = TypeFrames.rbegin(); Frame != TypeFrames.rend(); ++Frame)
		{
			if (Name == Frame->Name || Name == Frame->Scope.DisplayName || Name == Frame->Scope.SimpleName)
			{
				return true;
			}
		}
		for (auto ScopeIt = LocalTypeAliasScopes.rbegin();
		    ScopeIt != LocalTypeAliasScopes.rend();
		    ++ScopeIt)
		{
			if (ScopeIt->find(std::string(Name)) != ScopeIt->end())
			{
				return true;
			}
		}
		const auto CheckProgram = [&](const FProgram& TargetProgram) -> bool
		{
			const auto& Lookup = GetParsedTypeLookup(TargetProgram);
			const std::string Key(Name);
			for (auto Dot = Name.find('.'); Dot != std::string_view::npos; Dot = Name.find('.', Dot + 1))
			{
				const auto* Alias = FindVisibleTypeDeclaration(TargetProgram.TypeAliases, Lookup.AliasPrefixes,
				    Key.substr(0, Dot), FileLabel, VisibleModulePaths);
				if (!Alias || AliasDepth >= 32)
				{
					continue;
				}
				// An alias qualifier can name either a nested type or an ordinary
				// member. Only a declared type tail may enter constructor grammar.
				std::vector<FTypePathSegment> Segments;
				if (!ParseTypePath(Alias->TypeName, Segments))
				{
					continue;
				}
				std::string Target;
				for (const auto& Segment : Segments)
				{
					if (!Target.empty())
					{
						Target += '.';
					}
					Target += Segment.Name;
				}
				Target += Name.substr(Dot);
				if (IsUserTypeName(Target, AliasDepth + 1)) return true;
			}
			return FindVisibleTypeDeclaration(TargetProgram.Structs, Lookup.Structs, Key, FileLabel, VisibleModulePaths) || FindVisibleTypeDeclaration(TargetProgram.Classes, Lookup.Classes, Key, FileLabel, VisibleModulePaths) || FindVisibleTypeDeclaration(TargetProgram.Interfaces, Lookup.Interfaces, Key, FileLabel, VisibleModulePaths) || FindVisibleTypeDeclaration(TargetProgram.Enums, Lookup.Enums, Key, FileLabel, VisibleModulePaths) || FindVisibleTypeDeclaration(TargetProgram.TypeAliases, Lookup.Aliases, Key, FileLabel, VisibleModulePaths);
		};

		if (Program && CheckProgram(*Program))
		{
			return true;
		}
		if (ExternalTypeProgram && CheckProgram(*ExternalTypeProgram))
		{
			return true;
		}
		if (IsForwardTypeName(std::string(Name)))
		{
			return true;
		}
		if (Program)
		{
			const auto Separator = Name.rfind('.');
			if (Separator != std::string_view::npos &&
			    IsForwardTypeName(std::string(Name.substr(0, Separator))))
			{
				const std::string Owner(Name.substr(0, Separator));
				std::vector<std::string> Arguments;
				for (auto Frame = TypeFrames.rbegin(); Frame != TypeFrames.rend(); ++Frame)
				{
					if (Frame->Name == Owner)
					{
						Arguments = Frame->TemplateParameters.IsEmpty()
						    ? Frame->Parameters
						    : Frame->TemplateParameters.GetNames();
						break;
					}
				}
				const auto Binding = FindScopedTypeMember(Owner, Arguments, std::string(Name.substr(Separator + 1)));
				if (!Binding.Name.empty() || Binding.bAmbiguous)
				{
					return true;
				}
				const auto CheckOwner = [&](const FProgram& Target, const auto& Declarations,
				                            const ETypeMemberDeclarationKind Kind)
				{
					for (const auto Position : GetParsedTypeLookup(Target).Names(Kind, Owner))
					{
						const auto& Declaration = Declarations[Position];
						if (Declaration.Name == Name.substr(0, Separator))
						{
							// The concrete attempt above already queried this exact
							// owner/member/context; only a different symbolic schema can help.
							if (TemplateParameterNames(Declaration) == Arguments)
							{
								continue;
							}
							const auto Symbolic = FindScopedTypeMember(Declaration.Name,
							    TemplateParameterNames(Declaration), std::string(Name.substr(Separator + 1)));
							if (!Symbolic.Name.empty() || Symbolic.bAmbiguous)
							{
								return true;
							}
						}
					}
					return false;
				};
				if (CheckOwner(*Program, Program->Classes, ETypeMemberDeclarationKind::Class) || CheckOwner(*Program, Program->Structs, ETypeMemberDeclarationKind::Struct) || CheckOwner(*Program, Program->Interfaces, ETypeMemberDeclarationKind::Interface))
				{
					return true;
				}
				if (ExternalTypeProgram &&
				    (CheckOwner(*ExternalTypeProgram, ExternalTypeProgram->Classes, ETypeMemberDeclarationKind::Class) || CheckOwner(*ExternalTypeProgram, ExternalTypeProgram->Structs, ETypeMemberDeclarationKind::Struct) || CheckOwner(*ExternalTypeProgram, ExternalTypeProgram->Interfaces, ETypeMemberDeclarationKind::Interface)))
				{
					return true;
				}
			}
		}
		if (HostTypeNames.find(std::string(Name)) != HostTypeNames.end())
		{
			return true;
		}
		// Soft builtins (arity-matched soft-yield in the compiler): pair<K,V> / handle<T> /
		// delegate<R[,A[,B]]> / multicast_delegate[[A[,B]]] (delegate.vs).
		// Soft-listed so generic type apps parse even when soft injection is deferred.
		// Soft-yield is by type-param arity only — non-generic `struct pair` can coexist.
		return Name == "pair" || Name == "std.pair" || Name == "handle" || Name == "std.handle" || Name == "optional" || Name == "type" || Name == "field_info" || Name == "method_info" || Name == "module_info" || Name == "function_info" || Name == "global_info" || Name == "enum_member_info" || Name == "source_node_info" || Name == "annotation_info" || Name == "annotation_argument_info" || Name == "comment_info" || Name == "annotation_definition_info" || Name == "weak" || Name == "delegate" || Name == "std.delegate" || Name == "multicast_delegate" || Name == "std.multicast_delegate";
	}

	bool VeroScriptParser::IsInterfaceName(const std::string_view Name) const
	{
		const auto CheckProgram = [&](
		                              const FProgram& TargetProgram,
		                              const std::string_view Candidate) -> bool
		{
			return FindVisibleTypeDeclaration(TargetProgram.Interfaces,
			           GetParsedTypeLookup(TargetProgram).Interfaces, std::string(Candidate), FileLabel,
			           VisibleModulePaths) != nullptr;
		};
		const auto IsDirectInterface = [&](const std::string_view Candidate) -> bool
		{
			if (Program && CheckProgram(*Program, Candidate))
			{
				return true;
			}
			if (ExternalTypeProgram && CheckProgram(*ExternalTypeProgram, Candidate))
			{
				return true;
			}
			return IsForwardInterfaceName(std::string(Candidate));
		};
		if (IsDirectInterface(Name))
		{
			return true;
		}
		// `using I = IFoo;` / `typedef` — one-level alias expand (no recursive chains).
		const auto ResolveAliasTarget = [&](const FProgram& TargetProgram) -> std::string
		{
			const auto* Alias = FindVisibleTypeDeclaration(TargetProgram.TypeAliases,
			    GetParsedTypeLookup(TargetProgram).Aliases, std::string(Name), FileLabel, VisibleModulePaths);
			return Alias ? Alias->TypeName : std::string{};
		};
		std::string AliasTarget;
		if (Program)
		{
			AliasTarget = ResolveAliasTarget(*Program);
		}
		if (AliasTarget.empty() && ExternalTypeProgram)
		{
			AliasTarget = ResolveAliasTarget(*ExternalTypeProgram);
		}
		if (AliasTarget.empty())
		{
			return false;
		}
		std::string Leaf = std::move(AliasTarget);
		const std::string::size_type Lt = Leaf.find('<');
		if (Lt != std::string::npos)
		{
			Leaf = Leaf.substr(0, Lt);
		}
		const std::string::size_type Dot = Leaf.rfind('.');
		if (Dot != std::string::npos)
		{
			Leaf = Leaf.substr(Dot + 1);
		}
		return Leaf != Name && IsDirectInterface(Leaf);
	}

	bool VeroScriptParser::IsStructOrClassName(const std::string_view Name) const
	{
		if (IsInterfaceName(Name))
		{
			return false;
		}
		const auto CheckProgram = [&](const FProgram& TargetProgram) -> bool
		{
			const auto& Lookup = GetParsedTypeLookup(TargetProgram);
			const std::string Key(Name);
			return FindVisibleTypeDeclaration(TargetProgram.Structs, Lookup.Structs, Key, FileLabel, VisibleModulePaths) || FindVisibleTypeDeclaration(TargetProgram.Classes, Lookup.Classes, Key, FileLabel, VisibleModulePaths);
		};
		if (Program && CheckProgram(*Program))
		{
			return true;
		}
		if (ExternalTypeProgram && CheckProgram(*ExternalTypeProgram))
		{
			return true;
		}
		// Soft builtins (arity-matched soft-yield): pair / handle / delegate / multicast_delegate
		// stay parseable as type names even when a non-matching-arity user type shares the name.
		if (Name == "pair" || Name == "std.pair" || Name == "handle" || Name == "std.handle" || Name == "delegate" || Name == "std.delegate" || Name == "multicast_delegate" || Name == "std.multicast_delegate")
		{
			return true;
		}
		// Forward-scanned struct/class/enum/interface names — exclude interfaces and enums.
		if (IsForwardInterfaceName(std::string(Name)))
		{
			return false;
		}
		if (!IsForwardTypeName(std::string(Name)))
		{
			return false;
		}
		// Enum names are in ForwardTypeNames; reject if already known as enum in program.
		if (Program && GetParsedTypeLookup(*Program).Enums.count(std::string(Name)) != 0) return false;
		return true;
	}

	bool VeroScriptParser::ParseArraySuffix(std::string& InOutTypeName)
	{
		if (Runtime::IsDynamicArrayTypeName(InOutTypeName) || Runtime::IsCommonContainerTypeName(InOutTypeName))
		{
			if (CheckSymbol("["))
			{
				ReportErrorAt(Peek(), "container type cannot have a fixed size suffix");
				return false;
			}
			return true;
		}

		// C++-style multi-dim: `int xs[2][3]` → type "int[2][3]" (leftmost = outer).
		while (CheckSymbol("["))
		{
			if (!MatchSymbol("["))
			{
				return false;
			}

			const auto ExtentLocation = Peek().Location;
			const std::string Extent = ParseTemplateValueSource();
			if (bHasError || Extent.empty()) return false;
			VeroScriptLexer Lexer(Extent, FileLabel);
			VeroScriptParser Parser(Lexer.Tokenize(), FileLabel, Program.get(), VisibleModulePaths);
			auto Expression = Parser.ParseExpressionFragment(ActiveNamespacePrefix,
			    std::vector<std::string>(ActiveTypeParams.begin(), ActiveTypeParams.end()));
			if (!Expression || Lexer.HasError() || Parser.HasError())
			{
				ReportErrorAt(Peek(), "invalid array extent expression");
				return false;
			}
			FTemplateEvaluationContext Context;
			Context.ResolveCall = [](const FExpr&, const std::vector<FTemplateEvaluationResult>&)
			{
				FConstantFunction Function;
				Function.Status = ETemplateEvaluationStatus::Dependent;
				return Function;
			};
			Context.ResolveName = [](std::string_view, const FSourceLocation&)
			{
				FTemplateConstantSymbol Symbol;
				Symbol.Status = ETemplateEvaluationStatus::Dependent;
				return Symbol;
			};
			// Function-body extents are semantic requirements of the selected
			// instance. Parse their syntax now, evaluate after constexpr pruning.
			FTemplateEvaluationResult Value;
			if (!FunctionOwner.empty() || !LocalDeclarationPrefix.empty())
			{
				Value.Status = ETemplateEvaluationStatus::Dependent;
			}
			else
			{
				Value = EvaluateTemplateConstant(*Expression, Context);
			}
			std::string SizeSource = Extent;
			if (Value.Succeeded())
			{
				FTemplateValueType Integer;
				TryGetTemplateValueType("int", Integer);
				const auto Size = ConvertTemplateConstant(Value.Value, Integer, false, ExtentLocation);
				if (!Size.Succeeded() || Value.Value.Type.bBoolean || Value.Value.Type.bEnum || Size.Value.Bits == 0 || Size.Value.Bits > std::numeric_limits<std::int32_t>::max())
				{
					ReportErrorAt(Peek(), "array size must be a positive integral constant within range");
					return false;
				}
				SizeSource = std::to_string(Size.Value.Bits);
			}
			else if (Value.Status != ETemplateEvaluationStatus::Dependent)
			{
				ReportErrorAt(Peek(), "invalid array extent: " + Value.Reason);
				return false;
			}

			if (!MatchSymbol("]"))
			{
				ReportErrorAt(Peek(), "expected ']' after array size");
				return false;
			}

			InOutTypeName.push_back('[');
			InOutTypeName.append(SizeSource);
			InOutTypeName.push_back(']');
		}
		std::string ArrayElement;
		std::uint32_t ArrayLength = 0;
		if (Runtime::ParseNativeArrayType(InOutTypeName, ArrayElement, ArrayLength))
		{
			std::string LimitError;
			if (!Runtime::ValidateNativeArrayTypeLimits(InOutTypeName, &LimitError))
			{
				ReportErrorAt(Previous(), LimitError);
				return false;
			}
		}
		return true;
	}

	bool VeroScriptParser::ParseParamArraySuffix(std::string& InOutTypeName)
	{
		// Parameter forms: `int[2][3] xs`, or script-args `string[] args` (single [] only).
		while (CheckSymbol("["))
		{
			if (!MatchSymbol("["))
			{
				return false;
			}

			if (CheckSymbol("]"))
			{
				if (!MatchSymbol("]"))
				{
					return false;
				}
				if (Runtime::IsNativeArrayTypeName(InOutTypeName) || Runtime::IsScriptArgsArrayTypeName(InOutTypeName))
				{
					ReportErrorAt(Previous(), "cannot mix fixed-size and [] array suffixes");
					return false;
				}
				InOutTypeName += "[]";
				if (CheckSymbol("["))
				{
					ReportErrorAt(Peek(), "jagged [] array types are not supported");
					return false;
				}
				return true;
			}

			const auto ExtentLocation = Peek().Location;
			const std::string Extent = ParseTemplateValueSource();
			if (bHasError || Extent.empty()) return false;
			VeroScriptLexer Lexer(Extent, FileLabel);
			VeroScriptParser Parser(Lexer.Tokenize(), FileLabel, Program.get(), VisibleModulePaths);
			auto Expression = Parser.ParseExpressionFragment(ActiveNamespacePrefix,
			    std::vector<std::string>(ActiveTypeParams.begin(), ActiveTypeParams.end()));
			if (!Expression || Lexer.HasError() || Parser.HasError())
			{
				ReportErrorAt(Peek(), "invalid array extent expression");
				return false;
			}
			FTemplateEvaluationContext Context;
			Context.ResolveCall = [](const FExpr&, const std::vector<FTemplateEvaluationResult>&)
			{
				FConstantFunction Function;
				Function.Status = ETemplateEvaluationStatus::Dependent;
				return Function;
			};
			Context.ResolveName = [](std::string_view, const FSourceLocation&)
			{
				FTemplateConstantSymbol Symbol;
				Symbol.Status = ETemplateEvaluationStatus::Dependent;
				return Symbol;
			};
			// Function-body extents are semantic requirements of the selected
			// instance. Parse their syntax now, evaluate after constexpr pruning.
			FTemplateEvaluationResult Value;
			if (!FunctionOwner.empty() || !LocalDeclarationPrefix.empty())
			{
				Value.Status = ETemplateEvaluationStatus::Dependent;
			}
			else
			{
				Value = EvaluateTemplateConstant(*Expression, Context);
			}
			std::string SizeSource = Extent;
			if (Value.Succeeded())
			{
				FTemplateValueType Integer;
				TryGetTemplateValueType("int", Integer);
				const auto Size = ConvertTemplateConstant(Value.Value, Integer, false, ExtentLocation);
				if (!Size.Succeeded() || Value.Value.Type.bBoolean || Value.Value.Type.bEnum || Size.Value.Bits == 0 || Size.Value.Bits > std::numeric_limits<std::int32_t>::max())
				{
					ReportErrorAt(Peek(), "array size must be a positive integral constant within range");
					return false;
				}
				SizeSource = std::to_string(Size.Value.Bits);
			}
			else if (Value.Status != ETemplateEvaluationStatus::Dependent)
			{
				ReportErrorAt(Peek(), "invalid array extent: " + Value.Reason);
				return false;
			}

			if (!MatchSymbol("]"))
			{
				ReportErrorAt(Peek(), "expected ']' after array size");
				return false;
			}

			InOutTypeName.push_back('[');
			InOutTypeName.append(SizeSource);
			InOutTypeName.push_back(']');
		}
		std::string ArrayElement;
		std::uint32_t ArrayLength = 0;
		if (Runtime::ParseNativeArrayType(InOutTypeName, ArrayElement, ArrayLength))
		{
			std::string LimitError;
			if (!Runtime::ValidateNativeArrayTypeLimits(InOutTypeName, &LimitError))
			{
				ReportErrorAt(Previous(), LimitError);
				return false;
			}
		}
		return true;
	}

	bool VeroScriptParser::ParseOptionalParamDefault(FFunctionParam& Param, const bool bAllowDefaults)
	{
		if (!MatchSymbol("="))
		{
			return true;
		}
		if (Param.bIsVariadic || Param.bIsParameterPack)
		{
			ReportErrorAt(Previous(), Param.bIsParameterPack
			    ? "parameter pack cannot have a default value"
			    : "variadic parameter cannot have a default value");
			return false;
		}
		if (!bAllowDefaults)
		{
			ReportErrorAt(Previous(), "parameter defaults are not allowed here");
			return false;
		}
		if (Param.bIsRef && !Param.bIsConst && !Runtime::HasLeadingConstQualifier(Param.TypeName))
		{
			ReportErrorAt(Previous(), "mutable ref parameter cannot have a default value");
			return false;
		}
		Param.InitializerKind = CheckSymbol("{") ? EInitializerKind::CopyBrace : EInitializerKind::Equal;
		const auto DefaultStart = Current;
		Param.DefaultValue = ParseExpression();
		for (auto I = DefaultStart; I < Current; ++I)
		{
			if (!Param.DefaultValueSource.empty())
			{
				Param.DefaultValueSource += " ";
			}
			Param.DefaultValueSource.append(Tokens[I].Lexeme);
		}
		if (!Param.DefaultValue)
		{
			return false;
		}
		return true;
	}

	bool VeroScriptParser::ParseOptionalParamVariadic(FFunctionParam& Param, const bool bAllowVariadic)
	{
		if (!MatchSymbol("..."))
		{
			return true;
		}
		if (Param.bIsShorthandAuto || Runtime::StripLeadingConstQualifier(Param.TypeName) == "auto")
		{
			ReportErrorAt(Previous(), "cannot use '...' with shorthand 'auto' parameter");
			return false;
		}
		// 0.8.1 PACK-01: if the parameter type mentions an active type parameter pack,
		// this declares a heterogeneous function parameter pack (distinct from homogeneous
		// array variadic `bIsVariadic`).
		if (TypeNameMentionsActiveTypePack(Param.TypeName))
		{
			Param.bIsParameterPack = true;
			return true;
		}
		if (!bAllowVariadic)
		{
			ReportErrorAt(Previous(), "variadic parameters are not allowed here");
			return false;
		}
		if (Param.bIsRef)
		{
			ReportErrorAt(Previous(), "ref parameter cannot be variadic");
			return false;
		}
		Param.bIsVariadic = true;
		return true;
	}

	bool VeroScriptParser::ParseOptionalWhereBounds(
	    const std::vector<std::string>& TypeParams,
	    std::vector<FTypeParamBound>& OutBounds,
	    const char* GenericKindNoun)
	{
		if (!(Check(ETokenKind::Keyword) && Peek().Lexeme == "where"))
		{
			return true;
		}
		Advance();
		if (TypeParams.empty())
		{
			ReportErrorAt(
			    Previous(),
			    std::string("'where' clause requires a generic ") + GenericKindNoun);
			return false;
		}

		auto IsDeclTypeParam = [&TypeParams](const std::string_view Name) -> bool
		{
			return std::find(TypeParams.begin(), TypeParams.end(), Name) != TypeParams.end();
		};

		do
		{
			if (!Match(ETokenKind::Identifier) || !IsDeclTypeParam(Previous().Lexeme))
			{
				ReportErrorAt(Peek(), "expected type parameter in 'where' clause");
				return false;
			}
			const std::string TypeParam(Previous().Lexeme);
			if (!MatchSymbol(":"))
			{
				ReportErrorAt(Peek(), "expected ':' after type parameter in 'where' clause");
				return false;
			}

			for (;;)
			{
				const std::string InterfaceTypeName = ParseTypeName();
				if (bHasError || InterfaceTypeName.empty())
				{
					if (!bHasError)
					{
						ReportErrorAt(Peek(), "expected interface type in 'where' clause");
					}
					return false;
				}
				FTypeParamBound Bound;
				Bound.TypeParam = TypeParam;
				Bound.InterfaceTypeName = InterfaceTypeName;
				OutBounds.push_back(std::move(Bound));

				if (!CheckSymbol(","))
				{
					break;
				}
				if (Current + 1 < Tokens.size() && Tokens[Current + 1].Kind == ETokenKind::Identifier && IsDeclTypeParam(Tokens[Current + 1].Lexeme))
				{
					if (!(Current + 2 < Tokens.size() && Tokens[Current + 2].Kind == ETokenKind::Symbol && Tokens[Current + 2].Lexeme == ":"))
					{
						MatchSymbol(",");
						ReportErrorAt(
						    Tokens[Current],
						    "expected ':' after type parameter in 'where' clause");
						return false;
					}
					// Leave the comma for the outer `do/while (MatchSymbol(","))`.
					break;
				}
				if (!MatchSymbol(","))
				{
					break;
				}
			}
		}
		while (MatchSymbol(","));

		return true;
	}

	bool VeroScriptParser::ParseOptionalFunctionBounds(FFunctionDecl& Function)
	{
		return ParseOptionalWhereBounds(Function.TypeParams, Function.Bounds, "function");
	}

	bool VeroScriptParser::ParseOptionalRequiresClause(
	    const bool bIsGeneric,
	    FRequiresClause& OutClause,
	    const char* const GenericKindNoun)
	{
		if (!(Check(ETokenKind::Identifier) && Peek().Lexeme == "requires"))
		{
			return true;
		}
		const std::size_t RequiresBegin = Current;
		const FToken RequiresToken = Advance();
		if (!bIsGeneric)
		{
			ReportErrorAt(
			    RequiresToken,
			    std::string("'requires' clause requires a generic ") + GenericKindNoun);
			return false;
		}
		const std::size_t CondBegin = Current;
		std::unique_ptr<FExpr> Condition;
		if (MatchSymbol("("))
		{
			Condition = ParseExpression();
			if (!Condition || bHasError)
			{
				if (!bHasError)
				{
					ReportErrorAt(Peek(), "expected boolean constant expression in 'requires' clause");
				}
				return false;
			}
			if (!MatchSymbol(")"))
			{
				ReportErrorAt(Peek(), "expected ')' after 'requires' condition");
				return false;
			}
		}
		else
		{
			// Paren-free form is allowed ONLY when the entire condition is a single concept reference:
			// `requires Readable<T>` or `requires Rules::Addable<T>` or `requires ::Rules::Addable<T>`.
			const FSourceLocation HeadLocation = Peek().Location;
			bool bRootQualified = MatchSymbol("::");
			if (!Match(ETokenKind::Identifier))
			{
				ReportErrorAt(Peek(), "parentheses are required around general 'requires' condition; parentheses may be omitted only for a single concept reference");
				return false;
			}
			std::string FirstSegment(Previous().Lexeme);
			std::unique_ptr<FExpr> RefExpr = std::make_unique<FIdentifierExpr>(bRootQualified ? "::" + FirstSegment : FirstSegment);
			RefExpr->Location = HeadLocation;
			while (MatchSymbol("::"))
			{
				const FSourceLocation SepLoc = Previous().Location;
				if (!Match(ETokenKind::Identifier))
				{
					ReportErrorAt(Peek(), "expected concept name after '::' in 'requires' clause");
					return false;
				}
				auto Member = std::make_unique<FMemberAccessExpr>(std::move(RefExpr), std::string(Previous().Lexeme));
				Member->Separator = EMemberAccessSeparator::Scope;
				Member->SeparatorLocation = SepLoc;
				Member->Location = Previous().Location;
				RefExpr = std::move(Member);
			}
			if (!MatchSymbol("<"))
			{
				ReportErrorAt(Peek(), "parentheses are required around general 'requires' condition; parentheses may be omitted only for a single concept reference");
				return false;
			}
			std::vector<std::string> TypeArgs;
			do
			{
				if (CheckSymbol(">") || CheckSymbol(">>"))
				{
					break;
				}
				TypeArgs.push_back(ParseExpressionTypeArgumentName());
			}
			while (!bHasError && MatchSymbol(","));
			if (bHasError || !MatchCloseGeneric())
			{
				if (!bHasError)
				{
					ReportErrorAt(Peek(), "expected '>' after concept arguments in 'requires' clause");
				}
				return false;
			}
			if (RefExpr->Kind == EExprKind::Identifier)
			{
				auto& Ident = static_cast<FIdentifierExpr&>(*RefExpr);
				Ident.TypeArgs = std::move(TypeArgs);
				Ident.bExplicitTemplateArguments = true;
			}
			else if (RefExpr->Kind == EExprKind::MemberAccess)
			{
				auto& Member = static_cast<FMemberAccessExpr&>(*RefExpr);
				Member.TypeArgs = std::move(TypeArgs);
				Member.bExplicitTemplateArguments = true;
			}
			if (CheckSymbol("&&") || CheckSymbol("||") || CheckSymbol("==") || CheckSymbol("!=") || CheckSymbol("?"))
			{
				ReportErrorAt(Peek(), "parentheses are required around compound 'requires' condition");
				return false;
			}
			Condition = std::move(RefExpr);
		}
		const std::size_t CondEnd = Current;
		if (Condition && Condition->Kind == EExprKind::Requires)
		{
			ReportErrorAt(Condition->Location, "requires-expression is only allowed inside a concept definition");
			return false;
		}
		OutClause.Condition = std::move(Condition);
		OutClause.Location = RequiresToken.Location;
		OutClause.ConditionSource.clear();
		for (std::size_t I = CondBegin; I < CondEnd; ++I)
		{
			if (!OutClause.ConditionSource.empty())
			{
				OutClause.ConditionSource.push_back(' ');
			}
			OutClause.ConditionSource.append(Tokens[I].Lexeme);
		}
		if (!SourceText.empty() && CondEnd > RequiresBegin)
		{
			OutClause.SourceRange = CaptureSourceRange(RequiresBegin, CondEnd);
		}
		else
		{
			OutClause.SourceRange.Position.Begin = {std::string(FileLabel), RequiresToken.Location.Line, RequiresToken.Location.Column};
			const FToken& EndTok = CondEnd > 0 ? Tokens[CondEnd - 1] : RequiresToken;
			OutClause.SourceRange.Position.End = {std::string(FileLabel), EndTok.Location.Line, EndTok.Location.Column};
		}
		if (Check(ETokenKind::Keyword) && Peek().Lexeme == "where")
		{
			ReportErrorAt(Peek(), "'where' clause must precede 'requires' clause");
			return false;
		}
		if (Check(ETokenKind::Identifier) && Peek().Lexeme == "requires")
		{
			ReportErrorAt(Peek(), "duplicate 'requires' clause");
			return false;
		}
		return true;
	}

	bool VeroScriptParser::LooksLikeConceptDecl(const bool /*bHasTemplatePrefix*/) const
	{
		if (!(Check(ETokenKind::Identifier) && Peek().Lexeme == "concept"))
		{
			return false;
		}
		if (Current + 2 >= Tokens.size() || Tokens[Current + 1].Kind != ETokenKind::Identifier)
		{
			return false;
		}
		if (Tokens[Current + 2].Kind == ETokenKind::Symbol && Tokens[Current + 2].Lexeme == "=")
		{
			return true;
		}
		if (Tokens[Current + 2].Kind == ETokenKind::Symbol && Tokens[Current + 2].Lexeme == "<")
		{
			std::size_t Scan = Current + 3;
			std::size_t Angles = 1;
			std::size_t Parens = 0;
			while (Scan < Tokens.size() && Angles > 0)
			{
				const auto Lex = Tokens[Scan].Lexeme;
				if (Lex == "(") ++Parens;
				else if (Lex == ")" && Parens > 0) --Parens;
				else if (Parens == 0)
				{
					if (Lex == "<") ++Angles;
					else if (Lex == ">") --Angles;
					else if (Lex == ">>") Angles = Angles >= 2 ? Angles - 2 : 0;
					else if (Lex == ";" || Lex == "{" || Lex == "}") return false;
				}
				++Scan;
			}
			return Angles == 0 && Scan < Tokens.size() && Tokens[Scan].Kind == ETokenKind::Symbol && Tokens[Scan].Lexeme == "=";
		}
		return false;
	}

	bool VeroScriptParser::ParseConceptDecl(
	    const bool bExported,
	    FDeclMeta&& DeclMeta,
	    std::vector<std::string> PrefixTypeParams,
	    std::vector<std::string> PrefixTypeParamDefaults,
	    FTemplateParameterList PrefixTemplateParameters)
	{
		const std::size_t DeclBegin = Current;
		const FSourceLocation Location = Peek().Location;
		if (!Match(ETokenKind::Identifier) || Previous().Lexeme != "concept")
		{
			return false;
		}
		if (!Match(ETokenKind::Identifier))
		{
			ReportErrorAt(Peek(), "expected concept name");
			return false;
		}
		const FToken NameToken = Previous();
		const std::string QualifiedName = QualifyDeclName(std::string(NameToken.Lexeme));

		FConceptDecl Concept;
		Concept.Name = QualifiedName;
		Concept.ModulePath.assign(FileLabel);
		Concept.bExported = bExported;
		Concept.DeclMeta = std::move(DeclMeta);
		Concept.Location = Location;
		Concept.TypeParams = std::move(PrefixTypeParams);
		Concept.TypeParamDefaults = std::move(PrefixTypeParamDefaults);
		Concept.TemplateParameters = std::move(PrefixTemplateParameters);

		const bool bHasPrefix = !TemplateParameterNames(Concept).empty();
		if (MatchSymbol("<"))
		{
			if (bHasPrefix)
			{
				ReportErrorAt(Previous(), "cannot combine a template<...> prefix with concept-name parameters");
				return false;
			}
			if (!ParseTypeParameterList(Concept.TypeParams, Concept.TypeParamDefaults, &Concept.TemplateParameters))
			{
				return false;
			}
		}
		if (TemplateParameterNames(Concept).empty())
		{
			ReportErrorAt(NameToken, "concept declaration requires at least one template parameter");
			return false;
		}
		for (const auto& Param : Concept.TemplateParameters.GetParameters())
		{
			if (!Param.ConceptConstraintName.empty() || Param.bPendingShorthandDisambiguation)
			{
				ReportErrorAt(Param.Location, "concept-constrained template parameter shorthand is not supported on concept declarations");
				return false;
			}
		}
		if (!MatchSymbol("="))
		{
			ReportErrorAt(Peek(), "expected '=' in concept declaration");
			return false;
		}

		// Activate concept template parameters while parsing the constraint expression.
		const auto SavedTypeParams = ActiveTypeParams;
		const auto SavedValueParams = ActiveValueParams;
		struct FConceptScopeGuard
		{
			std::unordered_set<std::string>& TypeParamsRef;
			std::unordered_map<std::string, FTemplateParameter>& ValueParamsRef;
			const std::unordered_set<std::string>& SavedTypes;
			const std::unordered_map<std::string, FTemplateParameter>& SavedValues;
			~FConceptScopeGuard()
			{
				TypeParamsRef = SavedTypes;
				ValueParamsRef = SavedValues;
			}
		} ScopeGuard{ActiveTypeParams, ActiveValueParams, SavedTypeParams, SavedValueParams};

		for (const auto& Param : Concept.TemplateParameters.GetParameters())
		{
			if (Param.Kind == ETemplateParameterKind::Type)
			{
				ActiveTypeParams.insert(Param.Name);
			}
			else
			{
				ActiveValueParams[Param.Name] = Param;
			}
		}
		for (const auto& Name : Concept.TypeParams)
		{
			ActiveTypeParams.insert(Name);
		}

		const std::size_t ExprBegin = Current;
		Concept.Constraint = ParseExpression();
		if (!Concept.Constraint || bHasError)
		{
			if (!bHasError)
			{
				ReportErrorAt(Peek(), "expected constraint expression in concept declaration");
			}
			return false;
		}
		const std::size_t ExprEnd = Current;
		for (std::size_t I = ExprBegin; I < ExprEnd; ++I)
		{
			if (!Concept.ConstraintSource.empty())
			{
				Concept.ConstraintSource.push_back(' ');
			}
			Concept.ConstraintSource.append(Tokens[I].Lexeme);
		}
		if (!MatchSymbol(";"))
		{
			ReportErrorAt(Peek(), "expected ';' after concept declaration");
			return false;
		}
		if (!SourceText.empty() && Current > DeclBegin)
		{
			Concept.SourceRange = CaptureSourceRange(DeclBegin, Current);
		}
		Concept.DeclarationContext = CaptureDeclarationContext();
		ForwardConceptNames.insert(Concept.Name);
		for (const auto& Existing : Program->Concepts)
		{
			if (Existing.ModulePath == Concept.ModulePath && Existing.Name == Concept.Name)
			{
				ReportErrorAt(NameToken, "duplicate concept declaration: " + Concept.Name);
				return false;
			}
		}
		Program->Concepts.push_back(std::move(Concept));
		return true;
	}

	bool VeroScriptParser::IsKnownConceptName(const std::string_view Name) const
	{
		return ClassifyTemplateParamLead(Name).bMatchesConcept;
	}

	VeroScriptParser::FTemplateParamLeadClassification VeroScriptParser::ClassifyTemplateParamLead(
	    const std::string_view LeadName) const
	{
		FTemplateParamLeadClassification Result;
		if (LeadName.empty())
		{
			return Result;
		}
		std::string Normalized(LeadName);
		bool bRootQualified = false;
		if (Normalized.rfind("::", 0) == 0)
		{
			bRootQualified = true;
			Normalized.erase(0, 2);
		}
		for (std::size_t Pos = 0; (Pos = Normalized.find("::", Pos)) != std::string::npos;)
		{
			Normalized.replace(Pos, 2, ".");
			Pos += 1;
		}

		const auto HasConceptExact = [&](const std::string& FullName) -> bool
		{
			if (ForwardConceptNames.count(FullName) != 0)
			{
				return true;
			}
			if (Program)
			{
				for (const auto& C : Program->Concepts)
				{
					if (C.Name == FullName) return true;
				}
			}
			if (ExternalTypeProgram)
			{
				for (const auto& C : ExternalTypeProgram->Concepts)
				{
					if (C.Name == FullName && C.bExported &&
					    ParserDetail::IsDeclVisible(C.ModulePath, C.bExported, FileLabel, &VisibleModulePaths))
					{
						return true;
					}
				}
			}
			return false;
		};
		const auto HasTypeExact = [&](const std::string& FullName) -> bool
		{
			if (ForwardTypeNames.count(FullName) != 0 || HostTypeNames.count(FullName) != 0)
			{
				return true;
			}
			if (Program)
			{
				for (const auto& S : Program->Structs) if (S.Name == FullName) return true;
				for (const auto& C : Program->Classes) if (C.Name == FullName) return true;
				for (const auto& I : Program->Interfaces) if (I.Name == FullName) return true;
				for (const auto& E : Program->Enums) if (E.Name == FullName) return true;
				for (const auto& A : Program->TypeAliases) if (A.Name == FullName) return true;
			}
			if (ExternalTypeProgram)
			{
				for (const auto& S : ExternalTypeProgram->Structs) if (S.Name == FullName && S.bExported && ParserDetail::IsDeclVisible(S.ModulePath, S.bExported, FileLabel, &VisibleModulePaths)) return true;
				for (const auto& C : ExternalTypeProgram->Classes) if (C.Name == FullName && C.bExported && ParserDetail::IsDeclVisible(C.ModulePath, C.bExported, FileLabel, &VisibleModulePaths)) return true;
				for (const auto& I : ExternalTypeProgram->Interfaces) if (I.Name == FullName && I.bExported && ParserDetail::IsDeclVisible(I.ModulePath, I.bExported, FileLabel, &VisibleModulePaths)) return true;
				for (const auto& E : ExternalTypeProgram->Enums) if (E.Name == FullName && E.bExported && ParserDetail::IsDeclVisible(E.ModulePath, E.bExported, FileLabel, &VisibleModulePaths)) return true;
				for (const auto& A : ExternalTypeProgram->TypeAliases) if (A.Name == FullName && A.bExported && ParserDetail::IsDeclVisible(A.ModulePath, A.bExported, FileLabel, &VisibleModulePaths)) return true;
			}
			return false;
		};

		if (bRootQualified)
		{
			Result.bMatchesConcept = HasConceptExact(Normalized);
			Result.bMatchesType = HasTypeExact(Normalized);
			return Result;
		}

		// Walk enclosing namespaces from innermost to global; lexical shadowing stops at first hit.
		std::string Scope = ActiveNamespacePrefix;
		for (;;)
		{
			const std::string Candidate = Scope.empty() ? Normalized : (Scope + "." + Normalized);
			const bool bC = HasConceptExact(Candidate);
			const bool bT = HasTypeExact(Candidate);
			if (bC || bT)
			{
				Result.bMatchesConcept = bC;
				Result.bMatchesType = bT;
				return Result;
			}
			if (Scope.empty())
			{
				break;
			}
			const std::size_t Dot = Scope.rfind('.');
			Scope = Dot == std::string::npos ? std::string{} : Scope.substr(0, Dot);
		}

		// Check active lexical `using namespace ...;` directives at the same priority tier.
		if (Program)
		{
			for (const auto& UsingNs : Program->UsingNamespaces)
			{
				if (UsingNs.ModulePath != FileLabel)
				{
					continue;
				}
				if (!UsingNs.ScopeNamespace.empty() && ActiveNamespacePrefix != UsingNs.ScopeNamespace &&
				    ActiveNamespacePrefix.rfind(UsingNs.ScopeNamespace + ".", 0) != 0)
				{
					continue;
				}
				const std::string Candidate = UsingNs.NamespaceName + "." + Normalized;
				if (HasConceptExact(Candidate)) Result.bMatchesConcept = true;
				if (HasTypeExact(Candidate)) Result.bMatchesType = true;
			}
		}
		return Result;
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseArrayInitializer(
	    const std::string& TypeName,
	    const bool bExplicitTypeSyntax)
	{
		const std::size_t Begin = Current;
		const FSourceLocation Location = Peek().Location;
		if (!MatchSymbol("{"))
		{
			ReportErrorAt(Peek(), "expected '{' to begin array initializer");
			return nullptr;
		}

		std::string ElementType;
		const bool bKnowsElementType = !TypeName.empty() && TryGetBraceElementType(TypeName, ElementType);

		std::vector<std::unique_ptr<FExpr>> Elements;
		std::vector<FDesignatedInitEntry> DesignatedEntries;
		std::unordered_set<std::string> SeenDesignatedFields;
		bool bHasTrailingComma = false;
		bool bSawPositional = false;
		bool bSawDesignated = false;

		if (CheckSymbol(","))
		{
			ReportErrorAt(Peek(), "unexpected ',' in initializer list");
			return nullptr;
		}

		if (!CheckSymbol("}"))
		{
			for (;;)
			{
				if (CheckSymbol(","))
				{
					ReportErrorAt(Peek(), "empty element in initializer list");
					return nullptr;
				}
				if (CheckSymbol("."))
				{
					if (bSawPositional)
					{
						ReportErrorAt(Peek(), "cannot mix positional and designated initializers in the same initializer list");
						return nullptr;
					}
					bSawDesignated = true;
					Advance(); // consume '.'
					const std::size_t FieldBegin = Current;
					if (!MatchName())
					{
						ReportErrorAt(Peek(), "expected field name after '.' in designated initializer");
						return nullptr;
					}
					FDesignatedInitEntry Entry;
					Entry.FieldName.assign(Previous().Lexeme);
					Entry.FieldLocation = Previous().Location;
					if (!SourceText.empty() && Current > FieldBegin)
					{
						Entry.FieldRange = CaptureSourceRange(FieldBegin, Current);
					}
					if (CheckSymbol(".") || CheckSymbol("["))
					{
						ReportErrorAt(Peek(), "nested or indexed designated initializers are not supported");
						return nullptr;
					}
					if (!MatchSymbol("="))
					{
						ReportErrorAt(Peek(), "expected '=' after designated field name '." + Entry.FieldName + "'");
						return nullptr;
					}
					if (!SeenDesignatedFields.insert(Entry.FieldName).second)
					{
						ReportErrorAt(Entry.FieldLocation, "duplicate designated initializer for field '" + Entry.FieldName + "'");
						return nullptr;
					}
					if (CheckSymbol("{"))
					{
						Entry.bIsBraceValue = true;
						Entry.Value = ParseArrayInitializer({}, false);
					}
					else
					{
						Entry.Value = ParseExpression();
					}
					if (!Entry.Value)
					{
						return nullptr;
					}
					if (CheckSymbol("..."))
					{
						ReportErrorAt(Peek(), "pack expansion cannot produce designated initializers");
						return nullptr;
					}
					DesignatedEntries.push_back(std::move(Entry));
				}
				else
				{
					if (bSawDesignated)
					{
						ReportErrorAt(Peek(), "cannot mix designated and positional initializers in the same initializer list");
						return nullptr;
					}
					bSawPositional = true;
					const std::size_t ElemBegin = Current;
					std::unique_ptr<FExpr> Element;
					if (bKnowsElementType && CheckSymbol("{") && TypeSupportsBraceInitializer(ElementType))
					{
						Element = ParseTypedBraceInitializer(ElementType);
					}
					else
					{
						Element = ParseExpression();
					}
					if (!Element)
					{
						return nullptr;
					}
					if (MatchSymbol("..."))
					{
						const FSourceLocation EllipsisLoc = Previous().Location;
						auto PackExp = std::make_unique<FPackExpansionExpr>(std::move(Element));
						PackExp->Location = PackExp->Pattern->Location;
						PackExp->EllipsisLocation = EllipsisLoc;
						Element = FinishExpressionRange(std::move(PackExp), ElemBegin);
					}
					Elements.push_back(std::move(Element));
				}

				if (MatchSymbol(","))
				{
					if (CheckSymbol("}"))
					{
						bHasTrailingComma = true;
						break;
					}
					if (CheckSymbol(","))
					{
						ReportErrorAt(Peek(), "unexpected ',' in initializer list");
						return nullptr;
					}
					continue;
				}
				break;
			}
		}

		if (!MatchSymbol("}"))
		{
			ReportErrorAt(Peek(), "expected '}' after array initializer");
			return nullptr;
		}

		auto Init = std::make_unique<FArrayInitExpr>(
		    std::move(Elements),
		    bExplicitTypeSyntax ? TypeName : std::string{});
		Init->Location = Location;
		Init->bHasTrailingComma = bHasTrailingComma;
		Init->bIsDesignated = bSawDesignated;
		Init->DesignatedEntries = std::move(DesignatedEntries);
		return FinishExpressionRange(std::move(Init), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseMapInitializer(
	    const std::string& TypeName,
	    const bool bExplicitTypeSyntax)
	{
		const std::size_t Begin = Current;
		const FSourceLocation Location = Peek().Location;
		if (!MatchSymbol("{"))
		{
			ReportErrorAt(Peek(), "expected '{' to begin map initializer");
			return nullptr;
		}

		std::string ValueType;
		const bool bKnowsValueType = TryGetBraceMapValueType(TypeName, ValueType);

		std::vector<FMapInitEntry> Entries;
		bool bHasTrailingComma = false;
		if (CheckSymbol(","))
		{
			ReportErrorAt(Peek(), "unexpected ',' in map initializer");
			return nullptr;
		}
		if (!CheckSymbol("}"))
		{
			for (;;)
			{
				if (CheckSymbol(","))
				{
					ReportErrorAt(Peek(), "empty entry in map initializer");
					return nullptr;
				}
				std::unique_ptr<FExpr> Key = ParseExpression();
				if (!Key)
				{
					return nullptr;
				}
				if (!MatchSymbol(":"))
				{
					ReportErrorAt(Peek(), "expected ':' after map key in initializer");
					return nullptr;
				}
				std::unique_ptr<FExpr> Value;
				if (bKnowsValueType && CheckSymbol("{") && TypeSupportsBraceInitializer(ValueType))
				{
					Value = ParseTypedBraceInitializer(ValueType);
				}
				else
				{
					Value = ParseExpression();
				}
				if (!Value)
				{
					return nullptr;
				}
				FMapInitEntry Entry;
				Entry.Key = std::move(Key);
				Entry.Value = std::move(Value);
				Entries.push_back(std::move(Entry));
				if (MatchSymbol(","))
				{
					if (CheckSymbol("}"))
					{
						bHasTrailingComma = true;
						break;
					}
					if (CheckSymbol(","))
					{
						ReportErrorAt(Peek(), "unexpected ',' in map initializer");
						return nullptr;
					}
					continue;
				}
				break;
			}
		}

		if (!MatchSymbol("}"))
		{
			ReportErrorAt(Peek(), "expected '}' after map initializer");
			return nullptr;
		}

		auto Init = std::make_unique<FMapInitExpr>(
		    std::move(Entries),
		    bExplicitTypeSyntax ? TypeName : std::string{});
		Init->Location = Location;
		Init->bHasTrailingComma = bHasTrailingComma;
		return FinishExpressionRange(std::move(Init), Begin);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseTypedBraceInitializer(
	    const std::string& TypeName,
	    const bool bExplicitTypeSyntax)
	{
		if (bDeclarationOutline)
		{
			auto R = ParseDeferredExpression();
			if (R)
			{
				auto D = std::make_shared<FDeferredSyntax>(*R->DeferredSyntax);
				D->InitializerType = TypeName;
				R->DeferredSyntax = std::move(D);
			}
			return R;
		}
		// Alias-based container types can recurse without adding generic syntax
		// or entering ParseExpression. Bound this path independently, so wide
		// initializers retain the existing per-element expression budget.
		struct FInitializerDepthGuard
		{
			~FInitializerDepthGuard()
			{
				--Depth;
			}
			int& Depth;
		} DepthGuard{InitializerParseDepth};
		if (++InitializerParseDepth > 128 || !HasCompilerStackHeadroom())
		{
			ReportErrorAt(Peek(), "initializer nested too deeply");
			return nullptr;
		}
		const std::string EffectiveTypeName = ResolveBraceInitializerTypeName(TypeName);
		if (Runtime::IsMapTypeName(EffectiveTypeName) || Runtime::IsOrderedMapTypeName(EffectiveTypeName))
		{
			return ParseMapInitializer(TypeName, bExplicitTypeSyntax);
		}
		return ParseArrayInitializer(TypeName, bExplicitTypeSyntax);
	}

	std::unique_ptr<FExpr> VeroScriptParser::ParseTypedVarInitializer(
	    const std::string& TypeName,
	    const bool bAllowOmitEquals,
	    const EVariableInitializerContext Context,
	    EInitializerKind* OutInitializerKind)
	{
		if (OutInitializerKind)
		{
			*OutInitializerKind = EInitializerKind::None;
		}
		if (bDeclarationOutline && (CheckSymbol("=") || CheckSymbol("(") || CheckSymbol("{")))
		{
			if (OutInitializerKind)
			{
				if (CheckSymbol("("))
				{
					*OutInitializerKind = EInitializerKind::DirectParen;
				}
				else if (CheckSymbol("{"))
				{
					*OutInitializerKind = EInitializerKind::DirectBrace;
				}
				else if (CheckSymbol("="))
				{
					const bool bCopyBrace = Current + 1 < Tokens.size() && Tokens[Current + 1].Lexeme == "{";
					*OutInitializerKind = bCopyBrace ? EInitializerKind::CopyBrace : EInitializerKind::Equal;
				}
			}
			auto R = ParseDeferredExpression();
			if (R)
			{
				auto D = std::make_shared<FDeferredSyntax>(*R->DeferredSyntax);
				D->InitializerType = TypeName;
				D->bVariableInitializer = true;
				R->DeferredSyntax = std::move(D);
			}
			return R;
		}
		const bool bSupportsBrace = TypeSupportsBraceInitializer(TypeName);
		const std::string ResolvedTypeName = ResolveBraceInitializerTypeName(TypeName);
		const std::string StrippedResolvedType(Runtime::StripLeadingConstQualifier(ResolvedTypeName));
		const std::string CanonicalTypeName(CanonicalizePrimitiveTypeKeyword(StrippedResolvedType));
		const bool bAutoType = CanonicalTypeName == "auto";
		const bool bDecltypeAutoType = CanonicalTypeName == "decltype(auto)";

		if (CheckSymbol("("))
		{
			if (OutInitializerKind)
			{
				*OutInitializerKind = EInitializerKind::DirectParen;
			}
			if (Runtime::IsNativeArrayTypeName(TypeName))
			{
				ReportErrorAt(
				    Peek(),
				    "native array direct initialization is not supported; use '= {...}'");
				return nullptr;
			}
			const FSourceLocation Location = Peek().Location;
			std::unique_ptr<FExpr> Initializer = FinishCall(TypeName, Location);
			if (!Initializer)
			{
				return nullptr;
			}

			const bool bScalarType =
			    CanonicalTypeName == "bool" || CanonicalTypeName == "char" || CanonicalTypeName == "short" || CanonicalTypeName == "int" || CanonicalTypeName == "long" || CanonicalTypeName == "float" || CanonicalTypeName == "double" || CanonicalTypeName == "int64" || CanonicalTypeName == "uint64" || CanonicalTypeName == "string" || CanonicalTypeName == "wstring" || CanonicalTypeName == "unsigned char" || CanonicalTypeName == "unsigned short" || CanonicalTypeName == "unsigned int" || CanonicalTypeName == "unsigned long";
			if (!bScalarType && !bAutoType && !bDecltypeAutoType)
			{
				return Initializer;
			}

			FCallExpr& DirectCall = static_cast<FCallExpr&>(*Initializer);
			if (DirectCall.Arguments.size() > 1)
			{
				ReportErrorAt(
				    Peek(),
				    "direct initialization of '" + TypeName + "' accepts at most one argument");
				return nullptr;
			}
			if (DirectCall.Arguments.size() == 1)
			{
				if ((bAutoType || bDecltypeAutoType) &&
				    DirectCall.Arguments.front()->Kind == EExprKind::ArrayInit &&
				    static_cast<const FArrayInitExpr&>(*DirectCall.Arguments.front()).TypeName.empty())
				{
					ReportErrorAt(
					    DirectCall.Arguments.front()->Location,
					    "cannot deduce placeholder type from braced-init-list");
					return nullptr;
				}
				return std::move(DirectCall.Arguments.front());
			}
			if (bAutoType || bDecltypeAutoType)
			{
				ReportErrorAt(
				    Peek(),
				    "auto direct initialization requires exactly one argument");
				return nullptr;
			}

			std::unique_ptr<FExpr> DefaultValue;
			if (CanonicalTypeName == "bool")
			{
				DefaultValue = std::make_unique<FBooleanLiteralExpr>(false);
			}
			else if (CanonicalTypeName == "float" || CanonicalTypeName == "double")
			{
				DefaultValue = std::make_unique<FFloatLiteralExpr>(0.0);
			}
			else if (CanonicalTypeName == "string")
			{
				DefaultValue = std::make_unique<FStringLiteralExpr>(std::string{});
			}
			else if (CanonicalTypeName == "wstring")
			{
				DefaultValue = std::make_unique<FWStringLiteralExpr>(std::u16string{});
			}
			else
			{
				DefaultValue = std::make_unique<FIntegerLiteralExpr>(std::int32_t{0});
			}
			DefaultValue->Location = Location;
			return DefaultValue;
		}

		if (CheckSymbol("{"))
		{
			if (OutInitializerKind)
			{
				*OutInitializerKind = EInitializerKind::DirectBrace;
			}
			if (bDecltypeAutoType)
			{
				ReportErrorAt(
				    Peek(),
				    "decltype(auto) cannot use direct-list-initialization '{...}'");
				return nullptr;
			}
			if (bAutoType)
			{
				std::unique_ptr<FExpr> BraceInit = ParseArrayInitializer({}, false);
				if (!BraceInit)
				{
					return nullptr;
				}
				auto& List = static_cast<FArrayInitExpr&>(*BraceInit);
				if (List.bIsDesignated)
				{
					ReportErrorAt(
					    List.Location,
					    "cannot deduce 'auto' from designated initializer list");
					return nullptr;
				}
				if (List.Elements.size() != 1)
				{
					ReportErrorAt(
					    List.Location,
					    "auto direct-list initialization requires exactly one expression");
					return nullptr;
				}
				if (List.Elements.front()->Kind == EExprKind::ArrayInit &&
				    static_cast<const FArrayInitExpr&>(*List.Elements.front()).TypeName.empty())
				{
					ReportErrorAt(
					    List.Elements.front()->Location,
					    "cannot deduce 'auto' from nested braced-init-list");
					return nullptr;
				}
				return std::move(List.Elements.front());
			}
			if (bSupportsBrace)
			{
				return ParseTypedBraceInitializer(TypeName, false);
			}
			return ParseArrayInitializer({}, false);
		}

		if (!MatchSymbol("="))
		{
			const bool bAtDeclaratorEnd = CheckSymbol(";") || CheckSymbol(",");
			if (bAtDeclaratorEnd && Context == EVariableInitializerContext::LocalReference)
			{
				ReportErrorId(Peek(), "diag.compiler_reference_variable_requires_an_initializer");
				return nullptr;
			}
			if (bAllowOmitEquals || ResolvedTypeName == "variant" || StandardLibrary::ResolveTypeName(ResolvedTypeName) == "variant")
			{
				return nullptr;
			}
			if (bAtDeclaratorEnd && Context == EVariableInitializerContext::LocalValue)
			{
				if (bAutoType || bDecltypeAutoType)
				{
					ReportErrorId(Peek(), "diag.auto_variable_requires_an_initializer");
				}
				return nullptr;
			}
			ReportErrorAt(Peek(), "expected '=' in variable declaration");
			return nullptr;
		}

		if (CheckSymbol("{"))
		{
			if (OutInitializerKind)
			{
				*OutInitializerKind = EInitializerKind::CopyBrace;
			}
			if (bAutoType || bDecltypeAutoType)
			{
				ReportErrorAt(
				    Peek(),
				    "cannot deduce placeholder type from copy-list-initialization '= {...}'");
				return nullptr;
			}
			if (bSupportsBrace)
			{
				return ParseTypedBraceInitializer(TypeName);
			}
			return ParseArrayInitializer({}, false);
		}
		if (OutInitializerKind)
		{
			*OutInitializerKind = EInitializerKind::Equal;
		}
		return ParseExpression();
	}

	std::string VeroScriptParser::ResolveBraceInitializerTypeName(std::string TypeName) const
	{
		std::unordered_set<std::string> Visited;
		while (Visited.insert(TypeName).second)
		{
			bool bResolvedLocal = false;
			for (auto ScopeIt = LocalTypeAliasScopes.rbegin();
			    ScopeIt != LocalTypeAliasScopes.rend();
			    ++ScopeIt)
			{
				const auto AliasIt = ScopeIt->find(TypeName);
				if (AliasIt != ScopeIt->end())
				{
					TypeName = AliasIt->second;
					bResolvedLocal = true;
					break;
				}
			}
			if (bResolvedLocal)
			{
				continue;
			}
			const auto FindAlias = [&](const FProgram& TargetProgram) -> const FTypeAliasDecl*
			{
				for (const FTypeAliasDecl& AliasDecl : TargetProgram.TypeAliases)
				{
					if (AliasDecl.Name == TypeName && ParserDetail::IsDeclVisible(AliasDecl.ModulePath, AliasDecl.bExported, FileLabel, &VisibleModulePaths))
					{
						return &AliasDecl;
					}
				}
				return nullptr;
			};
			const FTypeAliasDecl* AliasDecl = Program ? FindAlias(*Program) : nullptr;
			if (!AliasDecl && ExternalTypeProgram)
			{
				AliasDecl = FindAlias(*ExternalTypeProgram);
			}
			if (!AliasDecl || AliasDecl->TypeName.empty())
			{
				break;
			}
			TypeName = AliasDecl->TypeName;
		}
		return TypeName;
	}

	bool VeroScriptParser::TypeSupportsBraceInitializer(const std::string& TypeName) const
	{
		const std::string EffectiveTypeName = ResolveBraceInitializerTypeName(TypeName);
		return Runtime::IsNativeArrayTypeName(EffectiveTypeName) || Runtime::IsDynamicArrayTypeName(EffectiveTypeName) || Runtime::IsMapTypeName(EffectiveTypeName) || Runtime::IsOrderedMapTypeName(EffectiveTypeName) || Runtime::IsSetTypeName(EffectiveTypeName) || Runtime::IsMultiSetTypeName(EffectiveTypeName) || Runtime::IsOrderedMultiSetTypeName(EffectiveTypeName) || Runtime::IsDequeTypeName(EffectiveTypeName) || Runtime::IsQueueTypeName(EffectiveTypeName) || Runtime::IsStackTypeName(EffectiveTypeName);
	}

	bool VeroScriptParser::TryGetBraceElementType(const std::string& TypeName, std::string& OutElementType) const
	{
		const std::string EffectiveTypeName = ResolveBraceInitializerTypeName(TypeName);
		std::uint32_t Length = 0;
		if (Runtime::IsNativeArrayTypeName(EffectiveTypeName))
		{
			return Runtime::ParseNativeArrayType(EffectiveTypeName, OutElementType, Length);
		}
		if (Runtime::IsDynamicArrayTypeName(EffectiveTypeName))
		{
			return Runtime::ParseDynamicArrayElementType(EffectiveTypeName, OutElementType);
		}
		if (Runtime::IsSetTypeName(EffectiveTypeName))
		{
			return Runtime::SplitSetElementType(EffectiveTypeName, OutElementType);
		}
		if (Runtime::IsMultiSetTypeName(EffectiveTypeName) || Runtime::IsOrderedMultiSetTypeName(EffectiveTypeName))
		{
			return Runtime::ParseMultiSetElementType(
			    EffectiveTypeName,
			    OutElementType);
		}
		if (Runtime::IsDequeTypeName(EffectiveTypeName))
		{
			return Runtime::ParseDequeElementType(EffectiveTypeName, OutElementType);
		}
		if (Runtime::IsQueueTypeName(EffectiveTypeName))
		{
			return Runtime::ParseQueueElementType(EffectiveTypeName, OutElementType);
		}
		if (Runtime::IsStackTypeName(EffectiveTypeName))
		{
			return Runtime::ParseStackElementType(EffectiveTypeName, OutElementType);
		}
		return false;
	}

	bool VeroScriptParser::TryGetBraceMapValueType(const std::string& TypeName, std::string& OutValueType) const
	{
		const std::string EffectiveTypeName = ResolveBraceInitializerTypeName(TypeName);
		std::string KeyType;
		if (Runtime::IsMapTypeName(EffectiveTypeName))
		{
			if (!Runtime::SplitMapType(EffectiveTypeName, KeyType, OutValueType))
			{
				return false;
			}
			if (Runtime::IsMultiMapTypeName(EffectiveTypeName))
			{
				OutValueType = "array<" + OutValueType + ">";
			}
			return true;
		}
		if (Runtime::IsOrderedMapTypeName(EffectiveTypeName))
		{
			if (!Runtime::SplitOrderedMapType(EffectiveTypeName, KeyType, OutValueType))
			{
				return false;
			}
			if (Runtime::IsOrderedMultiMapTypeName(EffectiveTypeName))
			{
				OutValueType = "array<" + OutValueType + ">";
			}
			return true;
		}
		return false;
	}

	bool VeroScriptParser::LooksLikeDecltypeTypeAt(const std::size_t Index) const
	{
		return Index + 1 < Tokens.size() &&
		    Tokens[Index].Kind == ETokenKind::Identifier &&
		    Tokens[Index].Lexeme == "decltype" &&
		    Tokens[Index + 1].Kind == ETokenKind::Symbol &&
		    Tokens[Index + 1].Lexeme == "(";
	}

	bool VeroScriptParser::TrySkipDecltypeTypeTokens(std::size_t& Index) const
	{
		if (!LooksLikeDecltypeTypeAt(Index))
		{
			return false;
		}
		std::size_t Scan = Index + 2;
		if (Scan >= Tokens.size() || Tokens[Scan].Lexeme == ")")
		{
			return false;
		}
		int ParenDepth = 1;
		int BracketDepth = 0;
		int BraceDepth = 0;
		while (Scan < Tokens.size() && ParenDepth > 0)
		{
			const auto Lex = Tokens[Scan].Lexeme;
			if (Lex == "(") ++ParenDepth;
			else if (Lex == ")") --ParenDepth;
			else if (Lex == "[") ++BracketDepth;
			else if (Lex == "]" && BracketDepth > 0) --BracketDepth;
			else if (Lex == "{") ++BraceDepth;
			else if (Lex == "}" && BraceDepth > 0) --BraceDepth;
			else if (Tokens[Scan].Kind == ETokenKind::EndOfFile) return false;
			++Scan;
		}
		if (ParenDepth != 0 || BracketDepth != 0 || BraceDepth != 0)
		{
			return false;
		}
		Index = Scan;
		return true;
	}

	std::string VeroScriptParser::ParseDecltypeTypeName(
	    const bool bAllowDecltypeAuto,
	    FPlaceholderSpec* OutPlaceholder)
	{
		const std::size_t Begin = Current;
		const FSourceLocation Location = Peek().Location;
		if (!Match(ETokenKind::Identifier) || Previous().Lexeme != "decltype")
		{
			ReportErrorAt(Peek(), "expected 'decltype'");
			return {};
		}
		if (!MatchSymbol("("))
		{
			ReportErrorAt(Peek(), "expected '(' after 'decltype'");
			return {};
		}
		if (CheckSymbol(")"))
		{
			ReportErrorAt(Peek(), "decltype(...) requires an expression operand");
			return {};
		}
		if (Check(ETokenKind::Keyword) && Peek().Lexeme == "auto" &&
		    Current + 1 < Tokens.size() && Tokens[Current + 1].Lexeme == ")")
		{
			Advance(); // auto
			Advance(); // )
			if (!bAllowDecltypeAuto)
			{
				ReportErrorAt(Location, "'decltype(auto)' is only allowed as a standalone placeholder type");
				return {};
			}
			if (OutPlaceholder)
			{
				OutPlaceholder->Kind = EPlaceholderKind::DecltypeAuto;
				OutPlaceholder->Location = Location;
				if (!SourceText.empty() && Current > Begin)
				{
					OutPlaceholder->SourceRange = CaptureSourceRange(Begin, Current);
				}
			}
			return "decltype(auto)";
		}

		// Detect whether the operand is wrapped in an extra pair of grouping parentheses,
		// distinguishing `decltype(x)` from `decltype((x))`.
		bool bInnerParenthesized = false;
		if (CheckSymbol("("))
		{
			std::size_t Scan = Current + 1;
			int Depth = 1;
			while (Scan < Tokens.size() && Depth > 0)
			{
				if (Tokens[Scan].Lexeme == "(") ++Depth;
				else if (Tokens[Scan].Lexeme == ")") --Depth;
				++Scan;
			}
			if (Depth == 0 && Scan < Tokens.size() && Tokens[Scan].Lexeme == ")")
			{
				bInnerParenthesized = true;
			}
		}

		const std::size_t ExprBegin = Current;
		std::unique_ptr<FExpr> Operand;
		if (bDeclarationOutline)
		{
			int Depth = 0;
			while (!IsAtEnd())
			{
				if (CheckSymbol("(")) ++Depth;
				else if (CheckSymbol(")"))
				{
					if (Depth == 0) break;
					--Depth;
				}
				Advance();
			}
		}
		else
		{
			Operand = ParseExpression();
			if (!Operand || bHasError)
			{
				if (!bHasError)
				{
					ReportErrorAt(Peek(), "expected expression inside decltype(...)");
				}
				return {};
			}
		}
		const std::size_t ExprEnd = Current;
		if (!MatchSymbol(")"))
		{
			ReportErrorAt(Peek(), "expected ')' after decltype expression");
			return {};
		}

		std::string ExprSource;
		for (std::size_t I = ExprBegin; I < ExprEnd; ++I)
		{
			const auto Lex = Tokens[I].Lexeme;
			if (!ExprSource.empty() && Lex != ")" && Lex != "]" && Lex != "." && Lex != "::" &&
			    Lex != "," && ExprSource.back() != '(' && ExprSource.back() != '[' &&
			    ExprSource.back() != '.' && ExprSource.back() != ':')
			{
				ExprSource.push_back(' ');
			}
			ExprSource.append(Lex);
		}
		std::string TypeText = "decltype(" + ExprSource + ")";
		if (Program)
		{
			FDecltypeTypeSpec Spec;
			Spec.TypeText = TypeText;
			Spec.ExpressionSource = std::move(ExprSource);
			Spec.Expression = std::move(Operand);
			Spec.bInnerParenthesized = bInnerParenthesized;
			Spec.Location = Location;
			if (!SourceText.empty() && Current > Begin)
			{
				Spec.SourceRange = CaptureSourceRange(Begin, Current);
			}
			Program->DecltypeSpecs.push_back(std::move(Spec));
		}
		return TypeText;
	}

	bool VeroScriptParser::TypeNameMentionsActiveTypePack(const std::string_view TypeName) const
	{
		if (ActiveTypePackParams.empty() || TypeName.empty())
		{
			return false;
		}
		std::size_t Index = 0;
		while (Index < TypeName.size())
		{
			const unsigned char Ch = static_cast<unsigned char>(TypeName[Index]);
			if ((Ch >= 'a' && Ch <= 'z') || (Ch >= 'A' && Ch <= 'Z') || Ch == '_')
			{
				const std::size_t Start = Index;
				++Index;
				while (Index < TypeName.size())
				{
					const unsigned char C2 = static_cast<unsigned char>(TypeName[Index]);
					if ((C2 >= 'a' && C2 <= 'z') || (C2 >= 'A' && C2 <= 'Z') ||
					    (C2 >= '0' && C2 <= '9') || C2 == '_')
					{
						++Index;
					}
					else
					{
						break;
					}
				}
				if (ActiveTypePackParams.count(std::string(TypeName.substr(Start, Index - Start))) != 0)
				{
					return true;
				}
			}
			else
			{
				++Index;
			}
		}
		return false;
	}
}
