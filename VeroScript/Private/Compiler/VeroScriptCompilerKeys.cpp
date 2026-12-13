// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptAst.h"
#include "VeroScriptBuiltins.h"
#include "VeroScriptBytecode.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptNative.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptStandardLibrary.h"
#include "VeroScriptTemplate.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace VeroScript
{
	namespace
	{
		bool IsAllowedStructKeyScalarType(const std::string_view Canonical)
		{
			return Canonical == "char" || Canonical == "int8" ||
			    Canonical == "unsigned char" || Canonical == "uint8" ||
			    Canonical == "short" || Canonical == "int16" ||
			    Canonical == "unsigned short" || Canonical == "uint16" ||
			    Canonical == "int" || Canonical == "int32" ||
			    Canonical == "unsigned int" || Canonical == "uint32" ||
			    Canonical == "int64" || Canonical == "long" ||
			    Canonical == "uint64" || Canonical == "unsigned long" ||
			    Canonical == "bool" || Canonical == "string" || Canonical == "wstring";
		}

		bool IsWeakWrapperTypeName(const std::string_view TypeName)
		{
			std::string_view View = TypeName;
			if (const std::size_t Sep = View.rfind('\x1F'); Sep != std::string_view::npos)
			{
				View = View.substr(Sep + 1);
			}
			return View.rfind("weak<", 0) == 0 || View.rfind("weak#", 0) == 0 ||
			    View.rfind("std.weak<", 0) == 0 || View.rfind("std.weak#", 0) == 0;
		}

		bool IsContainerOrArrayTypeName(const std::string_view TypeName)
		{
			return Runtime::IsDynamicArrayTypeName(TypeName) ||
			    Runtime::IsCommonContainerTypeName(TypeName) ||
			    Runtime::IsNativeArrayTypeName(TypeName) ||
			    Runtime::IsScriptArgsArrayTypeName(TypeName);
		}

		bool IsTemplateParamToken(const std::string_view Name, const std::unordered_map<std::string, std::string>& ActiveSubst)
		{
			if (Name.empty()) return false;
			const auto It = ActiveSubst.find(std::string(Name));
			if (It != ActiveSubst.end() && It->second == Name)
			{
				return true;
			}
			return false;
		}
	} // namespace

	VeroScriptCompiler::FResolvedContainerKey VeroScriptCompiler::ResolveContainerKey(
	    const std::string_view TypeName) const
	{
		return ResolveContainerKey(TypeName, CurrentModulePath);
	}

	VeroScriptCompiler::FResolvedContainerKey VeroScriptCompiler::ResolveContainerKey(
	    const std::string_view RawTypeName,
	    const std::string& ReferenceModulePath) const
	{
		FResolvedContainerKey Result;
		std::string TypeStr(TrimNativeTypeName(RawTypeName));
		if (TypeStr.empty())
		{
			Result.FailureReason = "empty key type";
			return Result;
		}

		// Substitute active template parameters first.
		TypeStr = SubstituteTypeName(TypeStr);
		TypeStr = std::string(TrimNativeTypeName(TypeStr));

		// Defer dependent template parameters until instantiation.
		if (IsTemplateParamToken(TypeStr, ActiveTypeSubst))
		{
			Result.Kind = EContainerKeyKind::Dependent;
			Result.CanonicalKeyType = TypeStr;
			return Result;
		}

		// Check references before alias expansion.
		if (Runtime::IsReferenceTypeName(TypeStr))
		{
			Result.FailureReason = "reference type cannot be a container key";
			return Result;
		}

		// Preserve outer constness across user and host alias expansion.
		bool bOuterConst = Runtime::HasLeadingConstQualifier(TypeStr) || Runtime::HasTrailingConstQualifier(TypeStr);
		std::string BaseType(Runtime::StripAllConstQualifiers(TypeStr));
		BaseType = ExpandUserTypeAlias(BaseType, ReferenceModulePath);
		BaseType = ExpandHostTypeAlias(BaseType);
		if (Runtime::IsReferenceTypeName(BaseType))
		{
			Result.FailureReason = "reference alias cannot be a container key";
			return Result;
		}
		if (Runtime::HasLeadingConstQualifier(BaseType) || Runtime::HasTrailingConstQualifier(BaseType))
		{
			bOuterConst = true;
			BaseType = std::string(Runtime::StripAllConstQualifiers(BaseType));
		}

		// Re-check dependent parameter after alias expansion (e.g. `using K = T;` inside template).
		if (IsTemplateParamToken(BaseType, ActiveTypeSubst))
		{
			Result.Kind = EContainerKeyKind::Dependent;
			Result.CanonicalKeyType = BaseType;
			return Result;
		}

		// Reject outer const-qualified key types (`const int`, `const C`, `C const`, `const shared<int>`).
		// Note: `shared<const C>`, `shared<C const>`, `shared<const int>` have NO outer const and remain valid.
		if (bOuterConst)
		{
			Result.FailureReason = "const-qualified type '" + TypeStr + "' cannot be used as a container key";
			return Result;
		}

		// Check for generic type application with dependent arguments (e.g. `KeyBox<T>` inside a template).
		{
			std::string GenericBase;
			std::vector<std::string> GenericArgs;
			if (SplitUserGenericTypeApp(BaseType, GenericBase, GenericArgs))
			{
				for (const std::string& Arg : GenericArgs)
				{
					const std::string Stripped(Runtime::StripAllConstQualifiers(Runtime::StripReferenceTypeName(TrimNativeTypeName(Arg))));
					if (IsTemplateParamToken(Stripped, ActiveTypeSubst))
					{
						Result.Kind = EContainerKeyKind::Dependent;
						Result.CanonicalKeyType = BaseType;
						return Result;
					}
				}
			}
		}

		// Canonicalize primitive scalar spellings before checking built-in keys.
		if (Runtime::IsPrimitiveValueTypeName(BaseType) || BaseType == "void")
		{
			const std::string CanonicalScalar(CanonicalizeNativeScalarTypeName(TrimNativeTypeName(BaseType)));
			if (Runtime::IsAllowedMapOrSetKeyType(CanonicalScalar))
			{
				Result.Kind = EContainerKeyKind::BuiltinScalar;
				Result.CanonicalKeyType = CanonicalScalar;
				return Result;
			}
			Result.FailureReason = "primitive type '" + CanonicalScalar + "' is not a supported container key type";
			return Result;
		}

		// Reject variant, containers, native arrays, function types, weak<T>, and interfaces.
		if (BaseType == "variant" || BaseType == "std.variant" || BaseType == "std::variant")
		{
			Result.FailureReason = "variant cannot be used as a container key";
			return Result;
		}
		if (IsContainerOrArrayTypeName(BaseType))
		{
			Result.FailureReason = "container or array type '" + BaseType + "' cannot be used as a container key";
			return Result;
		}
		if (Runtime::IsFunctionTypeName(BaseType))
		{
			Result.FailureReason = "function type cannot be used as a container key";
			return Result;
		}
		if (IsWeakWrapperTypeName(BaseType))
		{
			Result.FailureReason = "weak<T> cannot be used as a container key";
			return Result;
		}

		// Check enums BEFORE NormalizeTypeAlias would decay an unscoped enum to `int`.
		const std::string Qualified = QualifyTypeName(BaseType, ReferenceModulePath);
		if (IsScopedEnumTypeName(BaseType) || IsScopedEnumTypeName(Qualified))
		{
			Result.Kind = EContainerKeyKind::ScopedEnum;
			Result.CanonicalKeyType = Qualified;
			return Result;
		}
		if (IsEnumTypeName(BaseType) || IsEnumTypeName(Qualified))
		{
			Result.FailureReason = "unscoped enum '" + BaseType + "' cannot be used as a container key; use enum class";
			return Result;
		}

		// Check host types.
		if (ActiveBindings)
		{
			const FHostTypeDesc* const HostType = ActiveBindings->FindType(BaseType)
			    ? ActiveBindings->FindType(BaseType)
			    : ActiveBindings->FindType(Qualified);
			if (HostType)
			{
				if (HostType->Kind == EHostTypeKind::Class)
				{
					Result.Kind = EContainerKeyKind::HostClass;
					Result.CanonicalKeyType = HostType->Name;
					return Result;
				}
				if (HostType->Kind == EHostTypeKind::Struct)
				{
					if (HostType->CloneCallback && HostType->EqualsCallback && HostType->HashCallback)
					{
						Result.Kind = EContainerKeyKind::HostStruct;
						Result.CanonicalKeyType = HostType->Name;
						return Result;
					}
					Result.FailureReason = "host struct '" + HostType->Name + "' requires Clone, Equals, and Hash callbacks to be a container key";
					return Result;
				}
				Result.FailureReason = "host type '" + HostType->Name + "' cannot be used as a container key";
				return Result;
			}
		}

		// Check script interfaces (must be rejected).
		if (IsInterfaceTypeName(BaseType) || IsInterfaceTypeName(Qualified))
		{
			Result.FailureReason = "interface '" + BaseType + "' cannot be used as a container key";
			return Result;
		}

		// Re-check weak<T> on qualified linkage name.
		if (IsWeakWrapperTypeName(Qualified))
		{
			Result.FailureReason = "weak<T> cannot be used as a container key";
			return Result;
		}

		// Check script classes (including shared<T> / handle<T> builtin classes).
		const bool bIsClassOrStruct = IsClassOrStructType(Qualified) || IsClassOrStructType(BaseType);
		const bool bIsStruct = IsStructType(Qualified) || IsStructType(BaseType);
		if (bIsClassOrStruct && !bIsStruct)
		{
			Result.Kind = EContainerKeyKind::ScriptClass;
			Result.CanonicalKeyType = Qualified;
			return Result;
		}

		// Check script structs against the CORE-08 value-key protocol.
		if (bIsStruct)
		{
			std::string HashMethod;
			std::string EqualsMethod;
			std::string Reason;
			if (ValidateScriptStructKeyProtocol(Qualified, HashMethod, EqualsMethod, Reason))
			{
				Result.Kind = EContainerKeyKind::ScriptStruct;
				Result.CanonicalKeyType = Qualified;
				Result.HashMethodName = std::move(HashMethod);
				Result.EqualsMethodName = std::move(EqualsMethod);
				return Result;
			}
			Result.FailureReason = Reason.empty()
			    ? ("script struct '" + Qualified + "' does not satisfy container key requirements")
			    : std::move(Reason);
			return Result;
		}

		// Built-in allowed key type fallback (in case Qualified resolved to a scalar).
		if (Runtime::IsAllowedMapOrSetKeyType(Qualified))
		{
			Result.Kind = EContainerKeyKind::BuiltinScalar;
			Result.CanonicalKeyType = Qualified;
			return Result;
		}

		Result.FailureReason = "type '" + std::string(RawTypeName) + "' is not a valid container key type";
		return Result;
	}

	bool VeroScriptCompiler::IsAllowedMapOrSetKeyTypeForCompile(const std::string_view TypeName) const
	{
		return ResolveContainerKey(TypeName, CurrentModulePath).IsValidOrDependent();
	}

	bool VeroScriptCompiler::ParseMapTypeForCompile(
	    const std::string_view TypeName,
	    std::string& OutKeyType,
	    std::string& OutValueType) const
	{
		if (!Runtime::SplitMapType(TypeName, OutKeyType, OutValueType) || !IsAllowedMapOrSetKeyTypeForCompile(OutKeyType))
		{
			return false;
		}
		if (Runtime::IsMultiMapTypeName(TypeName))
		{
			OutValueType = "array<" + OutValueType + ">";
		}
		return true;
	}

	bool VeroScriptCompiler::ParseSetElementTypeForCompile(
	    const std::string_view TypeName,
	    std::string& OutElementType) const
	{
		return Runtime::SplitSetElementType(TypeName, OutElementType) && IsAllowedMapOrSetKeyTypeForCompile(OutElementType);
	}

	bool VeroScriptCompiler::ParseMultiSetElementTypeForCompile(
	    const std::string_view TypeName,
	    std::string& OutElementType) const
	{
		return Runtime::ParseMultiSetElementType(TypeName, OutElementType) && IsAllowedMapOrSetKeyTypeForCompile(OutElementType);
	}

	bool VeroScriptCompiler::ParseOrderedMapTypeForCompile(
	    const std::string_view TypeName,
	    std::string& OutKeyType,
	    std::string& OutValueType) const
	{
		if (!Runtime::SplitOrderedMapType(TypeName, OutKeyType, OutValueType) || !IsAllowedMapOrSetKeyTypeForCompile(OutKeyType))
		{
			return false;
		}
		if (Runtime::IsOrderedMultiMapTypeName(TypeName))
		{
			OutValueType = "array<" + OutValueType + ">";
		}
		return true;
	}

	bool VeroScriptCompiler::ValidateScriptStructKeySnapshotType(
	    const std::string& TypeName,
	    const std::string& ReferenceModulePath,
	    const std::string& FieldPath,
	    std::unordered_set<std::string>& Visiting,
	    std::string& OutReason) const
	{
		const std::string PathLabel = FieldPath.empty() ? TypeName : ("field '" + FieldPath + "' (" + TypeName + ")");
		if (Runtime::IsReferenceTypeName(TypeName))
		{
			OutReason = PathLabel + " is a reference field, which is not allowed in a struct key";
			return false;
		}

		// Strip const for field type inspection (const value fields are still copyable snapshots).
		std::string Unqualified(Runtime::StripAllConstQualifiers(TrimNativeTypeName(TypeName)));
		Unqualified = ExpandUserTypeAlias(Unqualified, ReferenceModulePath);
		Unqualified = ExpandHostTypeAlias(Unqualified);
		if (Runtime::IsReferenceTypeName(Unqualified))
		{
			OutReason = PathLabel + " is a reference field, which is not allowed in a struct key";
			return false;
		}
		Unqualified = std::string(Runtime::StripAllConstQualifiers(TrimNativeTypeName(Unqualified)));

		if (Runtime::IsPrimitiveValueTypeName(Unqualified))
		{
			const std::string Canonical(CanonicalizeNativeScalarTypeName(TrimNativeTypeName(Unqualified)));
			if (IsAllowedStructKeyScalarType(Canonical))
			{
				return true;
			}
			OutReason = PathLabel + " has disallowed scalar type '" + Canonical + "' (floating-point fields are not allowed in struct keys)";
			return false;
		}

		if (Unqualified == "void" || Unqualified == "variant" || IsContainerOrArrayTypeName(Unqualified) || Runtime::IsFunctionTypeName(Unqualified))
		{
			OutReason = PathLabel + " has disallowed type '" + Unqualified + "' for a struct key";
			return false;
		}

		const std::string Qualified = QualifyTypeName(Unqualified, ReferenceModulePath);

		// Enums (both scoped and unscoped, script and host) are plain value scalars.
		if (IsEnumTypeName(Unqualified) || IsEnumTypeName(Qualified) ||
		    IsScopedEnumTypeName(Unqualified) || IsScopedEnumTypeName(Qualified))
		{
			return true;
		}

		if (ActiveBindings)
		{
			if (const FHostTypeDesc* const HostType = ActiveBindings->FindType(Unqualified)
			        ? ActiveBindings->FindType(Unqualified)
			        : ActiveBindings->FindType(Qualified))
			{
				if (HostType->Kind == EHostTypeKind::Enum)
				{
					return true;
				}
				OutReason = PathLabel + " has host type '" + HostType->Name + "', which is not allowed in a script struct key";
				return false;
			}
		}

		if (!IsStructType(Qualified))
		{
			OutReason = PathLabel + " has handle/class/wrapper/interface type '" + Qualified + "', which is not allowed in a script struct key";
			return false;
		}

		if (!Visiting.insert(Qualified).second)
		{
			OutReason = "recursive struct field cycle at " + PathLabel;
			return false;
		}
		struct FVisitGuard
		{
			std::unordered_set<std::string>& Set;
			std::string Key;
			~FVisitGuard() { Set.erase(Key); }
		} Guard{Visiting, Qualified};

		// Locate the FStructDecl (handling both non-generic and concrete generic instantiations).
		const FStructDecl* StructDecl = nullptr;
		std::unordered_map<std::string, std::string> StructSubst;
		const std::string GenericBase = GenericTemplateBaseLinkage(Qualified);
		const std::string LookupLinkage = GenericBase.empty() ? Qualified : GenericBase;
		const std::vector<std::string> ConcreteArgs = DecodeGenericConcreteTypes(Qualified);

		if (ActiveProgram)
		{
			for (const std::size_t Idx : FindDeclarationCandidates(SourceStructIndices, LookupLinkage))
			{
				const FStructDecl& Candidate = ActiveProgram->Structs[Idx];
				if (GetSymbolLinkageName(Candidate.ModulePath, Candidate.bExported, Candidate.Name) == LookupLinkage)
				{
					const auto ParamNames = TemplateParameterNames(Candidate);
					if (ConcreteArgs.empty() ? ParamNames.empty() : (ParamNames.size() == ConcreteArgs.size()))
					{
						StructDecl = &Candidate;
						for (std::size_t I = 0; I < ConcreteArgs.size() && I < ParamNames.size(); ++I)
						{
							StructSubst[ParamNames[I]] = ConcreteArgs[I];
						}
						break;
					}
				}
			}
		}
		if (!StructDecl)
		{
			for (const FStructDecl& Candidate : BuiltinStructTemplates)
			{
				const std::string CandLinkage = GetSymbolLinkageName(Candidate.ModulePath, Candidate.bExported, Candidate.Name);
				if (CandLinkage == LookupLinkage || Candidate.Name == LookupLinkage)
				{
					const auto ParamNames = TemplateParameterNames(Candidate);
					if (ConcreteArgs.empty() ? ParamNames.empty() : (ParamNames.size() == ConcreteArgs.size()))
					{
						StructDecl = &Candidate;
						for (std::size_t I = 0; I < ConcreteArgs.size() && I < ParamNames.size(); ++I)
						{
							StructSubst[ParamNames[I]] = ConcreteArgs[I];
						}
						break;
					}
				}
			}
		}

		if (!StructDecl)
		{
			OutReason = "cannot inspect struct definition for '" + Qualified + "'";
			return false;
		}
		if (StructDecl->bIsStatic)
		{
			OutReason = "static struct '" + Qualified + "' cannot be a container key";
			return false;
		}

		// Reject custom destructors (allow absent or public `= default` destructor).
		if (StructDecl->Destructor)
		{
			if (!StructDecl->Destructor->bDefaulted || StructDecl->Destructor->Body)
			{
				OutReason = (FieldPath.empty() ? ("struct '" + Qualified + "'") : PathLabel) +
				    " has a custom destructor, which is not allowed in a struct key";
				return false;
			}
			if (StructDecl->Destructor->Access != EMemberAccess::Public)
			{
				OutReason = (FieldPath.empty() ? ("struct '" + Qualified + "'") : PathLabel) +
				    " has a non-public destructor";
				return false;
			}
		}

		// Reject user-defined, deleted, or non-public copy constructors.
		// Allow implicit or public `= default` memberwise copy.
		const auto SavedSubst = ActiveTypeSubst;
		const std::string SavedModule = CurrentModulePath;
		struct FEnvRestore
		{
			VeroScriptCompiler* Self;
			std::unordered_map<std::string, std::string> Subst;
			std::string Mod;
			~FEnvRestore()
			{
				Self->ActiveTypeSubst = std::move(Subst);
				Self->CurrentModulePath = std::move(Mod);
			}
		} Restore{const_cast<VeroScriptCompiler*>(this), SavedSubst, SavedModule};

		const_cast<VeroScriptCompiler*>(this)->ActiveTypeSubst = StructSubst;
		const_cast<VeroScriptCompiler*>(this)->CurrentModulePath = StructDecl->ModulePath;

		for (const FConstructorDecl& Ctor : StructDecl->Constructors)
		{
			if (!IsCopyConstructor(Ctor, Qualified, StructDecl->ModulePath))
			{
				continue;
			}
			if (Ctor.bDeleted)
			{
				OutReason = (FieldPath.empty() ? ("struct '" + Qualified + "'") : PathLabel) +
				    " has a deleted copy constructor";
				return false;
			}
			if (Ctor.Access != EMemberAccess::Public)
			{
				OutReason = (FieldPath.empty() ? ("struct '" + Qualified + "'") : PathLabel) +
				    " has a non-public copy constructor";
				return false;
			}
			if (!Ctor.bDefaulted)
			{
				OutReason = (FieldPath.empty() ? ("struct '" + Qualified + "'") : PathLabel) +
				    " has a custom copy constructor, which is not allowed in a struct key";
				return false;
			}
		}

		// Recursively inspect base struct if any.
		if (!StructDecl->BaseTypeName.empty())
		{
			const std::string SubstBase = SubstituteTypeName(StructDecl->BaseTypeName);
			const std::string BasePath = FieldPath.empty() ? ("base '" + SubstBase + "'") : (FieldPath + ".<base:" + SubstBase + ">");
			if (!ValidateScriptStructKeySnapshotType(SubstBase, StructDecl->ModulePath, BasePath, Visiting, OutReason))
			{
				return false;
			}
		}

		// Recursively inspect all non-static instance fields.
		for (const FFieldDecl& Field : StructDecl->Fields)
		{
			if (Field.bIsStatic)
			{
				continue;
			}
			const std::string NextPath = FieldPath.empty() ? Field.Name : (FieldPath + "." + Field.Name);
			if (Field.bIsMutable)
			{
				OutReason = "mutable field '" + NextPath + "' is not allowed in a struct key";
				return false;
			}
			const std::string SubstFieldType = SubstituteTypeName(Field.TypeName);
			if (!ValidateScriptStructKeySnapshotType(SubstFieldType, StructDecl->ModulePath, NextPath, Visiting, OutReason))
			{
				return false;
			}
		}

		return true;
	}

	bool VeroScriptCompiler::ValidateScriptStructKeyProtocol(
	    const std::string& CanonicalStructType,
	    std::string& OutHashMethodName,
	    std::string& OutEqualsMethodName,
	    std::string& OutReason) const
	{
		OutHashMethodName.clear();
		OutEqualsMethodName.clear();
		OutReason.clear();

		// 1. Validate snapshot copyability (fields, bases, copy ctor, dtor).
		std::unordered_set<std::string> Visiting;
		if (!ValidateScriptStructKeySnapshotType(CanonicalStructType, CurrentModulePath, {}, Visiting, OutReason))
		{
			return false;
		}

		// 2. Locate FStructDecl for K.
		const FStructDecl* StructDecl = nullptr;
		std::unordered_map<std::string, std::string> StructSubst;
		const std::string GenericBase = GenericTemplateBaseLinkage(CanonicalStructType);
		const std::string LookupLinkage = GenericBase.empty() ? CanonicalStructType : GenericBase;
		const std::vector<std::string> ConcreteArgs = DecodeGenericConcreteTypes(CanonicalStructType);

		if (ActiveProgram)
		{
			for (const std::size_t Idx : FindDeclarationCandidates(SourceStructIndices, LookupLinkage))
			{
				const FStructDecl& Candidate = ActiveProgram->Structs[Idx];
				if (GetSymbolLinkageName(Candidate.ModulePath, Candidate.bExported, Candidate.Name) == LookupLinkage)
				{
					const auto ParamNames = TemplateParameterNames(Candidate);
					if (ConcreteArgs.empty() ? ParamNames.empty() : (ParamNames.size() == ConcreteArgs.size()))
					{
						StructDecl = &Candidate;
						for (std::size_t I = 0; I < ConcreteArgs.size() && I < ParamNames.size(); ++I)
						{
							StructSubst[ParamNames[I]] = ConcreteArgs[I];
						}
						break;
					}
				}
			}
		}
		if (!StructDecl)
		{
			for (const FStructDecl& Candidate : BuiltinStructTemplates)
			{
				const std::string CandLinkage = GetSymbolLinkageName(Candidate.ModulePath, Candidate.bExported, Candidate.Name);
				if (CandLinkage == LookupLinkage || Candidate.Name == LookupLinkage)
				{
					const auto ParamNames = TemplateParameterNames(Candidate);
					if (ConcreteArgs.empty() ? ParamNames.empty() : (ParamNames.size() == ConcreteArgs.size()))
					{
						StructDecl = &Candidate;
						for (std::size_t I = 0; I < ConcreteArgs.size() && I < ParamNames.size(); ++I)
						{
							StructSubst[ParamNames[I]] = ConcreteArgs[I];
						}
						break;
					}
				}
			}
		}
		if (!StructDecl)
		{
			OutReason = "cannot find struct declaration for '" + CanonicalStructType + "'";
			return false;
		}

		// Evaluate method signatures strictly in K's definition environment.
		const auto SavedSubst = ActiveTypeSubst;
		const std::string SavedModule = CurrentModulePath;
		struct FEnvRestore
		{
			VeroScriptCompiler* Self;
			std::unordered_map<std::string, std::string> Subst;
			std::string Mod;
			~FEnvRestore()
			{
				Self->ActiveTypeSubst = std::move(Subst);
				Self->CurrentModulePath = std::move(Mod);
			}
		} Restore{const_cast<VeroScriptCompiler*>(this), SavedSubst, SavedModule};

		const_cast<VeroScriptCompiler*>(this)->ActiveTypeSubst = StructSubst;
		const_cast<VeroScriptCompiler*>(this)->CurrentModulePath = StructDecl->ModulePath;

		const auto NormalizeMethodReturnType = [&](const std::string& RawReturn) -> std::string
		{
			std::string Subst = SubstituteTypeName(RawReturn);
			if (Runtime::IsReferenceTypeName(Subst))
			{
				return Subst;
			}
			Subst = NormalizeTypeAlias(Subst, StructDecl->ModulePath);
			if (Runtime::HasLeadingConstQualifier(Subst) || Runtime::HasTrailingConstQualifier(Subst))
			{
				return Subst;
			}
			return CanonicalTypeNameForCoercion(QualifyTypeName(Subst, StructDecl->ModulePath));
		};

		const auto NormalizeParamType = [&](const FFunctionParam& Param) -> std::string
		{
			std::string Inner = SubstituteTypeName(Param.TypeName);
			bool bParamConst = Param.bIsConst || Runtime::HasLeadingConstQualifier(Inner) || Runtime::HasTrailingConstQualifier(Inner);
			Inner = NormalizeTypeAlias(Inner, StructDecl->ModulePath);
			bParamConst = bParamConst || Runtime::HasLeadingConstQualifier(Inner) || Runtime::HasTrailingConstQualifier(Inner);
			Inner = std::string(Runtime::StripAllConstQualifiers(Inner));
			Inner = CanonicalTypeNameForCoercion(QualifyTypeName(Inner, StructDecl->ModulePath));
			if (Param.bIsRef)
			{
				return (bParamConst ? "const ref " : "ref ") + Inner;
			}
			return Inner;
		};

		// 3. Find unique public, non-deleted, non-template, non-static `uint64 hash() const` on K.
		const FMethodDecl* MatchedHash = nullptr;
		int ZeroArgHashCandidates = 0;
		std::string HashRejectReason;
		for (const FMethodDecl& Method : StructDecl->Methods)
		{
			if (Method.Name != "hash")
			{
				continue;
			}
			const bool bIsTemplate = !Method.TemplateParameters.IsEmpty() || !Method.TypeParams.empty();
			// Count any overload callable with 0 args (including defaulted params or template with defaults)
			// to detect ambiguity on `k.hash()`.
			bool bCallableWithZeroArgs = Method.Parameters.empty();
			if (!bCallableWithZeroArgs && !Method.Parameters.empty())
			{
				bCallableWithZeroArgs = (Method.Parameters[0].DefaultValue != nullptr);
			}
			if (bCallableWithZeroArgs && !Method.bIsStatic)
			{
				++ZeroArgHashCandidates;
			}
			if (Method.bIsStatic)
			{
				if (HashRejectReason.empty()) HashRejectReason = "hash() must be an instance method, not static";
				continue;
			}
			if (bIsTemplate)
			{
				if (HashRejectReason.empty()) HashRejectReason = "hash() must not be a template method";
				continue;
			}
			if (!Method.Parameters.empty())
			{
				if (HashRejectReason.empty()) HashRejectReason = "hash() must take no parameters (default arguments are not permitted)";
				continue;
			}
			if (!Method.bIsConst)
			{
				HashRejectReason = "hash() must be const-qualified ('uint64 hash() const')";
				continue;
			}
			if (Method.bDeleted)
			{
				HashRejectReason = "hash() is deleted";
				continue;
			}
			if (Method.Access != EMemberAccess::Public)
			{
				HashRejectReason = "hash() must be public";
				continue;
			}
			const std::string Ret = NormalizeMethodReturnType(Method.ReturnType);
			if (Ret != "uint64")
			{
				HashRejectReason = "hash() must return exact 'uint64' (got '" + Ret + "')";
				continue;
			}
			if (MatchedHash)
			{
				OutReason = "ambiguous hash() member on struct '" + CanonicalStructType + "'";
				return false;
			}
			MatchedHash = &Method;
		}
		if (!MatchedHash)
		{
			OutReason = HashRejectReason.empty()
			    ? ("struct '" + CanonicalStructType + "' is missing required 'uint64 hash() const' member")
			    : ("struct '" + CanonicalStructType + "': " + HashRejectReason);
			return false;
		}
		if (ZeroArgHashCandidates > 1)
		{
			OutReason = "struct '" + CanonicalStructType + "' has ambiguous 0-argument hash() overloads";
			return false;
		}

		// 4. Find unique public, non-deleted, non-template, non-static `bool operator==(const K& other) const` on K.
		const FMethodDecl* MatchedEquals = nullptr;
		int ConstEqCandidates = 0;
		std::string EqRejectReason;
		const std::string ExpectedEqParam = "const ref " + CanonicalStructType;
		for (const FMethodDecl& Method : StructDecl->Methods)
		{
			if (Method.Name != "operator==")
			{
				continue;
			}
			const bool bIsTemplate = !Method.TemplateParameters.IsEmpty() || !Method.TypeParams.empty();
			if (!Method.bIsStatic && Method.bIsConst && Method.Parameters.size() == 1)
			{
				++ConstEqCandidates;
			}
			if (Method.bIsStatic)
			{
				if (EqRejectReason.empty()) EqRejectReason = "operator== must be an instance method, not static";
				continue;
			}
			if (bIsTemplate)
			{
				if (EqRejectReason.empty()) EqRejectReason = "operator== must not be a template method";
				continue;
			}
			if (Method.Parameters.size() != 1 || Method.Parameters[0].bIsVariadic || Method.Parameters[0].DefaultValue)
			{
				if (EqRejectReason.empty()) EqRejectReason = "operator== must take exactly one 'const " + CanonicalStructType + "&' parameter without default arguments";
				continue;
			}
			const std::string ParamType = NormalizeParamType(Method.Parameters[0]);
			if (ParamType != ExpectedEqParam)
			{
				if (EqRejectReason.empty()) EqRejectReason = "operator== parameter must be exact 'const " + CanonicalStructType + "&' (got '" + ParamType + "')";
				continue;
			}
			if (!Method.bIsConst)
			{
				EqRejectReason = "operator== must be const-qualified ('bool operator==(const " + CanonicalStructType + "&) const')";
				continue;
			}
			if (Method.bDeleted)
			{
				EqRejectReason = "operator== is deleted";
				continue;
			}
			if (Method.Access != EMemberAccess::Public)
			{
				EqRejectReason = "operator== must be public";
				continue;
			}
			const std::string Ret = NormalizeMethodReturnType(Method.ReturnType);
			if (Ret != "bool")
			{
				EqRejectReason = "operator== must return exact 'bool' (got '" + Ret + "')";
				continue;
			}
			if (MatchedEquals)
			{
				OutReason = "ambiguous operator== member on struct '" + CanonicalStructType + "'";
				return false;
			}
			MatchedEquals = &Method;
		}
		if (!MatchedEquals)
		{
			OutReason = EqRejectReason.empty()
			    ? ("struct '" + CanonicalStructType + "' is missing required 'bool operator==(const " + CanonicalStructType + "&) const' member")
			    : ("struct '" + CanonicalStructType + "': " + EqRejectReason);
			return false;
		}
		if (ConstEqCandidates > 1)
		{
			OutReason = "struct '" + CanonicalStructType + "' has ambiguous operator== overloads";
			return false;
		}

		// 5. Also verify that no non-const `hash()` or `operator==` or external ambiguity violates `std::Equatable<K>`.
		// If the module already compiled these methods, verify neither is unavailable (e.g. broken `= default`).
		OutHashMethodName = MakeMethodFunctionName(CanonicalStructType, "hash", {}, true);
		OutEqualsMethodName = MakeMethodFunctionName(CanonicalStructType, "operator==", {ExpectedEqParam}, true);
		if (Module)
		{
			for (const FBytecodeFunction& Func : Module->Functions)
			{
				if (Func.Name == OutEqualsMethodName && !Func.UnavailableReason.empty())
				{
					OutReason = "struct '" + CanonicalStructType + "' operator== is unavailable: " + Func.UnavailableReason;
					return false;
				}
			}
		}

		return true;
	}

	void VeroScriptCompiler::FinalizeStructKeyMetadata()
	{
		if (!Module)
		{
			return;
		}
		for (std::size_t TypeIdx = 0; TypeIdx < Module->Types.size(); ++TypeIdx)
		{
			auto& Type = Module->Types[TypeIdx];
			Type.KeyHashFunctionIndex = ~0u;
			Type.KeyEqualsFunctionIndex = ~0u;
			if (Type.Kind != EScriptObjectKind::Struct || Type.bIsStatic)
			{
				continue;
			}
			// Fast pre-check: only inspect structs that actually have both a public const
			// 0-arg `hash()` and a public const 1-arg `operator==` compiled in this module.
			const std::string ExpectedEqParam = "const ref " + Type.Name;
			const std::string ExpectedHashName = MakeMethodFunctionName(Type.Name, "hash", {}, true);
			const std::string ExpectedEqName = MakeMethodFunctionName(Type.Name, "operator==", {ExpectedEqParam}, true);
			std::uint32_t HashIdx = ~0u;
			std::uint32_t EqualsIdx = ~0u;
			for (std::size_t FuncIdx = 0; FuncIdx < Module->Functions.size(); ++FuncIdx)
			{
				const auto& F = Module->Functions[FuncIdx];
				if (!F.bIsMethod || F.bIsStaticMethod || F.bDeleted || !F.bIsConstMethod ||
				    F.Access != EMemberAccess::Public || F.OwnerTypeIndex != TypeIdx ||
				    !F.UnavailableReason.empty())
				{
					continue;
				}
				if (F.Name == ExpectedHashName && F.ParamCount == 0)
				{
					HashIdx = static_cast<std::uint32_t>(FuncIdx);
				}
				else if (F.Name == ExpectedEqName && F.ParamCount == 1)
				{
					EqualsIdx = static_cast<std::uint32_t>(FuncIdx);
				}
			}
			if (HashIdx == ~0u || EqualsIdx == ~0u)
			{
				continue;
			}
			// Metadata binding is a silent query; never leak probe diagnostics.
			const bool SavedHasError = bHasError;
			const FScriptError SavedError = Error;
			const std::size_t SavedDiagCount = Diagnostics.size();
			std::string HashName;
			std::string EqualsName;
			std::string Reason;
			const bool bValid = ValidateScriptStructKeyProtocol(Type.Name, HashName, EqualsName, Reason);
			bHasError = SavedHasError;
			Error = SavedError;
			if (Diagnostics.size() > SavedDiagCount)
			{
				Diagnostics.resize(SavedDiagCount);
			}
			if (bValid)
			{
				Type.KeyHashFunctionIndex = HashIdx;
				Type.KeyEqualsFunctionIndex = EqualsIdx;
			}
		}
	}

	namespace
	{
		std::string StripOuterSlotConstOnly(
		    const std::string& TypeName,
		    const bool bIsHandleType)
		{
			// For handle/class types: leading `const C` is target const (MUST NOT strip!),
			// trailing `C const` is slot const (may strip).
			// For value types (primitives, enums, structs): leading or trailing const is slot const.
			std::string_view View = TrimNativeTypeName(TypeName);
			if (bIsHandleType)
			{
				if (Runtime::HasTrailingConstQualifier(View))
				{
					View = TrimNativeTypeName(View.substr(0, View.size() - 6));
				}
				return std::string(View);
			}
			return std::string(Runtime::StripAllConstQualifiers(View));
		}
	} // namespace

	bool VeroScriptCompiler::TryResolveStdKeyOperationCallType(
	    const FCallExpr& Call,
	    const EBuiltinId Builtin,
	    std::string& OutType) const
	{
		const bool bIsHash = (Builtin == EBuiltinId::StdHash);
		const auto Args = Call.GetArguments();
		const std::size_t ExpectedArgs = bIsHash ? 1u : 2u;
		if (Args.size() != ExpectedArgs || Call.TypeArgs.size() > 1u)
		{
			return false;
		}

		// Validate each argument (including `&x` borrow rules).
		std::vector<std::string> DeducedArgTypes;
		DeducedArgTypes.reserve(Args.size());
		for (const FExpr* Arg : Args)
		{
			if (!Arg) return false;
			const FExpr* Inner = Arg;
			if (Arg->Kind == EExprKind::Ref)
			{
				Inner = static_cast<const FRefExpr&>(*Arg).Operand.get();
				if (!Inner || !CanBindImplicitRefArgument(*Inner, true))
				{
					return false;
				}
			}
			std::string ArgType;
			if (!TryResolveExprTypeName(*Inner, ArgType) || ArgType == "void")
			{
				return false;
			}
			ArgType = std::string(Runtime::StripReferenceTypeName(ArgType));
			const std::string BareForHandle(Runtime::StripAllConstQualifiers(ArgType));
			const bool bIsHandle = IsObjectHandleType(BareForHandle, CurrentModulePath);
			DeducedArgTypes.push_back(StripOuterSlotConstOnly(ArgType, bIsHandle));
		}

		// Determine key type K (explicit or deduced).
		std::string KeyType;
		if (Call.TypeArgs.size() == 1u)
		{
			KeyType = Call.TypeArgs[0];
		}
		else
		{
			if (!bIsHash)
			{
				// Mixed types without explicit K are rejected (no common-type guessing).
				const std::string A = CanonicalTypeNameForCoercion(QualifyTypeName(NormalizeTypeAlias(DeducedArgTypes[0]), CurrentModulePath));
				const std::string B = CanonicalTypeNameForCoercion(QualifyTypeName(NormalizeTypeAlias(DeducedArgTypes[1]), CurrentModulePath));
				if (A != B)
				{
					return false;
				}
			}
			KeyType = DeducedArgTypes[0];
		}

		const FResolvedContainerKey Resolved = ResolveContainerKey(KeyType, CurrentModulePath);
		if (!Resolved.IsValidOrDependent())
		{
			return false;
		}

		// If explicit K was supplied, check that every argument can convert/bind to K.
		if (Call.TypeArgs.size() == 1u && Resolved.Kind != EContainerKeyKind::Dependent)
		{
			for (const std::string& ArgT : DeducedArgTypes)
			{
				const std::string CanonicalArg = CanonicalTypeNameForCoercion(QualifyTypeName(NormalizeTypeAlias(ArgT), CurrentModulePath));
				if (CanonicalArg != Resolved.CanonicalKeyType &&
				    !IsSubtypeOf(CanonicalArg, Resolved.CanonicalKeyType))
				{
					return false;
				}
			}
		}

		OutType = bIsHash ? "uint64" : "bool";
		return true;
	}

	bool VeroScriptCompiler::CompileStdKeyOperationCall(
	    const FCallExpr& Call,
	    const EBuiltinId Builtin,
	    FEmitter& Emitter)
	{
		const bool bIsHash = (Builtin == EBuiltinId::StdHash);
		const char* OpName = bIsHash ? "std::hash" : "std::key_equal";
		const auto Args = Call.GetArguments();
		const std::size_t ExpectedArgs = bIsHash ? 1u : 2u;
		if (Args.size() != ExpectedArgs)
		{
			ReportError(std::string(OpName) + " expects " + std::to_string(ExpectedArgs) + " argument(s)", Call.Location);
			return false;
		}
		if (Call.TypeArgs.size() > 1u)
		{
			ReportError(std::string(OpName) + " accepts at most 1 explicit type argument", Call.Location);
			return false;
		}

		std::vector<const FExpr*> InnerArgs;
		std::vector<std::string> DeducedArgTypes;
		InnerArgs.reserve(Args.size());
		DeducedArgTypes.reserve(Args.size());
		for (const FExpr* Arg : Args)
		{
			const FExpr* Inner = Arg;
			if (Arg->Kind == EExprKind::Ref)
			{
				Inner = static_cast<const FRefExpr&>(*Arg).Operand.get();
				if (!Inner || !CanBindImplicitRefArgument(*Inner, true))
				{
					ReportError(std::string(OpName) + ": '&' requires an addressable key variable", Arg->Location);
					return false;
				}
			}
			std::string ArgType;
			if (!TryResolveExprTypeName(*Inner, ArgType) || ArgType == "void")
			{
				ReportError(std::string(OpName) + ": invalid key argument expression", Arg->Location);
				return false;
			}
			ArgType = std::string(Runtime::StripReferenceTypeName(ArgType));
			const std::string BareForHandle(Runtime::StripAllConstQualifiers(ArgType));
			const bool bIsHandle = IsObjectHandleType(BareForHandle, CurrentModulePath);
			InnerArgs.push_back(Inner);
			DeducedArgTypes.push_back(StripOuterSlotConstOnly(ArgType, bIsHandle));
		}

		std::string KeyType;
		if (Call.TypeArgs.size() == 1u)
		{
			KeyType = Call.TypeArgs[0];
		}
		else
		{
			if (!bIsHash)
			{
				const std::string A = CanonicalTypeNameForCoercion(QualifyTypeName(NormalizeTypeAlias(DeducedArgTypes[0]), CurrentModulePath));
				const std::string B = CanonicalTypeNameForCoercion(QualifyTypeName(NormalizeTypeAlias(DeducedArgTypes[1]), CurrentModulePath));
				if (A != B)
				{
					ReportError("std::key_equal: mixed key types '" + A + "' and '" + B + "' require an explicit type argument", Call.Location);
					return false;
				}
			}
			KeyType = DeducedArgTypes[0];
		}

		const FResolvedContainerKey Resolved = ResolveContainerKey(KeyType, CurrentModulePath);
		if (!Resolved.IsConcreteValid())
		{
			ReportError(
			    std::string(OpName) + ": invalid key type '" + KeyType + "'" +
			        (Resolved.FailureReason.empty() ? std::string{} : (": " + Resolved.FailureReason)),
			    Call.Location);
			return false;
		}

		// Ensure the target key type is registered in Module->Types if it's a script class/struct.
		if (Resolved.Kind == EContainerKeyKind::ScriptStruct || Resolved.Kind == EContainerKeyKind::ScriptClass)
		{
			(void)FindOrAddType(Resolved.CanonicalKeyType);
		}

		// Evaluate arguments left-to-right, each exactly once, coercing to K.
		for (std::size_t I = 0; I < InnerArgs.size(); ++I)
		{
			const std::string PreviousExpected = ExpressionExpectedType;
			ExpressionExpectedType = Resolved.CanonicalKeyType;
			const bool bCompiled = CompileExpression(*InnerArgs[I]);
			const bool bCoerced = bCompiled && EmitValueCoercionForTarget(Emitter, Resolved.CanonicalKeyType, *InnerArgs[I], InnerArgs[I]->Location);
			ExpressionExpectedType = PreviousExpected;
			if (!bCompiled || !bCoerced)
			{
				return false;
			}
		}

		// Pass the canonical key type as a linkage string so package rewriting keeps it valid.
		FBytecodeConstant TypeConst;
		TypeConst.Kind = EConstantKind::Str;
		TypeConst.bIsLinkageString = true;
		TypeConst.StringIndex = AddString(Resolved.CanonicalKeyType);
		Emitter.EmitU16Operand(EOpcode::ConstStr, AddConstant(TypeConst));
		Emitter.EmitCallBuiltin(Builtin, static_cast<std::uint8_t>(InnerArgs.size() + 1u));
		return true;
	}
} // namespace VeroScript
