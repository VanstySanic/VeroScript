// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAst.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptMemberAccess.h"
#include "VeroScriptModuleMeta.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptStandardLibrary.h"
#include "VeroScriptTemplate.h"

#include <algorithm>
#include <cctype>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace VeroScript
{
	namespace
	{
		std::string TrimView(std::string_view Text)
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

		bool SplitTopLevelGenericApp(
		    const std::string_view TypeName,
		    std::string& OutHead,
		    std::vector<std::string>& OutArgs)
		{
			OutHead.clear();
			OutArgs.clear();
			const std::size_t Open = TypeName.find('<');
			if (Open == std::string_view::npos || TypeName.back() != '>')
			{
				return false;
			}
			int Depth = 0;
			int ParenDepth = 0;
			for (std::size_t I = Open; I < TypeName.size(); ++I)
			{
				const char Ch = TypeName[I];
				if (Ch == '(') ++ParenDepth;
				else if (Ch == ')' && ParenDepth > 0) --ParenDepth;
				else if (ParenDepth == 0)
				{
					if (Ch == '<') ++Depth;
					else if (Ch == '>')
					{
						--Depth;
						if (Depth == 0 && I + 1 != TypeName.size())
						{
							return false;
						}
					}
				}
			}
			if (Depth != 0)
			{
				return false;
			}
			OutHead = TrimView(TypeName.substr(0, Open));
			const std::string_view Inner = TypeName.substr(Open + 1, TypeName.size() - Open - 2);
			if (TrimView(Inner).empty())
			{
				return true;
			}
			int ArgDepth = 0;
			int ArgParen = 0;
			int ArgBracket = 0;
			std::size_t Start = 0;
			for (std::size_t I = 0; I < Inner.size(); ++I)
			{
				const char Ch = Inner[I];
				if (Ch == '<') ++ArgDepth;
				else if (Ch == '>' && ArgDepth > 0) --ArgDepth;
				else if (Ch == '(') ++ArgParen;
				else if (Ch == ')' && ArgParen > 0) --ArgParen;
				else if (Ch == '[') ++ArgBracket;
				else if (Ch == ']' && ArgBracket > 0) --ArgBracket;
				else if (Ch == ',' && ArgDepth == 0 && ArgParen == 0 && ArgBracket == 0)
				{
					OutArgs.push_back(TrimView(Inner.substr(Start, I - Start)));
					Start = I + 1;
				}
			}
			OutArgs.push_back(TrimView(Inner.substr(Start)));
			return true;
		}

		bool IsIntegralScalarName(const std::string_view Name)
		{
			return Name == "char" || Name == "signed char" || Name == "unsigned char" ||
			       Name == "int8" || Name == "uint8" ||
			       Name == "int16" || Name == "uint16" ||
			       Name == "int32" || Name == "uint32" ||
			       Name == "int64" || Name == "uint64" ||
			       Name == "int" || Name == "unsigned" || Name == "unsigned int" ||
			       Name == "short" || Name == "ushort" || Name == "unsigned short" ||
			       Name == "long" || Name == "ulong" || Name == "unsigned long" ||
			       Name == "byte" || Name == "sbyte";
		}

		bool IsFloatingPointScalarName(const std::string_view Name)
		{
			return Name == "float" || Name == "double";
		}

		bool IsStandardSharedHead(const std::string_view Head)
		{
			return Head == "handle" || Head == "std.handle" || Head == "shared" || Head == "std.shared";
		}

		bool IsStandardWeakHead(const std::string_view Head)
		{
			return Head == "weak" || Head == "std.weak";
		}

		bool IsStandardBuiltinWrapperHead(const std::string_view Head)
		{
			return IsStandardSharedHead(Head) || IsStandardWeakHead(Head) ||
			       Head == "optional" || Head == "std.optional" ||
			       Head == "pair" || Head == "std.pair" ||
			       Head == "task" || Head == "std.task" ||
			       Head == "channel" || Head == "std.channel" ||
			       Head == "array" || Head == "std.array" ||
			       Head == "map" || Head == "std.map" ||
			       Head == "multimap" || Head == "std.multimap" ||
			       Head == "ordered_map" || Head == "std.ordered_map" ||
			       Head == "ordered_multimap" || Head == "std.ordered_multimap" ||
			       Head == "set" || Head == "std.set" ||
			       Head == "multiset" || Head == "std.multiset" ||
			       Head == "ordered_multiset" || Head == "std.ordered_multiset" ||
			       Head == "queue" || Head == "std.queue" ||
			       Head == "priority_queue" || Head == "std.priority_queue" ||
			       Head == "stack" || Head == "std.stack" ||
			       Head == "deque" || Head == "std.deque";
		}

		const FBlockStmt& GetConstantBoolReturnBody(const bool bValue)
		{
			static const auto MakeBody = [](const bool bReturnValue) -> std::unique_ptr<FBlockStmt>
			{
				auto Body = std::make_unique<FBlockStmt>();
				auto ReturnStmt = std::make_unique<FReturnStmt>(std::make_unique<FBooleanLiteralExpr>(bReturnValue));
				Body->Statements.push_back(std::move(ReturnStmt));
				return Body;
			};
			static const std::unique_ptr<FBlockStmt> TrueBody = MakeBody(true);
			static const std::unique_ptr<FBlockStmt> FalseBody = MakeBody(false);
			return bValue ? *TrueBody : *FalseBody;
		}

		struct FUnprivilegedScopeGuard;
	}

	struct FTraitEvalHelper
	{
		struct FUnprivilegedScopeGuard
		{
			VeroScriptCompiler& Compiler;
			std::string SavedOwner;
			std::string SavedAccess;
			bool SavedHasError;
			FScriptError SavedError;
			std::size_t SavedDiagCount;

			explicit FUnprivilegedScopeGuard(VeroScriptCompiler& InCompiler)
			    : Compiler(InCompiler)
			    , SavedOwner(InCompiler.CurrentOwnerTypeLinkage)
			    , SavedAccess(InCompiler.CurrentAccessFunctionLinkage)
			    , SavedHasError(InCompiler.bHasError)
			    , SavedError(InCompiler.Error)
			    , SavedDiagCount(InCompiler.Diagnostics.size())
			{
				Compiler.CurrentOwnerTypeLinkage.clear();
				Compiler.CurrentAccessFunctionLinkage.clear();
				Compiler.bHasError = false;
			}

			~FUnprivilegedScopeGuard()
			{
				Compiler.CurrentOwnerTypeLinkage = std::move(SavedOwner);
				Compiler.CurrentAccessFunctionLinkage = std::move(SavedAccess);
				Compiler.bHasError = SavedHasError;
				Compiler.Error = std::move(SavedError);
				Compiler.Diagnostics.resize(SavedDiagCount);
			}
		};

		// Canonicalize a type for std::traits without decaying unscoped enums to their underlying integer type.
		static bool CanonicalizeTraitType(
		    const VeroScriptCompiler& Compiler,
		    const std::string& RawInput,
		    const std::string& ReferenceModulePath,
		    std::string& OutCanonical,
		    bool& OutDependent,
		    std::string& OutError,
		    const int Depth = 0)
		{
			if (Depth > 64)
			{
				OutError = "circular or overly nested type in std::traits: " + RawInput;
				return false;
			}

			std::string TypeName = TrimView(Compiler.SubstituteTypeName(RawInput));
			if (TypeName.empty())
			{
				OutError = "empty type argument in std::traits";
				return false;
			}

			if (TypeName == "auto" || TypeName == "auto const" || TypeName == "const auto" ||
			    TypeName == "decltype(auto)" || CompilerDetail::IsPackBinding(TypeName) ||
			    CompilerDetail::TypeTextEndsWithEllipsis(TypeName))
			{
				OutDependent = true;
				OutCanonical = TypeName;
				return true;
			}

			// Handle reference layer first.
			if (Runtime::IsReferenceTypeName(TypeName))
			{
				bool bConstRef = Runtime::IsConstReferenceTypeName(TypeName);
				std::string InnerRaw(Runtime::StripReferenceTypeName(TypeName));
				std::string InnerCanon;
				bool bInnerDependent = false;
				if (!CanonicalizeTraitType(Compiler, InnerRaw, ReferenceModulePath, InnerCanon, bInnerDependent, OutError, Depth + 1))
				{
					return false;
				}
				if (bInnerDependent)
				{
					OutDependent = true;
					OutCanonical = (bConstRef ? "const ref " : "ref ") + InnerCanon;
					return true;
				}
				if (Runtime::IsReferenceTypeName(InnerCanon))
				{
					// Already a reference (e.g. from decltype((x)) or alias); keep reference.
					OutCanonical = InnerCanon;
					return true;
				}
				if (Runtime::StripAllConstQualifiers(InnerCanon) == "void")
				{
					OutError = "void reference type is invalid";
					return false;
				}
				if (Runtime::HasTrailingConstQualifier(InnerCanon))
				{
					InnerCanon.erase(InnerCanon.size() - 6);
					bConstRef = true;
				}
				OutCanonical = (bConstRef ? "const ref " : "ref ") + InnerCanon;
				return true;
			}

			// Peel leading/trailing const qualifiers.
			const bool bLeadingConst = Runtime::HasLeadingConstQualifier(TypeName);
			const bool bTrailingConst = Runtime::HasTrailingConstQualifier(TypeName);
			if (bLeadingConst || bTrailingConst)
			{
				std::string BareRaw(Runtime::StripAllConstQualifiers(TypeName));
				std::string InnerCanon;
				bool bInnerDependent = false;
				if (!CanonicalizeTraitType(Compiler, BareRaw, ReferenceModulePath, InnerCanon, bInnerDependent, OutError, Depth + 1))
				{
					return false;
				}
				if (bInnerDependent)
				{
					OutDependent = true;
					OutCanonical = TypeName;
					return true;
				}
				if (Runtime::IsReferenceTypeName(InnerCanon))
				{
					// Adding outer const to a reference type keeps the reference unchanged.
					OutCanonical = InnerCanon;
					return true;
				}
				const bool bCombinedLeading = bLeadingConst || Runtime::HasLeadingConstQualifier(InnerCanon);
				const bool bCombinedTrailing = bTrailingConst || Runtime::HasTrailingConstQualifier(InnerCanon);
				std::string Base(Runtime::StripAllConstQualifiers(InnerCanon));
				if (Base == "void")
				{
					OutCanonical = "void";
					return true;
				}
				if (Compiler.IsObjectHandleType(Base, ReferenceModulePath))
				{
					std::string Out = bCombinedLeading ? ("const " + Base) : Base;
					if (bCombinedTrailing)
					{
						Out += " const";
					}
					OutCanonical = std::move(Out);
					return true;
				}
				OutCanonical = (bCombinedLeading || bCombinedTrailing) ? (Base + " const") : Base;
				return true;
			}

			// Fallback decltype(...) resolution when TYPE-01 has not lowered it yet.
			if (TypeName.rfind("decltype(", 0) == 0 && TypeName.back() == ')')
			{
				if (Compiler.ActiveProgram)
				{
					for (const FDecltypeTypeSpec& Spec : Compiler.ActiveProgram->DecltypeSpecs)
					{
						if (Spec.TypeText == TypeName && Spec.Expression)
						{
							std::string ResolvedExprType;
							bool bResolved = Compiler.TryResolveExprRawTypeName(*Spec.Expression, ResolvedExprType);
							if (!bResolved || ResolvedExprType.empty())
							{
								bResolved = Compiler.TryResolveExprTypeName(*Spec.Expression, ResolvedExprType);
							}
							if (!bResolved || ResolvedExprType.empty())
							{
								OutDependent = true;
								OutCanonical = TypeName;
								return true;
							}
							if (Spec.bInnerParenthesized && !Runtime::IsReferenceTypeName(ResolvedExprType))
							{
								// For parenthesized lvalue expressions `decltype((x))`, yield a reference type.
								const FExpr* Core = Spec.Expression.get();
								bool bIsLvalue = false;
								bool bSlotConst = false;
								if (Core->Kind == EExprKind::Identifier)
								{
									bIsLvalue = true;
									const auto& Ident = static_cast<const FIdentifierExpr&>(*Core);
									for (std::size_t S = Compiler.Scopes.size(); S-- > 0;)
									{
										if (const auto It = Compiler.Scopes[S].Locals.find(Ident.Name); It != Compiler.Scopes[S].Locals.end())
										{
											bSlotConst = Compiler.Scopes[S].LocalConsts.count(Ident.Name) != 0;
											break;
										}
									}
								}
								else if (Core->Kind == EExprKind::MemberAccess || Core->Kind == EExprKind::IndexAccess)
								{
									bIsLvalue = true;
								}
								if (bIsLvalue)
								{
									if (Runtime::HasTrailingConstQualifier(ResolvedExprType))
									{
										ResolvedExprType.erase(ResolvedExprType.size() - 6);
										bSlotConst = true;
									}
									ResolvedExprType = (bSlotConst ? "const ref " : "ref ") + ResolvedExprType;
								}
							}
							return CanonicalizeTraitType(Compiler, ResolvedExprType, ReferenceModulePath, OutCanonical, OutDependent, OutError, Depth + 1);
						}
					}
				}
				// Fallback when DecltypeSpecs were not merged across modules: resolve simple identifier / parenthesized identifier directly from Scopes.
				std::string InnerExpr = TrimView(std::string_view(TypeName).substr(9, TypeName.size() - 10));
				bool bInnerParen = false;
				while (InnerExpr.size() >= 2 && InnerExpr.front() == '(' && InnerExpr.back() == ')')
				{
					bInnerParen = true;
					InnerExpr = TrimView(std::string_view(InnerExpr).substr(1, InnerExpr.size() - 2));
				}
				if (!InnerExpr.empty())
				{
					for (std::size_t S = Compiler.Scopes.size(); S-- > 0;)
					{
						if (const auto It = Compiler.Scopes[S].LocalTypes.find(InnerExpr); It != Compiler.Scopes[S].LocalTypes.end())
						{
							std::string ResolvedExprType = It->second;
							const bool bSlotConst = Compiler.Scopes[S].LocalConsts.count(InnerExpr) != 0;
							if (bInnerParen && !Runtime::IsReferenceTypeName(ResolvedExprType))
							{
								if (Runtime::HasTrailingConstQualifier(ResolvedExprType))
								{
									ResolvedExprType.erase(ResolvedExprType.size() - 6);
								}
								ResolvedExprType = (bSlotConst ? "const ref " : "ref ") + ResolvedExprType;
							}
							return CanonicalizeTraitType(Compiler, ResolvedExprType, ReferenceModulePath, OutCanonical, OutDependent, OutError, Depth + 1);
						}
					}
				}
				OutDependent = true;
				OutCanonical = TypeName;
				return true;
			}

			// Evaluate nested std::traits::*_t<...> transforms.
			std::string GenericHead;
			std::vector<std::string> GenericArgs;
			const bool bHasGeneric = SplitTopLevelGenericApp(TypeName, GenericHead, GenericArgs);
			if (bHasGeneric && StandardLibrary::IsTypeTraitTransform(GenericHead))
			{
				if (!Compiler.IsTypeTraitsLibraryVisible(ReferenceModulePath))
				{
					OutError = "std::traits requires importing \"traits.vs\" or \"core.vs\"";
					return false;
				}
				if (GenericArgs.size() != 1)
				{
					OutError = "std::traits type transformation expects exactly 1 type argument";
					return false;
				}
				std::string ArgCanon;
				bool bArgDependent = false;
				if (!CanonicalizeTraitType(Compiler, GenericArgs[0], ReferenceModulePath, ArgCanon, bArgDependent, OutError, Depth + 1))
				{
					return false;
				}
				if (bArgDependent)
				{
					OutDependent = true;
					OutCanonical = GenericHead + "<" + ArgCanon + ">";
					return true;
				}
				if (GenericHead == "__std_trait_remove_reference_t")
				{
					if (Runtime::IsConstReferenceTypeName(ArgCanon))
					{
						OutCanonical = std::string(Runtime::StripReferenceTypeName(ArgCanon)) + " const";
					}
					else if (Runtime::IsReferenceTypeName(ArgCanon))
					{
						OutCanonical = std::string(Runtime::StripReferenceTypeName(ArgCanon));
					}
					else
					{
						OutCanonical = ArgCanon;
					}
					return true;
				}
				if (GenericHead == "__std_trait_remove_const_t")
				{
					if (Runtime::IsReferenceTypeName(ArgCanon))
					{
						OutCanonical = ArgCanon;
					}
					else if (Runtime::HasTrailingConstQualifier(ArgCanon))
					{
						OutCanonical = ArgCanon.substr(0, ArgCanon.size() - 6);
					}
					else
					{
						OutCanonical = ArgCanon;
					}
					return true;
				}
				if (GenericHead == "__std_trait_add_const_t")
				{
					if (Runtime::IsReferenceTypeName(ArgCanon) || ArgCanon == "void" || Runtime::HasTrailingConstQualifier(ArgCanon))
					{
						OutCanonical = ArgCanon;
					}
					else
					{
						OutCanonical = ArgCanon + " const";
					}
					return true;
				}
				if (GenericHead == "__std_trait_remove_cvref_t")
				{
					std::string Unref = ArgCanon;
					if (Runtime::IsConstReferenceTypeName(Unref))
					{
						Unref = std::string(Runtime::StripReferenceTypeName(Unref)) + " const";
					}
					else if (Runtime::IsReferenceTypeName(Unref))
					{
						Unref = std::string(Runtime::StripReferenceTypeName(Unref));
					}
					if (Runtime::HasTrailingConstQualifier(Unref))
					{
						Unref.erase(Unref.size() - 6);
					}
					OutCanonical = std::move(Unref);
					return true;
				}
			}

			// Reject bare trait transform names without <T>.
			if (!bHasGeneric && StandardLibrary::IsTypeTraitTransform(TypeName))
			{
				OutError = "std::traits type transformation requires a type argument";
				return false;
			}

			// Primitive types and void.
			if (TypeName == "void")
			{
				OutCanonical = "void";
				return true;
			}
			if (Runtime::IsPrimitiveValueTypeName(TypeName))
			{
				OutCanonical = std::string(CanonicalizeNativeScalarTypeName(TrimNativeTypeName(TypeName)));
				return true;
			}
			if (TypeName == "string" || TypeName == "wstring" || TypeName == "variant" ||
			    Runtime::IsFunctionTypeName(TypeName) || Runtime::IsNativeArrayTypeName(TypeName))
			{
				OutCanonical = TypeName;
				return true;
			}

			// Expand std:: type aliases if still spelled with std. or shared.
			if (!bHasGeneric)
			{
				if (const std::string_view StdResolved = StandardLibrary::ResolveTypeName(TypeName); !StdResolved.empty())
				{
					if (StdResolved != TypeName)
					{
						return CanonicalizeTraitType(Compiler, std::string(StdResolved), ReferenceModulePath, OutCanonical, OutDependent, OutError, Depth + 1);
					}
				}
			}

			// Expand user and host type aliases (without decaying unscoped enums).
			{
				const std::string ExpandedUser = Compiler.ExpandUserTypeAlias(TypeName, ReferenceModulePath);
				if (ExpandedUser != TypeName)
				{
					return CanonicalizeTraitType(Compiler, ExpandedUser, ReferenceModulePath, OutCanonical, OutDependent, OutError, Depth + 1);
				}
				const std::string ExpandedHost = Compiler.ExpandHostTypeAlias(TypeName);
				if (ExpandedHost != TypeName)
				{
					return CanonicalizeTraitType(Compiler, ExpandedHost, ReferenceModulePath, OutCanonical, OutDependent, OutError, Depth + 1);
				}
			}

			// Handle generic applications (wrappers, containers, user generic types).
			if (bHasGeneric)
			{
				std::string CanonHead = GenericHead;
				if (const std::string_view StdHead = StandardLibrary::ResolveTypeName(CanonHead); !StdHead.empty())
				{
					CanonHead.assign(StdHead);
				}
				if (CanonHead == "std.handle" || CanonHead == "shared" || CanonHead == "std.shared")
				{
					CanonHead = "handle";
				}
				else if (CanonHead == "std.weak")
				{
					CanonHead = "weak";
				}
				else if (CanonHead == "std.optional")
				{
					CanonHead = "optional";
				}
				else if (CanonHead == "std.pair")
				{
					CanonHead = "pair";
				}

				std::string Built = CanonHead + "<";
				for (std::size_t I = 0; I < GenericArgs.size(); ++I)
				{
					if (I > 0) Built += ",";
					std::string ArgCanon;
					bool bArgDependent = false;
					if (!CanonicalizeTraitType(Compiler, GenericArgs[I], ReferenceModulePath, ArgCanon, bArgDependent, OutError, Depth + 1))
					{
						return false;
					}
					if (bArgDependent)
					{
						OutDependent = true;
					}
					if (!bArgDependent && Runtime::IsReferenceTypeName(ArgCanon))
					{
						OutError = "reference type is not allowed as a template argument for '" + CanonHead + "'";
						return false;
					}
					Built += ArgCanon;
				}
				Built += ">";
				if (OutDependent)
				{
					OutCanonical = std::move(Built);
					return true;
				}
				if (IsStandardBuiltinWrapperHead(CanonHead))
				{
					OutCanonical = std::move(Built);
					return true;
				}
				const std::string Qualified = Compiler.QualifyTypeName(Built, ReferenceModulePath);
				// Verify the generic template exists.
				const std::string BaseQual = Compiler.QualifyTypeName(CanonHead, ReferenceModulePath);
				bool bValidGeneric = Compiler.IsClassOrStructType(Qualified) || Compiler.IsInterfaceTypeName(Qualified);
				if (!bValidGeneric && Compiler.ActiveProgram)
				{
					for (const auto& S : Compiler.ActiveProgram->Structs)
					{
						if (Compiler.CanAccessSymbol(S.ModulePath, S.bExported, ReferenceModulePath) &&
						    (S.Name == CanonHead || Compiler.GetSymbolLinkageName(S.ModulePath, S.bExported, S.Name) == BaseQual))
						{
							bValidGeneric = true;
							break;
						}
					}
					if (!bValidGeneric)
					{
						for (const auto& C : Compiler.ActiveProgram->Classes)
						{
							if (Compiler.CanAccessSymbol(C.ModulePath, C.bExported, ReferenceModulePath) &&
							    (C.Name == CanonHead || Compiler.GetSymbolLinkageName(C.ModulePath, C.bExported, C.Name) == BaseQual))
							{
								bValidGeneric = true;
								break;
							}
						}
					}
					if (!bValidGeneric)
					{
						for (const auto& I : Compiler.ActiveProgram->Interfaces)
						{
							if (Compiler.CanAccessSymbol(I.ModulePath, I.bExported, ReferenceModulePath) &&
							    (I.Name == CanonHead || Compiler.GetSymbolLinkageName(I.ModulePath, I.bExported, I.Name) == BaseQual))
							{
								bValidGeneric = true;
								break;
							}
						}
					}
				}
				if (!bValidGeneric)
				{
					OutError = "unknown generic type in std::traits: " + RawInput;
					return false;
				}
				OutCanonical = Qualified;
				return true;
			}

			// Non-generic user or host type: check active template parameters first.
			if (Compiler.ActiveTypeSubst.empty())
			{
				// Check if TypeName is a declared enum, interface, struct, class, or host type.
			}
			const std::string Qualified = Compiler.QualifyTypeName(TypeName, ReferenceModulePath);

			// Check script enums (both scoped and unscoped).
			if (Compiler.ActiveProgram)
			{
				for (const FEnumDecl& EnumDecl : Compiler.ActiveProgram->Enums)
				{
					if (!Compiler.CanAccessSymbol(EnumDecl.ModulePath, EnumDecl.bExported, ReferenceModulePath))
					{
						continue;
					}
					const std::string Linkage = Compiler.GetSymbolLinkageName(EnumDecl.ModulePath, EnumDecl.bExported, EnumDecl.Name);
					if (EnumDecl.Name == TypeName || Linkage == Qualified || Linkage == TypeName)
					{
						OutCanonical = Linkage;
						return true;
					}
				}
			}

			if (Compiler.ActiveBindings)
			{
				if (const FHostTypeDesc* HostType = Compiler.ActiveBindings->FindType(Qualified))
				{
					OutCanonical = Qualified;
					return true;
				}
				if (const FHostTypeDesc* HostType = Compiler.ActiveBindings->FindType(TypeName))
				{
					OutCanonical = TypeName;
					return true;
				}
			}

			if (Compiler.IsInterfaceTypeName(Qualified) || Compiler.IsClassOrStructType(Qualified) || Compiler.IsEnumTypeName(Qualified))
			{
				OutCanonical = Qualified;
				return true;
			}

			// Check if this is an unsubstituted template parameter of an enclosing template.
			if (Compiler.ActiveProgram)
			{
				// If it's a bare identifier currently in ActiveTypeSubst as a key with empty value, treat as dependent.
				if (const auto Found = Compiler.ActiveTypeSubst.find(TypeName); Found != Compiler.ActiveTypeSubst.end() && Found->second.empty())
				{
					OutDependent = true;
					OutCanonical = TypeName;
					return true;
				}
			}

			OutError = "unknown type in std::traits: " + RawInput;
			return false;
		}

		static bool IsEnumCanonicalType(const VeroScriptCompiler& Compiler, const std::string& Bare, const std::string& ReferenceModulePath)
		{
			if (Compiler.ActiveProgram)
			{
				for (const FEnumDecl& EnumDecl : Compiler.ActiveProgram->Enums)
				{
					if (!Compiler.CanAccessSymbol(EnumDecl.ModulePath, EnumDecl.bExported, ReferenceModulePath))
					{
						continue;
					}
					const std::string Linkage = Compiler.GetSymbolLinkageName(EnumDecl.ModulePath, EnumDecl.bExported, EnumDecl.Name);
					if (EnumDecl.Name == Bare || Linkage == Bare)
					{
						return true;
					}
				}
			}
			if (Compiler.ActiveBindings)
			{
				if (const FHostTypeDesc* HostType = Compiler.ActiveBindings->FindType(Bare))
				{
					return HostType->Kind == EHostTypeKind::Enum;
				}
			}
			return Compiler.IsEnumTypeName(Bare);
		}

		static bool IsInterfaceCanonicalType(const VeroScriptCompiler& Compiler, const std::string& Bare)
		{
			return Compiler.IsInterfaceTypeName(Bare);
		}

		static bool IsSharedWrapperCanonicalType(const std::string& Bare)
		{
			std::string Head;
			std::vector<std::string> Args;
			return SplitTopLevelGenericApp(Bare, Head, Args) && IsStandardSharedHead(Head) && Args.size() == 1;
		}

		static bool IsWeakWrapperCanonicalType(const std::string& Bare)
		{
			std::string Head;
			std::vector<std::string> Args;
			return SplitTopLevelGenericApp(Bare, Head, Args) && IsStandardWeakHead(Head) && Args.size() == 1;
		}

		static bool IsStructCanonicalType(const VeroScriptCompiler& Compiler, const std::string& Bare, const std::string& ReferenceModulePath)
		{
			if (IsSharedWrapperCanonicalType(Bare) || IsWeakWrapperCanonicalType(Bare) ||
			    IsEnumCanonicalType(Compiler, Bare, ReferenceModulePath) || IsInterfaceCanonicalType(Compiler, Bare))
			{
				return false;
			}
			std::string Head;
			std::vector<std::string> Args;
			if (SplitTopLevelGenericApp(Bare, Head, Args) && IsStandardBuiltinWrapperHead(Head))
			{
				return false;
			}
			if (Compiler.ActiveBindings)
			{
				if (const FHostTypeDesc* HostType = Compiler.ActiveBindings->FindType(Bare))
				{
					return HostType->Kind == EHostTypeKind::Struct;
				}
			}
			if (Compiler.IsStructType(Bare))
			{
				return true;
			}
			if (SplitTopLevelGenericApp(Bare, Head, Args) && Compiler.ActiveProgram)
			{
				for (const auto& S : Compiler.ActiveProgram->Structs)
				{
					if (Compiler.CanAccessSymbol(S.ModulePath, S.bExported, ReferenceModulePath) &&
					    (S.Name == Head || Compiler.GetSymbolLinkageName(S.ModulePath, S.bExported, S.Name) == Head))
					{
						return true;
					}
				}
			}
			return false;
		}

		static bool IsClassCanonicalType(const VeroScriptCompiler& Compiler, const std::string& Bare, const std::string& ReferenceModulePath)
		{
			if (IsSharedWrapperCanonicalType(Bare) || IsWeakWrapperCanonicalType(Bare) ||
			    IsEnumCanonicalType(Compiler, Bare, ReferenceModulePath) || IsInterfaceCanonicalType(Compiler, Bare))
			{
				return false;
			}
			std::string Head;
			std::vector<std::string> Args;
			if (SplitTopLevelGenericApp(Bare, Head, Args) && IsStandardBuiltinWrapperHead(Head))
			{
				return false;
			}
			if (Compiler.ActiveBindings)
			{
				if (const FHostTypeDesc* HostType = Compiler.ActiveBindings->FindType(Bare))
				{
					return HostType->Kind == EHostTypeKind::Class;
				}
			}
			if (Compiler.IsClassOrStructType(Bare) && !Compiler.IsStructType(Bare) && !Compiler.IsInterfaceTypeName(Bare))
			{
				return true;
			}
			if (SplitTopLevelGenericApp(Bare, Head, Args) && Compiler.ActiveProgram)
			{
				for (const auto& C : Compiler.ActiveProgram->Classes)
				{
					if (Compiler.CanAccessSymbol(C.ModulePath, C.bExported, ReferenceModulePath) &&
					    (C.Name == Head || Compiler.GetSymbolLinkageName(C.ModulePath, C.bExported, C.Name) == Head))
					{
						return true;
					}
				}
			}
			return false;
		}

		// Convert a canonical trait type into the argument encoding expected by compiler overload resolution.
		// Non-reference types represent temporaries (rvalues), while reference types represent lvalues.
		static std::string MakeCallArgEncoding(const std::string& CanonType)
		{
			if (Runtime::IsReferenceTypeName(CanonType))
			{
				return CanonType;
			}
			// Value source: strip outermost slot const (a temporary has no writable slot).
			if (Runtime::HasTrailingConstQualifier(CanonType))
			{
				return CanonType.substr(0, CanonType.size() - 6);
			}
			return CanonType;
		}

		static bool CanBindReferenceTarget(
		    const VeroScriptCompiler& Compiler,
		    const std::string& FromCanon,
		    const std::string& ToRefCanon)
		{
			if (FromCanon == "void")
			{
				return false;
			}
			const bool bToConstSlot = Runtime::IsConstReferenceTypeName(ToRefCanon);
			const std::string ToInner(Runtime::StripReferenceTypeName(ToRefCanon));

			const bool bFromIsRef = Runtime::IsReferenceTypeName(FromCanon);
			const bool bFromConstSlot = bFromIsRef && Runtime::IsConstReferenceTypeName(FromCanon);
			const std::string FromInner = bFromIsRef
			    ? std::string(Runtime::StripReferenceTypeName(FromCanon))
			    : MakeCallArgEncoding(FromCanon);

			if (!bToConstSlot)
			{
				// Non-const reference requires a mutable lvalue (non-const-slot reference).
				if (!bFromIsRef || bFromConstSlot)
				{
					return false;
				}
				return FromInner == ToInner;
			}

			// Const reference: can bind to matching lvalue (mutable or const) or temporary of compatible type.
			if (FromInner == ToInner)
			{
				return true;
			}
			// Allow binding mutable object handle `C` / `C&` to `const C const&` (`const ref const C`).
			if (Runtime::HasLeadingConstQualifier(ToInner) && !Runtime::HasLeadingConstQualifier(FromInner) &&
			    std::string(Runtime::StripLeadingConstQualifier(ToInner)) == FromInner)
			{
				return true;
			}
			// Otherwise check implicit value convertibility to ToInner (temporary materialization).
			return Compiler.CanAssignBetweenTypes(ToInner, FromInner, true);
		}

		static bool EvaluateIsConvertible(
		    VeroScriptCompiler& Compiler,
		    const std::string& FromCanon,
		    const std::string& ToCanon,
		    const FSourceLocation& Location)
		{
			if (FromCanon == "void" || ToCanon == "void")
			{
				return FromCanon == "void" && ToCanon == "void";
			}

			FUnprivilegedScopeGuard Guard(Compiler);

			if (Runtime::IsReferenceTypeName(ToCanon))
			{
				return CanBindReferenceTarget(Compiler, FromCanon, ToCanon);
			}

			// Target is a non-reference value type; strip outermost slot const.
			std::string ToValue = Runtime::HasTrailingConstQualifier(ToCanon)
			    ? ToCanon.substr(0, ToCanon.size() - 6)
			    : ToCanon;
			const std::string FromArg = MakeCallArgEncoding(FromCanon);
			const std::string FromValue = Runtime::IsReferenceTypeName(FromCanon)
			    ? std::string(Runtime::StripReferenceTypeName(FromCanon))
			    : FromArg;

			// Exact same type: check if copyable when struct has user copy ctor.
			if (FromValue == ToValue)
			{
				if (Compiler.IsStructType(ToValue))
				{
					const FConstructorDecl* Ctor = nullptr;
					std::string CtorKey;
					bool bAmbiguous = false;
					if (Compiler.ResolveConstructorForCall(
					        ToValue, {FromArg}, Ctor, CtorKey, Location,
					        /*bReportErrors=*/false, &bAmbiguous,
					        /*bAllowExplicit=*/false, /*bAllowParamUserDefinedConversions=*/false))
					{
						if (bAmbiguous || !Ctor || Ctor->bDeleted || Ctor->Access != EMemberAccess::Public)
						{
							return false;
						}
						return true;
					}
					if (bAmbiguous)
					{
						return false;
					}
				}
				return true;
			}

			// Cannot implicitly drop object-level const (`const C` -> `C`).
			if (Runtime::HasLeadingConstQualifier(FromValue) && !Runtime::HasLeadingConstQualifier(ToValue) &&
			    std::string(Runtime::StripLeadingConstQualifier(FromValue)) == ToValue)
			{
				return false;
			}

			// Check single-arg non-explicit constructor on class/struct target.
			const std::string ToBare(Runtime::StripAllConstQualifiers(ToValue));
			if (Compiler.IsClassOrStructType(ToBare) && !Compiler.IsInterfaceTypeName(ToBare))
			{
				if (!Compiler.TypeHasUnimplementedPureVirtual(ToBare))
				{
					const FConstructorDecl* Ctor = nullptr;
					std::string CtorKey;
					bool bAmbiguous = false;
					if (Compiler.ResolveConstructorForCall(
					        ToBare, {FromArg}, Ctor, CtorKey, Location,
					        /*bReportErrors=*/false, &bAmbiguous,
					        /*bAllowExplicit=*/false, /*bAllowParamUserDefinedConversions=*/true,
					        /*bCheckExplicitAfterSelection=*/true))
					{
						if (!bAmbiguous && Ctor && !Ctor->bDeleted && !Ctor->bExplicit &&
						    Ctor->Access == EMemberAccess::Public)
						{
							return true;
						}
						return false;
					}
					if (bAmbiguous)
					{
						return false;
					}
				}
			}

			return Compiler.CanAssignBetweenTypes(ToValue, FromValue, true);
		}

		static bool EvaluateIsConstructible(
		    VeroScriptCompiler& Compiler,
		    const std::string& TargetCanon,
		    const std::vector<std::string>& ArgCanons,
		    const std::string& ReferenceModulePath,
		    const FSourceLocation& Location)
		{
			if (TargetCanon == "void")
			{
				return false;
			}
			for (const std::string& Arg : ArgCanons)
			{
				if (Arg == "void")
				{
					return false;
				}
			}

			FUnprivilegedScopeGuard Guard(Compiler);

			if (Runtime::IsReferenceTypeName(TargetCanon))
			{
				if (ArgCanons.size() != 1)
				{
					return false;
				}
				return CanBindReferenceTarget(Compiler, ArgCanons[0], TargetCanon);
			}

			// Strip outermost slot const on target.
			std::string TargetValue = Runtime::HasTrailingConstQualifier(TargetCanon)
			    ? TargetCanon.substr(0, TargetCanon.size() - 6)
			    : TargetCanon;
			const std::string TargetBare(Runtime::StripAllConstQualifiers(TargetValue));

			// Interfaces are not directly constructible.
			if (IsInterfaceCanonicalType(Compiler, TargetBare))
			{
				return false;
			}

			// Primitives, enums, strings, variant, functions.
			if (Runtime::IsPrimitiveValueTypeName(TargetBare) ||
			    TargetBare == "string" || TargetBare == "wstring" || TargetBare == "variant" ||
			    IsEnumCanonicalType(Compiler, TargetBare, ReferenceModulePath) ||
			    Runtime::IsFunctionTypeName(TargetBare))
			{
				if (ArgCanons.empty())
				{
					return true;
				}
				if (ArgCanons.size() == 1)
				{
					return EvaluateIsConvertible(Compiler, ArgCanons[0], TargetValue, Location);
				}
				return false;
			}

			// Builtin wrappers and containers.
			{
				std::string Head;
				std::vector<std::string> TypeParams;
				if (SplitTopLevelGenericApp(TargetBare, Head, TypeParams) && IsStandardBuiltinWrapperHead(Head))
				{
					if (ArgCanons.empty())
					{
						if (Head == "pair" || Head == "std.pair")
						{
							return TypeParams.size() == 2 &&
							       EvaluateIsConstructible(Compiler, TypeParams[0], {}, ReferenceModulePath, Location) &&
							       EvaluateIsConstructible(Compiler, TypeParams[1], {}, ReferenceModulePath, Location);
						}
						return true;
					}
					if (ArgCanons.size() == 1)
					{
						if (EvaluateIsConvertible(Compiler, ArgCanons[0], TargetValue, Location))
						{
							return true;
						}
						if ((Head == "optional" || Head == "std.optional" || IsStandardSharedHead(Head)) &&
						    TypeParams.size() == 1)
						{
							return EvaluateIsConvertible(Compiler, ArgCanons[0], TypeParams[0], Location);
						}
						return false;
					}
					if ((Head == "pair" || Head == "std.pair") && TypeParams.size() == 2 && ArgCanons.size() == 2)
					{
						return EvaluateIsConvertible(Compiler, ArgCanons[0], TypeParams[0], Location) &&
						       EvaluateIsConvertible(Compiler, ArgCanons[1], TypeParams[1], Location);
					}
					return false;
				}
			}

			// User or host class/struct.
			if (Compiler.IsClassOrStructType(TargetBare))
			{
				if (Compiler.TypeHasUnimplementedPureVirtual(TargetBare))
				{
					return false;
				}

				std::vector<std::string> EncodedArgs;
				EncodedArgs.reserve(ArgCanons.size());
				for (const std::string& Arg : ArgCanons)
				{
					EncodedArgs.push_back(MakeCallArgEncoding(Arg));
				}

				const FConstructorDecl* Ctor = nullptr;
				std::string CtorKey;
				bool bAmbiguous = false;
				const bool bFound = Compiler.ResolveConstructorForCall(
				    TargetBare, EncodedArgs, Ctor, CtorKey, Location,
				    /*bReportErrors=*/false, &bAmbiguous,
				    /*bAllowExplicit=*/true, /*bAllowParamUserDefinedConversions=*/true);
				if (bAmbiguous)
				{
					return false;
				}
				if (bFound && Ctor)
				{
					if (Ctor->bDeleted || Ctor->Access != EMemberAccess::Public)
					{
						return false;
					}
					return true;
				}

				// Implicit default constructor (0 args) when no user constructors are declared.
				if (ArgCanons.empty())
				{
					if (Compiler.TypeHasUserConstructors(TargetBare))
					{
						return false;
					}
					return true;
				}

				// Implicit copy construction (1 arg of same type) when no user copy constructor blocked it.
				if (ArgCanons.size() == 1)
				{
					const std::string ArgValue = Runtime::IsReferenceTypeName(ArgCanons[0])
					    ? std::string(Runtime::StripReferenceTypeName(ArgCanons[0]))
					    : MakeCallArgEncoding(ArgCanons[0]);
					if (ArgValue == TargetValue ||
					    (Runtime::HasLeadingConstQualifier(TargetValue) &&
					     std::string(Runtime::StripLeadingConstQualifier(TargetValue)) == ArgValue))
					{
						// Check if an explicit user copy constructor exists (deleted or inaccessible would have been caught above or blocked).
						// If no user copy constructor was matched, check whether any user copy constructor was declared (e.g. only taking non-const ref `S(S&)`).
						if (Compiler.ActiveProgram)
						{
							for (const FStructDecl& Decl : Compiler.ActiveProgram->Structs)
							{
								const std::string Linkage = Compiler.GetSymbolLinkageName(Decl.ModulePath, Decl.bExported, Decl.Name);
								if (Linkage == TargetBare || Decl.Name == TargetBare)
								{
									for (const FConstructorDecl& Candidate : Decl.Constructors)
									{
										if (Compiler.IsCopyConstructor(Candidate, TargetBare, Decl.ModulePath))
										{
											// A user copy constructor exists, but ResolveConstructorForCall did not select it
											// (e.g. non-const ref param vs const ref arg, or constraint failed).
											return false;
										}
									}
									break;
								}
							}
						}
						return true;
					}
				}
				return false;
			}

			return false;
		}
	};

	bool VeroScriptCompiler::IsTypeTraitsLibraryVisible(const std::string& ReferenceModulePath) const
	{
		if (!ActiveProgram)
		{
			return false;
		}
		for (const FStructDecl& StructDecl : ActiveProgram->Structs)
		{
			if (StructDecl.Name == "__std_traits_library_anchor" &&
			    StructDecl.bExported &&
			    StructDecl.TypeParams.empty() &&
			    CanAccessSymbol(StructDecl.ModulePath, StructDecl.bExported, ReferenceModulePath))
			{
				for (const auto& Annotation : StructDecl.DeclMeta.Annotations)
				{
					if (Annotation.Name == "@__std_traits_library" && Annotation.Arguments.empty())
					{
						return true;
					}
				}
			}
		}
		return false;
	}

	bool VeroScriptCompiler::TryEvaluateTypeTraitTransform(
	    const std::string& TypeName,
	    const std::string& ReferenceModulePath,
	    std::string& OutResult,
	    std::string* OutError) const
	{
		const std::string_view Bare = Runtime::StripAllConstQualifiers(TypeName);
		std::string Head;
		std::vector<std::string> Args;
		if (!SplitTopLevelGenericApp(Bare, Head, Args) || !StandardLibrary::IsTypeTraitTransform(Head))
		{
			return false;
		}
		std::string Canon;
		bool bDependent = false;
		std::string ErrorMsg;
		if (!FTraitEvalHelper::CanonicalizeTraitType(*this, TypeName, ReferenceModulePath, Canon, bDependent, ErrorMsg))
		{
			if (OutError)
			{
				*OutError = ErrorMsg;
			}
			else if (!bHasError)
			{
				const_cast<VeroScriptCompiler*>(this)->ReportError(ErrorMsg, {});
			}
			return false;
		}
		OutResult = std::move(Canon);
		return true;
	}

	ETemplateEvaluationStatus VeroScriptCompiler::TryEvaluateTypeTraitCall(
	    const FCallExpr& Call,
	    const std::string& ReferenceModulePath,
	    bool& OutValue,
	    std::string& OutError) const
	{
		OutValue = false;
		OutError.clear();

		if (!IsTypeTraitsLibraryVisible(ReferenceModulePath))
		{
			OutError = "std::traits requires importing \"traits.vs\" or \"core.vs\"";
			return ETemplateEvaluationStatus::Invalid;
		}
		if (!Call.GetArguments().empty())
		{
			OutError = "std::traits queries take no runtime arguments";
			return ETemplateEvaluationStatus::Invalid;
		}

		// Expand any type parameter packs in Call.TypeArgs.
		std::vector<std::string> ExpandedArgs;
		std::string PackError;
		if (!CompilerDetail::ExpandTypeArgumentList(
		        Call.TypeArgs,
		        ActiveTypeSubst,
		        [&](const std::string& T, const std::unordered_map<std::string, std::string>& S)
		        {
			        return SubstituteTypeNameWith(T, S);
		        },
		        ExpandedArgs,
		        PackError))
		{
			// If a pack is still unbound in a dependent template context, defer.
			for (const std::string& Arg : Call.TypeArgs)
			{
				if (CompilerDetail::TypeTextEndsWithEllipsis(Arg))
				{
					return ETemplateEvaluationStatus::Dependent;
				}
			}
			OutError = PackError.empty() ? "invalid pack expansion in std::traits" : PackError;
			return ETemplateEvaluationStatus::Invalid;
		}

		const std::string_view Trait = Call.Callee;
		if (Trait == "__std_trait_is_same" || Trait == "__std_trait_is_convertible")
		{
			if (ExpandedArgs.size() != 2)
			{
				OutError = "std::traits binary query expects exactly 2 type arguments";
				return ETemplateEvaluationStatus::Invalid;
			}
		}
		else if (Trait == "__std_trait_is_constructible")
		{
			if (ExpandedArgs.empty())
			{
				OutError = "std::traits::is_constructible expects at least 1 type argument";
				return ETemplateEvaluationStatus::Invalid;
			}
		}
		else
		{
			if (ExpandedArgs.size() != 1)
			{
				OutError = "std::traits unary query expects exactly 1 type argument";
				return ETemplateEvaluationStatus::Invalid;
			}
		}

		std::vector<std::string> CanonArgs;
		CanonArgs.reserve(ExpandedArgs.size());
		bool bAnyDependent = false;
		for (const std::string& RawArg : ExpandedArgs)
		{
			std::string Canon;
			bool bArgDependent = false;
			if (!FTraitEvalHelper::CanonicalizeTraitType(*this, RawArg, ReferenceModulePath, Canon, bArgDependent, OutError))
			{
				return ETemplateEvaluationStatus::Invalid;
			}
			if (bArgDependent)
			{
				bAnyDependent = true;
			}
			CanonArgs.push_back(std::move(Canon));
		}
		if (bAnyDependent)
		{
			return ETemplateEvaluationStatus::Dependent;
		}

		if (Trait == "__std_trait_is_same")
		{
			OutValue = (CanonArgs[0] == CanonArgs[1]);
			return ETemplateEvaluationStatus::Constant;
		}

		const std::string& T = CanonArgs[0];
		const bool bIsRef = Runtime::IsReferenceTypeName(T);
		const std::string Bare(Runtime::StripAllConstQualifiers(T));

		if (Trait == "__std_trait_is_reference")
		{
			OutValue = bIsRef;
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_integral")
		{
			OutValue = !bIsRef && IsIntegralScalarName(Bare);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_floating_point")
		{
			OutValue = !bIsRef && IsFloatingPointScalarName(Bare);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_arithmetic")
		{
			OutValue = !bIsRef && (IsIntegralScalarName(Bare) || IsFloatingPointScalarName(Bare));
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_shared")
		{
			OutValue = !bIsRef && FTraitEvalHelper::IsSharedWrapperCanonicalType(Bare);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_weak")
		{
			OutValue = !bIsRef && FTraitEvalHelper::IsWeakWrapperCanonicalType(Bare);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_enum")
		{
			OutValue = !bIsRef && FTraitEvalHelper::IsEnumCanonicalType(*this, Bare, ReferenceModulePath);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_interface")
		{
			OutValue = !bIsRef && FTraitEvalHelper::IsInterfaceCanonicalType(*this, Bare);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_struct")
		{
			OutValue = !bIsRef && FTraitEvalHelper::IsStructCanonicalType(*this, Bare, ReferenceModulePath);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_class")
		{
			OutValue = !bIsRef && FTraitEvalHelper::IsClassCanonicalType(*this, Bare, ReferenceModulePath);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_const")
		{
			OutValue = !bIsRef && Runtime::HasTrailingConstQualifier(T);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_slot_const")
		{
			OutValue = bIsRef ? Runtime::IsConstReferenceTypeName(T) : Runtime::HasTrailingConstQualifier(T);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_object_const")
		{
			std::string Inner = bIsRef ? std::string(Runtime::StripReferenceTypeName(T)) : T;
			if (Runtime::HasTrailingConstQualifier(Inner))
			{
				Inner.erase(Inner.size() - 6);
			}
			const std::string InnerBare(Runtime::StripAllConstQualifiers(Inner));
			OutValue = Runtime::HasLeadingConstQualifier(Inner) && IsObjectHandleType(InnerBare, ReferenceModulePath);
			return ETemplateEvaluationStatus::Constant;
		}

		auto& MutableCompiler = *const_cast<VeroScriptCompiler*>(this);
		if (Trait == "__std_trait_is_convertible")
		{
			OutValue = FTraitEvalHelper::EvaluateIsConvertible(MutableCompiler, CanonArgs[0], CanonArgs[1], Call.Location);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_constructible")
		{
			std::vector<std::string> CtorArgs(CanonArgs.begin() + 1, CanonArgs.end());
			OutValue = FTraitEvalHelper::EvaluateIsConstructible(MutableCompiler, CanonArgs[0], CtorArgs, ReferenceModulePath, Call.Location);
			return ETemplateEvaluationStatus::Constant;
		}
		if (Trait == "__std_trait_is_copy_constructible")
		{
			if (T == "void")
			{
				OutValue = false;
				return ETemplateEvaluationStatus::Constant;
			}
			if (bIsRef)
			{
				OutValue = true;
				return ETemplateEvaluationStatus::Constant;
			}
			std::string Unslot = Runtime::HasTrailingConstQualifier(T) ? T.substr(0, T.size() - 6) : T;
			std::string ConstSlotRef = "const ref " + Unslot;
			OutValue = FTraitEvalHelper::EvaluateIsConstructible(MutableCompiler, Unslot, {ConstSlotRef}, ReferenceModulePath, Call.Location);
			return ETemplateEvaluationStatus::Constant;
		}

		OutError = "unknown std::traits query: " + Call.Callee;
		return ETemplateEvaluationStatus::Invalid;
	}

	bool VeroScriptCompiler::ResolveTypeTraitCallType(const FCallExpr& Call, std::string& OutType) const
	{
		bool bValue = false;
		std::string ErrorMsg;
		const auto Status = TryEvaluateTypeTraitCall(Call, CurrentModulePath, bValue, ErrorMsg);
		if (Status == ETemplateEvaluationStatus::Invalid)
		{
			const_cast<VeroScriptCompiler*>(this)->ReportError(ErrorMsg, Call.Location);
			return false;
		}
		OutType = "bool";
		return true;
	}

	bool VeroScriptCompiler::CompileTypeTraitCall(const FCallExpr& Call, FEmitter& Emitter)
	{
		bool bValue = false;
		std::string ErrorMsg;
		const auto Status = TryEvaluateTypeTraitCall(Call, CurrentModulePath, bValue, ErrorMsg);
		if (Status != ETemplateEvaluationStatus::Constant)
		{
			ReportError(ErrorMsg.empty() ? "std::traits query could not be evaluated at compile time" : ErrorMsg, Call.Location);
			return false;
		}
		Emitter.EmitU8Operand(EOpcode::ConstBool, bValue ? 1 : 0);
		return true;
	}

	bool VeroScriptCompiler::TryResolveTypeTraitConstantCall(
	    const FCallExpr& Call,
	    const std::string& ReferenceModulePath,
	    FConstantFunction& OutFunction) const
	{
		if (!Call.bStandardLibraryQualified || !StandardLibrary::IsTypeTraitFunction(Call.Callee))
		{
			return false;
		}
		bool bValue = false;
		std::string ErrorMsg;
		const auto Status = TryEvaluateTypeTraitCall(Call, ReferenceModulePath, bValue, ErrorMsg);
		if (Status == ETemplateEvaluationStatus::Dependent)
		{
			OutFunction.Status = ETemplateEvaluationStatus::Dependent;
			return true;
		}
		if (Status != ETemplateEvaluationStatus::Constant)
		{
			OutFunction.Status = ETemplateEvaluationStatus::Invalid;
			OutFunction.Reason = ErrorMsg;
			return true;
		}
		OutFunction.Status = ETemplateEvaluationStatus::Constant;
		OutFunction.Identity = bValue ? "__std_trait_const_true" : "__std_trait_const_false";
		TryGetTemplateValueType("bool", OutFunction.ReturnType);
		OutFunction.Body = &GetConstantBoolReturnBody(bValue);
		return true;
	}
}
