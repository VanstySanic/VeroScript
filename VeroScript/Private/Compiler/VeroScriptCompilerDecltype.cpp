// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptLexer.h"
#include "VeroScriptMemberAccess.h"
#include "VeroScriptParser.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace VeroScript
{
	namespace
	{
		bool PositionStrictlyBefore(
		    const FAnnotationSourcePosition& Left,
		    const FSourceLocation& Right) noexcept
		{
			if (Left.Line == 0 || Right.Line == 0)
			{
				return false;
			}
			return Left.Line < Right.Line || (Left.Line == Right.Line && Left.Column < Right.Column);
		}

		bool PositionStrictlyBefore(
		    const FAnnotationSourcePosition& Left,
		    const FAnnotationSourcePosition& Right) noexcept
		{
			if (Left.Line == 0 || Right.Line == 0)
			{
				return false;
			}
			return Left.Line < Right.Line || (Left.Line == Right.Line && Left.Column < Right.Column);
		}

		std::size_t FindMatchingCloseParen(std::string_view Text, std::size_t OpenIndex) noexcept
		{
			int Depth = 0;
			bool bInString = false;
			bool bInChar = false;
			for (std::size_t I = OpenIndex; I < Text.size(); ++I)
			{
				const char C = Text[I];
				if (bInString)
				{
					if (C == '\\' && I + 1 < Text.size()) { ++I; continue; }
					if (C == '"') bInString = false;
					continue;
				}
				if (bInChar)
				{
					if (C == '\\' && I + 1 < Text.size()) { ++I; continue; }
					if (C == '\'') bInChar = false;
					continue;
				}
				if (C == '"') { bInString = true; continue; }
				if (C == '\'') { bInChar = true; continue; }
				if (C == '(') ++Depth;
				else if (C == ')')
				{
					--Depth;
					if (Depth == 0)
					{
						return I;
					}
				}
			}
			return std::string_view::npos;
		}
	}

	bool VeroScriptCompiler::IsExpressionParenthesized(const FExpr& Expression) noexcept
	{
		if (Expression.Kind == EExprKind::Identifier)
		{
			const auto& Ident = static_cast<const FIdentifierExpr&>(Expression);
			if (PositionStrictlyBefore(Expression.SourceRange.Position.Begin, Expression.Location))
			{
				return true;
			}
			if (Expression.SourceRange.End > Expression.SourceRange.Begin &&
			    (Expression.SourceRange.End - Expression.SourceRange.Begin) > Ident.Name.size() + 1)
			{
				return true;
			}
			return false;
		}
		if (Expression.Kind == EExprKind::MemberAccess)
		{
			const auto& Member = static_cast<const FMemberAccessExpr&>(Expression);
			if (Member.Object)
			{
				if (Expression.SourceRange.End > Expression.SourceRange.Begin &&
				    Member.Object->SourceRange.End > Member.Object->SourceRange.Begin)
				{
					return Expression.SourceRange.Begin < Member.Object->SourceRange.Begin;
				}
				return PositionStrictlyBefore(
				    Expression.SourceRange.Position.Begin,
				    Member.Object->SourceRange.Position.Begin);
			}
		}
		return false;
	}

	bool VeroScriptCompiler::ResolveDecltypeExpression(
	    const FExpr& Expression,
	    const bool bInnerParenthesized,
	    std::string& OutResolvedType,
	    const FSourceLocation& Location,
	    const bool bReportErrors) const
	{
		OutResolvedType.clear();
		if (!ActiveProgram)
		{
			return false;
		}
		CheckAnalysisCancellation();
		const FSourceLocation DiagLoc = Location.Line > 0 ? Location : Expression.Location;

		// Expand active parameter packs inside the unevaluated expression when instantiating a pack template.
		std::unique_ptr<FExpr> ExpandedOwner;
		const FExpr* TargetExpr = &Expression;
		if (CompilerDetail::HasAnyPackInBindings(ActiveTypeSubst))
		{
			CompilerDetail::FPackExpansionCallbacks Callbacks;
			Callbacks.SubstituteType = [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
			{
				return SubstituteTypeNameWith(T, S);
			};
			Callbacks.ReportError = [this, bReportErrors](const std::string& Msg, const FSourceLocation& Loc)
			{
				if (bReportErrors) ReportError(Msg, Loc);
			};
			bool bOk = true;
			ExpandedOwner = CompilerDetail::ExpandPackSyntaxInExpr(Expression, ActiveTypeSubst, Callbacks, bOk);
			if (!bOk || !ExpandedOwner)
			{
				return false;
			}
			TargetExpr = ExpandedOwner.get();
		}

		// Reject forbidden contextless / unexpanded forms immediately.
		switch (TargetExpr->Kind)
		{
		case EExprKind::NullptrLiteral:
			if (bReportErrors)
			{
				ReportError("cannot deduce type of untyped null literal in decltype", DiagLoc);
			}
			return false;
		case EExprKind::PackExpansion:
			if (bReportErrors)
			{
				ReportError("unexpanded parameter pack in decltype", DiagLoc);
			}
			return false;
		case EExprKind::ArrayInit:
			if (static_cast<const FArrayInitExpr&>(*TargetExpr).TypeName.empty())
			{
				if (bReportErrors)
				{
					ReportError("cannot deduce type of untyped braced-init-list in decltype", DiagLoc);
				}
				return false;
			}
			break;
		case EExprKind::MapInit:
			if (static_cast<const FMapInitExpr&>(*TargetExpr).TypeName.empty())
			{
				if (bReportErrors)
				{
					ReportError("cannot deduce type of untyped map-init-list in decltype", DiagLoc);
				}
				return false;
			}
			break;
		default:
			break;
		}

		const auto FormatDeclaredType = [this](const std::string& BaseType, const bool bIsConst, const bool bIsRef) -> std::string
		{
			const auto Norm = NormalizeTypeQualifiers(BaseType, bIsConst, CurrentModulePath);
			if (bIsRef)
			{
				return Norm.bSlotConst ? ("const ref " + Norm.ValueType()) : ("ref " + Norm.ValueType());
			}
			return Norm.CanonicalElementType();
		};

		// Rule 1: Unparenthesized id-expression or member access takes the declared type.
		if (!bInnerParenthesized && TargetExpr->Kind == EExprKind::Identifier)
		{
			const auto& Ident = static_cast<const FIdentifierExpr&>(*TargetExpr);
			const std::string& Name = Ident.Name;

			// 1a. Lexical local / parameter / static-local / enum / template constant
			for (auto ScopeIt = Scopes.rbegin(); ScopeIt != Scopes.rend(); ++ScopeIt)
			{
				if (const auto EnumIt = ScopeIt->EnumConstants.find(Name); EnumIt != ScopeIt->EnumConstants.end())
				{
					const auto TypeIt = EnumConstantTypeNames.find(EnumIt->second);
					OutResolvedType = (TypeIt != EnumConstantTypeNames.end() && !TypeIt->second.empty())
					    ? TypeIt->second
					    : std::string{"int"};
					return true;
				}
				if (const auto StaticIt = ScopeIt->StaticLocals.find(Name); StaticIt != ScopeIt->StaticLocals.end())
				{
					const auto TypeIt = GlobalVarTypes.find(StaticIt->second);
					if (TypeIt != GlobalVarTypes.end())
					{
						const bool bConst = GlobalVarConsts.count(StaticIt->second) != 0;
						OutResolvedType = FormatDeclaredType(TypeIt->second, bConst, false);
						return true;
					}
				}
				if (const auto LocalIt = ScopeIt->LocalTypes.find(Name); LocalIt != ScopeIt->LocalTypes.end())
				{
					const bool bRef = ScopeIt->LocalRefs.count(Name) != 0;
					const bool bConst = ScopeIt->LocalConsts.count(Name) != 0;
					OutResolvedType = FormatDeclaredType(LocalIt->second, bConst, bRef);
					return true;
				}
				if (const auto ConstIt = ScopeIt->TemplateConstants.find(Name); ConstIt != ScopeIt->TemplateConstants.end())
				{
					std::string ValType;
					if (TryResolveExprTypeName(*TargetExpr, ValType) && !ValType.empty())
					{
						OutResolvedType = ValType;
						return true;
					}
				}
			}

			// 1b. Template value parameter in ActiveTypeSubst
			if (const auto SubIt = ActiveTypeSubst.find(Name); SubIt != ActiveTypeSubst.end())
			{
				if (SubIt->second.rfind("@value:", 0) == 0)
				{
					std::string ValType;
					if (TryResolveExprTypeName(*TargetExpr, ValType) && !ValType.empty())
					{
						OutResolvedType = ValType;
						return true;
					}
				}
			}

			// 1c. Implicit `this` field (takes field's OWN declared type, ignoring const-method qualifier)
			if (!CurrentOwnerTypeLinkage.empty())
			{
				std::string FieldType;
				if (FindFieldTypeOnOwnerType(CurrentOwnerTypeLinkage, Name, FieldType))
				{
					if (!ValidateThisFieldAccess(DiagLoc, Name))
					{
						return false;
					}
					bool bFieldConst = false;
					FindFieldIsConstOnOwnerType(CurrentOwnerTypeLinkage, Name, bFieldConst);
					OutResolvedType = FormatDeclaredType(FieldType, bFieldConst, false);
					return true;
				}
			}

			// 1d. Module-scope / namespace global variable
			const std::string GlobalLinkage = ResolveGlobalLinkageName(Name, CurrentModulePath);
			if (!GlobalLinkage.empty())
			{
				if (const auto GlobalIt = GlobalVarTypes.find(GlobalLinkage); GlobalIt != GlobalVarTypes.end())
				{
					const bool bConst = GlobalVarConsts.count(GlobalLinkage) != 0;
					OutResolvedType = FormatDeclaredType(GlobalIt->second, bConst, false);
					return true;
				}
			}

			// 1e. Enum constant
			const std::string EnumLinkage = ResolveEnumConstantLinkageName(Name, CurrentModulePath);
			if (!EnumLinkage.empty())
			{
				const auto TypeIt = EnumConstantTypeNames.find(EnumLinkage);
				OutResolvedType = (TypeIt != EnumConstantTypeNames.end() && !TypeIt->second.empty())
				    ? TypeIt->second
				    : std::string{"int"};
				return true;
			}

			// 1f. Check if it is a unique non-template free function (reject overloaded sets / open templates).
			const std::vector<std::string> LookupNames = BuildFreeFunctionLookupNames(Name, CurrentModulePath);
			std::vector<const FFunctionDecl*> MatchingFns;
			std::vector<std::size_t> MergedIndices;
			for (const auto Index : FindDeclarationCandidates(SourceFunctionNames, LookupNames, MergedIndices))
			{
				const auto& Fn = ActiveProgram->Functions[Index];
				if (CanAccessSymbol(Fn.ModulePath, Fn.bExported, CurrentModulePath))
				{
					MatchingFns.push_back(&Fn);
				}
			}
			if (MatchingFns.size() > 1)
			{
				if (bReportErrors)
				{
					ReportError("ambiguous overloaded function in decltype: " + Name, DiagLoc);
				}
				return false;
			}
			if (MatchingFns.size() == 1)
			{
				if (!TemplateParameterNames(*MatchingFns[0]).empty() && !Ident.bExplicitTemplateArguments && Ident.TypeArgs.empty())
				{
					if (bReportErrors)
					{
						ReportError("cannot deduce type of uninstantiated function template in decltype: " + Name, DiagLoc);
					}
					return false;
				}
				std::string FnType;
				if (TryResolveExprTypeName(*TargetExpr, FnType) && !FnType.empty())
				{
					OutResolvedType = FnType;
					return true;
				}
			}

			if (bReportErrors)
			{
				ReportError("undeclared identifier in decltype: " + Name, DiagLoc);
			}
			return false;
		}

		if (!bInnerParenthesized && TargetExpr->Kind == EExprKind::MemberAccess)
		{
			const auto& Member = static_cast<const FMemberAccessExpr&>(*TargetExpr);
			if (!Member.Object)
			{
				return false;
			}
			// 2a. Namespace-qualified global
			std::string QualifiedGlobal;
			if (TryResolveNamespaceQualifiedGlobal(*Member.Object, Member.Member, QualifiedGlobal))
			{
				if (const auto It = GlobalVarTypes.find(QualifiedGlobal); It != GlobalVarTypes.end())
				{
					const bool bConst = GlobalVarConsts.count(QualifiedGlobal) != 0;
					OutResolvedType = FormatDeclaredType(It->second, bConst, false);
					return true;
				}
			}
			// 2b. Enum-qualified constant
			std::int64_t EnumVal = 0;
			std::string EnumDisplay;
			std::string ScopedEnumType;
			std::string UnderlyingType;
			if (TryResolveEnumQualifiedConstant(
			        *Member.Object, Member.Member, EnumVal, EnumDisplay, &ScopedEnumType, &UnderlyingType))
			{
				OutResolvedType = !ScopedEnumType.empty()
				    ? ScopedEnumType
				    : (!UnderlyingType.empty() ? UnderlyingType : std::string{"int"});
				return true;
			}
			// 2c. Static field
			std::string StaticGlobal, StaticType, AccessOwner;
			bool bStaticConst = false, bTypeReceiver = false;
			if (TryResolveStaticField(
			        *Member.Object, Member.Member, StaticGlobal, StaticType,
			        bStaticConst, AccessOwner, bTypeReceiver))
			{
				if (!ValidateMemberAccess(DiagLoc, AccessOwner, Member.Member, false))
				{
					return false;
				}
				OutResolvedType = FormatDeclaredType(StaticType, bStaticConst, false);
				return true;
			}
			// 2d. Instance field (takes field's OWN declared type, NOT affected by receiver constness)
			std::string ObjectType;
			if (TryResolveExprTypeName(*Member.Object, ObjectType) && !ObjectType.empty())
			{
				std::string FieldType;
				if (FindFieldTypeOnOwnerType(ObjectType, Member.Member, FieldType))
				{
					if (!ValidateMemberAccess(DiagLoc, ObjectType, Member.Member, false))
					{
						return false;
					}
					bool bFieldConst = false;
					FindFieldIsConstOnOwnerType(ObjectType, Member.Member, bFieldConst);
					OutResolvedType = FormatDeclaredType(FieldType, bFieldConst, false);
					return true;
				}
			}
			// Otherwise fall through to general expression rule (e.g. property getter / host member).
		}

		// Rule 2: Parenthesized expression or general expression.
		// Perform non-evaluating static validation of subexpressions where TryResolveExprRawTypeName
		// might silently return false or skip access checks.
		if (TargetExpr->Kind == EExprKind::MemberAccess)
		{
			const auto& Member = static_cast<const FMemberAccessExpr&>(*TargetExpr);
			if (Member.Object)
			{
				std::string ObjType;
				if (TryResolveExprTypeName(*Member.Object, ObjType) && !ObjType.empty())
				{
					std::string FieldType;
					if (FindFieldTypeOnOwnerType(ObjType, Member.Member, FieldType))
					{
						if (!ValidateMemberAccess(DiagLoc, ObjType, Member.Member, false))
						{
							return false;
						}
					}
				}
			}
		}

		// Validate index expressions statically (Z8/T3/Z10: invalid builtin index must be rejected).
		if (TargetExpr->Kind == EExprKind::IndexAccess)
		{
			const auto& IndexExpr = static_cast<const FIndexAccessExpr&>(*TargetExpr);
			if (IndexExpr.Object && IndexExpr.Index)
			{
				std::string ContainerType;
				std::string IndexType;
				if (!TryResolveExprTypeName(*IndexExpr.Object, ContainerType) || ContainerType.empty())
				{
					if (bReportErrors)
					{
						ReportError("cannot resolve container type in decltype index expression", DiagLoc);
					}
					return false;
				}
				if (!TryResolveExprTypeName(*IndexExpr.Index, IndexType) || IndexType.empty())
				{
					if (bReportErrors)
					{
						ReportError("cannot resolve index type in decltype index expression", DiagLoc);
					}
					return false;
				}
				const std::string BareContainer(Runtime::StripAllConstQualifiers(ContainerType));
				if (Runtime::IsDynamicArrayTypeName(BareContainer) ||
				    Runtime::IsNativeArrayTypeName(BareContainer) ||
				    BareContainer.rfind("deque<", 0) == 0)
				{
					const std::string BareIdx(Runtime::StripAllConstQualifiers(IndexType));
					if (!IsSignedIntegerTypeName(BareIdx) &&
					    BareIdx != "unsigned int" && BareIdx != "uint" &&
					    BareIdx != "uint8" && BareIdx != "uint16" &&
					    BareIdx != "uint32" && BareIdx != "uint64")
					{
						if (bReportErrors)
						{
							ReportError("array index must be an integer type, got " + IndexType, IndexExpr.Index->Location);
						}
						return false;
					}
				}
				else if (std::string KeyType, ValType;
				         ParseMapTypeForCompile(BareContainer, KeyType, ValType) ||
				         ParseOrderedMapTypeForCompile(BareContainer, KeyType, ValType))
				{
					if (!CanAssignBetweenTypes(KeyType, IndexType, false))
					{
						if (bReportErrors)
						{
							ReportError("map key type mismatch in decltype: expected " + KeyType + ", got " + IndexType,
							    IndexExpr.Index->Location);
						}
						return false;
					}
				}
			}
		}

		std::string RawType;
		if (!TryResolveExprRawTypeName(*TargetExpr, RawType) || RawType.empty())
		{
			if (bReportErrors && !HasError())
			{
				ReportError("cannot determine type of expression in decltype", DiagLoc);
			}
			return false;
		}
		if (RawType == "nullptr")
		{
			if (bReportErrors)
			{
				ReportError("cannot deduce type of untyped null literal in decltype", DiagLoc);
			}
			return false;
		}

		// If the expression already has a reference raw type (e.g. ref-returning call or ref var),
		// preserve it directly without forming a double reference.
		if (Runtime::IsReferenceTypeName(RawType))
		{
			OutResolvedType = RawType;
			return true;
		}

		// Check if the expression is an addressable borrowable lvalue -> yield reference with effective constness.
		if (CanBindImplicitRefArgument(*TargetExpr, false))
		{
			const bool bSlotConst = IsConstAssignTarget(*TargetExpr);
			const auto Norm = NormalizeTypeQualifiers(RawType, false, CurrentModulePath);
			OutResolvedType = bSlotConst
			    ? ("const ref " + Norm.ValueType())
			    : ("ref " + Norm.ValueType());
			return true;
		}

		// Prvalue (or void).
		if (RawType == "void")
		{
			OutResolvedType = "void";
			return true;
		}
		const auto Norm = NormalizeTypeQualifiers(RawType, false, CurrentModulePath);
		OutResolvedType = Norm.ValueType();
		return true;
	}

	bool VeroScriptCompiler::ResolveDecltypeTypeName(
	    const std::string_view DecltypeText,
	    const std::string& ReferenceModulePath,
	    std::string& OutResolvedType,
	    const FSourceLocation& Location,
	    const bool bReportErrors) const
	{
		OutResolvedType.clear();
		if (!ActiveProgram || DecltypeText.rfind("decltype(", 0) != 0 || DecltypeText.back() != ')')
		{
			return false;
		}
		const std::string Key(DecltypeText);
		if (std::find(ActiveDecltypeStack.begin(), ActiveDecltypeStack.end(), Key) != ActiveDecltypeStack.end())
		{
			if (bReportErrors)
			{
				std::string Chain;
				for (const auto& Item : ActiveDecltypeStack)
				{
					if (!Chain.empty()) Chain += " -> ";
					Chain += Item;
				}
				if (!Chain.empty()) Chain += " -> ";
				Chain += Key;
				ReportError("cyclic decltype dependency: " + Chain, Location);
			}
			return false;
		}

		// Find matching FDecltypeTypeSpec in ActiveProgram->DecltypeSpecs.
		const FDecltypeTypeSpec* MatchedSpec = nullptr;
		for (const FDecltypeTypeSpec& Spec : ActiveProgram->DecltypeSpecs)
		{
			if (Spec.TypeText != DecltypeText)
			{
				continue;
			}
			if (!MatchedSpec)
			{
				MatchedSpec = &Spec;
			}
			if (!ReferenceModulePath.empty() && Spec.Location.FileLabel == ReferenceModulePath)
			{
				MatchedSpec = &Spec;
				break;
			}
		}
		if (!MatchedSpec || !MatchedSpec->Expression)
		{
			// Fallback: parse `decltype(expr)` on the fly (handles deferred fragments or cached ASTs
			// whose DecltypeSpecs were not merged into ActiveProgram->DecltypeSpecs).
			auto CacheIt = ParsedDecltypeCache.find(Key);
			if (CacheIt == ParsedDecltypeCache.end())
			{
				const std::string ProbeSource = "void __vs_decltype_probe() { " + Key + " __v; }";
				VeroScriptLexer Lexer(ProbeSource, "<decltype-probe>");
				auto Tokens = Lexer.Tokenize();
				if (!Lexer.HasError())
				{
					VeroScriptParser Parser(std::move(Tokens), ProbeSource);
					auto ProbeProgram = Parser.ParseProgram();
					if (ProbeProgram && !Parser.HasError() && !ProbeProgram->DecltypeSpecs.empty() &&
					    ProbeProgram->DecltypeSpecs.front().Expression)
					{
						CacheIt = ParsedDecltypeCache.emplace(
						    Key, std::move(ProbeProgram->DecltypeSpecs.front())).first;
					}
				}
			}
			if (CacheIt != ParsedDecltypeCache.end() && CacheIt->second.Expression)
			{
				MatchedSpec = &CacheIt->second;
			}
		}
		if (!MatchedSpec || !MatchedSpec->Expression)
		{
			if (bReportErrors)
			{
				ReportError("unresolved decltype specifier: " + Key, Location);
			}
			return false;
		}

		struct FDecltypeStackGuard
		{
			std::vector<std::string>& Stack;
			~FDecltypeStackGuard() { Stack.pop_back(); }
		};
		ActiveDecltypeStack.push_back(Key);
		FDecltypeStackGuard Guard{ActiveDecltypeStack};

		const std::string SavedModule = CurrentModulePath;
		if (!ReferenceModulePath.empty())
		{
			CurrentModulePath = ReferenceModulePath;
		}
		const bool bOk = ResolveDecltypeExpression(
		    *MatchedSpec->Expression,
		    MatchedSpec->bInnerParenthesized,
		    OutResolvedType,
		    Location.Line > 0 ? Location : MatchedSpec->Location,
		    bReportErrors);
		CurrentModulePath = SavedModule;
		return bOk;
	}

	bool VeroScriptCompiler::ResolveDecltypeInCompoundType(
	    std::string& InOutTypeName,
	    const std::string& ReferenceModulePath,
	    const FSourceLocation& Location,
	    const bool bReportErrors) const
	{
		if (InOutTypeName.find("decltype(") == std::string::npos)
		{
			return true;
		}
		// Never resolve `decltype(auto)` here — that is a standalone placeholder (RET-05).
		if (InOutTypeName == "decltype(auto)")
		{
			return true;
		}

		// Handle outer reference wrapper (`ref decltype(...)` / `const ref decltype(...)`)
		// and reject double references (no reference collapsing in VeroScript 0.8.1).
		if (Runtime::IsReferenceTypeName(InOutTypeName))
		{
			const bool bOuterConstRef = Runtime::IsConstReferenceTypeName(InOutTypeName);
			std::string Inner(Runtime::StripReferenceTypeName(InOutTypeName));
			if (!ResolveDecltypeInCompoundType(Inner, ReferenceModulePath, Location, bReportErrors))
			{
				return false;
			}
			if (Runtime::IsReferenceTypeName(Inner))
			{
				if (bReportErrors)
				{
					ReportError("cannot form reference to reference type: " + InOutTypeName, Location);
				}
				return false;
			}
			if (Inner == "void")
			{
				if (bReportErrors)
				{
					ReportError("cannot form reference to void", Location);
				}
				return false;
			}
			const auto Norm = NormalizeTypeQualifiers(Inner, bOuterConstRef, ReferenceModulePath);
			InOutTypeName = Norm.bSlotConst
			    ? ("const ref " + Norm.ValueType())
			    : ("ref " + Norm.ValueType());
			return true;
		}

		// Handle outer const qualifiers (`const decltype(...)`, `decltype(...) const`, `const decltype(...) const`).
		if (Runtime::HasLeadingConstQualifier(InOutTypeName) || Runtime::HasTrailingConstQualifier(InOutTypeName))
		{
			const bool bLeading = Runtime::HasLeadingConstQualifier(InOutTypeName);
			const bool bTrailing = Runtime::HasTrailingConstQualifier(InOutTypeName);
			std::string Inner(Runtime::StripAllConstQualifiers(InOutTypeName));
			if (!ResolveDecltypeInCompoundType(Inner, ReferenceModulePath, Location, bReportErrors))
			{
				return false;
			}
			if (Runtime::IsReferenceTypeName(Inner))
			{
				// Applying const to a reference type preserves the reference and adds const to its slot/object.
				const bool bRefSlotConst = Runtime::IsConstReferenceTypeName(Inner);
				std::string RefTarget(Runtime::StripReferenceTypeName(Inner));
				if (IsObjectHandleType(std::string(Runtime::StripAllConstQualifiers(RefTarget)), ReferenceModulePath))
				{
					const bool bObjConst = bLeading || Runtime::HasLeadingConstQualifier(RefTarget);
					const bool bSlotConst = bRefSlotConst || bTrailing;
					std::string Base(Runtime::StripAllConstQualifiers(RefTarget));
					std::string Val = bObjConst ? ("const " + Base) : Base;
					InOutTypeName = bSlotConst ? ("const ref " + Val) : ("ref " + Val);
				}
				else
				{
					InOutTypeName = (bRefSlotConst || bLeading || bTrailing)
					    ? ("const ref " + RefTarget)
					    : ("ref " + RefTarget);
				}
				return true;
			}
			const auto Norm = NormalizeTypeQualifiers(Inner, bTrailing, ReferenceModulePath);
			const bool bObjConst = Norm.bObjectConst || (bLeading && Norm.bIsObjectHandle);
			const bool bSlotConst = Norm.bSlotConst || (bLeading && !Norm.bIsObjectHandle) || bTrailing;
			if (Norm.bIsObjectHandle)
			{
				std::string Out = bObjConst ? ("const " + Norm.BaseType) : Norm.BaseType;
				if (bSlotConst) Out += " const";
				InOutTypeName = std::move(Out);
			}
			else
			{
				InOutTypeName = bSlotConst ? (Norm.BaseType + " const") : Norm.BaseType;
			}
			return true;
		}

		// Exact standalone `decltype(...)`
		if (InOutTypeName.rfind("decltype(", 0) == 0)
		{
			const std::size_t Close = FindMatchingCloseParen(InOutTypeName, 8);
			if (Close != std::string::npos && Close + 1 == InOutTypeName.size())
			{
				std::string Resolved;
				if (!ResolveDecltypeTypeName(InOutTypeName, ReferenceModulePath, Resolved, Location, bReportErrors))
				{
					return false;
				}
				InOutTypeName = std::move(Resolved);
				return true;
			}
		}

		// Compound type containing one or more `decltype(...)` segments (e.g. `array<decltype(x)>`,
		// `decltype(x)[4]`, `Box<decltype(x), decltype(y)>`, `fn(decltype(x)) -> decltype(y)`).
		std::string Result;
		Result.reserve(InOutTypeName.size());
		std::size_t Pos = 0;
		while (Pos < InOutTypeName.size())
		{
			const std::size_t Found = InOutTypeName.find("decltype(", Pos);
			if (Found == std::string::npos)
			{
				Result.append(InOutTypeName, Pos, std::string::npos);
				break;
			}
			// Ensure `decltype` is a standalone token, not suffix of an identifier.
			if (Found > 0)
			{
				const char Prev = InOutTypeName[Found - 1];
				if ((Prev >= 'a' && Prev <= 'z') || (Prev >= 'A' && Prev <= 'Z') ||
				    (Prev >= '0' && Prev <= '9') || Prev == '_')
				{
					Result.append(InOutTypeName, Pos, Found + 9 - Pos);
					Pos = Found + 9;
					continue;
				}
			}
			const std::size_t Close = FindMatchingCloseParen(InOutTypeName, Found + 8);
			if (Close == std::string::npos)
			{
				Result.append(InOutTypeName, Pos, std::string::npos);
				break;
			}
			Result.append(InOutTypeName, Pos, Found - Pos);
			const std::string_view Segment(InOutTypeName.data() + Found, Close - Found + 1);
			if (Segment == "decltype(auto)")
			{
				Result.append(Segment);
			}
			else
			{
				std::string Resolved;
				if (!ResolveDecltypeTypeName(Segment, ReferenceModulePath, Resolved, Location, bReportErrors))
				{
					return false;
				}
				Result.append(Resolved);
			}
			Pos = Close + 1;
		}
		InOutTypeName = std::move(Result);
		return true;
	}
}
