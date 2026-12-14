// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptCompilerDeclarationLookup.h"
#include "VeroScriptCompilerPackSupport.h"
#include "VeroScriptCompilerStackGuard.h"

#include "VeroScriptAst.h"
#include "VeroScriptAstClone.h"
#include "VeroScriptBuiltins.h"
#include "VeroScriptEnumValueIdentity.h"
#include "VeroScriptMemberAccess.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptRuntime.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <tuple>
#include <type_traits>
#include <unordered_set>

namespace VeroScript
{
	bool VeroScriptCompiler::FindVirtualBaseMethod(
	    const std::string& OwnerLinkageName,
	    const FMethodDecl& Method,
	    const std::string& OwnerModulePath,
	    std::string& OutBaseLinkageName,
	    const FMethodDecl*& OutBaseMethod) const
	{
		OutBaseMethod = nullptr;
		OutBaseLinkageName.clear();
		if (!ActiveProgram)
		{
			return false;
		}
		SyncReturnDeductionCacheOwner();
		std::unordered_map<std::string, std::string> OwnerSubst;
		TryBuildGenericOwnerSubst(OwnerLinkageName, OwnerSubst, Method.Location);
		std::vector<std::string> Queue = GetAstBaseTypeNames(OwnerLinkageName);
		{
			const std::vector<std::string> Implemented =
			    GetAstImplementedInterfaceLinkages(OwnerLinkageName);
			Queue.insert(Queue.end(), Implemented.begin(), Implemented.end());
		}
		{
			const std::string OwnerTemplate = [&]() -> std::string
			{
				const std::string TemplateBase = GenericTemplateBaseLinkage(OwnerLinkageName);
				return TemplateBase.empty() ? OwnerLinkageName : TemplateBase;
			}();
			const std::size_t OwnerArity = TypeParamArityFromLinkage(OwnerLinkageName);
			for (const FInterfaceDecl& InterfaceDecl : ActiveProgram->Interfaces)
			{
				if (GetSymbolLinkageName(
				        InterfaceDecl.ModulePath,
				        InterfaceDecl.bExported,
				        InterfaceDecl.Name) != OwnerTemplate ||
				    TemplateParameterNames(InterfaceDecl).size() != OwnerArity)
				{
					continue;
				}
				for (const std::string& ParentName : InterfaceDecl.BaseInterfaceNames)
				{
					const std::string ParentLinkage =
					    ResolveInheritanceBaseLinkage(ParentName, InterfaceDecl.ModulePath);
					Queue.push_back(ParentLinkage.empty() ? ParentName : ParentLinkage);
				}
				break;
			}
		}
		std::unordered_set<std::string> Visited;
		for (std::size_t Qi = 0; Qi < Queue.size(); ++Qi)
		{
			const std::string CurrentLinkage = Queue[Qi];
			if (CurrentLinkage.empty() || !Visited.insert(CurrentLinkage).second)
			{
				continue;
			}
			const std::string LookupLinkage = [&]() -> std::string
			{
				const std::string TemplateBase = GenericTemplateBaseLinkage(CurrentLinkage);
				return TemplateBase.empty() ? CurrentLinkage : TemplateBase;
			}();
			std::unordered_map<std::string, std::string> BaseSubst;
			TryBuildGenericOwnerSubst(CurrentLinkage, BaseSubst, Method.Location);
			for (const FStructDecl& StructDecl : ActiveProgram->Structs)
			{
				if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) != LookupLinkage)
				{
					continue;
				}
				for (const FMethodDecl& Candidate : StructDecl.Methods)
				{
					if (!(Candidate.bVirtual || Candidate.bOverride) || !MethodSignaturesMatch(Method, Candidate, OwnerModulePath, StructDecl.ModulePath, OwnerSubst, BaseSubst))
					{
						continue;
					}
					OutBaseLinkageName = CurrentLinkage;
					OutBaseMethod = &Candidate;
					return true;
				}
				const std::vector<std::string> Bases = GetAstBaseTypeNames(CurrentLinkage);
				Queue.insert(Queue.end(), Bases.begin(), Bases.end());
				goto NextVirtual;
			}
			for (const FClassDecl& ClassDecl : ActiveProgram->Classes)
			{
				if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) != LookupLinkage)
				{
					continue;
				}
				for (const FMethodDecl& Candidate : ClassDecl.Methods)
				{
					if (!(Candidate.bVirtual || Candidate.bOverride) || !MethodSignaturesMatch(Method, Candidate, OwnerModulePath, ClassDecl.ModulePath, OwnerSubst, BaseSubst))
					{
						continue;
					}
					OutBaseLinkageName = CurrentLinkage;
					OutBaseMethod = &Candidate;
					return true;
				}
				const std::vector<std::string> Bases = GetAstBaseTypeNames(CurrentLinkage);
				Queue.insert(Queue.end(), Bases.begin(), Bases.end());
				goto NextVirtual;
			}
			for (const FInterfaceDecl& InterfaceDecl : ActiveProgram->Interfaces)
			{
				if (GetSymbolLinkageName(
				        InterfaceDecl.ModulePath,
				        InterfaceDecl.bExported,
				        InterfaceDecl.Name) != LookupLinkage)
				{
					continue;
				}
				for (const FMethodDecl& Candidate : InterfaceDecl.Methods)
				{
					// Only virtual/override interface slots participate in override/final
					// matching (abstract `;` methods are implemented, not overridden).
					if (!(Candidate.bVirtual || Candidate.bOverride) || !MethodSignaturesMatch(Method, Candidate, OwnerModulePath, InterfaceDecl.ModulePath, OwnerSubst, BaseSubst))
					{
						continue;
					}
					OutBaseLinkageName = CurrentLinkage;
					OutBaseMethod = &Candidate;
					return true;
				}
				for (const std::string& ParentName : InterfaceDecl.BaseInterfaceNames)
				{
					const std::string ParentLinkage =
					    ResolveInheritanceBaseLinkage(ParentName, InterfaceDecl.ModulePath);
					Queue.push_back(ParentLinkage.empty() ? ParentName : ParentLinkage);
				}
				goto NextVirtual;
			}
		NextVirtual:
			continue;
		}
		return false;
	}

	bool VeroScriptCompiler::ReportIfCannotOverrideFinalMethod(
	    const bool bFoundVirtualBase,
	    const FMethodDecl* BaseMethod,
	    const FMethodDecl& Method,
	    const FSourceLocation& Location)
	{
		if (bFoundVirtualBase && BaseMethod && BaseMethod->bFinal)
		{
			ReportErrorId("diag.cannot_override_final_method", Location, {Method.Name});
			return true;
		}
		return false;
	}

	bool VeroScriptCompiler::ReportIfDeletedMethodOverridesVirtual(
	    const std::string& OwnerLinkageName,
	    const FMethodDecl& Method,
	    const std::string& OwnerModulePath)
	{
		if (!Method.bDeleted || Method.bIsStatic)
		{
			return false;
		}
		std::string BaseLinkage;
		const FMethodDecl* BaseMethod = nullptr;
		if (!FindVirtualBaseMethod(
		        OwnerLinkageName,
		        Method,
		        OwnerModulePath,
		        BaseLinkage,
		        BaseMethod))
		{
			return false;
		}
		ReportErrorId(
		    "diag.deleted_method_cannot_override_virtual_base_method",
		    Method.Location,
		    {Method.Name});
		return true;
	}

	bool VeroScriptCompiler::IsVirtualOrOverridesVirtual(
	    const std::string& OwnerTypeName,
	    const FMethodDecl& Method) const
	{
		if (Method.bVirtual)
		{
			return true;
		}
		std::string OwnerLinkage = ResolveTypeLinkageName(OwnerTypeName, CurrentModulePath);
		if (OwnerLinkage.empty())
		{
			OwnerLinkage = OwnerTypeName;
		}
		std::string BaseLinkage;
		const FMethodDecl* BaseMethod = nullptr;
		return FindVirtualBaseMethod(
		    OwnerLinkage,
		    Method,
		    ResolveOwnerModulePath(OwnerLinkage),
		    BaseLinkage,
		    BaseMethod);
	}

	bool VeroScriptCompiler::IsSubtypeOf(
	    const std::string& SourceTypeName,
	    const std::string& TargetTypeName) const
	{
		if (!ActiveProgram || SourceTypeName.empty() || TargetTypeName.empty())
		{
			return false;
		}
		if (SourceTypeName == TargetTypeName)
		{
			return true;
		}

		// Interface upcast: interface-to-parent-interface, or class/struct that implements I
		// (including via base / inherited ImplementedInterfaceIndices).
		// Struct→interface assignment still emits CloneStruct (value-copy box) at the call site.
		if (IsInterfaceTypeName(TargetTypeName))
		{
			const auto ResolveIfaceLinkage = [this](const std::string& TypeName) -> std::string
			{
				if (FindGenericTypeMarker(TypeName) != std::string::npos)
				{
					return TypeName;
				}
				std::string GenericBase;
				std::vector<std::string> GenericArgs;
				if (SplitUserGenericTypeApp(TypeName, GenericBase, GenericArgs))
				{
					return QualifyTypeName(TypeName, CurrentModulePath);
				}
				if (TypeName.find('\x1F') != std::string::npos)
				{
					return TypeName;
				}
				const std::string Resolved = ResolveTypeLinkageName(TypeName, CurrentModulePath);
				return Resolved.empty() ? TypeName : Resolved;
			};
			const std::string TargetLinkage = ResolveIfaceLinkage(TargetTypeName);
			const std::uint16_t TargetIfaceIndex = FindInterfaceIndex(TargetLinkage);

			// IChild -> IParent (multi-parent interface graph).
			if (IsInterfaceTypeName(SourceTypeName))
			{
				const std::string SourceLinkage = ResolveIfaceLinkage(SourceTypeName);
				if (SourceLinkage == TargetLinkage)
				{
					return true;
				}
				if (Module && TargetIfaceIndex != static_cast<std::uint16_t>(-1))
				{
					const std::uint16_t SourceIfaceIndex = FindInterfaceIndex(SourceLinkage);
					if (SourceIfaceIndex != static_cast<std::uint16_t>(-1))
					{
						std::vector<std::uint16_t> IfaceQueue{SourceIfaceIndex};
						std::unordered_set<std::uint16_t> IfaceVisited;
						for (std::size_t Qi = 0; Qi < IfaceQueue.size(); ++Qi)
						{
							const std::uint16_t Walk = IfaceQueue[Qi];
							if (Walk >= Module->Interfaces.size() || !IfaceVisited.insert(Walk).second)
							{
								continue;
							}
							if (Walk == TargetIfaceIndex)
							{
								return true;
							}
							for (const std::uint16_t Parent :
							    Module->Interfaces[Walk].BaseInterfaceIndices)
							{
								IfaceQueue.push_back(Parent);
							}
						}
					}
				}
				// AST fallback (e.g. before Interfaces table is fully wired).
				std::vector<std::string> AstQueue{SourceLinkage};
				std::unordered_set<std::string> VisitedIfaces;
				for (std::size_t Qi = 0; Qi < AstQueue.size(); ++Qi)
				{
					const std::string CurrentLinkage = AstQueue[Qi];
					if (CurrentLinkage.empty() || !VisitedIfaces.insert(CurrentLinkage).second)
					{
						continue;
					}
					if (CurrentLinkage == TargetLinkage)
					{
						return true;
					}
					const FInterfaceDecl* const Decl = FindInterfaceDeclByLinkage(CurrentLinkage);
					if (!Decl)
					{
						continue;
					}
					std::unordered_map<std::string, std::string> Subst;
					BuildInterfaceTypeSubst(CurrentLinkage, Subst);
					for (const std::string& ParentName : Decl->BaseInterfaceNames)
					{
						const std::string ParentWritten =
						    SubstituteTypeNameWith(ParentName, Subst);
						const std::string Next =
						    ResolveInheritanceBaseLinkage(ParentWritten, Decl->ModulePath);
						if (!Next.empty())
						{
							AstQueue.push_back(Next);
						}
					}
				}
				return false;
			}

			if (TargetIfaceIndex == static_cast<std::uint16_t>(-1))
			{
				return false;
			}
			std::vector<std::string> Queue{SourceTypeName};
			std::unordered_set<std::string> Visited;
			for (std::size_t Qi = 0; Qi < Queue.size(); ++Qi)
			{
				const std::string Current = Queue[Qi];
				if (Current.empty() || !Visited.insert(Current).second)
				{
					continue;
				}
				if (Module)
				{
					for (const FBytecodeTypeDesc& TypeDesc : Module->Types)
					{
						if (TypeDesc.Name != Current)
						{
							continue;
						}
						for (const std::uint16_t IfaceIndex : TypeDesc.ImplementedInterfaceIndices)
						{
							std::vector<std::uint16_t> IfaceQueue{IfaceIndex};
							std::unordered_set<std::uint16_t> IfaceVisited;
							for (std::size_t Ii = 0; Ii < IfaceQueue.size(); ++Ii)
							{
								const std::uint16_t Walk = IfaceQueue[Ii];
								if (Walk >= Module->Interfaces.size() || !IfaceVisited.insert(Walk).second)
								{
									continue;
								}
								if (Walk == TargetIfaceIndex)
								{
									return true;
								}
								for (const std::uint16_t Parent :
								    Module->Interfaces[Walk].BaseInterfaceIndices)
								{
									IfaceQueue.push_back(Parent);
								}
							}
						}
						for (const std::uint16_t BaseIdx : TypeDesc.BaseTypeIndices)
						{
							if (BaseIdx < Module->Types.size())
							{
								Queue.push_back(Module->Types[BaseIdx].Name);
							}
						}
						if (!TypeDesc.HostBaseTypeName.empty())
						{
							Queue.push_back(TypeDesc.HostBaseTypeName);
						}
						goto ContinueIfaceSubtype;
					}
				}
				{
					// AST fallback: Module->Types may not yet list open-generic instances
					// (or may use a different spelling); still honor `: I` / inherited bases.
					const std::vector<std::string> AstIfaces =
					    GetAstImplementedInterfaceLinkages(Current);
					for (const std::string& IfaceLinkage : AstIfaces)
					{
						std::vector<std::string> WalkQueue{IfaceLinkage};
						std::unordered_set<std::string> IfaceVisited;
						for (std::size_t Wi = 0; Wi < WalkQueue.size(); ++Wi)
						{
							std::string Walk = WalkQueue[Wi];
							if (Walk.empty() || !IfaceVisited.insert(Walk).second)
							{
								continue;
							}
							if (Walk == TargetLinkage)
							{
								return true;
							}
							if (Module && TargetIfaceIndex != static_cast<std::uint16_t>(-1))
							{
								const std::uint16_t WalkIndex = FindInterfaceIndex(Walk);
								if (WalkIndex == TargetIfaceIndex)
								{
									return true;
								}
								if (WalkIndex != static_cast<std::uint16_t>(-1) && WalkIndex < Module->Interfaces.size())
								{
									for (const std::uint16_t Parent :
									    Module->Interfaces[WalkIndex].BaseInterfaceIndices)
									{
										if (Parent < Module->Interfaces.size())
										{
											WalkQueue.push_back(Module->Interfaces[Parent].Name);
										}
									}
									continue;
								}
							}
							const FInterfaceDecl* const Decl = FindInterfaceDeclByLinkage(Walk);
							if (!Decl)
							{
								continue;
							}
							std::unordered_map<std::string, std::string> Subst;
							BuildInterfaceTypeSubst(Walk, Subst);
							for (const std::string& ParentName : Decl->BaseInterfaceNames)
							{
								const std::string ParentWritten =
								    SubstituteTypeNameWith(ParentName, Subst);
								const std::string Next =
								    ResolveInheritanceBaseLinkage(
								        ParentWritten,
								        Decl->ModulePath);
								if (!Next.empty())
								{
									WalkQueue.push_back(Next);
								}
							}
						}
					}
					const std::vector<std::string> Bases = GetAstBaseTypeNames(Current);
					Queue.insert(Queue.end(), Bases.begin(), Bases.end());
				}
			ContinueIfaceSubtype:
				continue;
			}
			return false;
		}

		// Do not CanonicalTypeNameForCoercion / ResolveTypeLinkageName here: that can
		// collapse an exported simple name onto a shadowed private type in CurrentModulePath.
		std::vector<std::string> Queue{SourceTypeName};
		std::unordered_set<std::string> Visited;
		for (std::size_t Qi = 0; Qi < Queue.size(); ++Qi)
		{
			const std::string Current = Queue[Qi];
			if (Current.empty() || !Visited.insert(Current).second)
			{
				continue;
			}
			if (Current == TargetTypeName)
			{
				return true;
			}
			bool bFoundInModule = false;
			if (Module)
			{
				for (const FBytecodeTypeDesc& TypeDesc : Module->Types)
				{
					if (TypeDesc.Name != Current)
					{
						continue;
					}
					bFoundInModule = true;
					for (const std::uint16_t BaseIdx : TypeDesc.BaseTypeIndices)
					{
						if (BaseIdx < Module->Types.size())
						{
							Queue.push_back(Module->Types[BaseIdx].Name);
						}
					}
					if (!TypeDesc.HostBaseTypeName.empty())
					{
						Queue.push_back(TypeDesc.HostBaseTypeName);
					}
					break;
				}
			}
			if (bFoundInModule)
			{
				continue;
			}
			if (const auto* Host = ActiveBindings ? ActiveBindings->FindType(Current) : nullptr;
			    Host && Host->Kind == EHostTypeKind::Class && !Host->BaseTypeName.empty())
			{
				const auto* Base = ActiveBindings->FindType(Host->BaseTypeName);
				if (Base && Base->Kind == EHostTypeKind::Class && SameHostTypeProvider(*Host, *Base) &&
				    CanAccessNativeBinding(Base->Origin, Base->Name))
				{
					Queue.push_back(Base->Name);
				}
			}
			const std::vector<std::string> Bases = GetAstBaseTypeNames(Current);
			Queue.insert(Queue.end(), Bases.begin(), Bases.end());
		}
		return false;
	}

	std::vector<std::string> VeroScriptCompiler::GetAstBaseTypeNames(
	    const std::string& TypeLinkageName) const
	{
		std::vector<std::string> Result;
		if (Module)
		{
			const auto TypeIndex = FindRegisteredTypeIndex(TypeLinkageName);
			if (TypeIndex != static_cast<std::uint16_t>(-1))
			{
				const auto& TypeDesc = Module->Types[TypeIndex];
				for (const std::uint16_t BaseIndex : TypeDesc.BaseTypeIndices)
				{
					if (BaseIndex < Module->Types.size())
					{
						Result.push_back(Module->Types[BaseIndex].Name);
					}
				}
				if (!TypeDesc.HostBaseTypeName.empty())
				{
					Result.push_back(TypeDesc.HostBaseTypeName);
				}
				return Result;
			}
		}
		if (!ActiveProgram)
		{
			return Result;
		}
		const std::string TemplateLinkage = [&]() -> std::string
		{
			const std::string Base = GenericTemplateBaseLinkage(TypeLinkageName);
			return Base.empty() ? TypeLinkageName : Base;
		}();
		const std::vector<std::string> ConcreteTypes = DecodeGenericConcreteTypes(TypeLinkageName);
		const std::size_t WantedArity = TypeParamArityFromLinkage(TypeLinkageName);
		for (const auto DeclarationIndex : FindDeclarationCandidates(SourceStructIndices, TemplateLinkage))
		{
			const auto& StructDecl = ActiveProgram->Structs[DeclarationIndex];
			if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) != TemplateLinkage || TemplateParameterNames(StructDecl).size() != WantedArity)
			{
				continue;
			}
			if (StructDecl.BaseTypeName.empty())
			{
				return Result;
			}
			std::string BaseAsWritten = StructDecl.BaseTypeName;
			if (!TemplateParameterNames(StructDecl).empty() && ConcreteTypes.size() == TemplateParameterNames(StructDecl).size())
			{
				std::unordered_map<std::string, std::string> Subst;
				for (std::size_t Index = 0; Index < TemplateParameterNames(StructDecl).size(); ++Index)
				{
					Subst.emplace(TemplateParameterNames(StructDecl)[Index], ConcreteTypes[Index]);
				}
				BaseAsWritten = SubstituteTypeNameWith(StructDecl.BaseTypeName, Subst);
			}
			if (ActiveBindings && ActiveBindings->FindType(BaseAsWritten) != nullptr)
			{
				Result.push_back(BaseAsWritten);
				return Result;
			}
			const std::string BaseLinkage =
			    ResolveInheritanceBaseLinkage(BaseAsWritten, StructDecl.ModulePath);
			Result.push_back(BaseLinkage.empty() ? BaseAsWritten : BaseLinkage);
			return Result;
		}
		for (const auto DeclarationIndex : FindDeclarationCandidates(SourceClassIndices, TemplateLinkage))
		{
			const auto& ClassDecl = ActiveProgram->Classes[DeclarationIndex];
			if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) != TemplateLinkage || TemplateParameterNames(ClassDecl).size() != WantedArity)
			{
				continue;
			}
			std::unordered_map<std::string, std::string> Subst;
			if (!TemplateParameterNames(ClassDecl).empty() && ConcreteTypes.size() == TemplateParameterNames(ClassDecl).size())
			{
				for (std::size_t Index = 0; Index < TemplateParameterNames(ClassDecl).size(); ++Index)
				{
					Subst.emplace(TemplateParameterNames(ClassDecl)[Index], ConcreteTypes[Index]);
				}
			}
			for (const std::string& BaseSimple : ClassDecl.BaseTypeNames)
			{
				const std::string BaseAsWritten = Subst.empty()
				    ? BaseSimple
				    : SubstituteTypeNameWith(BaseSimple, Subst);
				if (ActiveBindings && ActiveBindings->FindType(BaseAsWritten) != nullptr)
				{
					Result.push_back(BaseAsWritten);
					continue;
				}
				const std::string BaseLinkage =
				    ResolveInheritanceBaseLinkage(BaseAsWritten, ClassDecl.ModulePath);
				Result.push_back(BaseLinkage.empty() ? BaseAsWritten : BaseLinkage);
			}
			return Result;
		}
		return Result;
	}

	std::string VeroScriptCompiler::ResolveHostDispatchTypeName(
	    const std::string& OwnerTypeName) const
	{
		if (OwnerTypeName.empty())
		{
			return {};
		}
		if (ActiveBindings && ActiveBindings->FindType(OwnerTypeName) != nullptr)
		{
			return OwnerTypeName;
		}
		if (!Module)
		{
			return {};
		}
		std::string OwnerLinkage = OwnerTypeName;
		if (FindGenericTypeMarker(OwnerTypeName) == std::string::npos && OwnerTypeName.find('\x1F') == std::string::npos)
		{
			const std::string Resolved = ResolveTypeLinkageName(OwnerTypeName, CurrentModulePath);
			if (!Resolved.empty())
			{
				OwnerLinkage = Resolved;
			}
		}
		std::vector<std::string> Queue{OwnerLinkage, OwnerTypeName};
		std::unordered_set<std::string> Visited;
		for (std::size_t Qi = 0; Qi < Queue.size(); ++Qi)
		{
			const std::string Current = Queue[Qi];
			if (Current.empty() || !Visited.insert(Current).second)
			{
				continue;
			}
			if (ActiveBindings && ActiveBindings->FindType(Current) != nullptr)
			{
				return Current;
			}
			const auto TypeIndex = FindRegisteredTypeIndex(Current);
			if (TypeIndex != static_cast<std::uint16_t>(-1))
			{
				const auto& TypeDesc = Module->Types[TypeIndex];
				if (!TypeDesc.HostBaseTypeName.empty())
				{
					// Only dispatch to a registered host type (stale BC / missing bindings).
					if (ActiveBindings && ActiveBindings->FindType(TypeDesc.HostBaseTypeName) != nullptr)
					{
						return TypeDesc.HostBaseTypeName;
					}
					return {};
				}
				for (const std::uint16_t BaseIdx : TypeDesc.BaseTypeIndices)
				{
					if (BaseIdx < Module->Types.size())
					{
						Queue.push_back(Module->Types[BaseIdx].Name);
					}
				}
			}
		}
		return {};
	}

	std::string VeroScriptCompiler::CurrentMethodHostBaseTypeName() const
	{
		if (!Module || !CurrentFunction || !CurrentFunction->bIsMethod)
		{
			return {};
		}
		if (CurrentFunction->OwnerTypeIndex >= Module->Types.size())
		{
			return {};
		}
		return ResolveHostDispatchTypeName(Module->Types[CurrentFunction->OwnerTypeIndex].Name);
	}

	bool VeroScriptCompiler::IsSuperReceiver(const FExpr& Object) const
	{
		if (Object.Kind != EExprKind::Identifier)
		{
			return false;
		}
		const std::string& Name = static_cast<const FIdentifierExpr&>(Object).Name;
		if (Name != "Super")
		{
			return false;
		}
		std::string BoundTypeName;
		std::uint16_t ThisFieldIndex = 0;
		return !TryResolveVariableTypeName(Name, BoundTypeName) && !ResolveThisField(Name, ThisFieldIndex) && !IsTypeNameWithoutValueBinding(Name);
	}

	bool VeroScriptCompiler::EmitHostBaseMethodCall(
	    FEmitter& Emitter,
	    const std::string& MethodName,
	    const FNativeFunction& HostNative,
	    const std::uint16_t HostNativeIndex,
	    const FExprArgumentView Arguments,
	    const FSourceLocation& Location)
	{
		const bool bHostStatic = HostNative.bHostStaticMethod || HostNative.ParamTypes.empty() || HostNative.ParamTypes[0] != ENativeType::HostObject;
		const std::size_t ExpectedArgs = bHostStatic
		    ? HostNative.ParamTypes.size()
		    : HostNative.ParamTypes.size() - 1;
		if (Arguments.size() != ExpectedArgs)
		{
			ReportError("wrong argument count for method: " + MethodName, Location);
			return false;
		}
		if (!bHostStatic)
		{
			Emitter.Emit(EOpcode::LoadThis);
		}
		for (std::size_t ArgumentIndex = 0; ArgumentIndex < Arguments.size(); ++ArgumentIndex)
		{
			if (!Arguments[ArgumentIndex])
			{
				ReportError("invalid argument for method: " + MethodName, Location);
				return false;
			}
			const std::size_t ParamIndex = bHostStatic ? ArgumentIndex : ArgumentIndex + 1;
			const auto Flag = NativeParamFlagAt(HostNative, ParamIndex);
			const bool bNativeParamIsRef = NativeParamFlagIsRef(Flag);
			if (Arguments[ArgumentIndex]->Kind == EExprKind::Ref && !bNativeParamIsRef)
			{
				ReportErrorId("diag.native_does_not_accept_ref_arguments", Location);
				return false;
			}
			const std::string ParamTypeName = ResolveNativeParamTypeName(HostNative, ParamIndex);
			if (bNativeParamIsRef)
			{
				if (!CompileOperatorArgument(Emitter, *Arguments[ArgumentIndex],
				        ((Flag & NativeParamFlagConstRef) ? "const ref " : "ref ") + ParamTypeName, Location,
				        ParamIndex < HostNative.ParamTypes.size() && HostNative.ParamTypes[ParamIndex] == ENativeType::HostObject))
				{
					return false;
				}
				continue;
			}
			const std::string PreviousExpectedType = ExpressionExpectedType;
			ExpressionExpectedType = ParamTypeName;
			const bool bCompiled = CompileExpression(*Arguments[ArgumentIndex]);
			const bool bCoerced = bCompiled && EmitValueCoercionForTarget(Emitter, ParamTypeName, *Arguments[ArgumentIndex], Location);
			ExpressionExpectedType = PreviousExpectedType;
			if (!bCompiled || !bCoerced)
			{
				return false;
			}
		}
		Emitter.EmitCallNative(
		    HostNativeIndex,
		    static_cast<std::uint8_t>(bHostStatic ? Arguments.size() : Arguments.size() + 1));
		if (HostNative.ReturnType == ENativeType::Void)
		{
			FBytecodeConstant Zero;
			Zero.Kind = EConstantKind::I32;
			Emitter.EmitU16Operand(EOpcode::ConstI32, AddConstant(Zero));
		}
		return true;
	}

	bool VeroScriptCompiler::EmitImplicitReceiverCompoundAssign(
	    FEmitter& Emitter,
	    const FAssignExpr& Assign,
	    const std::uint16_t HostGetterIndex,
	    const std::uint16_t HostSetterIndex,
	    const std::string& ThisFieldName,
	    const std::string& TargetTypeName,
	    const std::string& RightTypeName,
	    const FSourceLocation& Location)
	{
		const bool bThisField = !ThisFieldName.empty();
		// LoadThis is side-effect free, so the receiver needs no temp (unlike `obj.prop`).
		const auto EmitLoadCurrent = [&]()
		{
			if (bThisField)
			{
				Emitter.EmitU16Operand(EOpcode::LoadThisField, AddString(ThisFieldName));
			}
			else
			{
				Emitter.Emit(EOpcode::LoadThis);
				Emitter.EmitCallNative(HostGetterIndex, 1);
			}
		};

		EmitLoadCurrent();
		std::uint16_t OldTemp = 0;
		if (Assign.bFromPostfixIncDec)
		{
			OldTemp = AllocateAssignTemp();
			Emitter.EmitU16Operand(EOpcode::StoreLocal, OldTemp);
			Emitter.EmitU16Operand(EOpcode::LoadLocal, OldTemp);
		}
		std::string MutableRightTypeName = RightTypeName;
		if (!TryEmitIncDecUnitOne(Emitter, Assign, TargetTypeName, MutableRightTypeName) && !CompileExpression(*Assign.Value))
		{
			return false;
		}
		std::string OverloadedResultType;
		if (!EmitCompoundAssignOp(
		        Emitter,
		        Assign.CompoundOp,
		        TargetTypeName,
		        MutableRightTypeName,
		        Location,
		        &OverloadedResultType, Assign.Value.get()))
		{
			return false;
		}
		if (OverloadedResultType == "void")
		{
			Emitter.Emit(EOpcode::Pop);
			if (Assign.bFromPostfixIncDec)
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, OldTemp);
			}
			else
			{
				EmitLoadCurrent();
			}
			return true;
		}
		const std::string ResultTypeName = ResolveCompoundAssignResultType(
		    Assign.CompoundOp,
		    TargetTypeName,
		    MutableRightTypeName,
		    OverloadedResultType);
		if (!EmitValueCoercionBetweenTypes(
		        Emitter,
		        TargetTypeName,
		        ResultTypeName,
		        Location))
		{
			return false;
		}
		if (NeedsPassByValueCopy(TargetTypeName))
		{
			EmitValueCopy(Emitter, TargetTypeName);
		}
		if (bThisField)
		{
			Emitter.EmitU16Operand(EOpcode::StoreThisField, AddString(ThisFieldName));
			if (Assign.bFromPostfixIncDec)
			{
				Emitter.EmitU16Operand(EOpcode::LoadLocal, OldTemp);
			}
			else
			{
				Emitter.EmitU16Operand(EOpcode::LoadThisField, AddString(ThisFieldName));
			}
			return true;
		}
		const std::uint16_t ValueTemp = AllocateAssignTemp();
		Emitter.EmitU16Operand(EOpcode::StoreLocal, ValueTemp);
		Emitter.Emit(EOpcode::LoadThis);
		Emitter.EmitU16Operand(EOpcode::LoadLocal, ValueTemp);
		Emitter.EmitCallNative(HostSetterIndex, 2);
		if (Assign.bFromPostfixIncDec)
		{
			Emitter.EmitU16Operand(EOpcode::LoadLocal, OldTemp);
		}
		else
		{
			Emitter.EmitU16Operand(EOpcode::LoadLocal, ValueTemp);
		}
		return true;
	}

	bool VeroScriptCompiler::CompileSuperMethodCall(
	    const FMethodCallExpr& MethodCall,
	    FEmitter& Emitter)
	{
		if (!CurrentFunction || !CurrentFunction->bIsMethod)
		{
			ReportError("'Super' is only valid inside instance methods", MethodCall.Location);
			return false;
		}
		std::vector<std::string> ArgTypeNames;
		const auto& MethodArguments = MethodCall.GetArguments();
		ArgTypeNames.reserve(MethodArguments.size());
		for (const FExpr* ArgExpr : MethodArguments)
		{
			ArgTypeNames.push_back(ArgExpr ? EncodeOperatorArgType(*ArgExpr) : std::string{});
		}

		std::string BaseOwnerLinkage;
		const FMethodDecl* BaseMethod = nullptr;
		if (TryResolveSuperScriptMethod(
		        MethodCall.Method,
		        ArgTypeNames,
		        MethodCall.Location,
		        BaseOwnerLinkage,
		        BaseMethod) &&
		    BaseMethod)
		{
			if (BaseMethod->bDeleted)
			{
				ReportErrorId("diag.use_of_deleted_declaration", MethodCall.Location,
				    {MethodCall.Method});
				return false;
			}
			if (BaseMethod->bIsStatic)
			{
				ReportError(
				    "cannot call static method through 'Super': " + MethodCall.Method,
				    MethodCall.Location);
				return false;
			}
			if (CurrentFunction->bIsConstMethod && !BaseMethod->bIsConst)
			{
				ReportErrorId(
				    "diag.cannot_call_mutating_method_on_const",
				    MethodCall.Location,
				    {MethodCall.Method});
				return false;
			}
			if (!ValidateMemberAccess(
			        MethodCall.Location,
			        BaseOwnerLinkage,
			        MethodCall.Method,
			        true,
			        ArgTypeNames.size(),
			        BaseMethod))
			{
				return false;
			}
			if (!ParamsAcceptArgCount(BaseMethod->Parameters, MethodArguments.size()))
			{
				ReportError(
				    "wrong argument count for method: " + MethodCall.Method,
				    MethodCall.Location);
				return false;
			}
			const std::string BaseModulePath = [&]() -> std::string
			{
				const std::string Resolved = ResolveOwnerModulePath(BaseOwnerLinkage);
				return Resolved.empty() ? CurrentModulePath : Resolved;
			}();
			std::unordered_map<std::string, std::string> OwnerSubst;
			if (!GenericTemplateBaseLinkage(BaseOwnerLinkage).empty() && !TryBuildGenericOwnerSubst(BaseOwnerLinkage, OwnerSubst, MethodCall.Location))
			{
				ReportError(
				    "could not decode generic base type: " + DisplayTypeName(BaseOwnerLinkage),
				    MethodCall.Location);
				return false;
			}
			// Static bind: the base body must run even when the derived type overrides it.
			const std::string MethodKey = MakeMethodFunctionName(
			    BaseOwnerLinkage,
			    MethodCall.Method,
			    CanonicalMethodParamTypeNames(*BaseMethod, BaseModulePath, OwnerSubst),
			    BaseMethod->bIsConst);
			const std::uint16_t FunctionIndex = FindFunctionIndex(MethodKey);
			if (FunctionIndex == static_cast<std::uint16_t>(-1))
			{
				ReportError(
				    "base method has no body: " + MethodCall.Method,
				    MethodCall.Location);
				return false;
			}
			Emitter.Emit(EOpcode::LoadThis);
			const bool bVariadic = IsVariadicParamList(BaseMethod->Parameters);
			const std::size_t FixedCount = FixedParamCount(BaseMethod->Parameters);
			const std::size_t ArgCount = MethodArguments.size();
			const std::size_t FixedCompile = bVariadic
			    ? (std::min)(ArgCount, FixedCount)
			    : ArgCount;
			for (std::size_t ArgumentIndex = 0; ArgumentIndex < FixedCompile; ++ArgumentIndex)
			{
				const FExpr& RawArgument = *MethodArguments[ArgumentIndex];
				const bool bArgIsRef = RawArgument.Kind == EExprKind::Ref;
				const bool bParamIsRef = ArgumentIndex < BaseMethod->Parameters.size() && BaseMethod->Parameters[ArgumentIndex].bIsRef;
				if (bArgIsRef != bParamIsRef)
				{
					ReportErrorId(
					    bParamIsRef
					        ? "diag.ref_parameter_requires_ref_argument"
					        : "diag.ref_argument_requires_ref_parameter",
					    MethodCall.Location);
					return false;
				}
				const FExpr& Argument = UnwrapRefOperand(RawArgument);
				const std::string ParamType = ArgumentIndex < BaseMethod->Parameters.size()
				    ? QualifyTypeName(
				          SubstituteTypeNameWith(
				              BaseMethod->Parameters[ArgumentIndex].TypeName,
				              OwnerSubst),
				          BaseModulePath)
				    : std::string{};
				if (!ParamType.empty() && !ValidateDynamicArrayAssignment(ParamType, Argument, MethodCall.Location))
				{
					return false;
				}
				if (bArgIsRef)
				{
					const bool bMutableRef = !(ArgumentIndex < BaseMethod->Parameters.size() && BaseMethod->Parameters[ArgumentIndex].bIsConst);
					if (!ParamType.empty() && !ValidateRefArgumentType(ParamType, Argument, MethodCall.Location, !bMutableRef))
					{
						return false;
					}
					if (!CompileRefArgument(Emitter, Argument, MethodCall.Location, bMutableRef))
					{
						return false;
					}
					continue;
				}
				const std::string PreviousExpectedType = ExpressionExpectedType;
				if (!ParamType.empty())
				{
					ExpressionExpectedType = ParamType;
				}
				const bool bCompiledArg = CompileExpression(Argument);
				bool bCoerced = bCompiledArg;
				if (bCompiledArg && !ParamType.empty())
				{
					bCoerced = EmitValueCoercionForTarget(
					    Emitter,
					    ParamType,
					    Argument,
					    MethodCall.Location);
				}
				ExpressionExpectedType = PreviousExpectedType;
				if (!bCompiledArg || !bCoerced)
				{
					return false;
				}
				if (!ParamType.empty() && NeedsPassByValueCopy(ParamType) && !CanTransferCoercedValue(Argument, ParamType))
				{
					EmitValueCopy(Emitter, ParamType);
				}
			}
			if (bVariadic && ArgCount > FixedCount)
			{
				if (!EmitVariadicRestArgument(
				        Emitter,
				        BaseMethod->Parameters,
				        MethodArguments,
				        FixedCount,
				        BaseModulePath,
				        OwnerSubst,
				        MethodCall.Location))
				{
					return false;
				}
			}
			else if (!EmitTrailingDefaultArguments(
			             Emitter,
			             BaseMethod->Parameters,
			             bVariadic ? FixedCompile : ArgCount,
			             BaseModulePath,
			             OwnerSubst,
			             MethodCall.Location))
			{
				return false;
			}
			Emitter.EmitCallBoundMethod(
			    FunctionIndex,
			    static_cast<std::uint8_t>(BaseMethod->Parameters.size()));
			return true;
		}
		if (HasError())
		{
			return false;
		}

		const std::string HostBase = CurrentMethodHostBaseTypeName();
		if (!HostBase.empty())
		{
			std::uint16_t HostNativeIndex = static_cast<std::uint16_t>(-1);
			if (const FNativeFunction* const HostNative = FindNativeForCall(
			        MakeHostMethodNativeName(HostBase, MethodCall.Method),
			        MethodArguments, HostNativeIndex, MethodCall.Location, true, 0,
			        CurrentFunction && CurrentFunction->bIsConstMethod))
			{
				return EmitHostBaseMethodCall(
				    Emitter,
				    MethodCall.Method,
				    *HostNative,
				    HostNativeIndex,
				    MethodArguments,
				    MethodCall.Location);
			}
		}
		ReportError("unknown base method: " + MethodCall.Method, MethodCall.Location);
		return false;
	}

	bool VeroScriptCompiler::TryExtractExplicitReceiverAncestorCall(
	    const FMethodCallExpr& MethodCall,
	    FQualifiedAncestorCallInfo& OutInfo,
	    const bool bEmitDiagnostics)
	{
		OutInfo = {};
		if (MethodCall.Separator != EMemberAccessSeparator::Scope || !MethodCall.Object)
		{
			return false;
		}
		std::vector<const FMemberAccessExpr*> ScopeSegments;
		const FExpr* Cursor = MethodCall.Object.get();
		while (Cursor && Cursor->Kind == EExprKind::MemberAccess)
		{
			const auto& Access = static_cast<const FMemberAccessExpr&>(*Cursor);
			if (Access.Separator == EMemberAccessSeparator::Dot)
			{
				break;
			}
			ScopeSegments.push_back(&Access);
			Cursor = Access.Object.get();
		}
		if (!Cursor || Cursor->Kind != EExprKind::MemberAccess)
		{
			return false;
		}
		const auto& DotNode = static_cast<const FMemberAccessExpr&>(*Cursor);
		if (DotNode.Separator != EMemberAccessSeparator::Dot || !DotNode.Object)
		{
			return false;
		}

		const auto FormatSegment = [](const FMemberAccessExpr& Seg) -> std::string
		{
			std::string Result = Seg.Member;
			if (Seg.bExplicitTemplateArguments || !Seg.TypeArgs.empty())
			{
				Result.push_back('<');
				for (std::size_t Index = 0; Index < Seg.TypeArgs.size(); ++Index)
				{
					if (Index > 0) Result.push_back(',');
					Result += Seg.TypeArgs[Index];
				}
				Result.push_back('>');
			}
			return Result;
		};

		std::string RawQualifier = FormatSegment(DotNode);
		for (auto It = ScopeSegments.rbegin(); It != ScopeSegments.rend(); ++It)
		{
			RawQualifier.push_back('.');
			RawQualifier += FormatSegment(**It);
		}
		const std::string CanonicalQualifier = CanonicalTypeNameForCoercion(
		    QualifyTypeName(SubstituteTypeName(RawQualifier), CurrentModulePath));

		std::string GenericBase;
		std::vector<std::string> GenericArgs;
		const bool bQualifierIsType = !CanonicalQualifier.empty() &&
		    (FindGenericTypeMarker(CanonicalQualifier) != std::string::npos ||
		        SplitUserGenericTypeApp(CanonicalQualifier, GenericBase, GenericArgs) ||
		        IsTypeNameWithoutValueBinding(CanonicalQualifier) ||
		        IsInterfaceTypeName(CanonicalQualifier));

		std::string ReceiverType;
		const bool bHasReceiverType = TryResolveExprTypeName(*DotNode.Object, ReceiverType);
		std::string UnconstReceiver;
		bool bFirstSegmentIsField = false;
		if (bHasReceiverType && !ReceiverType.empty())
		{
			UnconstReceiver.assign(Runtime::StripAllConstQualifiers(ReceiverType));
			std::string UnusedFieldType;
			bFirstSegmentIsField = FindFieldTypeOnOwnerType(UnconstReceiver, DotNode.Member, UnusedFieldType);
		}

		if (bFirstSegmentIsField)
		{
			if (bQualifierIsType && ScopeSegments.empty() && !UnconstReceiver.empty() &&
			    IsSubtypeOf(UnconstReceiver, CanonicalQualifier))
			{
				if (bEmitDiagnostics)
				{
					ReportError(
					    "ambiguous '::' after field '" + DotNode.Member +
					        "' which also names an ancestor type; use '.' for field access or an unshadowed type alias for ancestor method call",
					    MethodCall.SeparatorLocation.Line > 0 ? MethodCall.SeparatorLocation : MethodCall.Location);
				}
				return true;
			}
			// Only a field (not an ancestor type) — let normal value separator check reject '::'.
			return false;
		}

		if (!bQualifierIsType)
		{
			return false;
		}

		OutInfo.ExplicitReceiver = DotNode.Object.get();
		OutInfo.QualifierTypeName = CanonicalQualifier;
		OutInfo.FirstSegmentName = DotNode.Member;
		OutInfo.QualifierLocation = DotNode.Location;
		OutInfo.bHasExplicitReceiver = true;
		return true;
	}

	bool VeroScriptCompiler::ResolveQualifiedAncestorMethod(
	    const FQualifiedAncestorCallInfo& Info,
	    const FMethodCallExpr& MethodCall,
	    const std::vector<std::string>& ArgTypeNames,
	    std::string& OutReceiverStaticType,
	    bool& OutReceiverIsConst,
	    std::string& OutResolvedOwnerLinkage,
	    const FMethodDecl*& OutMethod,
	    const bool bEmitDiagnostics)
	{
		OutReceiverStaticType.clear();
		OutReceiverIsConst = false;
		OutResolvedOwnerLinkage.clear();
		OutMethod = nullptr;

		if (Info.bHasExplicitReceiver)
		{
			std::string RawReceiverType;
			if (!Info.ExplicitReceiver || !TryResolveExprTypeName(*Info.ExplicitReceiver, RawReceiverType) || RawReceiverType.empty())
			{
				if (bEmitDiagnostics)
				{
					ReportError("could not resolve receiver type for qualified method call", MethodCall.Location);
				}
				return false;
			}
			const bool bOwnerObjectConst = Runtime::HasLeadingConstQualifier(RawReceiverType);
			OutReceiverStaticType.assign(Runtime::StripAllConstQualifiers(RawReceiverType));
			const bool bOwnerIsObjectHandle = IsObjectHandleType(OutReceiverStaticType, CurrentModulePath);
			OutReceiverIsConst = bOwnerIsObjectHandle
			    ? bOwnerObjectConst
			    : IsConstAssignTarget(*Info.ExplicitReceiver);
		}
		else
		{
			if (!Module || !CurrentFunction || !CurrentFunction->bIsMethod ||
			    CurrentFunction->OwnerTypeIndex >= Module->Types.size())
			{
				if (bEmitDiagnostics)
				{
					ReportError(
					    "cannot call non-static method '" + MethodCall.Method + "' without an instance",
					    MethodCall.Location);
				}
				return false;
			}
			OutReceiverStaticType = Module->Types[CurrentFunction->OwnerTypeIndex].Name;
			OutReceiverIsConst = CurrentFunction->bIsConstMethod;
		}

		std::string QualifierLinkage = ResolveTypeLinkageName(Info.QualifierTypeName, CurrentModulePath);
		if (QualifierLinkage.empty())
		{
			QualifierLinkage = Info.QualifierTypeName;
		}
		if (FindGenericTypeMarker(Info.QualifierTypeName) != std::string::npos)
		{
			QualifierLinkage = Info.QualifierTypeName;
		}

		if (!IsSubtypeOf(OutReceiverStaticType, QualifierLinkage))
		{
			if (bEmitDiagnostics)
			{
				ReportError(
				    "type '" + DisplayTypeName(QualifierLinkage) + "' is not an ancestor of '" +
				        DisplayTypeName(OutReceiverStaticType) + "'",
				    Info.QualifierLocation.Line > 0 ? Info.QualifierLocation : MethodCall.Location);
			}
			return false;
		}

		if (!ResolveMethodForCall(
		        QualifierLinkage,
		        MethodCall.Method,
		        ArgTypeNames,
		        OutResolvedOwnerLinkage,
		        OutMethod,
		        MethodCall.Location,
		        true,
		        bEmitDiagnostics,
		        nullptr,
		        OutReceiverIsConst,
		        (MethodCall.bExplicitTemplateArguments || !MethodCall.TypeArgs.empty()) ? &MethodCall.TypeArgs : nullptr) ||
		    !OutMethod)
		{
			return false;
		}
		if (OutResolvedOwnerLinkage.empty())
		{
			OutResolvedOwnerLinkage = QualifierLinkage;
		}
		return true;
	}

	bool VeroScriptCompiler::CompileQualifiedAncestorMethodCall(
	    const FQualifiedAncestorCallInfo& Info,
	    const FMethodCallExpr& MethodCall,
	    FEmitter& Emitter)
	{
		const auto& MethodArguments = MethodCall.GetArguments();
		std::vector<std::string> ArgTypeNames;
		ArgTypeNames.reserve(MethodArguments.size());
		for (const FExpr* ArgExpr : MethodArguments)
		{
			ArgTypeNames.push_back(ArgExpr ? EncodeOperatorArgType(*ArgExpr) : std::string{});
		}

		std::string ReceiverStaticType;
		bool bReceiverIsConst = false;
		std::string BaseOwnerLinkage;
		const FMethodDecl* BaseMethod = nullptr;
		if (!ResolveQualifiedAncestorMethod(
		        Info,
		        MethodCall,
		        ArgTypeNames,
		        ReceiverStaticType,
		        bReceiverIsConst,
		        BaseOwnerLinkage,
		        BaseMethod,
		        true))
		{
			// Check direct host base fallback for implicit `this` (`HostBase::f()`).
			if (!HasError() && !Info.bHasExplicitReceiver && CurrentFunction && CurrentFunction->bIsMethod)
			{
				const std::string HostBase = CurrentMethodHostBaseTypeName();
				if (!HostBase.empty() &&
				    (Info.QualifierTypeName == HostBase || DisplayTypeName(Info.QualifierTypeName) == DisplayTypeName(HostBase)))
				{
					std::uint16_t HostNativeIndex = static_cast<std::uint16_t>(-1);
					if (const FNativeFunction* const HostNative = FindNativeForCall(
					        MakeHostMethodNativeName(HostBase, MethodCall.Method),
					        MethodArguments, HostNativeIndex, MethodCall.Location, true, 0,
					        CurrentFunction->bIsConstMethod))
					{
						return EmitHostBaseMethodCall(
						    Emitter,
						    MethodCall.Method,
						    *HostNative,
						    HostNativeIndex,
						    MethodArguments,
						    MethodCall.Location);
					}
				}
			}
			if (!HasError())
			{
				ReportError("unknown ancestor method: " + MethodCall.Method, MethodCall.Location);
			}
			return false;
		}

		if (BaseMethod->bDeleted)
		{
			ReportErrorId("diag.use_of_deleted_declaration", MethodCall.Location, {MethodCall.Method});
			return false;
		}
		if (BaseMethod->bIsStatic)
		{
			ReportError(
			    "cannot call static method '" + MethodCall.Method + "' with explicit ancestor qualification",
			    MethodCall.Location);
			return false;
		}
		if (BaseMethod->bPureVirtual)
		{
			ReportError(
			    "cannot call pure virtual method: " + MethodCall.Method,
			    MethodCall.Location);
			return false;
		}
		if (bReceiverIsConst && !BaseMethod->bIsConst)
		{
			ReportErrorId(
			    "diag.cannot_call_mutating_method_on_const",
			    MethodCall.Location,
			    {MethodCall.Method});
			return false;
		}
		if (!ValidateMemberAccess(
		        MethodCall.Location,
		        ReceiverStaticType,
		        MethodCall.Method,
		        true,
		        ArgTypeNames.size(),
		        BaseMethod) ||
		    !ValidateMemberAccess(
		        MethodCall.Location,
		        BaseOwnerLinkage,
		        MethodCall.Method,
		        true,
		        ArgTypeNames.size(),
		        BaseMethod))
		{
			return false;
		}
		if (!ParamsAcceptArgCount(BaseMethod->Parameters, MethodArguments.size()))
		{
			ReportError("wrong argument count for method: " + MethodCall.Method, MethodCall.Location);
			return false;
		}

		const std::string BaseModulePath = [&]() -> std::string
		{
			const std::string Resolved = ResolveOwnerModulePath(BaseOwnerLinkage);
			return Resolved.empty() ? CurrentModulePath : Resolved;
		}();
		std::unordered_map<std::string, std::string> OwnerSubst;
		if (!GenericTemplateBaseLinkage(BaseOwnerLinkage).empty() &&
		    !TryBuildGenericOwnerSubst(BaseOwnerLinkage, OwnerSubst, MethodCall.Location))
		{
			ReportError(
			    "could not decode generic base type: " + DisplayTypeName(BaseOwnerLinkage),
			    MethodCall.Location);
			return false;
		}

		const std::string MethodKey = MakeMethodFunctionName(
		    BaseOwnerLinkage,
		    MethodCall.Method,
		    CanonicalMethodParamTypeNames(*BaseMethod, BaseModulePath, OwnerSubst),
		    BaseMethod->bIsConst);
		const std::uint16_t FunctionIndex = FindFunctionIndex(MethodKey);
		if (FunctionIndex == static_cast<std::uint16_t>(-1))
		{
			ReportError(
			    "ancestor method has no concrete implementation: " + MethodCall.Method,
			    MethodCall.Location);
			return false;
		}

		if (Info.bHasExplicitReceiver)
		{
			if (!CompileBorrowedReceiver(Emitter, *Info.ExplicitReceiver))
			{
				return false;
			}
		}
		else
		{
			Emitter.Emit(EOpcode::LoadThis);
		}

		const bool bVariadic = IsVariadicParamList(BaseMethod->Parameters);
		const std::size_t FixedCount = FixedParamCount(BaseMethod->Parameters);
		const std::size_t ArgCount = MethodArguments.size();
		const std::size_t FixedCompile = bVariadic ? (std::min)(ArgCount, FixedCount) : ArgCount;
		for (std::size_t ArgumentIndex = 0; ArgumentIndex < FixedCompile; ++ArgumentIndex)
		{
			const FExpr& RawArgument = *MethodArguments[ArgumentIndex];
			const bool bParamIsRef = ArgumentIndex < BaseMethod->Parameters.size() && BaseMethod->Parameters[ArgumentIndex].bIsRef;
			const FExpr& Argument = UnwrapRefOperand(RawArgument);
			const std::string ParamType = ArgumentIndex < BaseMethod->Parameters.size()
			    ? QualifyTypeName(
			          SubstituteTypeNameWith(
			              BaseMethod->Parameters[ArgumentIndex].TypeName,
			              OwnerSubst),
			          BaseModulePath)
			    : std::string{};
			if (!ParamType.empty() && !ValidateDynamicArrayAssignment(ParamType, Argument, MethodCall.Location))
			{
				return false;
			}
			if (bParamIsRef || RawArgument.Kind == EExprKind::Ref)
			{
				const bool bSlotConst = ArgumentIndex < BaseMethod->Parameters.size() &&
				    NormalizeTypeQualifiers(ParamType, BaseMethod->Parameters[ArgumentIndex].bIsConst, BaseModulePath).bSlotConst;
				const std::string EncodedParam = bParamIsRef
				    ? ((bSlotConst ? "const ref " : "ref ") + ParamType)
				    : ParamType;
				if (!CompileOperatorArgument(Emitter, RawArgument, EncodedParam, MethodCall.Location))
				{
					return false;
				}
				continue;
			}
			const std::string PreviousExpectedType = ExpressionExpectedType;
			if (!ParamType.empty())
			{
				ExpressionExpectedType = ParamType;
			}
			const bool bCompiledArg = CompileExpression(Argument);
			bool bCoerced = bCompiledArg;
			if (bCompiledArg && !ParamType.empty())
			{
				bCoerced = EmitValueCoercionForTarget(
				    Emitter,
				    ParamType,
				    Argument,
				    MethodCall.Location);
			}
			ExpressionExpectedType = PreviousExpectedType;
			if (!bCompiledArg || !bCoerced)
			{
				return false;
			}
			if (!ParamType.empty() && NeedsPassByValueCopy(ParamType) && !CanTransferCoercedValue(Argument, ParamType))
			{
				EmitValueCopy(Emitter, ParamType);
			}
		}
		if (bVariadic && ArgCount > FixedCount)
		{
			if (!EmitVariadicRestArgument(
			        Emitter,
			        BaseMethod->Parameters,
			        MethodArguments,
			        FixedCount,
			        BaseModulePath,
			        OwnerSubst,
			        MethodCall.Location))
			{
				return false;
			}
		}
		else if (!EmitTrailingDefaultArguments(
		             Emitter,
		             BaseMethod->Parameters,
		             bVariadic ? FixedCompile : ArgCount,
		             BaseModulePath,
		             OwnerSubst,
		             MethodCall.Location))
		{
			return false;
		}
		Emitter.EmitCallBoundMethod(
		    FunctionIndex,
		    static_cast<std::uint8_t>(BaseMethod->Parameters.size()));
		return true;
	}

	bool VeroScriptCompiler::TryResolveSuperScriptMethod(
	    const std::string& MethodName,
	    const std::vector<std::string>& ArgTypeNames,
	    const FSourceLocation& Location,
	    std::string& OutOwnerLinkageName,
	    const FMethodDecl*& OutMethod) const
	{
		OutOwnerLinkageName.clear();
		OutMethod = nullptr;
		if (!Module || !CurrentFunction || !CurrentFunction->bIsMethod || CurrentFunction->OwnerTypeIndex >= Module->Types.size())
		{
			return false;
		}
		const std::string OwnerLinkage = Module->Types[CurrentFunction->OwnerTypeIndex].Name;
		std::vector<std::pair<std::string, const FMethodDecl*>> Candidates;
		for (const std::string& BaseLinkage : GetAstBaseTypeNames(OwnerLinkage))
		{
			if (BaseLinkage.empty() || (ActiveBindings && ActiveBindings->FindType(BaseLinkage) != nullptr))
			{
				// Host bases have no script method table; the caller falls back to natives.
				continue;
			}
			std::string ResolvedOwner;
			const FMethodDecl* Method = nullptr;
			if (ResolveMethodForCall(
			        BaseLinkage,
			        MethodName,
			        ArgTypeNames,
			        ResolvedOwner,
			        Method,
			        Location,
			        true,
			        false,
			        nullptr,
			        CurrentFunction && CurrentFunction->bIsConstMethod) &&
			    Method)
			{
				const std::string Owner = ResolvedOwner.empty() ? BaseLinkage : ResolvedOwner;
				bool bDuplicate = false;
				for (const auto& Existing : Candidates)
				{
					if (Existing.first == Owner && Existing.second == Method)
					{
						bDuplicate = true;
						break;
					}
				}
				if (!bDuplicate)
				{
					Candidates.emplace_back(Owner, Method);
				}
			}
		}
		if (Candidates.size() > 1)
		{
			ReportErrorId(
			    "diag.ambiguous_method_reachable_from_multiple_bases_override_it_in",
			    Location,
			    {MethodName, OwnerLinkage});
			return false;
		}
		if (Candidates.size() == 1)
		{
			OutOwnerLinkageName = Candidates[0].first;
			OutMethod = Candidates[0].second;
			return true;
		}
		return false;
	}

	std::vector<std::string> VeroScriptCompiler::GetAstImplementedInterfaceLinkages(
	    const std::string& TypeLinkageName) const
	{
		std::vector<std::string> Result;
		if (!ActiveProgram)
		{
			return Result;
		}
		const std::string TemplateLinkage = [&]() -> std::string
		{
			const std::string Base = GenericTemplateBaseLinkage(TypeLinkageName);
			return Base.empty() ? TypeLinkageName : Base;
		}();
		const std::vector<std::string> ConcreteTypes = DecodeGenericConcreteTypes(TypeLinkageName);
		const std::size_t WantedArity = TypeParamArityFromLinkage(TypeLinkageName);
		auto ResolveIfaceList =
		    [&](const std::vector<std::string>& InterfaceTypeNames,
		        const std::string& OwnerModulePath,
		        const std::vector<std::string>& TypeParams)
		{
			std::unordered_map<std::string, std::string> Subst;
			if (!TypeParams.empty() && !ConcreteTypes.empty() && TypeParams.size() == ConcreteTypes.size())
			{
				for (std::size_t Index = 0; Index < TypeParams.size(); ++Index)
				{
					Subst.emplace(TypeParams[Index], ConcreteTypes[Index]);
				}
			}
			for (const std::string& InterfaceName : InterfaceTypeNames)
			{
				const std::string AsWritten = Subst.empty()
				    ? InterfaceName
				    : SubstituteTypeNameWith(InterfaceName, Subst);
				const std::string Linkage =
				    ResolveInheritanceBaseLinkage(AsWritten, OwnerModulePath);
				Result.push_back(Linkage.empty() ? AsWritten : Linkage);
			}
		};
		for (const auto DeclarationIndex : FindDeclarationCandidates(SourceStructIndices, TemplateLinkage))
		{
			const auto& StructDecl = ActiveProgram->Structs[DeclarationIndex];
			if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) != TemplateLinkage || TemplateParameterNames(StructDecl).size() != WantedArity)
			{
				continue;
			}
			ResolveIfaceList(
			    StructDecl.InterfaceTypeNames,
			    StructDecl.ModulePath,
			    TemplateParameterNames(StructDecl));
			return Result;
		}
		for (const auto DeclarationIndex : FindDeclarationCandidates(SourceClassIndices, TemplateLinkage))
		{
			const auto& ClassDecl = ActiveProgram->Classes[DeclarationIndex];
			if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) != TemplateLinkage || TemplateParameterNames(ClassDecl).size() != WantedArity)
			{
				continue;
			}
			ResolveIfaceList(
			    ClassDecl.InterfaceTypeNames,
			    ClassDecl.ModulePath,
			    TemplateParameterNames(ClassDecl));
			return Result;
		}
		return Result;
	}

	void VeroScriptCompiler::CollectAncestorLinkageSet(
	    const std::string& TypeLinkageName,
	    std::unordered_set<std::string>& OutAncestors) const
	{
		std::vector<std::string> Queue{TypeLinkageName};
		for (std::size_t Qi = 0; Qi < Queue.size(); ++Qi)
		{
			const std::string Current = Queue[Qi];
			if (Current.empty() || !OutAncestors.insert(Current).second)
			{
				continue;
			}
			const std::vector<std::string> Bases = GetAstBaseTypeNames(Current);
			Queue.insert(Queue.end(), Bases.begin(), Bases.end());
		}
	}

	bool VeroScriptCompiler::CheckDiamondInheritance(
	    const std::vector<std::string>& BaseTypeNamesSimple,
	    const std::string& OwnerModulePath,
	    const FSourceLocation& Location)
	{
		if (BaseTypeNamesSimple.size() < 2)
		{
			return true;
		}
		std::vector<std::unordered_set<std::string>> AncestorSets;
		AncestorSets.reserve(BaseTypeNamesSimple.size());
		for (const std::string& BaseSimple : BaseTypeNamesSimple)
		{
			const std::string BaseLinkage =
			    ResolveInheritanceBaseLinkage(BaseSimple, OwnerModulePath);
			if (BaseLinkage.empty())
			{
				ReportErrorId("diag.unknown_base_type", Location, {BaseSimple});
				return false;
			}
			std::unordered_set<std::string> Ancestors;
			CollectAncestorLinkageSet(BaseLinkage, Ancestors);
			AncestorSets.push_back(std::move(Ancestors));
		}
		for (std::size_t I = 0; I < AncestorSets.size(); ++I)
		{
			for (std::size_t J = I + 1; J < AncestorSets.size(); ++J)
			{
				for (const std::string& Ancestor : AncestorSets[I])
				{
					if (AncestorSets[J].count(Ancestor) > 0)
					{
						ReportErrorId(
						    "diag.diamond_inheritance_is_not_allowed_common_ancestor_reachable_via_and",
						    Location,
						    {
						        DisplayTypeName(Ancestor),
						        BaseTypeNamesSimple[I],
						        BaseTypeNamesSimple[J],
						    });
						return false;
					}
				}
			}
		}
		return true;
	}

	bool VeroScriptCompiler::TypeHasUserConstructors(const std::string& TypeLinkageName) const
	{
		if (!ActiveProgram)
		{
			return false;
		}
		SyncReturnDeductionCacheOwner();
		const std::string TemplateBase = GenericTemplateBaseLinkage(TypeLinkageName);
		const std::string LookupName = TemplateBase.empty() ? TypeLinkageName : TemplateBase;
		const std::size_t WantedArity = TypeParamArityFromLinkage(TypeLinkageName);
		for (const auto DeclarationIndex : FindDeclarationCandidates(SourceStructIndices, LookupName))
		{
			const auto& StructDecl = ActiveProgram->Structs[DeclarationIndex];
			if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) == LookupName && TemplateParameterNames(StructDecl).size() == WantedArity)
			{
				return !StructDecl.Constructors.empty();
			}
		}
		for (const auto DeclarationIndex : FindDeclarationCandidates(SourceClassIndices, LookupName))
		{
			const auto& ClassDecl = ActiveProgram->Classes[DeclarationIndex];
			if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) == LookupName && TemplateParameterNames(ClassDecl).size() == WantedArity)
			{
				return !ClassDecl.Constructors.empty();
			}
		}
		for (const FStructDecl& StructDecl : BuiltinStructTemplates)
		{
			if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) == LookupName && TemplateParameterNames(StructDecl).size() == WantedArity)
			{
				return !StructDecl.Constructors.empty();
			}
		}
		for (const FClassDecl& ClassDecl : BuiltinClassTemplates)
		{
			if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) == LookupName && TemplateParameterNames(ClassDecl).size() == WantedArity)
			{
				return !ClassDecl.Constructors.empty();
			}
		}
		return false;
	}

	bool VeroScriptCompiler::EnsureConstructorSpecialization(
	    const std::string& TypeLinkageName,
	    const std::string& TypeSimpleName,
	    const FConstructorDecl& RawConstructor,
	    const std::string& DeclModulePath,
	    const std::unordered_map<std::string, std::string>& Bindings,
	    const std::string& CtorKey,
	    const FSourceLocation& Location)
	{
		if (!Module || !ActiveProgram)
		{
			return false;
		}
		if (FindFunctionIndex(CtorKey) != static_cast<std::uint16_t>(-1))
		{
			return true;
		}
		const std::uint16_t OwnerTypeIndex = FindRegisteredTypeIndex(TypeLinkageName);
		if (OwnerTypeIndex == static_cast<std::uint16_t>(-1))
		{
			return false;
		}

		const std::vector<FFieldDecl>* OwnFields = nullptr;
		std::vector<std::string> BaseTypeNames;
		const std::string TemplateBase = GenericTemplateBaseLinkage(TypeLinkageName);
		const std::string LookupName = TemplateBase.empty() ? TypeLinkageName : TemplateBase;
		const std::size_t WantedArity = TypeParamArityFromLinkage(TypeLinkageName);

		const auto FindOwnerDecl = [&](const auto& Decls) -> bool
		{
			for (const auto& Decl : Decls)
			{
				if (GetSymbolLinkageName(Decl.ModulePath, Decl.bExported, Decl.Name) == LookupName &&
				    TemplateParameterNames(Decl).size() == WantedArity)
				{
					OwnFields = &Decl.Fields;
					if constexpr (std::is_same_v<std::decay_t<decltype(Decl)>, FStructDecl>)
					{
						if (!Decl.BaseTypeName.empty())
						{
							BaseTypeNames.push_back(SubstituteTypeNameWith(Decl.BaseTypeName, Bindings));
						}
					}
					else
					{
						for (const std::string& Base : Decl.BaseTypeNames)
						{
							BaseTypeNames.push_back(SubstituteTypeNameWith(Base, Bindings));
						}
					}
					return true;
				}
			}
			return false;
		};
		if (!FindOwnerDecl(ActiveProgram->Structs) &&
		    !FindOwnerDecl(ActiveProgram->Classes) &&
		    !FindOwnerDecl(BuiltinStructTemplates) &&
		    !FindOwnerDecl(BuiltinClassTemplates))
		{
			return false;
		}

		const auto SavedSubst = ActiveTypeSubst;
		const auto SavedModule = CurrentModulePath;
		ActiveTypeSubst = Bindings;
		CurrentModulePath = DeclModulePath;

		FConstructorDecl ExpandedCtor;
		ExpandedCtor.Access = RawConstructor.Access;
		ExpandedCtor.bExplicit = RawConstructor.bExplicit;
		ExpandedCtor.bDeleted = RawConstructor.bDeleted;
		ExpandedCtor.bDefaulted = RawConstructor.bDefaulted;
		ExpandedCtor.DeclMeta = RawConstructor.DeclMeta;
		ExpandedCtor.Location = RawConstructor.Location;

		bool bExpandOk = true;
		if (CompilerDetail::HasParameterPackInParams(RawConstructor.Parameters))
		{
			std::string PackErr;
			if (!CompilerDetail::ExpandFunctionParameterList(
			        RawConstructor.Parameters, ActiveTypeSubst,
			        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
			        {
				        return SubstituteTypeNameWith(T, S);
			        },
			        ExpandedCtor.Parameters, ActiveTypeSubst, PackErr))
			{
				ReportError(PackErr, Location);
				bExpandOk = false;
			}
		}
		else
		{
			for (const FFunctionParam& Param : RawConstructor.Parameters)
			{
				FFunctionParam Copy = CloneFunctionParameter(Param);
				Copy.TypeName = SubstituteTypeNameWith(Copy.TypeName, ActiveTypeSubst);
				ExpandedCtor.Parameters.push_back(std::move(Copy));
			}
		}

		if (bExpandOk)
		{
			CompilerDetail::FPackExpansionCallbacks Callbacks;
			Callbacks.SubstituteType = [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
			{
				return SubstituteTypeNameWith(T, S);
			};
			Callbacks.ReportError = [this](const std::string& Msg, const FSourceLocation& Loc)
			{
				ReportError(Msg, Loc);
			};

			for (const auto& BaseInit : RawConstructor.BaseInits)
			{
				FBaseCtorInit CopyInit;
				CopyInit.BaseName = SubstituteTypeNameWith(BaseInit.BaseName, ActiveTypeSubst);
				CopyInit.Location = BaseInit.Location;
				CopyInit.Delimiter = BaseInit.Delimiter;
				CopyInit.bHasTrailingComma = BaseInit.bHasTrailingComma;
				if (!CompilerDetail::ExpandPackExprList(BaseInit.Args, ActiveTypeSubst, Callbacks, CopyInit.Args))
				{
					bExpandOk = false;
					break;
				}
				ExpandedCtor.BaseInits.push_back(std::move(CopyInit));
			}
			if (bExpandOk)
			{
				for (const auto& FieldInit : RawConstructor.FieldInits)
				{
					FFieldCtorInit CopyInit;
					CopyInit.FieldName = FieldInit.FieldName;
					CopyInit.Location = FieldInit.Location;
					CopyInit.Delimiter = FieldInit.Delimiter;
					CopyInit.bHasTrailingComma = FieldInit.bHasTrailingComma;
					if (!CompilerDetail::ExpandPackExprList(FieldInit.Args, ActiveTypeSubst, Callbacks, CopyInit.Args))
					{
						bExpandOk = false;
						break;
					}
					ExpandedCtor.FieldInits.push_back(std::move(CopyInit));
				}
			}
			if (bExpandOk && RawConstructor.Body)
			{
				ExpandedCtor.Body = CompilerDetail::ExpandPackSyntaxInBlock(*RawConstructor.Body, ActiveTypeSubst, Callbacks, bExpandOk);
			}
		}

		bool bCompiled = false;
		if (bExpandOk)
		{
			bCompiled = CompileConstructor(
			    TypeLinkageName,
			    TypeSimpleName,
			    ExpandedCtor,
			    *OwnFields,
			    BaseTypeNames,
			    OwnerTypeIndex,
			    DeclModulePath,
			    ExpandedCtor.Location);
		}
		ActiveTypeSubst = SavedSubst;
		CurrentModulePath = SavedModule;
		return bCompiled;
	}

	bool VeroScriptCompiler::ResolveConstructorForCall(
	    const std::string& TypeLinkageName,
	    const std::vector<std::string>& ArgTypeNames,
	    const FConstructorDecl*& OutConstructor,
	    std::string& OutCtorKey,
	    const FSourceLocation& Location,
	    const bool bReportErrors,
	    bool* OutAmbiguous,
	    const bool bAllowExplicit,
	    const bool bAllowParamUserDefinedConversions,
	    const bool bCheckExplicitAfterSelection) const
	{
		OutConstructor = nullptr;
		OutCtorKey.clear();
		if (OutAmbiguous)
		{
			*OutAmbiguous = false;
		}
		if (!ActiveProgram)
		{
			return false;
		}
		SyncReturnDeductionCacheOwner();

		const std::string TemplateBase = GenericTemplateBaseLinkage(TypeLinkageName);
		const std::string LookupName = TemplateBase.empty() ? TypeLinkageName : TemplateBase;
		const std::size_t WantedArity = TypeParamArityFromLinkage(TypeLinkageName);
		const std::size_t ArgCount = ArgTypeNames.size();
		const std::string SimpleName = GetTypeSimpleName(TypeLinkageName);

		std::unordered_map<std::string, std::string> OwnerSubst;
		TryBuildGenericOwnerSubst(TypeLinkageName, OwnerSubst, Location);

		struct FCtorCandidate
		{
			int Score = -1;
			const FConstructorDecl* Constructor = nullptr;
			const FConstructorDecl* RawConstructor = nullptr;
			std::string DeclModulePath;
			std::unordered_map<std::string, std::string> Subst;
			bool bIsOwnTemplate = false;
			bool bHasParamPack = false;
		};

		const auto ScoreConstructorParams =
		    [&](const std::vector<FFunctionParam>& Parameters,
		        const std::string& DeclModulePath,
		        const std::unordered_map<std::string, std::string>& Subst) -> int
		{
			if (!ParamsAcceptArgCount(Parameters, ArgCount))
			{
				return -1;
			}
			const std::vector<std::string> ParamTypes =
			    CanonicalParamTypeNames(Parameters, DeclModulePath, Subst);
			const bool bVariadic = IsVariadicParamList(Parameters);
			const std::size_t FixedCount = FixedParamCount(Parameters);
			int Score = 0;
			bool bAnyTypedArg = false;
			bool bTypeMismatch = false;
			const auto ScorePair =
			    [&](const std::string& ArgTypeName, const std::string& ParamCanonical)
			{
				if (ArgTypeName.empty())
				{
					return;
				}
				bAnyTypedArg = true;
				int Contribution = 0;
				if (!TryScoreArgParamTypes(
				        ArgTypeName,
				        ParamCanonical,
				        Contribution,
				        bAllowParamUserDefinedConversions))
				{
					bTypeMismatch = true;
					return;
				}
				Score += Contribution;
			};
			const std::size_t FixedCompare = (std::min)(ArgCount, FixedCount);
			for (std::size_t Index = 0; Index < FixedCompare; ++Index)
			{
				ScorePair(ArgTypeNames[Index], ParamTypes[Index]);
			}
			if (bVariadic && ArgCount > FixedCount)
			{
				std::string ElementType = Parameters.back().TypeName;
				ElementType = CanonicalTypeNameForCoercion(
				    QualifyTypeName(
				        NormalizeTypeAlias(
				            SubstituteTypeNameWith(ElementType, Subst),
				            DeclModulePath),
				        DeclModulePath));
				for (std::size_t Index = FixedCount; Index < ArgCount; ++Index)
				{
					ScorePair(ArgTypeNames[Index], ElementType);
				}
			}
			if (bTypeMismatch)
			{
				return -2;
			}
			if (!bAnyTypedArg)
			{
				Score = 0;
			}
			return Score;
		};

		std::vector<FCtorCandidate> Scored;
		const auto ConsiderDecl =
		    [&](const std::vector<FConstructorDecl>& Constructors,
		        const std::string& DeclModulePath,
		        const std::size_t TypeParamCount,
		        const std::string& DeclLinkage)
		{
			if (DeclLinkage != LookupName || TypeParamCount != WantedArity)
			{
				return;
			}
			for (const FConstructorDecl& Constructor : Constructors)
			{
				if (Constructor.bExplicit && !bAllowExplicit && !bCheckExplicitAfterSelection)
				{
					continue;
				}
				const bool bOwnTemplate = !TemplateParameterNames(Constructor).empty();
				const bool bHasPack = CompilerDetail::HasParameterPackInParams(Constructor.Parameters);

				if (bOwnTemplate)
				{
					FFunctionDecl Signature;
					Signature.Name = SimpleName;
					Signature.ModulePath = DeclModulePath;
					Signature.TypeParams = Constructor.TypeParams;
					Signature.TypeParamDefaults = Constructor.TypeParamDefaults;
					Signature.TemplateParameters = Constructor.TemplateParameters;
					Signature.ReturnType = "void";
					Signature.Bounds = Constructor.Bounds;
					for (auto& Bound : Signature.Bounds)
					{
						Bound.InterfaceTypeName = SubstituteTypeNameWith(Bound.InterfaceTypeName, OwnerSubst);
					}
					for (auto& Default : Signature.TypeParamDefaults)
					{
						Default = SubstituteTypeNameWith(Default, OwnerSubst);
					}
					for (const auto& Parameter : Constructor.Parameters)
					{
						auto Copy = CloneFunctionParameter(Parameter);
						Copy.TypeName = SubstituteTypeNameWith(Copy.TypeName, OwnerSubst);
						Signature.Parameters.push_back(std::move(Copy));
					}
					std::vector<std::string> ConcreteArgs;
					if (!TryInferGenericFunctionTypeParams(Signature, ArgTypeNames, {}, ConcreteArgs, &OwnerSubst))
					{
						continue;
					}
					auto CombinedSubst = OwnerSubst;
					const auto& OwnNames = TemplateParameterNames(Signature);
					for (std::size_t Idx = 0; Idx < OwnNames.size() && Idx < ConcreteArgs.size(); ++Idx)
					{
						CombinedSubst[OwnNames[Idx]] = ConcreteArgs[Idx];
					}
					const auto ConstraintCheck = CheckDeclarationConstraints(
					    Constructor.TemplateParameters,
					    Constructor.TypeParams,
					    Signature.Bounds,
					    Constructor.RequiresClause,
					    ConcreteArgs,
					    DeclModulePath,
					    TypeLinkageName.rfind('.') == std::string::npos ? std::string{} : TypeLinkageName.substr(0, TypeLinkageName.rfind('.')),
					    TypeLinkageName + "::" + SimpleName,
					    Constructor.Location,
					    Location,
					    &OwnerSubst);
					if (ConstraintCheck.Status != EConstraintCheckStatus::Satisfied)
					{
						if (ConstraintCheck.Status == EConstraintCheckStatus::HardError && bReportErrors)
						{
							ReportError(ConstraintCheck.Reason,
							    ConstraintCheck.Location.Line > 0 ? ConstraintCheck.Location : Location);
						}
						continue;
					}
					std::vector<FFunctionParam> ExpandedParams;
					if (CompilerDetail::HasParameterPackInParams(Signature.Parameters))
					{
						std::string PackErr;
						if (!CompilerDetail::ExpandFunctionParameterList(
						        Signature.Parameters, CombinedSubst,
						        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
						        {
							        return SubstituteTypeNameWith(T, S);
						        },
						        ExpandedParams, CombinedSubst, PackErr))
						{
							continue;
						}
					}
					else
					{
						for (auto& P : Signature.Parameters)
						{
							P.TypeName = SubstituteTypeNameWith(P.TypeName, CombinedSubst);
						}
						ExpandedParams = std::move(Signature.Parameters);
					}
					const int Score = ScoreConstructorParams(ExpandedParams, DeclModulePath, CombinedSubst);
					if (Score < 0)
					{
						continue;
					}
					FConstructorDecl TempCtor;
					TempCtor.Access = Constructor.Access;
					TempCtor.bExplicit = Constructor.bExplicit;
					TempCtor.bDeleted = Constructor.bDeleted;
					TempCtor.bDefaulted = Constructor.bDefaulted;
					TempCtor.DeclMeta = Constructor.DeclMeta;
					TempCtor.Location = Constructor.Location;
					TempCtor.Parameters = std::move(ExpandedParams);
					const std::string SpecKey = MakeConstructorKey(
					    TypeLinkageName,
					    SimpleName.empty() ? TypeNameLeaf(LookupName) : SimpleName,
					    TempCtor,
					    DeclModulePath,
					    CombinedSubst);
					auto It = ConstructorSpecializations.find(SpecKey);
					if (It == ConstructorSpecializations.end())
					{
						FConstructorSpecialization Spec;
						Spec.Declaration = &Constructor;
						Spec.DeclModulePath = DeclModulePath;
						Spec.Bindings = CombinedSubst;
						Spec.bIsOwnTemplate = true;
						Spec.Signature = std::make_unique<FConstructorDecl>(std::move(TempCtor));
						It = ConstructorSpecializations.emplace(SpecKey, std::move(Spec)).first;
					}
					Scored.push_back(FCtorCandidate{
					    Score, It->second.Signature.get(), &Constructor, DeclModulePath,
					    std::move(CombinedSubst), true, bHasPack});
					continue;
				}

				if (bHasPack)
				{
					std::unordered_map<std::string, std::string> ExpandedSubst = OwnerSubst;
					std::vector<FFunctionParam> ExpandedParams;
					std::string PackErr;
					if (!CompilerDetail::ExpandFunctionParameterList(
					        Constructor.Parameters, ExpandedSubst,
					        [this](const std::string& T, const std::unordered_map<std::string, std::string>& S)
					        {
						        return SubstituteTypeNameWith(T, S);
					        },
					        ExpandedParams, ExpandedSubst, PackErr))
					{
						continue;
					}
					const int Score = ScoreConstructorParams(ExpandedParams, DeclModulePath, ExpandedSubst);
					if (Score < -2 || Score == -1)
					{
						continue;
					}
					FConstructorDecl TempCtor;
					TempCtor.Access = Constructor.Access;
					TempCtor.bExplicit = Constructor.bExplicit;
					TempCtor.bDeleted = Constructor.bDeleted;
					TempCtor.bDefaulted = Constructor.bDefaulted;
					TempCtor.DeclMeta = Constructor.DeclMeta;
					TempCtor.Location = Constructor.Location;
					TempCtor.Parameters = std::move(ExpandedParams);
					const std::string SpecKey = MakeConstructorKey(
					    TypeLinkageName,
					    SimpleName.empty() ? TypeNameLeaf(LookupName) : SimpleName,
					    TempCtor,
					    DeclModulePath,
					    ExpandedSubst);
					auto It = ConstructorSpecializations.find(SpecKey);
					if (It == ConstructorSpecializations.end())
					{
						FConstructorSpecialization Spec;
						Spec.Declaration = &Constructor;
						Spec.DeclModulePath = DeclModulePath;
						Spec.Bindings = ExpandedSubst;
						Spec.bIsOwnTemplate = false;
						Spec.Signature = std::make_unique<FConstructorDecl>(std::move(TempCtor));
						It = ConstructorSpecializations.emplace(SpecKey, std::move(Spec)).first;
					}
					Scored.push_back(FCtorCandidate{
					    Score, It->second.Signature.get(), &Constructor, DeclModulePath,
					    std::move(ExpandedSubst), false, true});
					continue;
				}

				const int Score = ScoreConstructorParams(Constructor.Parameters, DeclModulePath, OwnerSubst);
				if (Score < -2 || Score == -1)
				{
					continue;
				}
				Scored.push_back(FCtorCandidate{
				    Score, &Constructor, &Constructor, DeclModulePath, OwnerSubst, false, false});
			}
		};

		for (const FStructDecl& StructDecl : ActiveProgram->Structs)
		{
			ConsiderDecl(
			    StructDecl.Constructors,
			    StructDecl.ModulePath,
			    TemplateParameterNames(StructDecl).size(),
			    GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name));
		}
		for (const FClassDecl& ClassDecl : ActiveProgram->Classes)
		{
			ConsiderDecl(
			    ClassDecl.Constructors,
			    ClassDecl.ModulePath,
			    TemplateParameterNames(ClassDecl).size(),
			    GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name));
		}
		for (const FStructDecl& StructDecl : BuiltinStructTemplates)
		{
			ConsiderDecl(
			    StructDecl.Constructors,
			    StructDecl.ModulePath,
			    TemplateParameterNames(StructDecl).size(),
			    GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name));
		}
		for (const FClassDecl& ClassDecl : BuiltinClassTemplates)
		{
			ConsiderDecl(
			    ClassDecl.Constructors,
			    ClassDecl.ModulePath,
			    TemplateParameterNames(ClassDecl).size(),
			    GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name));
		}

		if (Scored.empty())
		{
			if (bReportErrors)
			{
				ReportErrorId(
				    "diag.no_matching_constructor_for_type",
				    Location,
				    {SimpleName.empty() ? TypeLinkageName : SimpleName});
			}
			return false;
		}

		// Prefer viable scores (>= 0) over weak type-mismatch (-2).
		std::vector<const FCtorCandidate*> Viable;
		for (const FCtorCandidate& Entry : Scored)
		{
			if (Entry.Score >= 0)
			{
				Viable.push_back(&Entry);
			}
		}
		if (!Viable.empty())
		{
			const auto BuildCallParams = [&](const FCtorCandidate& Candidate) -> std::vector<std::string>
			{
				std::vector<std::string> Params =
				    CanonicalParamTypeNames(Candidate.Constructor->Parameters, Candidate.DeclModulePath, Candidate.Subst);
				if (IsVariadicParamList(Candidate.Constructor->Parameters))
				{
					const std::size_t FixedCount = FixedParamCount(Candidate.Constructor->Parameters);
					std::string ElementType = Candidate.Constructor->Parameters.back().TypeName;
					ElementType = CanonicalTypeNameForCoercion(
					    QualifyTypeName(
					        NormalizeTypeAlias(
					            SubstituteTypeNameWith(ElementType, Candidate.Subst),
					            Candidate.DeclModulePath),
					        Candidate.DeclModulePath));
					Params.resize(FixedCount);
					while (Params.size() < ArgCount)
					{
						Params.push_back(ElementType);
					}
				}
				return Params;
			};

			std::vector<std::pair<const FCtorCandidate*, std::vector<std::string>>> Candidates;
			Candidates.reserve(Viable.size());
			for (const FCtorCandidate* Entry : Viable)
			{
				Candidates.emplace_back(Entry, BuildCallParams(*Entry));
			}
			const auto Original = Candidates;
			Candidates.erase(
			    std::remove_if(
			        Candidates.begin(),
			        Candidates.end(),
			        [&](const auto& Candidate)
			{
				return std::any_of(
				    Original.begin(),
				    Original.end(),
				    [&](const auto& Other)
				{
					return Other.first->Constructor != Candidate.first->Constructor &&
					    PreferOperatorReferenceOverload(ArgTypeNames, Other.second, Candidate.second);
				});
			}),
			    Candidates.end());
			if (Candidates.size() > 1)
			{
				const bool bHasNonTemplate = std::any_of(Candidates.begin(), Candidates.end(),
				    [](const auto& Entry) { return !Entry.first->bIsOwnTemplate; });
				if (bHasNonTemplate)
				{
					Candidates.erase(
					    std::remove_if(Candidates.begin(), Candidates.end(),
					        [](const auto& Entry) { return Entry.first->bIsOwnTemplate; }),
					    Candidates.end());
				}
			}
			if (Candidates.size() > 1)
			{
				const bool bHasNonPack = std::any_of(Candidates.begin(), Candidates.end(),
				    [](const auto& Entry) { return !Entry.first->bHasParamPack; });
				if (bHasNonPack)
				{
					Candidates.erase(
					    std::remove_if(Candidates.begin(), Candidates.end(),
					        [](const auto& Entry) { return Entry.first->bHasParamPack; }),
					    Candidates.end());
				}
			}
			if (Candidates.size() > 1)
			{
				const bool bHasNonVariadic = std::any_of(Candidates.begin(), Candidates.end(),
				    [this](const auto& Entry) { return !IsVariadicParamList(Entry.first->Constructor->Parameters); });
				if (bHasNonVariadic)
				{
					Candidates.erase(
					    std::remove_if(Candidates.begin(), Candidates.end(),
					        [this](const auto& Entry) { return IsVariadicParamList(Entry.first->Constructor->Parameters); }),
					    Candidates.end());
				}
			}
			if (Candidates.size() != 1)
			{
				if (OutAmbiguous)
				{
					*OutAmbiguous = true;
				}
				if (bReportErrors)
				{
					ReportErrorId(
					    "diag.ambiguous_overload_for_method",
					    Location,
					    {SimpleName.empty() ? TypeLinkageName : SimpleName});
				}
				return false;
			}
			const FCtorCandidate* Selected = Candidates.front().first;
			OutConstructor = Selected->Constructor;
			if (OutConstructor->bExplicit && !bAllowExplicit && bCheckExplicitAfterSelection)
			{
				if (bReportErrors)
				{
					ReportError(
					    "cannot use explicit constructor in implicit list-initialization: " + (SimpleName.empty() ? TypeLinkageName : SimpleName),
					    Location);
				}
				OutConstructor = nullptr;
				return false;
			}
			if (bReportErrors && OutConstructor->Access != EMemberAccess::Public)
			{
				FMemberAccessInfo Info;
				Info.bFound = true;
				Info.EffectiveAccess = OutConstructor->Access;
				Info.DeclaringOwnerLinkage = LookupName;
				Info.DeclaringArity = WantedArity;
				const auto Separator = FindMethodLinkageSeparator(CurrentAccessFunctionLinkage);
				const auto Context = Separator == std::string::npos ? CurrentOwnerTypeLinkage
				                                                    : CurrentAccessFunctionLinkage.substr(0, Separator);
				if (!IsCurrentFunctionFriendOf(Info, TypeLinkageName) &&
				    !CanAccessMemberFromContext(Info, Context, *ActiveProgram, TypeLinkageName, false, ActiveImportIndex))
				{
					ReportError("constructor is inaccessible: " + SimpleName, Location);
					OutConstructor = nullptr;
					return false;
				}
			}
			if (OutConstructor->bDeleted)
			{
				if (bReportErrors)
				{
					ReportErrorId(
					    "diag.use_of_deleted_declaration",
					    Location,
					    {SimpleName.empty() ? TypeLinkageName : SimpleName});
				}
				OutConstructor = nullptr;
				return false;
			}
			OutCtorKey = MakeConstructorKey(
			    TypeLinkageName,
			    SimpleName.empty() ? TypeNameLeaf(LookupName) : SimpleName,
			    *OutConstructor,
			    Selected->DeclModulePath,
			    Selected->Subst);
			if (Selected->bIsOwnTemplate && Module && !bInPureSignatureQuery &&
			    FindFunctionIndex(OutCtorKey) == static_cast<std::uint16_t>(-1))
			{
				if (!const_cast<VeroScriptCompiler*>(this)->EnsureConstructorSpecialization(
				        TypeLinkageName,
				        SimpleName.empty() ? TypeNameLeaf(LookupName) : SimpleName,
				        *Selected->RawConstructor,
				        Selected->DeclModulePath,
				        Selected->Subst,
				        OutCtorKey,
				        Location))
				{
					OutConstructor = nullptr;
					OutCtorKey.clear();
					return false;
				}
			}
			return true;
		}

		// Only weak (-2) candidates: treat as no match for reporting.
		if (bReportErrors)
		{
			ReportErrorId(
			    "diag.no_matching_constructor_for_type",
			    Location,
			    {SimpleName.empty() ? TypeLinkageName : SimpleName});
		}
		return false;
	}

	bool VeroScriptCompiler::TypeHasZeroArgConstructor(const std::string& TypeLinkageName) const
	{
		const FConstructorDecl* Constructor = nullptr;
		std::string CtorKey;
		return ResolveConstructorForCall(
		    TypeLinkageName,
		    {},
		    Constructor,
		    CtorKey,
		    {},
		    false,
		    nullptr);
	}

	bool VeroScriptCompiler::TypeHasUnimplementedPureVirtual(
	    const std::string& TypeLinkageName,
	    std::string* const OutMethodName) const
	{
		if (OutMethodName)
		{
			OutMethodName->clear();
		}
		if (!ActiveProgram || TypeLinkageName.empty())
		{
			return false;
		}

		struct FVirtualSlot
		{
			std::string RootIdentity;
			std::string Signature;
			std::string MethodName;
			bool bPure = false;
		};
		std::unordered_set<std::string> Active;
		std::unordered_map<std::string, std::vector<FVirtualSlot>> Completed;
		std::function<bool(const std::string&, std::vector<FVirtualSlot>&)> Collect;
		Collect = [&](const std::string& Linkage, std::vector<FVirtualSlot>& OutSlots) -> bool
		{
			if (Linkage.empty())
			{
				return true;
			}
			const auto Cached = Completed.find(Linkage);
			if (Cached != Completed.end())
			{
				OutSlots = Cached->second;
				return true;
			}
			if (!Active.insert(Linkage).second)
			{
				return true;
			}
			const auto Leave = [&](const bool bComplete = false)
			{
				Active.erase(Linkage);
				// A diamond reuses the same owner's final slots on each path.
				// The root is visited once, so ordinary types need no cache entry.
				if (bComplete && Linkage != TypeLinkageName)
				{
					Completed.emplace(Linkage, OutSlots);
				}
			};
			const std::string TemplateBase = GenericTemplateBaseLinkage(Linkage);
			const std::string Lookup = TemplateBase.empty() ? Linkage : TemplateBase;
			const std::vector<std::string> ConcreteArgs = DecodeGenericConcreteTypes(Linkage);
			const std::size_t WantedArity = TypeParamArityFromLinkage(Linkage);

			const auto ApplyMethods = [&](const std::vector<FMethodDecl>& Methods,
			                              const std::string& ModulePath,
			                              const std::vector<std::string>& TypeParams)
			{
				std::unordered_map<std::string, std::string> Subst;
				if (TypeParams.size() == ConcreteArgs.size())
				{
					for (std::size_t Index = 0; Index < TypeParams.size(); ++Index)
					{
						Subst.emplace(TypeParams[Index], ConcreteArgs[Index]);
					}
				}
				for (const FMethodDecl& Method : Methods)
				{
					if (Method.bIsStatic || Method.bDeleted)
					{
						continue;
					}
					const bool bIntroducesSlot = Method.bVirtual || Method.bOverride;
					const bool bConversion = Method.Name.rfind("operator conv ", 0) == 0;
					// A normal method can only affect an existing slot with the same
					// name. Conversions may match after canonicalizing their type.
					if (!bIntroducesSlot && std::none_of(OutSlots.begin(), OutSlots.end(),
					        [&](const FVirtualSlot& Slot)
					{
						return bConversion || Slot.MethodName == Method.Name;
					}))
					{
						continue;
					}
					const std::vector<std::string> Params =
					    CanonicalMethodParamTypeNames(Method, ModulePath, Subst);
					std::string Signature = bConversion
					    ? ConversionOperatorMethodName(CanonicalTypeNameForCoercion(QualifyTypeName(
					          NormalizeTypeAlias(SubstituteTypeNameWith(Method.ReturnType, Subst), ModulePath),
					          ModulePath)))
					    : Method.Name;
					Signature.push_back('#');
					for (const std::string& Param : Params)
					{
						Signature += std::to_string(Param.size());
						Signature.push_back(':');
						Signature += Param;
					}
					std::string ReturnType = QualifyTypeName(
					    NormalizeTypeAlias(
					        SubstituteTypeNameWith(Method.ReturnType, Subst),
					        ModulePath),
					    ModulePath);
					if (bConversion)
					{
						ReturnType = CanonicalTypeNameForCoercion(ReturnType);
					}

					Signature += "#return";
					Signature += std::to_string(ReturnType.size());
					Signature.push_back(':');
					Signature += ReturnType;
					Signature += Method.bIsConst ? "#const" : "#mutable";
					bool bOverrode = false;
					for (FVirtualSlot& Slot : OutSlots)
					{
						if (Slot.Signature == Signature)
						{
							Slot.bPure = Method.bPureVirtual;
							Slot.MethodName = Method.Name;
							bOverrode = true;
						}
					}
					if (!bOverrode && bIntroducesSlot)
					{
						OutSlots.push_back(FVirtualSlot{
						    Linkage + "::" + Signature,
						    std::move(Signature),
						    Method.Name,
						    Method.bPureVirtual});
					}
				}
			};
			const auto ApplyDestructor = [&](const FDestructorDecl* const Destructor)
			{
				bool bOverrode = false;
				for (FVirtualSlot& Slot : OutSlots)
				{
					if (Slot.Signature == "@destructor")
					{
						// Every derived type has an implicit destructor, which is the final
						// overrider of all inherited virtual destructors.
						Slot.bPure = Destructor && Destructor->bPureVirtual;
						Slot.MethodName = "~" + GetTypeSimpleName(Linkage);
						bOverrode = true;
					}
				}
				if (Destructor && Destructor->bPureVirtual && !bOverrode)
				{
					OutSlots.push_back(FVirtualSlot{
					    Linkage + "::@destructor",
					    "@destructor",
					    "~" + GetTypeSimpleName(Linkage),
					    true});
				}
			};

			const auto CollectParents = [&](const std::vector<std::string>& Parents) -> bool
			{
				for (const std::string& Parent : Parents)
				{
					std::vector<FVirtualSlot> ParentSlots;
					if (!Collect(Parent, ParentSlots))
					{
						return false;
					}
					for (FVirtualSlot& Slot : ParentSlots)
					{
						const auto Duplicate = std::find_if(
						    OutSlots.begin(), OutSlots.end(),
						    [&](const FVirtualSlot& Existing)
						{
							return Existing.RootIdentity == Slot.RootIdentity;
						});
						if (Duplicate == OutSlots.end())
						{
							OutSlots.push_back(std::move(Slot));
						}
					}
				}
				return true;
			};

			for (const auto DeclarationIndex : FindDeclarationCandidates(SourceStructIndices, Lookup))
			{
				const FStructDecl& Decl = ActiveProgram->Structs[DeclarationIndex];
				if (GetSymbolLinkageName(Decl.ModulePath, Decl.bExported, Decl.Name) != Lookup || TemplateParameterNames(Decl).size() != WantedArity)
				{
					continue;
				}
				std::vector<std::string> Parents = GetAstBaseTypeNames(Linkage);
				const std::vector<std::string> Interfaces = GetAstImplementedInterfaceLinkages(Linkage);
				Parents.insert(Parents.end(), Interfaces.begin(), Interfaces.end());
				if (!CollectParents(Parents))
				{
					Leave();
					return false;
				}
				ApplyDestructor(Decl.Destructor.get());
				ApplyMethods(Decl.Methods, Decl.ModulePath, TemplateParameterNames(Decl));
				Leave(true);
				return true;
			}
			for (const auto DeclarationIndex : FindDeclarationCandidates(SourceClassIndices, Lookup))
			{
				const FClassDecl& Decl = ActiveProgram->Classes[DeclarationIndex];
				if (GetSymbolLinkageName(Decl.ModulePath, Decl.bExported, Decl.Name) != Lookup || TemplateParameterNames(Decl).size() != WantedArity)
				{
					continue;
				}
				std::vector<std::string> Parents = GetAstBaseTypeNames(Linkage);
				const std::vector<std::string> Interfaces = GetAstImplementedInterfaceLinkages(Linkage);
				Parents.insert(Parents.end(), Interfaces.begin(), Interfaces.end());
				if (!CollectParents(Parents))
				{
					Leave();
					return false;
				}
				ApplyDestructor(Decl.Destructor.get());
				ApplyMethods(Decl.Methods, Decl.ModulePath, TemplateParameterNames(Decl));
				Leave(true);
				return true;
			}
			for (const auto DeclarationIndex : FindDeclarationCandidates(SourceInterfaceIndices, Lookup))
			{
				const FInterfaceDecl& Decl = ActiveProgram->Interfaces[DeclarationIndex];
				if (GetSymbolLinkageName(Decl.ModulePath, Decl.bExported, Decl.Name) != Lookup || TemplateParameterNames(Decl).size() != WantedArity)
				{
					continue;
				}
				std::unordered_map<std::string, std::string> Subst;
				if (TemplateParameterNames(Decl).size() == ConcreteArgs.size())
				{
					for (std::size_t Index = 0; Index < TemplateParameterNames(Decl).size(); ++Index)
					{
						Subst.emplace(TemplateParameterNames(Decl)[Index], ConcreteArgs[Index]);
					}
				}
				std::vector<std::string> Parents;
				for (const std::string& ParentAsWritten : Decl.BaseInterfaceNames)
				{
					const std::string Substituted = SubstituteTypeNameWith(ParentAsWritten, Subst);
					const std::string Resolved = ResolveInheritanceBaseLinkage(Substituted, Decl.ModulePath);
					Parents.push_back(Resolved.empty() ? Substituted : Resolved);
				}
				if (!CollectParents(Parents))
				{
					Leave();
					return false;
				}
				ApplyMethods(Decl.Methods, Decl.ModulePath, TemplateParameterNames(Decl));
				Leave(true);
				return true;
			}
			Leave(true);
			return true;
		};

		std::vector<FVirtualSlot> Slots;
		Collect(TypeLinkageName, Slots);
		for (const FVirtualSlot& Slot : Slots)
		{
			if (Slot.bPure)
			{
				if (OutMethodName)
				{
					*OutMethodName = Slot.MethodName;
				}
				return true;
			}
		}
		if (Module)
		{
			const auto TypeIndex = FindRegisteredTypeIndex(TypeLinkageName);
			if (TypeIndex != static_cast<std::uint16_t>(-1) && Module->Types[TypeIndex].bIsAbstract) return true;
		}
		return false;
	}

	bool VeroScriptCompiler::RequireConcreteType(
	    const std::string& TypeLinkageName,
	    const FSourceLocation& Location)
	{
		const std::string ResolvedTypeLinkage =
		    ResolveTypeLinkageName(TypeLinkageName, CurrentModulePath);
		if (ActiveProgram)
		{
			for (const FStructDecl& StructDecl : ActiveProgram->Structs)
			{
				if (!StructDecl.bIsStatic)
				{
					continue;
				}
				const std::string StructLinkage = GetSymbolLinkageName(
				    StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name);
				if (TypeLinkageName == StructDecl.Name || TypeLinkageName == StructLinkage || (!ResolvedTypeLinkage.empty() && ResolvedTypeLinkage == StructLinkage))
				{
					ReportError(
					    "cannot instantiate static struct '" + DisplayTypeName(TypeLinkageName) + "'",
					    Location);
					return false;
				}
			}
			for (const FClassDecl& ClassDecl : ActiveProgram->Classes)
			{
				if (!ClassDecl.bIsStatic)
				{
					continue;
				}
				const std::string ClassLinkage = GetSymbolLinkageName(
				    ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name);
				if (TypeLinkageName == ClassDecl.Name || TypeLinkageName == ClassLinkage || (!ResolvedTypeLinkage.empty() && ResolvedTypeLinkage == ClassLinkage))
				{
					ReportError(
					    "cannot instantiate static class '" + DisplayTypeName(TypeLinkageName) + "'",
					    Location);
					return false;
				}
			}
		}
		if (Module)
		{
			for (const FBytecodeTypeDesc& Type : Module->Types)
			{
				if ((Type.Name == TypeLinkageName || (!ResolvedTypeLinkage.empty() && Type.Name == ResolvedTypeLinkage)) && Type.bIsStatic)
				{
					ReportError(
					    "cannot instantiate static " + std::string(Type.Kind == EScriptObjectKind::Struct ? "struct '" : "class '") + DisplayTypeName(TypeLinkageName) + "'",
					    Location);
					return false;
				}
			}
		}
		std::string MethodName;
		if (!TypeHasUnimplementedPureVirtual(TypeLinkageName, &MethodName))
		{
			return true;
		}
		const std::string TypeName = DisplayTypeName(TypeLinkageName);
		ReportError(
		    "cannot instantiate abstract type '" + TypeName + "'" + (MethodName.empty() ? std::string{} : "; pure virtual method remains: " + MethodName),
		    Location);
		return false;
	}

	std::string VeroScriptCompiler::GetTypeSimpleName(const std::string& TypeLinkageName) const
	{
		if (!ActiveProgram)
		{
			return {};
		}
		const std::string TemplateBase = GenericTemplateBaseLinkage(TypeLinkageName);
		const std::string LookupName = TemplateBase.empty() ? TypeLinkageName : TemplateBase;
		for (const auto Index : FindDeclarationCandidates(SourceStructIndices, LookupName))
		{
			const FStructDecl& StructDecl = ActiveProgram->Structs[Index];
			if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) == LookupName)
			{
				return TypeNameLeaf(StructDecl.Name);
			}
		}
		for (const auto Index : FindDeclarationCandidates(SourceClassIndices, LookupName))
		{
			const FClassDecl& ClassDecl = ActiveProgram->Classes[Index];
			if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) == LookupName)
			{
				return TypeNameLeaf(ClassDecl.Name);
			}
		}
		const std::size_t Sep = LookupName.find('\x1F');
		if (Sep != std::string::npos)
		{
			return TypeNameLeaf(LookupName.substr(Sep + 1));
		}
		return TypeNameLeaf(LookupName);
	}

	std::string VeroScriptCompiler::MakeConstructorKey(
	    const std::string& TypeLinkageName,
	    const std::string& TypeSimpleName,
	    const FConstructorDecl& Constructor,
	    const std::string& DeclModulePath,
	    const std::unordered_map<std::string, std::string>& Subst) const
	{
		return MakeConstructorFunctionName(
		    TypeLinkageName,
		    TypeNameLeaf(TypeSimpleName),
		    CanonicalParamTypeNames(Constructor.Parameters, DeclModulePath, Subst));
	}

	bool VeroScriptCompiler::UsesTrivialDefaultConstruction(const std::uint16_t TypeIndex) const
	{
		if (TypeIndex >= Module->Types.size()) return false;
		const auto& Type = Module->Types[TypeIndex];
		if (!Type.BaseTypeIndices.empty() || !Type.HostBaseTypeName.empty() || TypeHasUserConstructors(Type.Name))
		{
			return false;
		}
		for (const auto& Entry : Type.DeclMeta)
		{
			if (Entry.first == ClassDefaultsLinkageMetaKey) return false;
		}
		for (const auto& Field : Type.Fields)
		{
			if (Field.bHasInitCode || Runtime::IsReferenceTypeName(Field.DeclaredTypeName)) return false;
			if (!Field.bHasDefault && ActiveProgram)
			{
				const std::string TemplateBase = GenericTemplateBaseLinkage(Type.Name);
				const std::string LookupName = TemplateBase.empty() ? Type.Name : TemplateBase;
				const std::size_t WantedArity = TypeParamArityFromLinkage(Type.Name);
				for (const FStructDecl& SD : ActiveProgram->Structs)
				{
					if (GetSymbolLinkageName(SD.ModulePath, SD.bExported, SD.Name) == LookupName &&
					    TemplateParameterNames(SD).size() == WantedArity)
					{
						for (const FFieldDecl& AstField : SD.Fields)
						{
							if (!AstField.bIsStatic && AstField.Name == Field.Name && AstField.DefaultValue)
							{
								return false;
							}
						}
						break;
					}
				}
			}
			if (Field.TypeName != "bool" && Field.TypeName != "string" && Field.TypeName != "wstring" && !IsNumericTypeName(Field.TypeName) && !IsEnumTypeName(Field.TypeName))
			{
				return false;
			}
		}
		return true;
	}

	bool VeroScriptCompiler::EnsureImplicitDefaultConstructor(
	    const std::string& TypeLinkageName, const std::uint16_t TypeIndex,
	    const FSourceLocation& Location, std::uint16_t& OutFunctionIndex)
	{
		const std::string TypeName = TypeLinkageName;
		const std::string TemplateBase = GenericTemplateBaseLinkage(TypeName);
		const std::string Lookup = TemplateBase.empty() ? TypeName : TemplateBase;
		const std::string SimpleName = TypeNameLeaf(GetTypeSimpleName(Lookup));
		const std::string Key = MakeConstructorFunctionName(TypeName, SimpleName, {});
		OutFunctionIndex = FindFunctionIndex(Key);
		if (OutFunctionIndex != static_cast<std::uint16_t>(-1)) return true;

		const std::vector<FFieldDecl>* Fields = nullptr;
		std::vector<std::string> Bases;
		std::string OwnerModule;
		const auto Arity = TypeParamArityFromLinkage(TypeName);
		const auto Find = [&](const auto& Declarations, const FDeclarationIndex* const Indices = nullptr)
		{
			const auto* Candidates = Indices ? &FindDeclarationCandidates(*Indices, Lookup) : nullptr;
			const auto Count = Candidates ? Candidates->size() : Declarations.size();
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				const auto& Declaration = Declarations[Candidates ? (*Candidates)[Index] : Index];
				if (GetSymbolLinkageName(Declaration.ModulePath, Declaration.bExported, Declaration.Name) != Lookup || TemplateParameterNames(Declaration).size() != Arity)
				{
					continue;
				}
				Fields = &Declaration.Fields;
				OwnerModule = Declaration.ModulePath;
				using FDeclaration = std::decay_t<decltype(Declaration)>;
				if constexpr (std::is_same_v<FDeclaration, FClassDecl>)
				{
					Bases = Declaration.BaseTypeNames;
				}
				else if (!Declaration.BaseTypeName.empty())
				{
					Bases.push_back(Declaration.BaseTypeName);
				}
				return true;
			}
			return false;
		};
		if (!ActiveProgram || !(Find(ActiveProgram->Structs, &SourceStructIndices) || Find(ActiveProgram->Classes, &SourceClassIndices) || Find(BuiltinStructTemplates) || Find(BuiltinClassTemplates)))
		{
			ReportError("implicit constructor declaration is unavailable: " + TypeName, Location);
			return false;
		}
		std::unordered_map<std::string, std::string> Bindings;
		if (!TryBuildGenericOwnerSubst(TypeName, Bindings, Location)) return false;
		auto PreviousBindings = ActiveTypeSubst;
		struct FRestoreBindings
		{
			std::unordered_map<std::string, std::string>& Target;
			std::unordered_map<std::string, std::string>& Previous;
			~FRestoreBindings()
			{
				Target = std::move(Previous);
			}
		} Restore{ActiveTypeSubst, PreviousBindings};
		ActiveTypeSubst = std::move(Bindings);
		Bases.clear();
		for (const auto Base : Module->Types[TypeIndex].BaseTypeIndices)
		{
			Bases.push_back(Module->Types[Base].Name);
		}
		FConstructorDecl Constructor;
		Constructor.Access = EMemberAccess::Public;
		Constructor.bDefaulted = true;
		Constructor.Location = Location;
		Constructor.Body = std::make_unique<FBlockStmt>();
		Constructor.Body->Location = Location;
		// Publish a signature before descending into its subobjects.
		if (!EnsureFunctionStub(Key, "void", 0, true, TypeIndex, false, Location) || !CompileConstructor(TypeName, SimpleName, Constructor, *Fields, Bases, TypeIndex, OwnerModule, Location))
		{
			return false;
		}
		OutFunctionIndex = FindFunctionIndex(Key);
		return OutFunctionIndex != static_cast<std::uint16_t>(-1);
	}

	bool VeroScriptCompiler::EnsureDefaultValueConstruction(
	    const std::string& TypeName, const FSourceLocation& Location)
	{
		const auto Type = CanonicalTypeNameForCoercion(QualifyTypeName(
		    NormalizeTypeAlias(SubstituteTypeName(TypeName)), CurrentModulePath));
		std::string Element;
		std::uint32_t Length = 0;
		if (Runtime::ParseNativeArrayType(Type, Element, Length))
		{
			return EnsureDefaultValueConstruction(Element, Location);
		}
		if (!IsStructType(Type) || (ActiveBindings && ActiveBindings->FindType(Type))) return true;
		std::string Linkage;
		std::uint16_t TypeIndex = static_cast<std::uint16_t>(-1);
		if (!EnsureStructTypeResolved(Type, Linkage, &TypeIndex, Location) || !RequireConcreteType(Linkage, Location))
		{
			return false;
		}
		if (UsesTrivialDefaultConstruction(TypeIndex)) return true;
		if (TypeHasUserConstructors(Linkage))
		{
			const FConstructorDecl* Constructor = nullptr;
			std::string Key;
			// Check at every use, including when another permitted use created the factory.
			if (!ResolveConstructorForCall(Linkage, {}, Constructor, Key, Location) || !Constructor) return false;
		}
		else
		{
			std::uint16_t ConstructorIndex = static_cast<std::uint16_t>(-1);
			if (!EnsureImplicitDefaultConstructor(Linkage, TypeIndex, Location, ConstructorIndex)) return false;
		}
		const std::string FactoryName = Linkage + std::string(DefaultConstructionFactorySuffix);
		if (Module->FunctionIndices.count(FactoryName) != 0) return true;
		const std::string OwnerModule = ResolveOwnerModulePath(Linkage);
		// Shared type descriptors carry public grants. Lexical array construction
		// binds any additional visibility at its own source location.
		const std::string Access = GenericTemplateBaseLinkage(Linkage) == "type"
		    ? std::string{}
		    : CurrentAccessFunctionLinkage;
		auto Call = std::make_unique<FCallExpr>(Linkage, std::vector<std::unique_ptr<FExpr>>{});
		Call->Location = Location;
		FBlockStmt Body;
		Body.Location = Location;
		auto Return = std::make_unique<FReturnStmt>(std::move(Call));
		Return->Location = Location;
		Body.Statements.push_back(std::move(Return));
		const std::vector<FFunctionParam> Parameters;
		auto PreviousBindings = ActiveTypeSubst;
		struct FRestoreBindings
		{
			std::unordered_map<std::string, std::string>& Target;
			std::unordered_map<std::string, std::string>& Previous;
			~FRestoreBindings()
			{
				Target = std::move(Previous);
			}
		} Restore{ActiveTypeSubst, PreviousBindings};
		ActiveTypeSubst.clear();
		return CompileFunction(FactoryName, Linkage, Parameters, Body, false, 0,
		    OwnerModule, Location, false, nullptr, false, nullptr, &Access);
	}

	bool VeroScriptCompiler::EmitDefaultInitializedValue(
	    FEmitter& Emitter, const std::string& TypeName, const FSourceLocation& Location)
	{
		const auto Type = CanonicalTypeNameForCoercion(QualifyTypeName(
		    NormalizeTypeAlias(SubstituteTypeName(TypeName)), CurrentModulePath));
		if (Runtime::IsNativeArrayTypeName(Type))
		{
			FArrayInitExpr Initializer({});
			Initializer.Location = Location;
			return CompileNativeArrayInit(Type, Initializer, Emitter, Location);
		}
		if (Runtime::IsDynamicArrayTypeName(Type) || Runtime::IsCommonContainerTypeName(Type) || IsStructType(Type) || Type == "std.memory.buffer" || Type == "std.memory.view" || Type == "std.memory.readonly_view")
		{
			FCallExpr Call(Type, {});
			Call.Location = Location;
			return CompileExpression(Call);
		}
		if (Type == "variant")
		{
			Emitter.EmitCallBuiltin(EBuiltinId::VariantEmpty, 0);
			return true;
		}
		if (Type == "string" || Type == "wstring")
		{
			FBytecodeConstant Value;
			Value.Kind = Type == "string" ? EConstantKind::Str : EConstantKind::WStr;
			Value.StringIndex = Type == "string" ? AddString("") : AddWString(u"");
			Emitter.EmitU16Operand(EOpcode::ConstStr, AddConstant(Value));
			return true;
		}
		if (Type == "bool")
		{
			Emitter.EmitU8Operand(EOpcode::ConstBool, 0);
			return true;
		}
		if (IsNumericTypeName(Type) || IsEnumTypeName(Type))
		{
			FBytecodeConstant Value;
			if (IsScopedEnumTypeName(Type))
			{
				Value.Kind = EConstantKind::Enum;
				Value.StringIndex = AddString(Runtime::EnumValueTypeName(*Module, Type));
			}
			else if (Type == "float")
			{
				Value.Kind = EConstantKind::F32;
			}
			else if (Type == "double")
			{
				Value.Kind = EConstantKind::F64;
			}
			else if (Type == "int64" || Type == "long")
			{
				Value.Kind = EConstantKind::I64;
			}
			else if (Type == "char")
			{
				Value.Kind = EConstantKind::I8;
			}
			else if (Type == "short")
			{
				Value.Kind = EConstantKind::I16;
			}
			else if (Type == "uint64" || Type == "unsigned long")
			{
				Value.Kind = EConstantKind::U64;
			}
			else if (Type == "unsigned char")
			{
				Value.Kind = EConstantKind::U8;
			}
			else if (Type == "unsigned short")
			{
				Value.Kind = EConstantKind::U16;
			}
			else if (Runtime::IsUnsignedTypeName(Type))
			{
				Value.Kind = EConstantKind::U32;
			}
			Emitter.EmitU16Operand(Type == "float" || Type == "double" ? EOpcode::ConstF64 : EOpcode::ConstI32,
			    AddConstant(Value));
			return true;
		}
		Emitter.Emit(EOpcode::ConstNull);
		return true;
	}

	bool VeroScriptCompiler::EmitImplicitAncestorDefaultCtors(
	    FEmitter& Emitter,
	    const std::string& TypeLinkageName,
	    const FSourceLocation& Location,
	    const bool bObjectOnStack)
	{
		const std::string Type = TypeLinkageName;
		const auto TypeIndex = FindRegisteredTypeIndex(Type);
		std::uint16_t ConstructorIndex = static_cast<std::uint16_t>(-1);
		if (TypeIndex == static_cast<std::uint16_t>(-1) || !EnsureImplicitDefaultConstructor(Type, TypeIndex, Location, ConstructorIndex))
		{
			return false;
		}
		Emitter.Emit(bObjectOnStack ? EOpcode::Dup : EOpcode::LoadThis);
		Emitter.EmitCallBoundMethod(ConstructorIndex, 0);
		Emitter.Emit(EOpcode::Pop);
		return true;
	}

	bool VeroScriptCompiler::ReportIncompatibleVirtualOverride(
	    const std::string& OwnerLinkageName,
	    const FMethodDecl& Method,
	    const std::string& OwnerModulePath,
	    const FSourceLocation& Location)
	{
		// A conversion's target is part of its name. Equal private alias spellings
		// in different declaration modules can denote different targets, which
		// introduce separate conversions rather than incompatible return types.
		if (Method.Name.rfind("operator conv ", 0) == 0) return false;
		std::vector<std::string> Queue = GetAstBaseTypeNames(OwnerLinkageName);
		std::unordered_set<std::string> Visited;
		for (std::size_t Qi = 0; Qi < Queue.size(); ++Qi)
		{
			const std::string CurrentLinkage = Queue[Qi];
			if (CurrentLinkage.empty() || !Visited.insert(CurrentLinkage).second)
			{
				continue;
			}
			const std::string LookupLinkage = [&]() -> std::string
			{
				const std::string TemplateBase = GenericTemplateBaseLinkage(CurrentLinkage);
				return TemplateBase.empty() ? CurrentLinkage : TemplateBase;
			}();
			for (const FStructDecl& StructDecl : ActiveProgram->Structs)
			{
				if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) != LookupLinkage)
				{
					continue;
				}
				for (const FMethodDecl& Candidate : StructDecl.Methods)
				{
					if (!Candidate.bVirtual || Candidate.Name != Method.Name || Candidate.Parameters.size() != Method.Parameters.size() || Candidate.bIsConst != Method.bIsConst)
					{
						continue;
					}
					bool bParamsMatch = true;
					for (std::size_t Index = 0; Index < Method.Parameters.size(); ++Index)
					{
						if (QualifyTypeName(
						        NormalizeTypeAlias(
						            Method.Parameters[Index].TypeName,
						            OwnerModulePath),
						        OwnerModulePath) != QualifyTypeName(NormalizeTypeAlias(Candidate.Parameters[Index].TypeName, StructDecl.ModulePath), StructDecl.ModulePath))
						{
							bParamsMatch = false;
							break;
						}
					}
					if (!bParamsMatch)
					{
						continue;
					}
					if (!MethodSignaturesMatch(
					        Method,
					        Candidate,
					        OwnerModulePath,
					        StructDecl.ModulePath))
					{
						ReportErrorId("diag.method_overrides_virtual_base_but_return_type_differs", Location, {Method.Name});
						return true;
					}
				}
				const std::vector<std::string> Bases = GetAstBaseTypeNames(CurrentLinkage);
				Queue.insert(Queue.end(), Bases.begin(), Bases.end());
				goto NextIncompatible;
			}
			for (const FClassDecl& ClassDecl : ActiveProgram->Classes)
			{
				if (GetSymbolLinkageName(ClassDecl.ModulePath, ClassDecl.bExported, ClassDecl.Name) != LookupLinkage)
				{
					continue;
				}
				for (const FMethodDecl& Candidate : ClassDecl.Methods)
				{
					if (!Candidate.bVirtual || Candidate.Name != Method.Name || Candidate.Parameters.size() != Method.Parameters.size() || Candidate.bIsConst != Method.bIsConst)
					{
						continue;
					}
					bool bParamsMatch = true;
					for (std::size_t Index = 0; Index < Method.Parameters.size(); ++Index)
					{
						if (QualifyTypeName(
						        NormalizeTypeAlias(
						            Method.Parameters[Index].TypeName,
						            OwnerModulePath),
						        OwnerModulePath) != QualifyTypeName(NormalizeTypeAlias(Candidate.Parameters[Index].TypeName, ClassDecl.ModulePath), ClassDecl.ModulePath))
						{
							bParamsMatch = false;
							break;
						}
					}
					if (!bParamsMatch)
					{
						continue;
					}
					if (!MethodSignaturesMatch(
					        Method,
					        Candidate,
					        OwnerModulePath,
					        ClassDecl.ModulePath))
					{
						ReportErrorId("diag.method_overrides_virtual_base_but_return_type_differs", Location, {Method.Name});
						return true;
					}
				}
				const std::vector<std::string> Bases = GetAstBaseTypeNames(CurrentLinkage);
				Queue.insert(Queue.end(), Bases.begin(), Bases.end());
				goto NextIncompatible;
			}
		NextIncompatible:
			continue;
		}
		return false;
	}

	bool VeroScriptCompiler::EmitDefaultTypeConstruction(
	    FEmitter& Emitter,
	    const std::string& TypeLinkageName,
	    const std::uint16_t TypeIndex,
	    const FSourceLocation& Location)
	{
		if (!RequireConcreteType(TypeLinkageName, Location))
		{
			return false;
		}
		if (UsesTrivialDefaultConstruction(TypeIndex))
		{
			Emitter.EmitU16Operand(EOpcode::NewObject, TypeIndex);
			EmitReflectionScopeBinding(Emitter, TypeIndex);
			return true;
		}
		Emitter.EmitU16Operand(EOpcode::NewUninitializedObject, TypeIndex);
		if (!EmitImplicitAncestorDefaultCtors(Emitter, TypeLinkageName, Location)) return false;
		EmitReflectionScopeBinding(Emitter, TypeIndex);
		return true;
	}

	bool VeroScriptCompiler::AppendInheritedAndOwnFields(
	    FBytecodeTypeDesc& TypeDesc,
	    const std::string& OwnTypeName,
	    const std::vector<std::string>& BaseTypeNamesSimple,
	    const EScriptObjectKind ExpectedKind,
	    const std::vector<FFieldDecl>& OwnFields,
	    const std::string& OwnerModulePath,
	    const FSourceLocation& Location,
	    const std::vector<std::string>& InterfaceTypeNames,
	    const std::vector<EMemberAccess>& BaseAccess,
	    const bool bCompileFieldDefaults)
	{
		// Every layout builder registers its owner before resolving bases and
		// fields. Distinct types can exhaust the native stack without a cycle.
		if (TypesInProgress.size() > 64 || !HasCompilerStackHeadroom())
		{
			ReportError("type resolution nesting limit exceeded", Location);
			return false;
		}
		struct FNamespaceRestore
		{
			std::string& Target;
			std::string Previous;
			~FNamespaceRestore()
			{
				Target = std::move(Previous);
			}
		} NamespaceRestore{CurrentNamespacePrefix, CurrentNamespacePrefix};
		// Field type expressions belong to their declaring type, including when
		// its layout is first requested from another namespace. Local declarations
		// retain the lexical context restored by scoped type instantiation.
		if (!TypeDesc.Scope.bLocal)
		{
			CurrentNamespacePrefix = NamespaceFromFunctionLinkage(OwnTypeName);
		}
		std::size_t BaseOrdinal = 0;
		for (const std::string& BaseAsWritten : BaseTypeNamesSimple)
		{
			const std::string BaseTypeNameSimple = NormalizeInheritanceTypeName(BaseAsWritten, OwnerModulePath);
			const EMemberAccess InheritanceAccess = BaseOrdinal < BaseAccess.size()
			    ? BaseAccess[BaseOrdinal]
			    : EMemberAccess::Private;
			++BaseOrdinal;
			if (BaseTypeNameSimple.empty())
			{
				continue;
			}

			if (ActiveBindings)
			{
				if (const FHostTypeDesc* const HostType = ActiveBindings->FindType(BaseTypeNameSimple))
				{
					if (ExpectedKind == EScriptObjectKind::Struct && HostType->Kind != EHostTypeKind::Struct)
					{
						ReportErrorId(
						    "diag.host_base_kind_mismatch",
						    Location,
						    {BaseTypeNameSimple, "struct"});
						return false;
					}
					if (ExpectedKind == EScriptObjectKind::Class && HostType->Kind != EHostTypeKind::Class)
					{
						ReportErrorId(
						    "diag.host_base_kind_mismatch",
						    Location,
						    {BaseTypeNameSimple, "class"});
						return false;
					}
					if (HostType->Kind != EHostTypeKind::Class && HostType->Kind != EHostTypeKind::Struct)
					{
						ReportErrorId(
						    "diag.host_base_must_be_class_or_struct",
						    Location,
						    {BaseTypeNameSimple});
						return false;
					}
					if (!HostType->bInheritable)
					{
						ReportErrorId(
						    "diag.cannot_inherit_from_non_inheritable_host_type",
						    Location,
						    {BaseTypeNameSimple});
						return false;
					}
					if (!TypeDesc.HostBaseTypeName.empty())
					{
						ReportErrorId(
						    "diag.cannot_mix_host_and_script_bases",
						    Location,
						    {BaseTypeNameSimple});
						return false;
					}
					if (!TypeDesc.BaseTypeIndices.empty())
					{
						ReportErrorId(
						    "diag.cannot_mix_host_and_script_bases",
						    Location,
						    {BaseTypeNameSimple});
						return false;
					}
					TypeDesc.HostBaseTypeName = HostType->Name;
					TypeDesc.HostBaseTypeId = HostType->Id.Value;
					continue;
				}
			}

			std::string GenericBase;
			std::vector<std::string> GenericArgs;
			if (SplitUserGenericTypeApp(BaseTypeNameSimple, GenericBase, GenericArgs))
			{
				const FStructDecl* const GenericStruct =
				    FindGenericStructDecl(GenericBase, OwnerModulePath, GenericArgs.size());
				const FClassDecl* const GenericClass =
				    FindGenericClassDecl(GenericBase, OwnerModulePath, GenericArgs.size());
				if (ExpectedKind == EScriptObjectKind::Struct)
				{
					if (!GenericStruct)
					{
						if (GenericClass)
						{
							ReportErrorId(
							    "diag.struct_can_only_inherit_from_struct_got_class",
							    Location,
							    {GenericBase});
						}
						else
						{
							ReportErrorId("diag.unknown_base_type", Location, {BaseTypeNameSimple});
						}
						return false;
					}
					if (GenericStruct->bFinal)
					{
						ReportErrorId(
						    "diag.cannot_inherit_from_final_type",
						    Location,
						    {BaseTypeNameSimple});
						return false;
					}
				}
				else
				{
					if (!GenericClass)
					{
						if (GenericStruct)
						{
							ReportErrorId(
							    "diag.class_can_only_inherit_from_class_got_struct",
							    Location,
							    {GenericBase});
						}
						else
						{
							ReportErrorId("diag.unknown_base_type", Location, {BaseTypeNameSimple});
						}
						return false;
					}
					if (GenericClass->bFinal)
					{
						ReportErrorId(
						    "diag.cannot_inherit_from_final_type",
						    Location,
						    {BaseTypeNameSimple});
						return false;
					}
				}
				if (GenericStruct && GenericStruct->bIsStatic)
				{
					ReportError("cannot inherit from static struct '" + GenericBase + "'", Location);
					return false;
				}
				if (GenericClass && GenericClass->bIsStatic)
				{
					ReportError("cannot inherit from static class '" + GenericBase + "'", Location);
					return false;
				}

				std::string ResolvedBaseLinkage;
				std::uint16_t BaseTypeIndex = static_cast<std::uint16_t>(-1);
				if (!EnsureStructTypeResolved(
				        BaseTypeNameSimple,
				        ResolvedBaseLinkage,
				        &BaseTypeIndex,
				        Location))
				{
					if (!HasError())
					{
						ReportErrorId("diag.unknown_base_type", Location, {BaseTypeNameSimple});
					}
					return false;
				}
				TypeDesc.BaseTypeIndices.push_back(BaseTypeIndex);
				TypeDesc.BaseInheritanceAccess.push_back(InheritanceAccess);
				const FBytecodeTypeDesc& BaseDesc = Module->Types[BaseTypeIndex];
				if (BaseDesc.Kind != ExpectedKind)
				{
					ReportErrorId("diag.base_type_kind_mismatch_for", Location, {BaseTypeNameSimple});
					return false;
				}
				if (!TypeDesc.HostBaseTypeName.empty())
				{
					ReportErrorId(
					    "diag.cannot_mix_host_and_script_bases",
					    Location,
					    {BaseTypeNameSimple});
					return false;
				}
				if (!BaseDesc.HostBaseTypeName.empty())
				{
					TypeDesc.HostBaseTypeName = BaseDesc.HostBaseTypeName;
					TypeDesc.HostBaseTypeId = BaseDesc.HostBaseTypeId;
				}
				for (const FBytecodeFieldDesc& BaseField : BaseDesc.Fields)
				{
					for (const FBytecodeFieldDesc& Existing : TypeDesc.Fields)
					{
						if (Existing.Name == BaseField.Name)
						{
							ReportError(
							    "field name collision with base type: " + BaseField.Name,
							    Location);
							return false;
						}
					}
					TypeDesc.Fields.push_back(BaseField);
				}
				continue;
			}

			const FStructDecl* BaseStruct = nullptr;
			const FClassDecl* BaseClass = nullptr;
			const FStructDecl* LocalStruct = nullptr;
			const FClassDecl* LocalClass = nullptr;
			for (const FStructDecl& StructDecl : ActiveProgram->Structs)
			{
				if (StructDecl.Name != BaseTypeNameSimple || !CanAccessSymbol(StructDecl.ModulePath, StructDecl.bExported, OwnerModulePath))
				{
					continue;
				}
				if (StructDecl.ModulePath == OwnerModulePath)
				{
					LocalStruct = &StructDecl;
					break;
				}
				if (!BaseStruct)
				{
					BaseStruct = &StructDecl;
				}
			}
			if (LocalStruct)
			{
				BaseStruct = LocalStruct;
			}
			for (const FClassDecl& ClassDecl : ActiveProgram->Classes)
			{
				if (ClassDecl.Name != BaseTypeNameSimple || !CanAccessSymbol(ClassDecl.ModulePath, ClassDecl.bExported, OwnerModulePath))
				{
					continue;
				}
				if (ClassDecl.ModulePath == OwnerModulePath)
				{
					LocalClass = &ClassDecl;
					break;
				}
				if (!BaseClass)
				{
					BaseClass = &ClassDecl;
				}
			}
			if (LocalClass)
			{
				BaseClass = LocalClass;
			}
			if (!BaseStruct && !BaseClass)
			{
				ReportErrorId("diag.unknown_base_type", Location, {BaseTypeNameSimple});
				return false;
			}
			if (!TypeDesc.HostBaseTypeName.empty())
			{
				ReportErrorId(
				    "diag.cannot_mix_host_and_script_bases",
				    Location,
				    {BaseTypeNameSimple});
				return false;
			}
			if (ExpectedKind == EScriptObjectKind::Struct)
			{
				if (!BaseStruct)
				{
					ReportErrorId(
					    "diag.struct_can_only_inherit_from_struct_got_class",
					    Location,
					    {BaseTypeNameSimple});
					return false;
				}
				if (BaseStruct->bFinal)
				{
					ReportErrorId(
					    "diag.cannot_inherit_from_final_type",
					    Location,
					    {BaseTypeNameSimple});
					return false;
				}
				if (BaseStruct->bIsStatic)
				{
					ReportError("cannot inherit from static struct '" + BaseTypeNameSimple + "'", Location);
					return false;
				}
				if (!TemplateParameterNames(*BaseStruct).empty())
				{
					ReportErrorId(
					    "diag.cannot_inherit_from_generic_type_provide_type_arguments",
					    Location,
					    {BaseTypeNameSimple});
					return false;
				}
			}
			else
			{
				if (!BaseClass)
				{
					ReportErrorId(
					    "diag.class_can_only_inherit_from_class_got_struct",
					    Location,
					    {BaseTypeNameSimple});
					return false;
				}
				if (BaseClass->bFinal)
				{
					ReportErrorId(
					    "diag.cannot_inherit_from_final_type",
					    Location,
					    {BaseTypeNameSimple});
					return false;
				}
				if (BaseClass->bIsStatic)
				{
					ReportError("cannot inherit from static class '" + BaseTypeNameSimple + "'", Location);
					return false;
				}
				if (!TemplateParameterNames(*BaseClass).empty())
				{
					ReportErrorId(
					    "diag.cannot_inherit_from_generic_type_provide_type_arguments",
					    Location,
					    {BaseTypeNameSimple});
					return false;
				}
			}

			const std::string BaseLinkageName = BaseStruct
			    ? GetSymbolLinkageName(BaseStruct->ModulePath, BaseStruct->bExported, BaseStruct->Name)
			    : GetSymbolLinkageName(BaseClass->ModulePath, BaseClass->bExported, BaseClass->Name);
			const std::uint16_t BaseTypeIndex = FindOrAddType(BaseLinkageName);
			if (BaseTypeIndex == static_cast<std::uint16_t>(-1))
			{
				return false;
			}
			TypeDesc.BaseTypeIndices.push_back(BaseTypeIndex);
			TypeDesc.BaseInheritanceAccess.push_back(InheritanceAccess);
			const FBytecodeTypeDesc& BaseDesc = Module->Types[BaseTypeIndex];
			if (BaseDesc.bIsStatic)
			{
				ReportError(
				    "cannot inherit from static " + std::string(BaseDesc.Kind == EScriptObjectKind::Struct ? "struct '" : "class '") + BaseTypeNameSimple + "'",
				    Location);
				return false;
			}
			if (BaseDesc.Kind != ExpectedKind)
			{
				ReportErrorId("diag.base_type_kind_mismatch_for", Location, {BaseTypeNameSimple});
				return false;
			}
			if (!BaseDesc.HostBaseTypeName.empty())
			{
				if (!TypeDesc.HostBaseTypeName.empty() && TypeDesc.HostBaseTypeName != BaseDesc.HostBaseTypeName)
				{
					ReportErrorId(
					    "diag.cannot_mix_host_and_script_bases",
					    Location,
					    {BaseDesc.HostBaseTypeName});
					return false;
				}
				TypeDesc.HostBaseTypeName = BaseDesc.HostBaseTypeName;
				TypeDesc.HostBaseTypeId = BaseDesc.HostBaseTypeId;
			}
			for (const FBytecodeFieldDesc& BaseField : BaseDesc.Fields)
			{
				for (const FBytecodeFieldDesc& Existing : TypeDesc.Fields)
				{
					if (Existing.Name == BaseField.Name)
					{
						ReportError(
						    "field name collision with base type: " + BaseField.Name,
						    Location);
						return false;
					}
				}
				TypeDesc.Fields.push_back(BaseField);
			}
		}

		TypeDesc.OwnFieldStartIndex = static_cast<std::uint16_t>(TypeDesc.Fields.size());

		if (!InterfaceTypeNames.empty() && !AppendFlattenedInterfaceFields(TypeDesc, InterfaceTypeNames, OwnerModulePath, Location))
		{
			return false;
		}

		for (const FFieldDecl& Field : OwnFields)
		{
			// C++-style static data members are shared globals (Type.Name), never part
			// of the per-instance object layout — but keep DeclMeta for embed reflection.
			if (Field.bIsStatic)
			{
				if (!ValidateFieldTypeName(Field.TypeName, Field.Location))
				{
					return false;
				}
				FBytecodeFieldDesc StaticDesc;
				StaticDesc.Name = Field.Name;
				const std::string DeclaredType = SubstituteTypeName(Field.TypeName);
				StaticDesc.DeclaredTypeName = QualifyTypeName(
				    DeclaredType, OwnerModulePath);
				StaticDesc.TypeName = QualifyTypeName(
				    NormalizeTypeAlias(StaticDesc.DeclaredTypeName, OwnerModulePath),
				    OwnerModulePath);
				StaticDesc.bIsConst = Field.bIsConst;
				StaticDesc.bConstexpr = Field.bConstexpr;
				StaticDesc.DeclMeta = Field.DeclMeta;
				TypeDesc.StaticFields.push_back(std::move(StaticDesc));
				continue;
			}
			if (!ValidateFieldTypeName(Field.TypeName, Field.Location))
			{
				return false;
			}
			if (!TypeDesc.HostBaseTypeName.empty() && ActiveBindings)
			{
				if (const FHostTypeDesc* const HostType =
				        ActiveBindings->FindType(TypeDesc.HostBaseTypeName))
				{
					for (const FHostMemberDesc& Member : HostType->Members)
					{
						if (Member.Name != Field.Name)
						{
							continue;
						}
						if (Member.Kind == EHostMemberKind::Field || Member.Kind == EHostMemberKind::PropertyGetter || Member.Kind == EHostMemberKind::PropertySetter || Member.Kind == EHostMemberKind::Method)
						{
							ReportErrorId(
							    "diag.field_collides_with_host_member",
							    Field.Location,
							    {Field.Name, TypeDesc.HostBaseTypeName});
							return false;
						}
					}
				}
			}
			for (const FBytecodeFieldDesc& Existing : TypeDesc.Fields)
			{
				if (Existing.Name == Field.Name)
				{
					ReportError(
					    "field name collision with base type: " + Field.Name,
					    Field.Location);
					return false;
				}
			}
			FBytecodeFieldDesc FieldDesc;
			FieldDesc.Name = Field.Name;
			const std::string DeclaredType = SubstituteTypeName(Field.TypeName);
			FieldDesc.DeclaredTypeName = QualifyTypeName(
			    DeclaredType, OwnerModulePath);
			const std::string RawFieldType = QualifyTypeName(
			    NormalizeTypeAlias(FieldDesc.DeclaredTypeName, OwnerModulePath),
			    OwnerModulePath);
			const auto FieldNorm = NormalizeTypeQualifiers(RawFieldType, Field.bIsConst, OwnerModulePath);
			FieldDesc.DeclaredTypeName.assign(Runtime::StripTrailingConstQualifier(FieldDesc.DeclaredTypeName));
			FieldDesc.TypeName = FieldNorm.ValueType();
			if (!Field.DefaultValue && !Field.bAllowUninitializedHostStruct && ActiveBindings)
			{
				const auto RequireHostStructInit = [&](const std::string& HostTypeName) -> bool
				{
					const FHostTypeDesc* const HostType = ActiveBindings->FindType(HostTypeName);
					if (!HostType || HostType->Kind != EHostTypeKind::Struct ||
					    Memory::IsTypeName(HostTypeName))
					{
						return true;
					}
					ReportErrorId(
					    "diag.host_struct_field_requires_initializer",
					    Field.Location,
					    {Field.Name, HostTypeName});
					return false;
				};
				std::string ElementType;
				std::uint32_t ArrayLength = 0;
				const std::string FieldTypeSimple = SubstituteTypeName(Field.TypeName);
				if (Runtime::IsNativeArrayTypeName(FieldTypeSimple) && Runtime::ParseNativeArrayType(FieldTypeSimple, ElementType, ArrayLength))
				{
					if (!RequireHostStructInit(ElementType))
					{
						return false;
					}
				}
				else if (!RequireHostStructInit(FieldTypeSimple))
				{
					return false;
				}
			}
			const auto PreviousOwner = CurrentOwnerTypeLinkage;
			const auto PreviousAccess = CurrentAccessFunctionLinkage;
			CurrentOwnerTypeLinkage = OwnTypeName;
			CurrentAccessFunctionLinkage = OwnTypeName + "::@initializer";
			FieldDesc.bIsMutable = Field.bIsMutable;
			FieldDesc.bIsConst = FieldNorm.bSlotConst;
			FieldDesc.bConstexpr = Field.bConstexpr;
			FieldDesc.Access = Field.Access;
			const bool FieldCompiled = !bCompileFieldDefaults || CompileFieldDefault(Field, FieldDesc);
			CurrentOwnerTypeLinkage = PreviousOwner;
			CurrentAccessFunctionLinkage = PreviousAccess;
			if (!FieldCompiled)
			{
				return false;
			}
			FieldDesc.DeclMeta = Field.DeclMeta;
			TypeDesc.Fields.push_back(std::move(FieldDesc));
		}
		return true;
	}

	namespace
	{
		struct FIntTypeRange
		{
			bool bValid = false;
			bool bSigned = false;
			int Bits = 0;
			std::int64_t MinSigned = 0;
			std::uint64_t MaxUnsigned = 0;
		};

		FIntTypeRange ClassifyIntType(const std::string& Type)
		{
			if (Type == "char" || Type == "int8")
			{
				return {true, true, 8, -128, 127};
			}
			if (Type == "unsigned char" || Type == "uint8")
			{
				return {true, false, 8, 0, 255};
			}
			if (Type == "short" || Type == "int16")
			{
				return {true, true, 16, -32768, 32767};
			}
			if (Type == "unsigned short" || Type == "uint16")
			{
				return {true, false, 16, 0, 65535};
			}
			if (Type == "int" || Type == "long" || Type == "int32")
			{
				return {true, true, 32, (std::numeric_limits<std::int32_t>::min)(), static_cast<std::uint64_t>((std::numeric_limits<std::int32_t>::max)())};
			}
			if (Type == "unsigned int" || Type == "unsigned long" || Type == "uint32")
			{
				return {true, false, 32, 0, (std::numeric_limits<std::uint32_t>::max)()};
			}
			if (Type == "int64")
			{
				return {true, true, 64, (std::numeric_limits<std::int64_t>::min)(), static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())};
			}
			if (Type == "uint64")
			{
				return {true, false, 64, 0, (std::numeric_limits<std::uint64_t>::max)()};
			}
			return {};
		}

		bool IsFloatType(const std::string& Type)
		{
			return Type == "float" || Type == "double";
		}

		bool IntFitsInRange(const bool bValSigned, const std::int64_t SignedVal, const std::uint64_t UnsignedVal, const FIntTypeRange& Target)
		{
			if (bValSigned)
			{
				if (SignedVal < 0)
				{
					return Target.bSigned && SignedVal >= Target.MinSigned;
				}
				return static_cast<std::uint64_t>(SignedVal) <= Target.MaxUnsigned;
			}
			return UnsignedVal <= Target.MaxUnsigned;
		}

		bool IntExactRoundTripToFloat(const bool bValSigned, const std::int64_t SignedVal, const std::uint64_t UnsignedVal, const bool bTargetDouble)
		{
			if (bTargetDouble)
			{
				if (bValSigned)
				{
					const double D = static_cast<double>(SignedVal);
					if (!std::isfinite(D) || D < -9223372036854775808.0 || D >= 9223372036854775808.0)
					{
						return false;
					}
					return static_cast<std::int64_t>(D) == SignedVal;
				}
				const double D = static_cast<double>(UnsignedVal);
				if (!std::isfinite(D) || D < 0.0 || D >= 18446744073709551616.0)
				{
					return false;
				}
				return static_cast<std::uint64_t>(D) == UnsignedVal;
			}
			if (bValSigned)
			{
				const float F = static_cast<float>(SignedVal);
				if (!std::isfinite(F) || F < -9223372036854775808.0f || F >= 9223372036854775808.0f)
				{
					return false;
				}
				return static_cast<std::int64_t>(F) == SignedVal;
			}
			const float F = static_cast<float>(UnsignedVal);
			if (!std::isfinite(F) || F < 0.0f || F >= 18446744073709551616.0f)
			{
				return false;
			}
			return static_cast<std::uint64_t>(F) == UnsignedVal;
		}

		bool ExprReferencesAnyFieldName(const FExpr& Expr, const std::unordered_set<std::string>& ForbiddenNames, std::string& OutName)
		{
			switch (Expr.Kind)
			{
			case EExprKind::Identifier:
				{
					const auto& Id = static_cast<const FIdentifierExpr&>(Expr);
					if (ForbiddenNames.count(Id.Name) != 0)
					{
						OutName = Id.Name;
						return true;
					}
					return false;
				}
			case EExprKind::MemberAccess:
				{
					const auto& MA = static_cast<const FMemberAccessExpr&>(Expr);
					if (MA.Object && MA.Object->Kind == EExprKind::This && ForbiddenNames.count(MA.Member) != 0)
					{
						OutName = MA.Member;
						return true;
					}
					return MA.Object && ExprReferencesAnyFieldName(*MA.Object, ForbiddenNames, OutName);
				}
			case EExprKind::Unary:
				{
					const auto& U = static_cast<const FUnaryExpr&>(Expr);
					return U.Operand && ExprReferencesAnyFieldName(*U.Operand, ForbiddenNames, OutName);
				}
			case EExprKind::Binary:
				{
					const auto& B = static_cast<const FBinaryExpr&>(Expr);
					return (B.Left && ExprReferencesAnyFieldName(*B.Left, ForbiddenNames, OutName)) ||
					    (B.Right && ExprReferencesAnyFieldName(*B.Right, ForbiddenNames, OutName));
				}
			case EExprKind::Conditional:
				{
					const auto& T = static_cast<const FConditionalExpr&>(Expr);
					return (T.Condition && ExprReferencesAnyFieldName(*T.Condition, ForbiddenNames, OutName)) ||
					    (T.ThenExpr && ExprReferencesAnyFieldName(*T.ThenExpr, ForbiddenNames, OutName)) ||
					    (T.ElseExpr && ExprReferencesAnyFieldName(*T.ElseExpr, ForbiddenNames, OutName));
				}
			case EExprKind::Call:
				{
					const auto& C = static_cast<const FCallExpr&>(Expr);
					if (C.CalleeExpr && ExprReferencesAnyFieldName(*C.CalleeExpr, ForbiddenNames, OutName))
					{
						return true;
					}
					for (const FExpr* Arg : C.GetArguments())
					{
						if (Arg && ExprReferencesAnyFieldName(*Arg, ForbiddenNames, OutName))
						{
							return true;
						}
					}
					for (const auto& Entry : C.DesignatedEntries)
					{
						if (Entry.Value && ExprReferencesAnyFieldName(*Entry.Value, ForbiddenNames, OutName))
						{
							return true;
						}
					}
					return false;
				}
			case EExprKind::MethodCall:
				{
					const auto& MC = static_cast<const FMethodCallExpr&>(Expr);
					if (MC.Object && ExprReferencesAnyFieldName(*MC.Object, ForbiddenNames, OutName))
					{
						return true;
					}
					for (const FExpr* Arg : MC.GetArguments())
					{
						if (Arg && ExprReferencesAnyFieldName(*Arg, ForbiddenNames, OutName))
						{
							return true;
						}
					}
					return false;
				}
			case EExprKind::IndexAccess:
				{
					const auto& IA = static_cast<const FIndexAccessExpr&>(Expr);
					return (IA.Object && ExprReferencesAnyFieldName(*IA.Object, ForbiddenNames, OutName)) ||
					    (IA.Index && ExprReferencesAnyFieldName(*IA.Index, ForbiddenNames, OutName));
				}
			case EExprKind::ArrayInit:
				{
					const auto& AI = static_cast<const FArrayInitExpr&>(Expr);
					for (const auto& Elem : AI.Elements)
					{
						if (Elem && ExprReferencesAnyFieldName(*Elem, ForbiddenNames, OutName))
						{
							return true;
						}
					}
					for (const auto& Entry : AI.DesignatedEntries)
					{
						if (Entry.Value && ExprReferencesAnyFieldName(*Entry.Value, ForbiddenNames, OutName))
						{
							return true;
						}
					}
					return false;
				}
			case EExprKind::Ref:
				{
					const auto& R = static_cast<const FRefExpr&>(Expr);
					return R.Operand && ExprReferencesAnyFieldName(*R.Operand, ForbiddenNames, OutName);
				}
			default:
				return false;
			}
		}

		bool IsBareArrayInitExpr(const FExpr* Expr)
		{
			return Expr && Expr->Kind == EExprKind::ArrayInit &&
			    static_cast<const FArrayInitExpr*>(Expr)->TypeName.empty();
		}

		std::string StripArgQualifiersForCTAD(std::string Type)
		{
			Type.assign(Runtime::StripReferenceTypeName(Type));
			Type.assign(Runtime::StripAllConstQualifiers(Type));
			return Type;
		}
	}

	bool VeroScriptCompiler::IsScalarInitializableTypeName(const std::string& TypeName) const
	{
		const std::string Bare(Runtime::StripAllConstQualifiers(
		    NormalizeTypeAlias(SubstituteTypeName(TypeName))));
		return Bare == "bool" || Bare == "char" || Bare == "unsigned char" ||
		    Bare == "short" || Bare == "unsigned short" ||
		    Bare == "int" || Bare == "unsigned int" ||
		    Bare == "long" || Bare == "unsigned long" ||
		    Bare == "int64" || Bare == "uint64" ||
		    Bare == "float" || Bare == "double" ||
		    Bare == "string" || Bare == "wstring" ||
		    IsEnumTypeName(Bare);
	}

	bool VeroScriptCompiler::CheckListNarrowingConversion(
	    const std::string& TargetTypeName,
	    const std::string& SourceTypeName,
	    const FExpr* SourceExpr,
	    const FSourceLocation& Location,
	    const bool bReportErrors) const
	{
		const std::string Target(Runtime::StripAllConstQualifiers(
		    NormalizeTypeAlias(SubstituteTypeName(TargetTypeName))));
		const std::string Source(Runtime::StripAllConstQualifiers(
		    NormalizeTypeAlias(SubstituteTypeName(SourceTypeName))));
		if (Target.empty() || Source.empty() || Target == Source)
		{
			return true;
		}

		const FIntTypeRange TargetInt = ClassifyIntType(Target);
		const FIntTypeRange SourceInt = ClassifyIntType(Source);
		const bool bTargetFloat = IsFloatType(Target);
		const bool bSourceFloat = IsFloatType(Source);

		const auto ReportNarrowing = [&]() -> bool
		{
			if (bReportErrors)
			{
				ReportError(
				    "narrowing conversion from '" + Source + "' to '" + Target + "' is not allowed in list-initialization",
				    Location);
			}
			return false;
		};

		// Evaluate compile-time constant if available.
		bool bHasIntConst = false;
		bool bIntConstSigned = false;
		std::int64_t IntConstSigned = 0;
		std::uint64_t IntConstUnsigned = 0;
		bool bHasFloatConst = false;
		double FloatConstVal = 0.0;

		if (SourceExpr)
		{
			FBytecodeConstant Const;
			if (const_cast<VeroScriptCompiler*>(this)->TryCompileDefaultConstant(*SourceExpr, Const))
			{
				switch (Const.Kind)
				{
				case EConstantKind::I8:
					bHasIntConst = true; bIntConstSigned = true; IntConstSigned = Const.I8; break;
				case EConstantKind::I16:
					bHasIntConst = true; bIntConstSigned = true; IntConstSigned = Const.I16; break;
				case EConstantKind::I32:
					bHasIntConst = true; bIntConstSigned = true; IntConstSigned = Const.I32; break;
				case EConstantKind::I64:
					bHasIntConst = true; bIntConstSigned = true; IntConstSigned = Const.I64; break;
				case EConstantKind::U8:
					bHasIntConst = true; bIntConstSigned = false; IntConstUnsigned = Const.U8; break;
				case EConstantKind::U16:
					bHasIntConst = true; bIntConstSigned = false; IntConstUnsigned = Const.U16; break;
				case EConstantKind::U32:
					bHasIntConst = true; bIntConstSigned = false; IntConstUnsigned = Const.U32; break;
				case EConstantKind::U64:
					bHasIntConst = true; bIntConstSigned = false; IntConstUnsigned = Const.U64; break;
				case EConstantKind::F32:
					bHasFloatConst = true; FloatConstVal = Const.F32; break;
				case EConstantKind::F64:
					bHasFloatConst = true; FloatConstVal = Const.F64; break;
				default:
					break;
				}
			}
			else
			{
				const FTemplateEvaluationResult Eval = const_cast<VeroScriptCompiler*>(this)->EvaluateTemplateExpression(
				    *SourceExpr, CurrentModulePath, ActiveTypeSubst, CurrentNamespacePrefix, false);
				if (Eval.Succeeded() && !Eval.Value.Type.bBoolean && !Eval.Value.Type.bEnum)
				{
					if (!Eval.Value.Type.bUnsigned)
					{
						bHasIntConst = true;
						bIntConstSigned = true;
						IntConstSigned = static_cast<std::int64_t>(Eval.Value.Bits);
					}
					else
					{
						bHasIntConst = true;
						bIntConstSigned = false;
						IntConstUnsigned = Eval.Value.Bits;
					}
				}
			}
		}

		// Float -> Integer: ALWAYS narrowing (even 3.0).
		if (bSourceFloat && TargetInt.bValid)
		{
			return ReportNarrowing();
		}

		// Double -> Float: narrowing unless finite constant round-trips exactly.
		if (Source == "double" && Target == "float")
		{
			if (bHasFloatConst && std::isfinite(FloatConstVal) &&
			    static_cast<double>(static_cast<float>(FloatConstVal)) == FloatConstVal)
			{
				return true;
			}
			return ReportNarrowing();
		}

		// Integer -> Float: check lossless range, else require exact constant round-trip.
		if (SourceInt.bValid && bTargetFloat)
		{
			const bool bTargetDouble = (Target == "double");
			if ((bTargetDouble && SourceInt.Bits <= 32) || (!bTargetDouble && SourceInt.Bits <= 16))
			{
				return true;
			}
			if (bHasIntConst && IntExactRoundTripToFloat(bIntConstSigned, IntConstSigned, IntConstUnsigned, bTargetDouble))
			{
				return true;
			}
			return ReportNarrowing();
		}

		// Integer -> Integer: check range inclusion, else require in-range constant.
		if (SourceInt.bValid && TargetInt.bValid)
		{
			const bool bAlwaysFits =
			    (SourceInt.bSigned == TargetInt.bSigned && SourceInt.Bits <= TargetInt.Bits) ||
			    (!SourceInt.bSigned && TargetInt.bSigned && SourceInt.Bits < TargetInt.Bits);
			if (bAlwaysFits)
			{
				return true;
			}
			if (bHasIntConst && IntFitsInRange(bIntConstSigned, IntConstSigned, IntConstUnsigned, TargetInt))
			{
				return true;
			}
			return ReportNarrowing();
		}

		// Numeric -> bool in list-init is narrowing.
		if (Target == "bool" && (SourceInt.bValid || bSourceFloat))
		{
			return ReportNarrowing();
		}

		return true;
	}

	bool VeroScriptCompiler::CompileScalarTypeConstruction(
	    const std::string& TargetTypeName,
	    const std::vector<const FExpr*>& Args,
	    const bool bIsBraceInit,
	    FEmitter& Emitter,
	    const FSourceLocation& Location)
	{
		const std::string EffectiveTarget(Runtime::StripAllConstQualifiers(
		    NormalizeTypeAlias(SubstituteTypeName(TargetTypeName))));
		if (Args.size() > 1)
		{
			ReportError(
			    "direct initialization of '" + DisplayTypeName(EffectiveTarget) + "' accepts at most one argument",
			    Location);
			return false;
		}
		if (Args.empty())
		{
			return EmitDefaultInitializedValue(Emitter, EffectiveTarget, Location);
		}
		const FExpr* Arg = Args.front();
		if (!Arg)
		{
			ReportError("missing scalar initializer argument", Location);
			return false;
		}
		if (IsBareArrayInitExpr(Arg))
		{
			ReportError(
			    "cannot initialize scalar '" + DisplayTypeName(EffectiveTarget) + "' from nested braced-init-list",
			    Arg->Location);
			return false;
		}
		const std::string PreviousExpected = ExpressionExpectedType;
		ExpressionExpectedType = EffectiveTarget;
		const bool bCompiled = CompileExpression(*Arg);
		ExpressionExpectedType = PreviousExpected;
		if (!bCompiled)
		{
			return false;
		}
		std::string SourceType;
		if (!TryResolveExprTypeName(*Arg, SourceType))
		{
			ReportErrorId(
			    "diag.cannot_convert_expression_of_unknown_type_to",
			    Arg->Location.Line > 0 ? Arg->Location : Location,
			    {DisplayTypeName(EffectiveTarget)});
			return false;
		}
		if (bIsBraceInit)
		{
			if (!CheckListNarrowingConversion(
			        EffectiveTarget,
			        SourceType,
			        Arg,
			        Arg->Location.Line > 0 ? Arg->Location : Location,
			        true))
			{
				return false;
			}
		}
		return EmitValueCoercionBetweenTypes(
		    Emitter,
		    EffectiveTarget,
		    NormalizeTypeAlias(SourceType),
		    Arg->Location.Line > 0 ? Arg->Location : Location,
		    true,
		    IsConstAssignTarget(*Arg));
	}

	bool VeroScriptCompiler::TryGetAggregateStructInfo(
	    const std::string& TypeLinkageName,
	    FAggregateStructInfo& OutInfo,
	    const bool bForDesignated,
	    const FSourceLocation& Location) const
	{
		OutInfo = {};
		if (!ActiveProgram || TypeLinkageName.empty())
		{
			return false;
		}
		const std::string BareLinkage(Runtime::StripAllConstQualifiers(TypeLinkageName));
		const std::string TemplateBase = GenericTemplateBaseLinkage(BareLinkage);
		const std::string LookupName = TemplateBase.empty() ? BareLinkage : TemplateBase;
		const std::size_t WantedArity = TypeParamArityFromLinkage(BareLinkage);

		const FStructDecl* FoundDecl = nullptr;
		bool bFromBuiltins = false;
		for (const FStructDecl& StructDecl : ActiveProgram->Structs)
		{
			if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) == LookupName &&
			    TemplateParameterNames(StructDecl).size() == WantedArity)
			{
				FoundDecl = &StructDecl;
				break;
			}
		}
		if (!FoundDecl)
		{
			for (const FStructDecl& StructDecl : BuiltinStructTemplates)
			{
				if (GetSymbolLinkageName(StructDecl.ModulePath, StructDecl.bExported, StructDecl.Name) == LookupName &&
				    TemplateParameterNames(StructDecl).size() == WantedArity)
				{
					FoundDecl = &StructDecl;
					bFromBuiltins = true;
					break;
				}
			}
		}
		if (!FoundDecl)
		{
			return false;
		}
		const bool bIsBuiltinPair = bFromBuiltins && (FoundDecl->Name == "pair" || FoundDecl->Name == "std.pair");
		if (bForDesignated && bIsBuiltinPair)
		{
			return false;
		}
		// Other builtin templates (e.g. optional, reflection infos) are not user aggregates.
		if (bFromBuiltins && !bIsBuiltinPair)
		{
			return false;
		}
		// Restricted script struct aggregate rules (Section 3.2(4)):
		// No user-declared constructors, no user-declared destructor, no base classes, no interfaces.
		if (!FoundDecl->Constructors.empty() ||
		    FoundDecl->Destructor != nullptr ||
		    !FoundDecl->BaseTypeName.empty() ||
		    !FoundDecl->InterfaceTypeNames.empty())
		{
			return false;
		}

		std::unordered_map<std::string, std::string> OwnerSubst;
		if (!TemplateBase.empty())
		{
			if (!TryBuildGenericOwnerSubst(BareLinkage, OwnerSubst, Location))
			{
				return false;
			}
		}

		std::vector<const FFieldDecl*> InstanceFields;
		for (const FFieldDecl& Field : FoundDecl->Fields)
		{
			if (Field.bIsStatic)
			{
				continue;
			}
			if (Field.Access != EMemberAccess::Public)
			{
				return false;
			}
			const std::string SubstFieldType = OwnerSubst.empty()
			    ? Field.TypeName
			    : SubstituteTypeNameWith(Field.TypeName, OwnerSubst);
			if (Runtime::IsReferenceTypeName(SubstFieldType))
			{
				return false;
			}
			InstanceFields.push_back(&Field);
		}

		OutInfo.Decl = FoundDecl;
		OutInfo.TypeLinkage = BareLinkage;
		OutInfo.DeclModulePath = FoundDecl->ModulePath;
		OutInfo.OwnerSubst = std::move(OwnerSubst);
		OutInfo.Fields = std::move(InstanceFields);
		OutInfo.bIsBuiltinPair = bIsBuiltinPair;
		return true;
	}

	bool VeroScriptCompiler::EnsureAggregateFieldDefaultHelper(
	    const std::string& TypeLinkageName,
	    const std::uint16_t TypeIndex,
	    const FAggregateStructInfo& Info,
	    const std::size_t FieldIndex,
	    const FSourceLocation& Location,
	    std::uint16_t& OutFunctionIndex)
	{
		const FFieldDecl& Field = *Info.Fields[FieldIndex];
		const std::string HelperKey = TypeLinkageName + "::$agg_default_" + Field.Name;
		const std::uint16_t Existing = FindFunctionIndex(HelperKey);
		if (Existing != static_cast<std::uint16_t>(-1))
		{
			OutFunctionIndex = Existing;
			return true;
		}

		// Reject forward references to this field or later uninitialized fields.
		if (Field.DefaultValue)
		{
			std::unordered_set<std::string> LaterFields;
			for (std::size_t J = FieldIndex; J < Info.Fields.size(); ++J)
			{
				LaterFields.insert(Info.Fields[J]->Name);
			}
			std::string BadField;
			if (ExprReferencesAnyFieldName(*Field.DefaultValue, LaterFields, BadField))
			{
				ReportError(
				    "field default initializer for '" + Field.Name + "' cannot read uninitialized field '" + BadField + "'",
				    Field.DefaultValue->Location.Line > 0 ? Field.DefaultValue->Location : Location);
				return false;
			}
		}

		const std::string RawFieldType = QualifyTypeName(
		    NormalizeTypeAlias(
		        Info.OwnerSubst.empty() ? Field.TypeName : SubstituteTypeNameWith(Field.TypeName, Info.OwnerSubst),
		        Info.DeclModulePath),
		    Info.DeclModulePath);
		const std::string FieldType = NormalizeTypeQualifiers(RawFieldType, false, Info.DeclModulePath).ValueType();

		if (!EnsureFunctionStub(HelperKey, FieldType, 0, true, TypeIndex, false, Field.Location))
		{
			return false;
		}
		const std::uint16_t HelperIndex = FindFunctionIndex(HelperKey);
		if (HelperIndex == static_cast<std::uint16_t>(-1))
		{
			return false;
		}

		// Save outer compilation state.
		FBytecodeFunction* const SavedFunction = CurrentFunction;
		std::vector<FScope> SavedScopes;
		SavedScopes.swap(Scopes);
		std::vector<std::unordered_map<std::string, std::string>> SavedAliases;
		SavedAliases.swap(LocalTypeAliasScopes);
		const auto SavedSubst = ActiveTypeSubst;
		const auto SavedModule = CurrentModulePath;
		const auto SavedOwner = CurrentOwnerTypeLinkage;
		const auto SavedAccess = CurrentAccessFunctionLinkage;
		const auto SavedNamespace = CurrentNamespacePrefix;
		const auto SavedReturnType = CurrentFunctionReturnType;
		const auto SavedExpected = ExpressionExpectedType;
		const auto SavedNextLocal = NextLocalSlot;
		const auto SavedNextAssignTemp = NextAssignTempId;
		const auto SavedBraceDirect = bCurrentBraceInitIsDirect;

		CurrentFunction = &Module->Functions[HelperIndex];
		CurrentFunction->Code.clear();
		CurrentFunction->DebugLines.clear();
		CurrentFunction->LocalCount = 0;
		NextLocalSlot = 0;
		NextAssignTempId = 0;
		ActiveTypeSubst = Info.OwnerSubst;
		CurrentModulePath = Info.DeclModulePath;
		CurrentOwnerTypeLinkage = TypeLinkageName;
		CurrentAccessFunctionLinkage = TypeLinkageName + "::@initializer";
		CurrentNamespacePrefix = NamespaceFromFunctionLinkage(CurrentAccessFunctionLinkage);
		CurrentFunctionReturnType = FieldType;
		ExpressionExpectedType = FieldType;
		bCurrentBraceInitIsDirect = (Field.InitializerKind == EInitializerKind::DirectBrace);

		FEmitter HelperEmitter = MakeEmitter();
		bool bOk = false;
		if (Field.DefaultValue->Kind == EExprKind::MapInit)
		{
			bOk = CompileMapInit(FieldType, static_cast<const FMapInitExpr&>(*Field.DefaultValue), HelperEmitter, Field.Location);
		}
		else
		{
			bOk = CompileExpression(*Field.DefaultValue) &&
			    EmitValueCoercionForTarget(HelperEmitter, FieldType, *Field.DefaultValue, Field.Location);
		}
		if (bOk && NeedsPassByValueCopy(FieldType) && !CanTransferCoercedValue(*Field.DefaultValue, FieldType))
		{
			EmitValueCopy(HelperEmitter, FieldType);
		}
		if (bOk)
		{
			HelperEmitter.Emit(EOpcode::Return);
		}
		CurrentFunction->LocalCount = (std::max)(CurrentFunction->LocalCount, NextLocalSlot);

		// Restore outer compilation state.
		Scopes.swap(SavedScopes);
		LocalTypeAliasScopes.swap(SavedAliases);
		CurrentFunction = SavedFunction;
		ActiveTypeSubst = SavedSubst;
		CurrentModulePath = SavedModule;
		CurrentOwnerTypeLinkage = SavedOwner;
		CurrentAccessFunctionLinkage = SavedAccess;
		CurrentNamespacePrefix = SavedNamespace;
		CurrentFunctionReturnType = SavedReturnType;
		ExpressionExpectedType = SavedExpected;
		NextLocalSlot = SavedNextLocal;
		NextAssignTempId = SavedNextAssignTemp;
		bCurrentBraceInitIsDirect = SavedBraceDirect;

		if (!bOk)
		{
			return false;
		}
		OutFunctionIndex = HelperIndex;
		return true;
	}

	bool VeroScriptCompiler::EmitAggregateConstruction(
	    const std::string& TypeLinkageName,
	    const std::uint16_t TypeIndex,
	    const FAggregateStructInfo& Info,
	    const std::vector<const FExpr*>& PositionalArgs,
	    const std::vector<FDesignatedInitEntry>* DesignatedEntries,
	    const bool bIsBraceInit,
	    FEmitter& Emitter,
	    const FSourceLocation& Location)
	{
		std::vector<const FExpr*> FieldExprs(Info.Fields.size(), nullptr);
		if (DesignatedEntries != nullptr)
		{
			int LastIndex = -1;
			for (const FDesignatedInitEntry& Entry : *DesignatedEntries)
			{
				int FoundIndex = -1;
				for (std::size_t I = 0; I < Info.Fields.size(); ++I)
				{
					if (Info.Fields[I]->Name == Entry.FieldName)
					{
						FoundIndex = static_cast<int>(I);
						break;
					}
				}
				if (FoundIndex < 0)
				{
					// Provide specific diagnostic if it's a static field, private field, or method.
					const FSourceLocation ErrLoc = Entry.FieldLocation.Line > 0 ? Entry.FieldLocation : Location;
					if (Info.Decl)
					{
						for (const FFieldDecl& F : Info.Decl->Fields)
						{
							if (F.Name == Entry.FieldName && F.bIsStatic)
							{
								ReportError("designated initializer cannot target static field '" + Entry.FieldName + "'", ErrLoc);
								return false;
							}
						}
						for (const FMethodDecl& M : Info.Decl->Methods)
						{
							if (M.Name == Entry.FieldName)
							{
								ReportError("designated initializer cannot target method '" + Entry.FieldName + "'", ErrLoc);
								return false;
							}
						}
					}
					ReportError("unknown field '" + Entry.FieldName + "' in designated initializer", ErrLoc);
					return false;
				}
				if (FoundIndex == LastIndex)
				{
					ReportError(
					    "duplicate designated initializer for field '" + Entry.FieldName + "'",
					    Entry.FieldLocation.Line > 0 ? Entry.FieldLocation : Location);
					return false;
				}
				if (FoundIndex < LastIndex)
				{
					ReportError(
					    "designated initializer for field '" + Entry.FieldName + "' is out of declaration order",
					    Entry.FieldLocation.Line > 0 ? Entry.FieldLocation : Location);
					return false;
				}
				LastIndex = FoundIndex;
				FieldExprs[static_cast<std::size_t>(FoundIndex)] = Entry.Value.get();
			}
		}
		else
		{
			if (PositionalArgs.size() > Info.Fields.size())
			{
				ReportError(
				    "too many initializers for aggregate struct '" + DisplayTypeName(TypeLinkageName) + "'",
				    Location);
				return false;
			}
			for (std::size_t I = 0; I < PositionalArgs.size(); ++I)
			{
				FieldExprs[I] = PositionalArgs[I];
			}
		}

		// Keep the partially initialized struct on the operand stack so exception
		// unwinding destroys completed fields in reverse order if a later field throws.
		Emitter.EmitU16Operand(EOpcode::NewUninitializedObject, TypeIndex);

		const auto& BoundFields = Module->Types[TypeIndex].Fields;
		for (std::size_t I = 0; I < Info.Fields.size(); ++I)
		{
			const FFieldDecl& Field = *Info.Fields[I];
			const std::string RawFieldType = QualifyTypeName(
			    NormalizeTypeAlias(
			        Info.OwnerSubst.empty() ? Field.TypeName : SubstituteTypeNameWith(Field.TypeName, Info.OwnerSubst),
			        Info.DeclModulePath),
			    Info.DeclModulePath);
			const std::string FieldType = NormalizeTypeQualifiers(RawFieldType, false, Info.DeclModulePath).ValueType();

			Emitter.Emit(EOpcode::Dup);
			if (const FExpr* ExplicitExpr = FieldExprs[I])
			{
				const std::string PreviousExpected = ExpressionExpectedType;
				const bool PreviousBraceDirect = bCurrentBraceInitIsDirect;
				ExpressionExpectedType = FieldType;
				bCurrentBraceInitIsDirect = false;
				const bool bCompiled = CompileExpression(*ExplicitExpr);
				if (!bCompiled)
				{
					ExpressionExpectedType = PreviousExpected;
					bCurrentBraceInitIsDirect = PreviousBraceDirect;
					return false;
				}
				if (bIsBraceInit && !IsBareArrayInitExpr(ExplicitExpr))
				{
					std::string SourceType;
					if (TryResolveExprTypeName(*ExplicitExpr, SourceType))
					{
						if (!CheckListNarrowingConversion(
						        FieldType,
						        SourceType,
						        ExplicitExpr,
						        ExplicitExpr->Location.Line > 0 ? ExplicitExpr->Location : Location,
						        true))
						{
							ExpressionExpectedType = PreviousExpected;
							bCurrentBraceInitIsDirect = PreviousBraceDirect;
							return false;
						}
					}
				}
				const bool bCoerced = EmitValueCoercionForTarget(
				    Emitter, FieldType, *ExplicitExpr, ExplicitExpr->Location.Line > 0 ? ExplicitExpr->Location : Location);
				ExpressionExpectedType = PreviousExpected;
				bCurrentBraceInitIsDirect = PreviousBraceDirect;
				if (!bCoerced)
				{
					return false;
				}
				if (NeedsPassByValueCopy(FieldType) && !CanTransferCoercedValue(*ExplicitExpr, FieldType))
				{
					EmitValueCopy(Emitter, FieldType);
				}
			}
			else
			{
				// Omitted field: use declaration default if present, else default-initialize.
				const auto BoundIt = std::find_if(BoundFields.begin(), BoundFields.end(),
				    [&](const FBytecodeFieldDesc& Candidate)
				{
					return Candidate.Name == Field.Name;
				});
				if (Field.DefaultValue)
				{
					if (BoundIt != BoundFields.end() && BoundIt->bHasDefault)
					{
						const FBytecodeConstant& Value = BoundIt->DefaultValue;
						if (Value.Kind == EConstantKind::Bool)
						{
							Emitter.EmitU8Operand(EOpcode::ConstBool, Value.Bool ? 1 : 0);
						}
						else
						{
							const EOpcode Opcode =
							    (Value.Kind == EConstantKind::Str || Value.Kind == EConstantKind::WStr)
							    ? EOpcode::ConstStr
							    : (Value.Kind == EConstantKind::F32 || Value.Kind == EConstantKind::F64)
							    ? EOpcode::ConstF64
							    : EOpcode::ConstI32;
							Emitter.EmitU16Operand(Opcode, AddConstant(Value));
						}
					}
					else
					{
						std::uint16_t HelperIndex = static_cast<std::uint16_t>(-1);
						if (!EnsureAggregateFieldDefaultHelper(TypeLinkageName, TypeIndex, Info, I, Location, HelperIndex))
						{
							return false;
						}
						Emitter.Emit(EOpcode::Dup);
						Emitter.EmitCallBoundMethod(HelperIndex, 0);
					}
				}
				else if (Field.bIsConst)
				{
					ReportError(
					    "const field '" + Field.Name + "' in aggregate '" + DisplayTypeName(TypeLinkageName) + "' must be initialized",
					    Location);
					return false;
				}
				else
				{
					if (!EmitDefaultInitializedValue(Emitter, FieldType, Location))
					{
						return false;
					}
				}
			}
			Emitter.EmitU16Operand(EOpcode::StoreField, AddString(Field.Name));
			Emitter.Emit(EOpcode::Pop);
		}

		return true;
	}

	bool VeroScriptCompiler::CompileBraceListInit(
	    const std::string& TargetTypeName,
	    const FArrayInitExpr& Init,
	    const bool bDirectInit,
	    FEmitter& Emitter,
	    const FSourceLocation& Location)
	{
		const std::string EffectiveType = NormalizeTypeAlias(SubstituteTypeName(TargetTypeName));
		const std::string BareType(Runtime::StripAllConstQualifiers(EffectiveType));
		if (BareType.empty())
		{
			ReportError("braced-init-list requires a target type", Location);
			return false;
		}

		// 1. Native array T[N]
		if (Runtime::IsNativeArrayTypeName(BareType))
		{
			if (Init.bIsDesignated)
			{
				ReportError("designated initializers are not supported for native arrays", Location);
				return false;
			}
			return CompileNativeArrayInit(BareType, Init, Emitter, Location);
		}

		// 2. Containers & maps
		if (Runtime::IsDynamicArrayTypeName(BareType) || Runtime::IsSetTypeName(BareType) ||
		    Runtime::IsMultiSetTypeName(BareType) || Runtime::IsOrderedMultiSetTypeName(BareType) ||
		    Runtime::IsDequeTypeName(BareType) || Runtime::IsQueueTypeName(BareType) ||
		    Runtime::IsStackTypeName(BareType))
		{
			if (Init.bIsDesignated)
			{
				ReportError("designated initializers are not supported for container '" + DisplayTypeName(BareType) + "'", Location);
				return false;
			}
			return CompileContainerListInit(BareType, Init, Emitter, Location);
		}
		if (Runtime::IsMapTypeName(BareType) || Runtime::IsOrderedMapTypeName(BareType))
		{
			if (Init.bIsDesignated || !Init.Elements.empty())
			{
				ReportError("map initializer requires key:value entries", Location);
				return false;
			}
			Emitter.EmitU16Operand(
			    Runtime::IsOrderedMapTypeName(BareType) ? EOpcode::NewOrderedMap : EOpcode::NewMap,
			    AddString(BareType));
			return true;
		}

		// 3. Scalars & enums
		if (IsScalarInitializableTypeName(BareType))
		{
			if (Init.bIsDesignated)
			{
				ReportError("designated initializers are not supported for scalar type '" + DisplayTypeName(BareType) + "'", Location);
				return false;
			}
			std::vector<const FExpr*> Args;
			Args.reserve(Init.Elements.size());
			for (const auto& Elem : Init.Elements)
			{
				Args.push_back(Elem.get());
			}
			return CompileScalarTypeConstruction(BareType, Args, true, Emitter, Location);
		}

		// 4. Host types
		if (ActiveBindings && ActiveBindings->FindType(BareType) != nullptr)
		{
			if (Init.bIsDesignated)
			{
				ReportError("designated initializers are not supported for host type '" + DisplayTypeName(BareType) + "'", Location);
				return false;
			}
			FCallExpr HostCall(BareType, {});
			HostCall.Location = Location;
			HostCall.bIsBraceInit = true;
			HostCall.BorrowArgumentsFrom(Init.Elements);
			return CompileExpression(HostCall);
		}

		// 5. Script struct / class
		std::string ResolvedLinkage;
		std::uint16_t TypeIndex = static_cast<std::uint16_t>(-1);
		if (!EnsureStructTypeResolved(BareType, ResolvedLinkage, &TypeIndex, Location))
		{
			const std::string LookupLinkage = ResolveTypeLinkageName(BareType, CurrentModulePath);
			if (!LookupLinkage.empty() && !IsInterfaceTypeName(LookupLinkage))
			{
				TypeIndex = FindOrAddType(LookupLinkage);
				if (TypeIndex != static_cast<std::uint16_t>(-1))
				{
					ResolvedLinkage = LookupLinkage;
				}
			}
		}
		if (ResolvedLinkage.empty() || TypeIndex == static_cast<std::uint16_t>(-1))
		{
			if (!bHasError)
			{
				ReportError("brace list initializer is not supported for " + DisplayTypeName(BareType), Location);
			}
			return false;
		}
		if (IsInterfaceTypeName(ResolvedLinkage))
		{
			ReportError("cannot construct interface type: " + DisplayTypeName(BareType), Location);
			return false;
		}

		// Designated initializer: must be an eligible script struct aggregate (not builtin pair).
		if (Init.bIsDesignated)
		{
			FAggregateStructInfo AggInfo;
			if (!TryGetAggregateStructInfo(ResolvedLinkage, AggInfo, true, Location))
			{
				ReportError(
				    "designated initializers require a qualifying aggregate struct: " + DisplayTypeName(BareType),
				    Location);
				return false;
			}
			return EmitAggregateConstruction(
			    ResolvedLinkage, TypeIndex, AggInfo, {}, &Init.DesignatedEntries, true, Emitter, Location);
		}

		std::vector<const FExpr*> PositionalArgs;
		PositionalArgs.reserve(Init.Elements.size());
		for (const auto& Elem : Init.Elements)
		{
			PositionalArgs.push_back(Elem.get());
		}

		// Single-argument same-type copy when no user constructors exist.
		if (PositionalArgs.size() == 1 && PositionalArgs[0] && PositionalArgs[0]->Kind != EExprKind::Ref &&
		    !TypeHasUserConstructors(ResolvedLinkage))
		{
			std::string SingleArgType;
			if (TryResolveExprTypeName(*PositionalArgs[0], SingleArgType) &&
			    CanonicalTypeNameForCoercion(SingleArgType) == CanonicalTypeNameForCoercion(ResolvedLinkage))
			{
				if (!CompileExpression(*PositionalArgs[0]))
				{
					return false;
				}
				if (NeedsPassByValueCopy(ResolvedLinkage) && !CanTransferCoercedValue(*PositionalArgs[0], ResolvedLinkage))
				{
					EmitValueCopy(Emitter, ResolvedLinkage);
				}
				return true;
			}
		}

		// User-defined constructors (struct or class).
		if (TypeHasUserConstructors(ResolvedLinkage))
		{
			std::vector<std::string> CtorArgTypes;
			CtorArgTypes.reserve(PositionalArgs.size());
			for (const FExpr* ArgExpr : PositionalArgs)
			{
				if (!ArgExpr)
				{
					CtorArgTypes.emplace_back();
					continue;
				}
				std::string ArgType;
				const std::string PreviousExpected = ExpressionExpectedType;
				ExpressionExpectedType.clear();
				const bool bResolved = TryResolveExprTypeName(*ArgExpr, ArgType);
				const std::string Encoded = bResolved ? EncodeOperatorArgType(*ArgExpr) : std::string{};
				ExpressionExpectedType = PreviousExpected;
				CtorArgTypes.push_back(Encoded);
			}

			const FConstructorDecl* MatchingCtor = nullptr;
			std::string CtorKey;
			if (!ResolveConstructorForCall(
			        ResolvedLinkage,
			        CtorArgTypes,
			        MatchingCtor,
			        CtorKey,
			        Location,
			        true,
			        nullptr,
			        bDirectInit,
			        true,
			        !bDirectInit) ||
			    !MatchingCtor)
			{
				return false;
			}
			std::uint16_t CtorIndex = FindFunctionIndex(CtorKey);
			if (CtorIndex == static_cast<std::uint16_t>(-1) &&
			    EnsureFunctionStub(CtorKey, "void", static_cast<std::uint8_t>(MatchingCtor->Parameters.size()),
			        true, TypeIndex, false, Location))
			{
				CtorIndex = FindFunctionIndex(CtorKey);
			}
			if (CtorIndex == static_cast<std::uint16_t>(-1))
			{
				ReportErrorId("diag.no_matching_constructor_for_type", Location, {DisplayTypeName(BareType)});
				return false;
			}
			std::unordered_map<std::string, std::string> OwnerSubst;
			if (!TryBuildGenericOwnerSubst(ResolvedLinkage, OwnerSubst, Location))
			{
				ReportError("failed to resolve type arguments for constructor: " + DisplayTypeName(BareType), Location);
				return false;
			}
			if (!RequireConcreteType(ResolvedLinkage, Location))
			{
				return false;
			}

			Emitter.EmitU16Operand(EOpcode::NewUninitializedObject, TypeIndex);
			const std::uint16_t CtorTemp = Module->Types[TypeIndex].Kind == EScriptObjectKind::Class
			    ? static_cast<std::uint16_t>(-1)
			    : AllocateAssignTemp();
			Emitter.Emit(EOpcode::Dup);
			if (CtorTemp != static_cast<std::uint16_t>(-1))
			{
				Emitter.EmitU16Operand(EOpcode::StoreLocal, CtorTemp);
			}
			const bool bCtorVariadic = IsVariadicParamList(MatchingCtor->Parameters);
			const std::size_t CtorFixedCount = FixedParamCount(MatchingCtor->Parameters);
			const std::size_t FixedArgsToEmit = bCtorVariadic
			    ? (std::min)(PositionalArgs.size(), CtorFixedCount)
			    : PositionalArgs.size();
			for (std::size_t ArgIndex = 0; ArgIndex < FixedArgsToEmit; ++ArgIndex)
			{
				const FExpr& Argument = *PositionalArgs[ArgIndex];
				const auto& Parameter = MatchingCtor->Parameters[ArgIndex];
				const std::string ParamType = OwnerSubst.empty()
				    ? SubstituteTypeName(Parameter.TypeName)
				    : SubstituteTypeNameWith(Parameter.TypeName, OwnerSubst);
				const std::string PreviousExpected = ExpressionExpectedType;
				const bool PreviousBraceDirect = bCurrentBraceInitIsDirect;
				ExpressionExpectedType = ParamType;
				bCurrentBraceInitIsDirect = false;
				const auto ParamNorm = NormalizeTypeQualifiers(
				    QualifyTypeName(NormalizeTypeAlias(ParamType, CurrentModulePath), CurrentModulePath),
				    Parameter.bIsConst, CurrentModulePath);
				const std::string BoundType = Parameter.bIsRef
				    ? (ParamNorm.bSlotConst ? "const ref " : "ref ") + ParamNorm.ValueType()
				    : ParamNorm.ValueType();
				const bool bCoerced = CompileOperatorArgument(Emitter, Argument, BoundType, Location);
				ExpressionExpectedType = PreviousExpected;
				bCurrentBraceInitIsDirect = PreviousBraceDirect;
				if (!bCoerced)
				{
					return false;
				}
			}
			if (bCtorVariadic && PositionalArgs.size() > CtorFixedCount)
			{
				if (!EmitVariadicRestArgument(Emitter, MatchingCtor->Parameters, FExprArgumentView(&PositionalArgs),
				        CtorFixedCount, ResolveOwnerModulePath(ResolvedLinkage), OwnerSubst, Location))
				{
					return false;
				}
			}
			else if (!EmitTrailingDefaultArguments(Emitter, MatchingCtor->Parameters, FixedArgsToEmit,
			        ResolveOwnerModulePath(ResolvedLinkage), OwnerSubst, Location))
			{
				return false;
			}
			Emitter.EmitCallBoundMethod(CtorIndex, static_cast<std::uint8_t>(MatchingCtor->Parameters.size()));
			Emitter.Emit(EOpcode::Pop);
			if (CtorTemp != static_cast<std::uint16_t>(-1))
			{
				Emitter.EmitU16Operand(EOpcode::TakeLocal, CtorTemp);
			}
			if (PositionalArgs.empty())
			{
				EmitReflectionScopeBinding(Emitter, TypeIndex);
			}
			return true;
		}

		// Empty brace `{}` on type without user constructors -> default construction.
		if (PositionalArgs.empty())
		{
			return EmitDefaultTypeConstruction(Emitter, ResolvedLinkage, TypeIndex, Location);
		}

		// Non-empty positional brace list on type without user constructors -> restricted struct aggregate.
		FAggregateStructInfo AggInfo;
		if (TryGetAggregateStructInfo(ResolvedLinkage, AggInfo, false, Location))
		{
			return EmitAggregateConstruction(
			    ResolvedLinkage, TypeIndex, AggInfo, PositionalArgs, nullptr, true, Emitter, Location);
		}

		ReportError(
		    "type '" + DisplayTypeName(BareType) + "' is not an aggregate and has no matching constructor",
		    Location);
		return false;
	}

	bool VeroScriptCompiler::TryDeduceClassTemplateArgs(
	    const std::string& TemplateName,
	    const std::vector<const FExpr*>& PositionalArgs,
	    const std::vector<FDesignatedInitEntry>* DesignatedEntries,
	    const bool bIsBraceInit,
	    const bool bDirectInit,
	    std::string& OutConcreteTypeName,
	    const FSourceLocation& Location,
	    const bool bReportErrors) const
	{
		(void)bIsBraceInit;
		(void)bDirectInit;
		OutConcreteTypeName.clear();
		if (!ActiveProgram || TemplateName.empty())
		{
			return false;
		}
		// Never trigger CTAD if there is an explicit `<...>` already or if an arity-0 type exists.
		if (TemplateName.find('<') != std::string::npos)
		{
			return false;
		}
		if (FindGenericStructDecl(TemplateName, CurrentModulePath, 0) != nullptr ||
		    FindGenericClassDecl(TemplateName, CurrentModulePath, 0) != nullptr)
		{
			return false;
		}

		// Helper to unify a pattern type against a concrete argument type.
		std::function<bool(
		    const std::string&,
		    const std::string&,
		    const std::unordered_set<std::string>&,
		    const std::unordered_set<std::string>&,
		    std::unordered_map<std::string, std::string>&,
		    const std::string&)>
		    UnifyPattern = [&](
		                       const std::string& RawPattern,
		                       const std::string& RawArgType,
		                       const std::unordered_set<std::string>& OwnerTypeParams,
		                       const std::unordered_set<std::string>& OwnerValueParams,
		                       std::unordered_map<std::string, std::string>& Bindings,
		                       const std::string& DeclModule) -> bool
		{
			std::string Pattern = StripArgQualifiersForCTAD(RawPattern);
			std::string ArgType = StripArgQualifiersForCTAD(RawArgType);
			if (Pattern.empty() || ArgType.empty() || ArgType == "nullptr" || ArgType == "void")
			{
				return false;
			}
			if (OwnerTypeParams.count(Pattern) != 0)
			{
				const std::string CanonArg = CanonicalTypeNameForCoercion(NormalizeTypeAlias(ArgType, CurrentModulePath));
				const auto Existing = Bindings.find(Pattern);
				if (Existing != Bindings.end())
				{
					return CanonicalTypeNameForCoercion(Existing->second) == CanonArg;
				}
				Bindings.emplace(Pattern, ArgType);
				return true;
			}
			// Native array pattern `Elem[N]`
			if (Runtime::IsNativeArrayTypeName(Pattern))
			{
				if (!Runtime::IsNativeArrayTypeName(ArgType))
				{
					return false;
				}
				const auto OpenP = Pattern.find('[');
				const auto CloseP = Pattern.rfind(']');
				std::string ArgElem;
				std::uint32_t ArgLen = 0;
				if (OpenP == std::string::npos || CloseP == std::string::npos || CloseP <= OpenP + 1 ||
				    !Runtime::ParseNativeArrayType(ArgType, ArgElem, ArgLen))
				{
					return false;
				}
				const std::string PatElem = Pattern.substr(0, OpenP);
				const std::string PatLen = Pattern.substr(OpenP + 1, CloseP - OpenP - 1);
				if (OwnerValueParams.count(PatLen) != 0)
				{
					const std::string LenStr = std::to_string(ArgLen);
					const auto Existing = Bindings.find(PatLen);
					if (Existing != Bindings.end() && Existing->second != LenStr)
					{
						return false;
					}
					Bindings.emplace(PatLen, LenStr);
				}
				return UnifyPattern(PatElem, ArgElem, OwnerTypeParams, OwnerValueParams, Bindings, DeclModule);
			}
			// Generic application `Base<P1, P2, ...>`
			std::string PatBase;
			std::vector<std::string> PatArgs;
			if (SplitUserGenericTypeApp(Pattern, PatBase, PatArgs))
			{
				std::string ArgBase;
				std::vector<std::string> ArgArgs;
				if (!SplitUserGenericTypeApp(ArgType, ArgBase, ArgArgs))
				{
					// Try demangling internal generic name if needed.
					const std::string ArgTemplateBase = GenericTemplateBaseLinkage(ArgType);
					if (ArgTemplateBase.empty())
					{
						return false;
					}
					std::unordered_map<std::string, std::string> ArgSubst;
					if (!TryBuildGenericOwnerSubst(ArgType, ArgSubst, Location))
					{
						return false;
					}
					const std::string PatLinkage = ResolveTypeLinkageName(PatBase, DeclModule, PatArgs.size());
					if (PatLinkage != ArgTemplateBase)
					{
						return false;
					}
					// Match using template parameter order of the target template.
					const FStructDecl* SD = FindGenericStructDecl(PatBase, DeclModule, PatArgs.size());
					const FClassDecl* CD = SD ? nullptr : FindGenericClassDecl(PatBase, DeclModule, PatArgs.size());
					const std::vector<std::string> Names = SD ? TemplateParameterNames(*SD) : (CD ? TemplateParameterNames(*CD) : std::vector<std::string>{});
					if (Names.size() != PatArgs.size())
					{
						return false;
					}
					for (std::size_t I = 0; I < PatArgs.size(); ++I)
					{
						const auto It = ArgSubst.find(Names[I]);
						if (It == ArgSubst.end())
						{
							return false;
						}
						if (!UnifyPattern(PatArgs[I], It->second, OwnerTypeParams, OwnerValueParams, Bindings, DeclModule))
						{
							return false;
						}
					}
					return true;
				}
				if (PatArgs.size() != ArgArgs.size())
				{
					return false;
				}
				const std::string PatLink = ResolveTypeLinkageName(PatBase, DeclModule, PatArgs.size());
				const std::string ArgLink = ResolveTypeLinkageName(ArgBase, CurrentModulePath, ArgArgs.size());
				if (PatBase != ArgBase && (PatLink.empty() || PatLink != ArgLink))
				{
					return false;
				}
				for (std::size_t I = 0; I < PatArgs.size(); ++I)
				{
					if (!UnifyPattern(PatArgs[I], ArgArgs[I], OwnerTypeParams, OwnerValueParams, Bindings, DeclModule))
					{
						return false;
					}
				}
				return true;
			}
			// Concrete pattern (doesn't mention any owner template param): accept (conversion checked later).
			return true;
		};

		// Collect candidate generic structs & classes matching TemplateName.
		struct FTemplateCandidate
		{
			const FStructDecl* StructDecl = nullptr;
			const FClassDecl* ClassDecl = nullptr;
			std::string DeclLinkage;
			std::string DeclModulePath;
			bool bIsBuiltin = false;
			bool bIsBuiltinPair = false;
		};
		std::vector<FTemplateCandidate> Templates;

		const auto MatchesLookupName = [&](const std::string& DeclName, const std::string& DeclModule, const bool bExported) -> bool
		{
			if (!CanAccessSymbol(DeclModule, bExported, CurrentModulePath))
			{
				return false;
			}
			if (DeclName == TemplateName)
			{
				return true;
			}
			for (const std::string& Candidate : BuildLexicalNamespaceLookupNames(TemplateName))
			{
				if (DeclName == Candidate)
				{
					return true;
				}
			}
			for (const std::string& Candidate : BuildUsingNamespaceLookupNames(TemplateName, CurrentModulePath))
			{
				if (DeclName == Candidate)
				{
					return true;
				}
			}
			return false;
		};

		for (const FStructDecl& SD : ActiveProgram->Structs)
		{
			if (!TemplateParameterNames(SD).empty() && MatchesLookupName(SD.Name, SD.ModulePath, SD.bExported))
			{
				Templates.push_back({&SD, nullptr, GetSymbolLinkageName(SD.ModulePath, SD.bExported, SD.Name), SD.ModulePath, false, false});
			}
		}
		for (const FClassDecl& CD : ActiveProgram->Classes)
		{
			if (!TemplateParameterNames(CD).empty() && MatchesLookupName(CD.Name, CD.ModulePath, CD.bExported))
			{
				Templates.push_back({nullptr, &CD, GetSymbolLinkageName(CD.ModulePath, CD.bExported, CD.Name), CD.ModulePath, false, false});
			}
		}
		// Soft builtin `pair` / `std.pair` (only if no user template matched or explicit `std.pair`).
		if (TemplateName == "pair" || TemplateName == "std.pair")
		{
			const bool bExplicitStd = (TemplateName == "std.pair");
			if (bExplicitStd || Templates.empty())
			{
				for (const FStructDecl& SD : BuiltinStructTemplates)
				{
					if ((bExplicitStd && (SD.Name == "pair" || SD.Name == "std.pair")) ||
					    (!bExplicitStd && SD.Name == "pair"))
					{
						Templates.push_back({&SD, nullptr, GetSymbolLinkageName(SD.ModulePath, SD.bExported, SD.Name), SD.ModulePath, true, true});
						break;
					}
				}
			}
		}

		if (Templates.empty())
		{
			return false;
		}

		std::vector<std::string> DeducedInstances;
		const auto AddDeduced = [&](const std::string& Mangled)
		{
			if (std::find(DeducedInstances.begin(), DeducedInstances.end(), Mangled) == DeducedInstances.end())
			{
				DeducedInstances.push_back(Mangled);
			}
		};

		for (const FTemplateCandidate& Cand : Templates)
		{
			const std::vector<std::string> ParamNames = Cand.StructDecl
			    ? TemplateParameterNames(*Cand.StructDecl)
			    : TemplateParameterNames(*Cand.ClassDecl);
			const auto& TemplateParams = Cand.StructDecl ? Cand.StructDecl->TemplateParameters : Cand.ClassDecl->TemplateParameters;
			const auto& LegacyDefaults = Cand.StructDecl ? Cand.StructDecl->TypeParamDefaults : Cand.ClassDecl->TypeParamDefaults;

			const auto& TemplateParamVec = TemplateParams.GetParameters();
			std::unordered_set<std::string> OwnerTypeParams;
			std::unordered_set<std::string> OwnerValueParams;
			for (std::size_t I = 0; I < ParamNames.size(); ++I)
			{
				if (I < TemplateParamVec.size() && TemplateParamVec[I].Kind == ETemplateParameterKind::Value)
				{
					OwnerValueParams.insert(ParamNames[I]);
				}
				else
				{
					OwnerTypeParams.insert(ParamNames[I]);
				}
			}

			// Same-type copy deduction: `Box(existingBox)` -> `Box<int>` (no double wrapping).
			if (DesignatedEntries == nullptr && PositionalArgs.size() == 1 && PositionalArgs[0])
			{
				std::string SingleType;
				if (TryResolveExprTypeName(*PositionalArgs[0], SingleType))
				{
					const std::string BareSingle = StripArgQualifiersForCTAD(SingleType);
					const std::string SingleBase = GenericTemplateBaseLinkage(BareSingle);
					if (!SingleBase.empty() && SingleBase == Cand.DeclLinkage &&
					    TypeParamArityFromLinkage(BareSingle) == ParamNames.size())
					{
						AddDeduced(BareSingle);
						continue;
					}
				}
			}

			const auto CompleteBindings = [&](std::unordered_map<std::string, std::string>& Bindings, std::vector<std::string>& OutArgs) -> bool
			{
				OutArgs.clear();
				OutArgs.reserve(ParamNames.size());
				for (std::size_t I = 0; I < ParamNames.size(); ++I)
				{
					const auto It = Bindings.find(ParamNames[I]);
					if (It != Bindings.end() && !It->second.empty())
					{
						OutArgs.push_back(It->second);
						continue;
					}
					// Try default template argument.
					std::string DefaultArg;
					if (I < TemplateParamVec.size() && TemplateParamVec[I].HasDefault())
					{
						DefaultArg = TemplateParamVec[I].Kind == ETemplateParameterKind::Type
						    ? TemplateParamVec[I].DefaultTypeName
						    : TemplateParamVec[I].DefaultSource;
					}
					else if (I < LegacyDefaults.size() && !LegacyDefaults[I].empty())
					{
						DefaultArg = LegacyDefaults[I];
					}
					if (DefaultArg.empty())
					{
						return false;
					}
					const std::string SubstDefault = SubstituteTypeNameWith(DefaultArg, Bindings);
					Bindings.emplace(ParamNames[I], SubstDefault);
					OutArgs.push_back(SubstDefault);
				}
				return true;
			};

			const auto& Ctors = Cand.StructDecl ? Cand.StructDecl->Constructors : Cand.ClassDecl->Constructors;
			if (!Ctors.empty())
			{
				if (DesignatedEntries != nullptr)
				{
					// Types with user constructors do not support designated initializers.
					continue;
				}
				for (const FConstructorDecl& Ctor : Ctors)
				{
					if (!ParamsAcceptArgCount(Ctor.Parameters, PositionalArgs.size()))
					{
						continue;
					}
					// Exclude constructor-own template parameters from owner deduction set.
					std::unordered_set<std::string> CtorOwnParams;
					for (const auto& P : Ctor.TemplateParameters.GetParameters())
					{
						CtorOwnParams.insert(P.Name);
					}
					for (const auto& P : Ctor.TypeParams)
					{
						CtorOwnParams.insert(P);
					}
					std::unordered_set<std::string> EffTypeParams = OwnerTypeParams;
					std::unordered_set<std::string> EffValueParams = OwnerValueParams;
					for (const auto& Own : CtorOwnParams)
					{
						EffTypeParams.erase(Own);
						EffValueParams.erase(Own);
					}

					std::unordered_map<std::string, std::string> Bindings;
					bool bOk = true;
					const std::size_t FixedCount = FixedParamCount(Ctor.Parameters);
					for (std::size_t I = 0; I < PositionalArgs.size(); ++I)
					{
						const FExpr* Arg = PositionalArgs[I];
						if (!Arg || IsBareArrayInitExpr(Arg))
						{
							// Bare list cannot deduce template parameters.
							continue;
						}
						std::string ArgType;
						if (!TryResolveExprTypeName(*Arg, ArgType) || ArgType.empty())
						{
							bOk = false;
							break;
						}
						const std::string& ParamPat = (I < FixedCount)
						    ? Ctor.Parameters[I].TypeName
						    : Ctor.Parameters.back().TypeName;
						if (!UnifyPattern(ParamPat, ArgType, EffTypeParams, EffValueParams, Bindings, Cand.DeclModulePath))
						{
							bOk = false;
							break;
						}
					}
					if (!bOk)
					{
						continue;
					}
					std::vector<std::string> FinalArgs;
					if (!CompleteBindings(Bindings, FinalArgs))
					{
						continue;
					}
					const std::string Mangled = MangleGenericInstanceName(Cand.DeclLinkage, FinalArgs);
					AddDeduced(Mangled);
				}
			}
			else if (Cand.StructDecl &&
			    Cand.StructDecl->Destructor == nullptr &&
			    Cand.StructDecl->BaseTypeName.empty() &&
			    Cand.StructDecl->InterfaceTypeNames.empty())
			{
				// Generic aggregate CTAD (including builtin pair<T,U>!).
				if (DesignatedEntries != nullptr && Cand.bIsBuiltinPair)
				{
					continue;
				}
				std::vector<const FFieldDecl*> InstanceFields;
				bool bAllPublic = true;
				for (const FFieldDecl& Field : Cand.StructDecl->Fields)
				{
					if (Field.bIsStatic) continue;
					if (Field.Access != EMemberAccess::Public || Runtime::IsReferenceTypeName(Field.TypeName))
					{
						bAllPublic = false;
						break;
					}
					InstanceFields.push_back(&Field);
				}
				if (!bAllPublic)
				{
					continue;
				}

				std::unordered_map<std::string, std::string> Bindings;
				bool bOk = true;
				if (DesignatedEntries != nullptr)
				{
					int LastIdx = -1;
					for (const FDesignatedInitEntry& Entry : *DesignatedEntries)
					{
						int FoundIdx = -1;
						for (std::size_t I = 0; I < InstanceFields.size(); ++I)
						{
							if (InstanceFields[I]->Name == Entry.FieldName)
							{
								FoundIdx = static_cast<int>(I);
								break;
							}
						}
						if (FoundIdx < 0 || FoundIdx <= LastIdx)
						{
							bOk = false;
							break;
						}
						LastIdx = FoundIdx;
						if (!Entry.Value || IsBareArrayInitExpr(Entry.Value.get()))
						{
							continue;
						}
						std::string ArgType;
						if (!TryResolveExprTypeName(*Entry.Value, ArgType) || ArgType.empty())
						{
							bOk = false;
							break;
						}
						if (!UnifyPattern(InstanceFields[static_cast<std::size_t>(FoundIdx)]->TypeName, ArgType, OwnerTypeParams, OwnerValueParams, Bindings, Cand.DeclModulePath))
						{
							bOk = false;
							break;
						}
					}
				}
				else
				{
					if (PositionalArgs.size() > InstanceFields.size())
					{
						continue;
					}
					for (std::size_t I = 0; I < PositionalArgs.size(); ++I)
					{
						const FExpr* Arg = PositionalArgs[I];
						if (!Arg || IsBareArrayInitExpr(Arg))
						{
							continue;
						}
						std::string ArgType;
						if (!TryResolveExprTypeName(*Arg, ArgType) || ArgType.empty())
						{
							bOk = false;
							break;
						}
						if (!UnifyPattern(InstanceFields[I]->TypeName, ArgType, OwnerTypeParams, OwnerValueParams, Bindings, Cand.DeclModulePath))
						{
							bOk = false;
							break;
						}
					}
				}
				if (!bOk)
				{
					continue;
				}
				std::vector<std::string> FinalArgs;
				if (!CompleteBindings(Bindings, FinalArgs))
				{
					continue;
				}
				const std::string Mangled = MangleGenericInstanceName(Cand.DeclLinkage, FinalArgs);
				AddDeduced(Mangled);
			}
		}

		if (DeducedInstances.size() == 1)
		{
			OutConcreteTypeName = DeducedInstances.front();
			return true;
		}
		if (bReportErrors)
		{
			if (DeducedInstances.size() > 1)
			{
				ReportError("ambiguous class template argument deduction for '" + TemplateName + "'", Location);
			}
			else
			{
				ReportError("could not deduce template arguments for '" + TemplateName + "'", Location);
			}
		}
		return false;
	}

	bool VeroScriptCompiler::ResolveFunctionForCallWithBraceLists(
	    const FCallExpr& Call,
	    const std::vector<std::string>& CallArgTypeNames,
	    const FFunctionDecl*& OutFunction,
	    std::string& OutLinkageName,
	    const FSourceLocation& Location) const
	{
		OutFunction = nullptr;
		OutLinkageName.clear();
		if (!ActiveProgram)
		{
			return false;
		}
		SyncReturnDeductionCacheOwner();

		const std::vector<std::string> LookupNames =
		    BuildFreeFunctionLookupNames(Call.Callee, CurrentModulePath);
		std::vector<std::size_t> MergedIndices;
		std::vector<const FFunctionDecl*> AllCandidates;
		std::unordered_set<const FFunctionDecl*> SeenFuncs;
		for (const auto Index : FindDeclarationCandidates(SourceFunctionNames, LookupNames, MergedIndices))
		{
			const auto& Func = ActiveProgram->Functions[Index];
			if (!SeenFuncs.insert(&Func).second)
			{
				continue;
			}
			if (!TemplateParameterNames(Func).empty())
			{
				continue;
			}
			if (!CanAccessSymbol(Func.ModulePath, Func.bExported, CurrentModulePath))
			{
				continue;
			}
			if (!ParamsAcceptArgCount(Func.Parameters, Call.GetArguments().size()))
			{
				continue;
			}
			AllCandidates.push_back(&Func);
		}
		if (AllCandidates.empty())
		{
			return false;
		}

		struct FArgEval
		{
			bool bFeasible = false;
			bool bIsList = false;
			bool bRejectedExplicit = false;
			int ConvRank = 0;      // for non-list arg
			int PassingRank = 4;   // 4=ByValue, 3=DirectMutRef, 2=DirectConstRef, 1=TempBorrow
			std::vector<int> ElemRanks; // for list arg (empty for `{}`)
			std::string TargetType;
		};

		const auto ComputePassingRank = [&](const std::string& EncodedArg, const std::string& Param) -> int
		{
			if (!Runtime::IsReferenceTypeName(Param))
			{
				return 4;
			}
			if (!Runtime::IsConstReferenceTypeName(Param))
			{
				return 3;
			}
			if (EncodedArg.rfind("rvalue ", 0) == 0)
			{
				return 1;
			}
			std::string ArgBase = EncodedArg;
			if (ArgBase.rfind("const lvalue ", 0) == 0) ArgBase.erase(0, 13);
			else if (ArgBase.rfind("lvalue ", 0) == 0) ArgBase.erase(0, 7);
			else if (ArgBase.rfind("const ref ", 0) == 0) ArgBase.erase(0, 10);
			else if (ArgBase.rfind("ref ", 0) == 0) ArgBase.erase(0, 4);
			ArgBase.assign(Runtime::StripTrailingConstQualifier(CanonicalTypeNameForCoercion(NormalizeTypeAlias(ArgBase))));
			std::string ParamBase(Runtime::StripTrailingConstQualifier(
			    CanonicalTypeNameForCoercion(NormalizeTypeAlias(std::string(Runtime::StripReferenceTypeName(Param))))));
			return ArgBase == ParamBase ? 2 : 1;
		};

		const auto EvaluateListArg = [&](const FArrayInitExpr& List, const std::string& ParamType) -> FArgEval
		{
			FArgEval Res;
			Res.bIsList = true;
			const bool bIsRef = Runtime::IsReferenceTypeName(ParamType);
			const bool bIsConstRef = Runtime::IsConstReferenceTypeName(ParamType);
			const std::string ValueType(Runtime::StripReferenceTypeName(ParamType));
			const std::string BareTarget(Runtime::StripAllConstQualifiers(NormalizeTypeAlias(ValueType)));
			Res.TargetType = BareTarget;

			// Mutable ref parameter: only feasible for `{lvalue}` of exact type.
			if (bIsRef && !bIsConstRef)
			{
				if (!List.bIsDesignated && List.Elements.size() == 1 && List.Elements[0])
				{
					const FExpr& Elem = *List.Elements[0];
					std::string ElemType;
					if (TryResolveExprTypeName(Elem, ElemType) &&
					    CanBindImplicitRefArgument(Elem, true) &&
					    CanonicalTypeNameForCoercion(NormalizeTypeAlias(ElemType)) == CanonicalTypeNameForCoercion(BareTarget))
					{
						Res.bFeasible = true;
						Res.PassingRank = 3;
						Res.ElemRanks = {2};
					}
				}
				return Res;
			}

			// Const ref parameter: direct borrow if `{exact_lvalue}`, else temp borrow.
			if (bIsConstRef)
			{
				if (!List.bIsDesignated && List.Elements.size() == 1 && List.Elements[0])
				{
					const FExpr& Elem = *List.Elements[0];
					std::string ElemType;
					if (TryResolveExprTypeName(Elem, ElemType) &&
					    CanBindImplicitRefArgument(Elem, false) &&
					    CanonicalTypeNameForCoercion(NormalizeTypeAlias(ElemType)) == CanonicalTypeNameForCoercion(BareTarget))
					{
						Res.bFeasible = true;
						Res.PassingRank = 2;
						Res.ElemRanks = {2};
						return Res;
					}
				}
				Res.PassingRank = 1;
			}
			else
			{
				Res.PassingRank = 4;
			}

			// Check if ValueType can be implicitly list-initialized from List.
			if (IsScalarInitializableTypeName(BareTarget))
			{
				if (List.bIsDesignated || List.Elements.size() > 1)
				{
					return Res;
				}
				if (List.Elements.empty())
				{
					Res.bFeasible = true;
					return Res;
				}
				const FExpr* Elem = List.Elements[0].get();
				if (!Elem || IsBareArrayInitExpr(Elem))
				{
					return Res;
				}
				std::string ElemType;
				if (!TryResolveExprTypeName(*Elem, ElemType))
				{
					return Res;
				}
				if (!CheckListNarrowingConversion(BareTarget, ElemType, Elem, Location, false))
				{
					return Res;
				}
				int Score = 0;
				if (!TryScoreArgParamTypes(EncodeOperatorArgType(*Elem), BareTarget, Score, true))
				{
					return Res;
				}
				Res.bFeasible = true;
				Res.ElemRanks = {Score};
				return Res;
			}

			if (Runtime::IsDynamicArrayTypeName(BareTarget) || Runtime::IsNativeArrayTypeName(BareTarget))
			{
				if (List.bIsDesignated)
				{
					return Res;
				}
				std::string ElemTarget;
				std::uint32_t NativeLen = 0;
				if (Runtime::IsNativeArrayTypeName(BareTarget))
				{
					if (!Runtime::ParseNativeArrayType(BareTarget, ElemTarget, NativeLen) || List.Elements.size() > NativeLen)
					{
						return Res;
					}
				}
				else if (!Runtime::ParseDynamicArrayElementType(BareTarget, ElemTarget))
				{
					return Res;
				}
				for (const auto& Elem : List.Elements)
				{
					if (!Elem) return Res;
					if (IsBareArrayInitExpr(Elem.get()))
					{
						Res.ElemRanks.push_back(1);
						continue;
					}
					int Score = 0;
					if (!TryScoreArgParamTypes(EncodeOperatorArgType(*Elem), ElemTarget, Score, true))
					{
						return Res;
					}
					Res.ElemRanks.push_back(Score);
				}
				Res.bFeasible = true;
				return Res;
			}

			// Script struct / class target
			std::string TargetLinkage = ResolveTypeLinkageName(BareTarget, CurrentModulePath);
			if (TargetLinkage.empty())
			{
				TargetLinkage = BareTarget;
			}
			if (List.bIsDesignated)
			{
				FAggregateStructInfo AggInfo;
				if (!TryGetAggregateStructInfo(TargetLinkage, AggInfo, true, Location))
				{
					return Res;
				}
				int LastIdx = -1;
				std::vector<bool> Provided(AggInfo.Fields.size(), false);
				for (const FDesignatedInitEntry& Entry : List.DesignatedEntries)
				{
					int FoundIdx = -1;
					for (std::size_t I = 0; I < AggInfo.Fields.size(); ++I)
					{
						if (AggInfo.Fields[I]->Name == Entry.FieldName)
						{
							FoundIdx = static_cast<int>(I);
							break;
						}
					}
					if (FoundIdx < 0 || FoundIdx <= LastIdx)
					{
						return Res;
					}
					LastIdx = FoundIdx;
					Provided[static_cast<std::size_t>(FoundIdx)] = true;
					const FFieldDecl& Field = *AggInfo.Fields[static_cast<std::size_t>(FoundIdx)];
					const std::string FieldType = QualifyTypeName(
					    NormalizeTypeAlias(
					        AggInfo.OwnerSubst.empty() ? Field.TypeName : SubstituteTypeNameWith(Field.TypeName, AggInfo.OwnerSubst),
					        AggInfo.DeclModulePath),
					    AggInfo.DeclModulePath);
					const std::string BareField(Runtime::StripAllConstQualifiers(FieldType));
					if (!Entry.Value) return Res;
					if (IsBareArrayInitExpr(Entry.Value.get()))
					{
						Res.ElemRanks.push_back(1);
						continue;
					}
					std::string ValType;
					if (!TryResolveExprTypeName(*Entry.Value, ValType)) return Res;
					if (!CheckListNarrowingConversion(BareField, ValType, Entry.Value.get(), Location, false)) return Res;
					int Score = 0;
					if (!TryScoreArgParamTypes(EncodeOperatorArgType(*Entry.Value), BareField, Score, true)) return Res;
					Res.ElemRanks.push_back(Score);
				}
				for (std::size_t I = 0; I < AggInfo.Fields.size(); ++I)
				{
					if (!Provided[I] && AggInfo.Fields[I]->bIsConst && !AggInfo.Fields[I]->DefaultValue)
					{
						return Res;
					}
				}
				Res.bFeasible = true;
				return Res;
			}

			if (TypeHasUserConstructors(TargetLinkage))
			{
				std::vector<std::string> CtorArgs;
				CtorArgs.reserve(List.Elements.size());
				for (const auto& Elem : List.Elements)
				{
					CtorArgs.push_back(Elem && !IsBareArrayInitExpr(Elem.get()) ? EncodeOperatorArgType(*Elem) : std::string{});
				}
				// First check with explicit allowed so we know if best ctor is explicit!
				const FConstructorDecl* BestCtor = nullptr;
				std::string BestKey;
				bool bAmbig = false;
				if (!ResolveConstructorForCall(TargetLinkage, CtorArgs, BestCtor, BestKey, Location, false, &bAmbig, true, true, false) || !BestCtor)
				{
					return Res;
				}
				if (BestCtor->bExplicit)
				{
					Res.bRejectedExplicit = true;
					return Res;
				}
				std::unordered_map<std::string, std::string> Subst;
				TryBuildGenericOwnerSubst(TargetLinkage, Subst, Location);
				const auto ParamTypes = CanonicalParamTypeNames(BestCtor->Parameters, ResolveOwnerModulePath(TargetLinkage), Subst);
				for (std::size_t I = 0; I < List.Elements.size(); ++I)
				{
					if (I >= ParamTypes.size()) break;
					if (CtorArgs[I].empty())
					{
						Res.ElemRanks.push_back(1);
						continue;
					}
					int Score = 0;
					TryScoreArgParamTypes(CtorArgs[I], ParamTypes[I], Score, true);
					Res.ElemRanks.push_back(Score);
				}
				Res.bFeasible = true;
				return Res;
			}

			if (List.Elements.empty())
			{
				if (IsClassOrStructType(TargetLinkage))
				{
					Res.bFeasible = true;
				}
				return Res;
			}

			FAggregateStructInfo AggInfo;
			if (TryGetAggregateStructInfo(TargetLinkage, AggInfo, false, Location))
			{
				if (List.Elements.size() > AggInfo.Fields.size())
				{
					return Res;
				}
				for (std::size_t I = 0; I < List.Elements.size(); ++I)
				{
					const FFieldDecl& Field = *AggInfo.Fields[I];
					const std::string FieldType = QualifyTypeName(
					    NormalizeTypeAlias(
					        AggInfo.OwnerSubst.empty() ? Field.TypeName : SubstituteTypeNameWith(Field.TypeName, AggInfo.OwnerSubst),
					        AggInfo.DeclModulePath),
					    AggInfo.DeclModulePath);
					const std::string BareField(Runtime::StripAllConstQualifiers(FieldType));
					const FExpr* Elem = List.Elements[I].get();
					if (!Elem) return Res;
					if (IsBareArrayInitExpr(Elem))
					{
						Res.ElemRanks.push_back(1);
						continue;
					}
					std::string ValType;
					if (!TryResolveExprTypeName(*Elem, ValType)) return Res;
					if (!CheckListNarrowingConversion(BareField, ValType, Elem, Location, false)) return Res;
					int Score = 0;
					if (!TryScoreArgParamTypes(EncodeOperatorArgType(*Elem), BareField, Score, true)) return Res;
					Res.ElemRanks.push_back(Score);
				}
				Res.bFeasible = true;
				return Res;
			}
			return Res;
		};

		struct FScoredFunc
		{
			const FFunctionDecl* Func = nullptr;
			std::vector<FArgEval> Evals;
		};
		std::vector<FScoredFunc> Viable;
		bool bAnyExplicitRejected = false;

		for (const FFunctionDecl* Func : AllCandidates)
		{
			const std::vector<std::string> ParamTypes = CanonicalParamTypeNames(Func->Parameters, Func->ModulePath, {});
			FScoredFunc Entry;
			Entry.Func = Func;
			Entry.Evals.reserve(Call.GetArguments().size());
			bool bAllOk = true;
			for (std::size_t I = 0; I < Call.GetArguments().size(); ++I)
			{
				const FExpr* Arg = Call.GetArguments()[I];
				const std::string& Param = (I < ParamTypes.size()) ? ParamTypes[I] : ParamTypes.back();
				if (IsBareArrayInitExpr(Arg))
				{
					FArgEval Ev = EvaluateListArg(static_cast<const FArrayInitExpr&>(*Arg), Param);
					if (Ev.bRejectedExplicit)
					{
						bAnyExplicitRejected = true;
					}
					if (!Ev.bFeasible)
					{
						bAllOk = false;
						break;
					}
					Entry.Evals.push_back(std::move(Ev));
				}
				else
				{
					FArgEval Ev;
					int Score = 0;
					if (!CallArgTypeNames[I].empty() && TryScoreArgParamTypes(CallArgTypeNames[I], Param, Score, true))
					{
						Ev.bFeasible = true;
						Ev.ConvRank = Score;
						Ev.PassingRank = ComputePassingRank(CallArgTypeNames[I], Param);
					}
					else
					{
						bAllOk = false;
						break;
					}
					Entry.Evals.push_back(std::move(Ev));
				}
			}
			if (bAllOk)
			{
				Viable.push_back(std::move(Entry));
			}
		}

		if (Viable.empty())
		{
			if (bAnyExplicitRejected)
			{
				ReportError("cannot use explicit constructor in implicit list-initialization for call to '" + Call.Callee + "'", Location);
			}
			else
			{
				ReportErrorId("diag.no_matching_overload_for_function", Location, {Call.Callee});
			}
			return false;
		}

		// Strict Pareto comparison between two viable candidates.
		// Returns +1 if Left > Right, -1 if Right > Left, 0 if equal, 2 if incomparable.
		const auto CompareArg = [](const FArgEval& L, const FArgEval& R) -> int
		{
			if (!L.bIsList)
			{
				if (L.ConvRank != R.ConvRank) return L.ConvRank > R.ConvRank ? 1 : -1;
				if (L.PassingRank != R.PassingRank) return L.PassingRank > R.PassingRank ? 1 : -1;
				return 0;
			}
			// Bare list: empty list gives no conversion preference!
			if (L.ElemRanks.empty() && R.ElemRanks.empty())
			{
				if (L.TargetType == R.TargetType && L.PassingRank != R.PassingRank)
				{
					return L.PassingRank > R.PassingRank ? 1 : -1;
				}
				return 0;
			}
			if (L.ElemRanks.size() != R.ElemRanks.size())
			{
				return 2; // incomparable
			}
			bool bLBetter = false;
			bool bRBetter = false;
			for (std::size_t K = 0; K < L.ElemRanks.size(); ++K)
			{
				if (L.ElemRanks[K] > R.ElemRanks[K]) bLBetter = true;
				else if (L.ElemRanks[K] < R.ElemRanks[K]) bRBetter = true;
			}
			if (bLBetter && bRBetter) return 2; // incomparable -> ambiguity
			if (bLBetter) return 1;
			if (bRBetter) return -1;
			// All element ranks equal: break tie by passing rank (e.g. ByValue > DirectMutRef for f({x})).
			if (L.TargetType == R.TargetType && L.PassingRank != R.PassingRank)
			{
				return L.PassingRank > R.PassingRank ? 1 : -1;
			}
			return 0;
		};

		const auto Dominates = [&](const FScoredFunc& L, const FScoredFunc& R) -> bool
		{
			bool bAnyBetter = false;
			for (std::size_t I = 0; I < L.Evals.size(); ++I)
			{
				const int Cmp = CompareArg(L.Evals[I], R.Evals[I]);
				if (Cmp == -1 || Cmp == 2)
				{
					return false;
				}
				if (Cmp == 1)
				{
					bAnyBetter = true;
				}
			}
			return bAnyBetter;
		};

		std::vector<const FScoredFunc*> Undominated;
		for (std::size_t I = 0; I < Viable.size(); ++I)
		{
			bool bBeaten = false;
			for (std::size_t J = 0; J < Viable.size(); ++J)
			{
				if (I != J && Dominates(Viable[J], Viable[I]))
				{
					bBeaten = true;
					break;
				}
			}
			if (!bBeaten)
			{
				Undominated.push_back(&Viable[I]);
			}
		}

		if (Undominated.size() != 1)
		{
			ReportErrorId("diag.ambiguous_overload_for_method", Location, {Call.Callee});
			return false;
		}
		OutFunction = Undominated.front()->Func;
		OutLinkageName = MakeFreeFunctionLinkageName(*OutFunction);
		return true;
	}
}
