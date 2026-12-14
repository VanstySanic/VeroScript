// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptParserLookup.h"

#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptModuleAnalysisInternal.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptNamespaceLookup.h"
#include "VeroScriptParserBindings.h"
#include "VeroScriptParserDetail.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptStandardLibrary.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace VeroScript
{
	namespace
	{
		template<typename TDecl>
		std::string MakeDeclProofFingerprint(const TDecl& Decl)
		{
			std::string Out;
			Out.reserve(Decl.ModulePath.size() + Decl.Name.size() + 32);
			Out += Decl.ModulePath;
			Out += '|';
			Out += Decl.bExported ? '1' : '0';
			Out += '|';
			Out += Decl.Name;
			Out += '|';
			Out += Decl.Scope.ScopeId;
			Out += '|';
			Out += Decl.Scope.OwnerTypeName;
			Out += '|';
			Out += Decl.Scope.DisplayName;
			if constexpr (std::is_same_v<TDecl, FTypeAliasDecl>)
			{
				Out += '|';
				Out += Decl.TypeName;
			}
			return Out;
		}

		std::vector<std::string> CollectCandidateFingerprints(
		    const FProgram& Target,
		    const ETypeMemberDeclarationKind Kind,
		    const std::vector<std::size_t>& Indices)
		{
			std::vector<std::string> Out;
			Out.reserve(Indices.size());
			for (const std::size_t Index : Indices)
			{
				switch (Kind)
				{
				case ETypeMemberDeclarationKind::Struct:
					if (Index < Target.Structs.size()) Out.push_back(MakeDeclProofFingerprint(Target.Structs[Index]));
					break;
				case ETypeMemberDeclarationKind::Class:
					if (Index < Target.Classes.size()) Out.push_back(MakeDeclProofFingerprint(Target.Classes[Index]));
					break;
				case ETypeMemberDeclarationKind::Interface:
					if (Index < Target.Interfaces.size()) Out.push_back(MakeDeclProofFingerprint(Target.Interfaces[Index]));
					break;
				case ETypeMemberDeclarationKind::Enum:
					if (Index < Target.Enums.size()) Out.push_back(MakeDeclProofFingerprint(Target.Enums[Index]));
					break;
				case ETypeMemberDeclarationKind::Alias:
					if (Index < Target.TypeAliases.size()) Out.push_back(MakeDeclProofFingerprint(Target.TypeAliases[Index]));
					break;
				default:
					break;
				}
			}
			return Out;
		}
	}
	bool VeroScriptParser::FParsedTypeLookup::Matches(const FProgram& Program) const
	{
		return Owner == &Program && StructCount == Program.Structs.size() && ClassCount == Program.Classes.size() && InterfaceCount == Program.Interfaces.size() && EnumCount == Program.Enums.size() && AliasCount == Program.TypeAliases.size();
	}

	void VeroScriptParser::FParsedTypeLookup::Append(const FProgram& Program)
	{
		if (Owner != &Program || StructCount > Program.Structs.size() || ClassCount > Program.Classes.size() || InterfaceCount > Program.Interfaces.size() || EnumCount > Program.Enums.size() || AliasCount > Program.TypeAliases.size())
		{
			*this = {};
			Owner = &Program;
		}
		const auto Add = [&](const auto& Declarations, auto& Index, std::size_t& Count,
		                     const ETypeMemberDeclarationKind Kind)
		{
			while (Count < Declarations.size())
			{
				if ((Count & 255u) == 0u)
				{
					CheckAnalysisCancellation();
				}
				const auto& D = Declarations[Count];
				Index[D.Name].push_back(Count);
				if (!D.Scope.DisplayName.empty() && D.Scope.DisplayName != D.Name)
				{
					DisplayNames[static_cast<unsigned>(Kind)][D.Scope.DisplayName].push_back(Count);
				}
				if (!D.Scope.OwnerTypeName.empty())
				{
					Children[static_cast<unsigned>(Kind)][MakeTypeMemberLookupKey(D.ModulePath,
					                                          D.Scope.ScopeId, D.Scope.OwnerTypeName, D.Scope.SimpleName)]
					    .push_back(Count);
				}
				++Count;
			}
		};
		Add(Program.Structs, Structs, StructCount, ETypeMemberDeclarationKind::Struct);
		Add(Program.Classes, Classes, ClassCount, ETypeMemberDeclarationKind::Class);
		Add(Program.Interfaces, Interfaces, InterfaceCount, ETypeMemberDeclarationKind::Interface);
		Add(Program.Enums, Enums, EnumCount, ETypeMemberDeclarationKind::Enum);
		const auto PreviousAliases = AliasCount;
		Add(Program.TypeAliases, Aliases, AliasCount, ETypeMemberDeclarationKind::Alias);
		for (auto Position = PreviousAliases; Position < AliasCount; ++Position)
		{
			const auto& Alias = Program.TypeAliases[Position];
			AliasPrefixes[Alias.Scope.DisplayName.empty() ? Alias.Name : Alias.Scope.DisplayName].push_back(Position);
		}
	}

	const std::vector<std::size_t>& VeroScriptParser::FParsedTypeLookup::Names(
	    const ETypeMemberDeclarationKind Kind, const std::string& Name) const
	{
		const FTypeNameIndex* Index = nullptr;
		switch (Kind)
		{
		case ETypeMemberDeclarationKind::Class:
			{
				Index = &Classes;
				break;
			}
		case ETypeMemberDeclarationKind::Struct:
			{
				Index = &Structs;
				break;
			}
		case ETypeMemberDeclarationKind::Interface:
			{
				Index = &Interfaces;
				break;
			}
		case ETypeMemberDeclarationKind::Enum:
			{
				Index = &Enums;
				break;
			}
		case ETypeMemberDeclarationKind::Alias:
			{
				Index = &Aliases;
				break;
			}

		default:
			{
				break;
			}
		}
		static const std::vector<std::size_t> Empty;
		if (!Index) return Empty;
		const auto Found = Index->find(Name);
		return Found == Index->end() ? Empty : Found->second;
	}

	const std::vector<std::size_t>& VeroScriptParser::FParsedTypeLookup::ByDisplayName(
	    const ETypeMemberDeclarationKind Kind, const std::string& DisplayName) const
	{
		static const std::vector<std::size_t> Empty;
		const auto& Index = DisplayNames[static_cast<unsigned>(Kind)];
		if (Index.empty()) return Empty;
		const auto Found = Index.find(DisplayName);
		return Found == Index.end() ? Empty : Found->second;
	}

	const std::vector<std::size_t>& VeroScriptParser::FParsedTypeLookup::Nested(
	    const ETypeMemberDeclarationKind Kind, const std::string& Module, const std::string& Scope,
	    const std::string& OwnerName, const std::string& Member) const
	{
		static const std::vector<std::size_t> Empty;
		const auto& Index = Children[static_cast<unsigned>(Kind)];
		if (Index.empty()) return Empty;
		const auto Found = Index.find(MakeTypeMemberLookupKey(Module, Scope, OwnerName, Member));
		return Found == Index.end() ? Empty : Found->second;
	}

	const VeroScriptParser::FParsedTypeLookup& VeroScriptParser::GetParsedTypeLookup(const FProgram& Target) const
	{
		if (&Target == Program.get())
		{
			if (!ParsedTypeLookup)
			{
				ParsedTypeLookup = std::make_shared<FParsedTypeLookup>();
			}
			ParsedTypeLookup->Append(Target);
			return *ParsedTypeLookup;
		}
		if (!ExternalTypeLookup || !ExternalTypeLookup->Matches(Target))
		{
			auto Built = std::make_shared<FParsedTypeLookup>();
			Built->Append(Target);
			ExternalTypeLookup = std::move(Built);
		}
		return *ExternalTypeLookup;
	}

	const VeroScriptParser::FForwardTypeLookup& VeroScriptParser::GetExternalForwardTypeLookup(
	    const ModuleVisibility::FImportIndex* ImportIndex) const
	{
		if (!ExternalForwardTypeLookup || ExternalForwardTypeLookup->Module != FileLabel || !ExternalForwardTypeLookup->Declarations->Matches(*ExternalTypeProgram))
		{
			(void)GetParsedTypeLookup(*ExternalTypeProgram);
			auto Built = std::make_shared<FForwardTypeLookup>();
			Built->Declarations = ExternalTypeLookup;
			Built->Module = std::string(FileLabel);
			const auto Add = [&](const auto& Declarations)
			{
				for (std::size_t Position = 0; Position < Declarations.size(); ++Position)
				{
					if ((Position & 255u) == 0u)
					{
						CheckAnalysisCancellation();
					}
					const auto& D = Declarations[Position];
				if (ModuleVisibility::CanAccessSymbol(
				        *ExternalTypeProgram, D.ModulePath, D.bExported, Built->Module, ImportIndex))
					{
						Built->Names.insert(D.Name);
						if (!D.Scope.DisplayName.empty())
						{
							Built->Names.insert(D.Scope.DisplayName);
						}
					}
				}
			};
			Add(ExternalTypeProgram->Structs);
			Add(ExternalTypeProgram->Classes);
			Add(ExternalTypeProgram->Interfaces);
			Add(ExternalTypeProgram->Enums);
			Add(ExternalTypeProgram->TypeAliases);
			for (const auto& D : ExternalTypeProgram->Interfaces)
			{
				if (Built->Names.count(D.Name))
				{
					Built->Interfaces.insert(D.Name);
				}
			}
			ExternalForwardTypeLookup = std::move(Built);
		}
		return *ExternalForwardTypeLookup;
	}

	void VeroScriptParser::EnableLookupProofRecording()
	{
		LookupProof = std::make_shared<FLookupProof>();
	}

	std::shared_ptr<const VeroScriptParser::FLookupProof> VeroScriptParser::GetLookupProof() const
	{
		return LookupProof;
	}

	bool VeroScriptParser::HasHostTypeName(const std::string& Name) const
	{
		const bool Found = HostTypeNames.find(Name) != HostTypeNames.end();
		if (LookupProof && LookupProof->bComplete)
		{
			if (LookupProof->HostTypeQueries.find(Name) == LookupProof->HostTypeQueries.end())
			{
				if (LookupProof->TotalQueries() >= FLookupProof::MaxQueries)
				{
					LookupProof->bComplete = false;
				}
				else
				{
					LookupProof->HostTypeQueries.emplace(Name, Found);
				}
			}
		}
		return Found;
	}

	void VeroScriptParser::RecordHostSignatureQueries(const std::string_view TypeName) const
	{
		if (!LookupProof || !LookupProof->bComplete || TypeName.empty())
		{
			return;
		}
		(void)HasHostTypeName(std::string(TypeName));
		std::size_t Pos = 0;
		while ((Pos = TypeName.find('<', Pos)) != std::string_view::npos)
		{
			std::size_t Begin = Pos;
			while (Begin > 0)
			{
				const char C = TypeName[Begin - 1];
				if (C == '<' || C == ',' || C == ' ' || C == '>')
				{
					break;
				}
				--Begin;
			}
			if (Begin < Pos)
			{
				(void)HasHostTypeName(std::string(TypeName.substr(Begin, Pos - Begin)));
			}
			++Pos;
		}
	}

	FTypeMemberLookupView VeroScriptParser::GetTypeMemberLookupView() const
	{
		return {this,
		    [](const void* Context, const FProgram& Target, const ETypeMemberDeclarationKind Kind,
		        const std::string& Name) -> const std::vector<std::size_t>&
		{
			const auto* Parser = static_cast<const VeroScriptParser*>(Context);
			const auto& Result = Parser->GetParsedTypeLookup(Target).Names(Kind, Name);
			if (Parser->LookupProof && Parser->LookupProof->bComplete && &Target == Parser->ExternalTypeProgram)
			{
				const std::string Key = std::to_string(static_cast<unsigned>(Kind)) + '\x1F' + Name;
				if (Parser->LookupProof->ExternalTypeNameQueries.find(Key) == Parser->LookupProof->ExternalTypeNameQueries.end())
				{
					if (Parser->LookupProof->TotalQueries() >= FLookupProof::MaxQueries)
					{
						Parser->LookupProof->bComplete = false;
					}
					else
					{
						Parser->LookupProof->ExternalTypeNameQueries.emplace(Key, CollectCandidateFingerprints(Target, Kind, Result));
					}
				}
			}
			return Result;
		},
		    [](const void* Context, const FProgram& Target, const ETypeMemberDeclarationKind Kind,
		        const std::string& Module, const std::string& Scope, const std::string& Owner,
		        const std::string& Member) -> const std::vector<std::size_t>&
		{
			const auto* Parser = static_cast<const VeroScriptParser*>(Context);
			const auto& Result = Parser->GetParsedTypeLookup(Target).Nested(
			    Kind, Module, Scope, Owner, Member);
			if (Parser->LookupProof && Parser->LookupProof->bComplete && &Target == Parser->ExternalTypeProgram)
			{
				const std::string Key = std::to_string(static_cast<unsigned>(Kind)) + '\x1F' +
				    MakeTypeMemberLookupKey(Module, Scope, Owner, Member);
				if (Parser->LookupProof->ExternalNestedTypeQueries.find(Key) == Parser->LookupProof->ExternalNestedTypeQueries.end())
				{
					if (Parser->LookupProof->TotalQueries() >= FLookupProof::MaxQueries)
					{
						Parser->LookupProof->bComplete = false;
					}
					else
					{
						Parser->LookupProof->ExternalNestedTypeQueries.emplace(Key, CollectCandidateFingerprints(Target, Kind, Result));
					}
				}
			}
			return Result;
		}};
	}

	bool VeroScriptParser::IsForwardTypeName(const std::string& Name) const
	{
		const bool bInLocalOrExternalForward = ForwardTypeNames.count(Name) != 0;
		const bool bInFragmentExternal = bFragmentForwardLookup && ExternalTypeProgram &&
		    GetExternalForwardTypeLookup().Names.count(Name) != 0;
		if (LookupProof && LookupProof->bComplete && ExternalTypeProgram)
		{
			if (LookupProof->ExternalForwardTypeQueries.find(Name) == LookupProof->ExternalForwardTypeQueries.end())
			{
				if (LookupProof->TotalQueries() >= FLookupProof::MaxQueries)
				{
					LookupProof->bComplete = false;
				}
				else
				{
					bool bExternalHit = bInFragmentExternal;
					if (!bFragmentForwardLookup)
					{
						const auto& ExtLookup = GetParsedTypeLookup(*ExternalTypeProgram);
						const auto HasExported = [&](const auto& Decls, const auto& Idx)
						{
							const auto It = Idx.find(Name);
							if (It == Idx.end()) return false;
							for (const std::size_t Pos : It->second)
							{
								const auto& D = Decls[Pos];
								if (D.bExported && ParserDetail::IsDeclVisible(D.ModulePath, D.bExported, FileLabel, &VisibleModulePaths))
								{
									return true;
								}
							}
							return false;
						};
						bExternalHit = HasExported(ExternalTypeProgram->Structs, ExtLookup.Structs) ||
						    HasExported(ExternalTypeProgram->Classes, ExtLookup.Classes) ||
						    HasExported(ExternalTypeProgram->Interfaces, ExtLookup.Interfaces) ||
						    HasExported(ExternalTypeProgram->Enums, ExtLookup.Enums) ||
						    HasExported(ExternalTypeProgram->TypeAliases, ExtLookup.Aliases);
					}
					LookupProof->ExternalForwardTypeQueries.emplace(Name, bExternalHit);
				}
			}
		}
		return bInLocalOrExternalForward || bInFragmentExternal;
	}

	bool VeroScriptParser::IsForwardInterfaceName(const std::string& Name) const
	{
		const bool bInLocalOrExternalForward = ForwardInterfaceNames.count(Name) != 0;
		const bool bInFragmentExternal = bFragmentForwardLookup && ExternalTypeProgram &&
		    GetExternalForwardTypeLookup().Interfaces.count(Name) != 0;
		if (LookupProof && LookupProof->bComplete && ExternalTypeProgram)
		{
			if (LookupProof->ExternalForwardInterfaceQueries.find(Name) == LookupProof->ExternalForwardInterfaceQueries.end())
			{
				if (LookupProof->TotalQueries() >= FLookupProof::MaxQueries)
				{
					LookupProof->bComplete = false;
				}
				else
				{
					bool bExternalHit = bInFragmentExternal;
					if (!bFragmentForwardLookup)
					{
						const auto& ExtLookup = GetParsedTypeLookup(*ExternalTypeProgram);
						const auto It = ExtLookup.Interfaces.find(Name);
						if (It != ExtLookup.Interfaces.end())
						{
							for (const std::size_t Pos : It->second)
							{
								const auto& D = ExternalTypeProgram->Interfaces[Pos];
								if (D.bExported && ParserDetail::IsDeclVisible(D.ModulePath, D.bExported, FileLabel, &VisibleModulePaths))
								{
									bExternalHit = true;
									break;
								}
							}
						}
					}
					LookupProof->ExternalForwardInterfaceQueries.emplace(Name, bExternalHit);
				}
			}
		}
		return bInLocalOrExternalForward || bInFragmentExternal;
	}

	namespace
	{
		thread_local const FParserLookupContext* ActiveLookupContextHead = nullptr;
	}

	bool FParserLookupContext::VerifyLookupProofWithContext(
	    const VeroScriptParser::FLookupProof& Proof,
	    const FProgram* ExternalProgram,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& VisibleModulePaths,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const bool bFragmentForwardLookup,
	    const ModuleVisibility::FImportIndex* ImportIndex,
	    const FParserLookupContext* LookupContext)
	{
			if (!Proof.bComplete)
			{
				return false;
			}
			for (const auto& [Name, Expected] : Proof.HostTypeQueries)
			{
				if ((HostTypeNames.find(Name) != HostTypeNames.end()) != Expected)
				{
					return false;
				}
			}
			const bool bNeedsExternal = !Proof.ExternalForwardTypeQueries.empty() ||
			    !Proof.ExternalForwardInterfaceQueries.empty() ||
			    !Proof.ExternalTypeNameQueries.empty() ||
			    !Proof.ExternalNestedTypeQueries.empty() ||
			    Proof.bQueriedExternalUsingNamespaces;
			if (bNeedsExternal && !ExternalProgram)
			{
				return false;
			}
			if (!LookupContext && ExternalProgram)
			{
				LookupContext = FParserLookupContext::FindActiveForProgram(ExternalProgram, ImportIndex);
			}
			if (LookupContext && &LookupContext->GetProgram() != ExternalProgram)
			{
				LookupContext = nullptr;
			}

			std::shared_ptr<const VeroScriptParser::FParsedTypeLookup> SharedDeclLookup;
			VeroScriptParser::FParsedTypeLookup LocalDeclLookup;
			const VeroScriptParser::FParsedTypeLookup* ExtLookup = nullptr;
			const bool bNeedsDeclLookup = ExternalProgram && (!Proof.ExternalTypeNameQueries.empty() ||
			    !Proof.ExternalNestedTypeQueries.empty() ||
			    (!bFragmentForwardLookup && (!Proof.ExternalForwardTypeQueries.empty() || !Proof.ExternalForwardInterfaceQueries.empty())));
			if (bNeedsDeclLookup)
			{
				if (LookupContext)
				{
					SharedDeclLookup = LookupContext->GetDeclarationLookup();
					ExtLookup = SharedDeclLookup.get();
				}
				else
				{
					LocalDeclLookup.Append(*ExternalProgram);
					ExtLookup = &LocalDeclLookup;
				}
			}
			if (!Proof.ExternalForwardTypeQueries.empty() || !Proof.ExternalForwardInterfaceQueries.empty())
			{
				if (bFragmentForwardLookup)
				{
					const bool bCanReuseForward = LookupContext &&
					    (ImportIndex == nullptr || ImportIndex == &LookupContext->GetImportIndex());
					if (bCanReuseForward)
					{
						const auto SharedForward = LookupContext->GetFragmentForwardLookup(CurrentModulePath);
						for (const auto& [Name, Expected] : Proof.ExternalForwardTypeQueries)
						{
							if ((SharedForward->Names.count(Name) != 0) != Expected) return false;
						}
						for (const auto& [Name, Expected] : Proof.ExternalForwardInterfaceQueries)
						{
							if ((SharedForward->Interfaces.count(Name) != 0) != Expected) return false;
						}
					}
					else
					{
						std::unordered_set<std::string> ExtNames;
						std::unordered_set<std::string> ExtInterfaces;
						const auto Add = [&](const auto& Decls, const bool bIsInterface)
						{
							for (const auto& D : Decls)
							{
								if (ModuleVisibility::CanAccessSymbol(*ExternalProgram, D.ModulePath, D.bExported, CurrentModulePath, ImportIndex))
								{
									ExtNames.insert(D.Name);
									if (!D.Scope.DisplayName.empty()) ExtNames.insert(D.Scope.DisplayName);
									if (bIsInterface) ExtInterfaces.insert(D.Name);
								}
							}
						};
						Add(ExternalProgram->Structs, false);
						Add(ExternalProgram->Classes, false);
						Add(ExternalProgram->Interfaces, true);
						Add(ExternalProgram->Enums, false);
						Add(ExternalProgram->TypeAliases, false);
						for (const auto& [Name, Expected] : Proof.ExternalForwardTypeQueries)
						{
							if ((ExtNames.count(Name) != 0) != Expected) return false;
						}
						for (const auto& [Name, Expected] : Proof.ExternalForwardInterfaceQueries)
						{
							if ((ExtInterfaces.count(Name) != 0) != Expected) return false;
						}
					}
				}
				else
				{
					const auto HasExported = [&](const auto& Decls, const auto& Idx, const std::string& Name)
					{
						const auto It = Idx.find(Name);
						if (It == Idx.end()) return false;
						for (const std::size_t Pos : It->second)
						{
							const auto& D = Decls[Pos];
							if (D.bExported && ParserDetail::IsDeclVisible(D.ModulePath, D.bExported, CurrentModulePath, &VisibleModulePaths))
							{
								return true;
							}
						}
						return false;
					};
					for (const auto& [Name, Expected] : Proof.ExternalForwardTypeQueries)
					{
						const bool Actual = HasExported(ExternalProgram->Structs, ExtLookup->Structs, Name) ||
						    HasExported(ExternalProgram->Classes, ExtLookup->Classes, Name) ||
						    HasExported(ExternalProgram->Interfaces, ExtLookup->Interfaces, Name) ||
						    HasExported(ExternalProgram->Enums, ExtLookup->Enums, Name) ||
						    HasExported(ExternalProgram->TypeAliases, ExtLookup->Aliases, Name);
						if (Actual != Expected) return false;
					}
					for (const auto& [Name, Expected] : Proof.ExternalForwardInterfaceQueries)
					{
						const bool Actual = HasExported(ExternalProgram->Interfaces, ExtLookup->Interfaces, Name);
						if (Actual != Expected) return false;
					}
				}
			}
			if (!Proof.NamespaceQueries.empty())
			{
				const bool bCanReuseNs = LookupContext && ExternalProgram &&
				    (&HostTypeNames == &LookupContext->GetHostNames() || HostTypeNames == LookupContext->GetHostNames());
				if (bCanReuseNs)
				{
					const auto SharedNs = LookupContext->GetNamespaceLookup();
					for (const auto& [Key, Expected] : Proof.NamespaceQueries)
					{
						const auto Sep = Key.find('\x1F');
						if (Sep == std::string::npos) return false;
						const std::string RefMod = Key.substr(0, Sep);
						const std::string NsName = Key.substr(Sep + 1);
						const bool Actual = StandardLibrary::IsNamespace(NsName) ||
						    SharedNs->Contains(*ExternalProgram, NsName, RefMod, ImportIndex, &VisibleModulePaths);
						if (Actual != Expected) return false;
					}
				}
				else
				{
					FProgram EmptyProgram;
					const FProgram& NsProg = ExternalProgram ? *ExternalProgram : EmptyProgram;
					FNamespaceLookup NsLookup(NsProg);
					for (const auto& HostName : HostTypeNames)
					{
						NsLookup.Add(HostName, {}, true, false);
					}
					for (const auto& [Key, Expected] : Proof.NamespaceQueries)
					{
						const auto Sep = Key.find('\x1F');
						if (Sep == std::string::npos) return false;
						const std::string RefMod = Key.substr(0, Sep);
						const std::string NsName = Key.substr(Sep + 1);
						const bool Actual = StandardLibrary::IsNamespace(NsName) ||
						    NsLookup.Contains(NsProg, NsName, RefMod, ImportIndex, &VisibleModulePaths);
						if (Actual != Expected) return false;
					}
				}
			}
			for (const auto& [Key, Expected] : Proof.ExternalTypeNameQueries)
			{
				const auto Sep = Key.find('\x1F');
				if (Sep == std::string::npos) return false;
				const auto Kind = static_cast<ETypeMemberDeclarationKind>(std::stoul(Key.substr(0, Sep)));
				const std::string Name = Key.substr(Sep + 1);
				const auto Actual = CollectCandidateFingerprints(*ExternalProgram, Kind, ExtLookup->Names(Kind, Name));
				if (Actual != Expected) return false;
			}
			for (const auto& [Key, Expected] : Proof.ExternalNestedTypeQueries)
			{
				const auto Sep = Key.find('\x1F');
				if (Sep == std::string::npos) return false;
				const auto Kind = static_cast<ETypeMemberDeclarationKind>(std::stoul(Key.substr(0, Sep)));
				const std::string LookupKey = Key.substr(Sep + 1);
				const auto& Index = ExtLookup->Children[static_cast<unsigned>(Kind)];
				const auto It = Index.find(LookupKey);
				static const std::vector<std::size_t> EmptyIndices;
				const auto Actual = CollectCandidateFingerprints(*ExternalProgram, Kind, It == Index.end() ? EmptyIndices : It->second);
				if (Actual != Expected) return false;
			}
			if (Proof.bQueriedExternalUsingNamespaces)
			{
				std::vector<std::string> Actual;
				for (const auto& D : ExternalProgram->UsingNamespaces)
				{
					if (D.ModulePath == CurrentModulePath)
					{
						Actual.push_back(D.ScopeNamespace + '\x1F' + D.NamespaceName + '\x1F' +
						    std::to_string(D.Location.Line) + ':' + std::to_string(D.Location.Column));
					}
				}
			if (Actual != Proof.ExternalUsingNamespaces) return false;
		}
		return true;
	}

	bool VerifyParserLookupProof(
	    const VeroScriptParser::FLookupProof& Proof,
	    const FProgram* ExternalProgram,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& VisibleModulePaths,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const bool bFragmentForwardLookup,
	    const ModuleVisibility::FImportIndex* ImportIndex,
	    const FParserLookupContext* LookupContext)
	{
		return FParserLookupContext::VerifyLookupProofWithContext(Proof, ExternalProgram, CurrentModulePath,
		    VisibleModulePaths, HostTypeNames, bFragmentForwardLookup, ImportIndex, LookupContext);
	}

	bool VeroScriptParser::VerifyLookupProof(
	    const VeroScriptParser::FLookupProof& Proof,
	    const FProgram* ExternalProgram,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& VisibleModulePaths,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const bool bFragmentForwardLookup,
	    const ModuleVisibility::FImportIndex* ImportIndex)
	{
		return FParserLookupContext::VerifyLookupProofWithContext(Proof, ExternalProgram, CurrentModulePath,
		    VisibleModulePaths, HostTypeNames, bFragmentForwardLookup, ImportIndex, nullptr);
	}

	bool FParserLookupContext::FNamespaceCounts::Matches(const FProgram& Target) const noexcept
	{
		return bValid &&
		    Namespaces == Target.Namespaces.size() &&
		    Structs == Target.Structs.size() &&
		    Classes == Target.Classes.size() &&
		    Interfaces == Target.Interfaces.size() &&
		    Enums == Target.Enums.size() &&
		    TypeAliases == Target.TypeAliases.size() &&
		    Functions == Target.Functions.size() &&
		    TopLevelStatements == Target.TopLevelStatements.size();
	}

	void FParserLookupContext::FNamespaceCounts::Capture(const FProgram& Target) noexcept
	{
		Namespaces = Target.Namespaces.size();
		Structs = Target.Structs.size();
		Classes = Target.Classes.size();
		Interfaces = Target.Interfaces.size();
		Enums = Target.Enums.size();
		TypeAliases = Target.TypeAliases.size();
		Functions = Target.Functions.size();
		TopLevelStatements = Target.TopLevelStatements.size();
		bValid = true;
	}

	FParserLookupContext::FParserLookupContext(const FProgram& InProgram, const IHostBindingCatalog* Bindings)
	    : Program(InProgram), ImportIndex(InProgram.Imports)
	{
		if (Bindings)
		{
			for (const auto& Type : Bindings->GetTypes())
			{
				HostNames.insert(Type.Name);
			}
			for (const auto& Type : Bindings->GetTypeAliases())
			{
				HostNames.insert(Type.Name);
			}
			for (const auto& Type : Bindings->GetGenericTypeTemplates())
			{
				HostNames.insert(Type.Name);
			}
		}
		PreviousActive = ActiveLookupContextHead;
		ActiveLookupContextHead = this;
	}

	FParserLookupContext::~FParserLookupContext() noexcept
	{
		if (ActiveLookupContextHead == this)
		{
			ActiveLookupContextHead = PreviousActive;
		}
	}

	const FParserLookupContext* FParserLookupContext::FindActiveForProgram(
	    const FProgram* TargetProgram,
	    const ModuleVisibility::FImportIndex* TargetImportIndex) noexcept
	{
		if (!TargetProgram) return nullptr;
		for (const auto* Ctx = ActiveLookupContextHead; Ctx != nullptr; Ctx = Ctx->PreviousActive)
		{
			if (&Ctx->Program == TargetProgram &&
			    (!TargetImportIndex || &Ctx->ImportIndex == TargetImportIndex))
			{
				return Ctx;
			}
		}
		return nullptr;
	}

	std::shared_ptr<const VeroScriptParser::FParsedTypeLookup> FParserLookupContext::GetDeclarationLookup() const
	{
		if (!Declarations || !Declarations->Matches(Program))
		{
			auto Built = std::make_shared<VeroScriptParser::FParsedTypeLookup>();
			Built->Append(Program);
			Declarations = std::move(Built);
			Forward.clear();
			++IndexBuildStats.DeclarationIndexBuilds;
			ModuleAnalysisInternal::RecordLookupIndexDeclarationBuild();
		}
		return Declarations;
	}

	std::shared_ptr<const FNamespaceLookup> FParserLookupContext::GetNamespaceLookup() const
	{
		if (!NamespaceLookup || !NamespaceCounts.Matches(Program))
		{
			auto Built = std::make_shared<FNamespaceLookup>(Program);
			for (const auto& HostName : HostNames)
			{
				Built->Add(HostName, {}, true, false);
			}
			NamespaceLookup = std::move(Built);
			NamespaceCounts.Capture(Program);
			++IndexBuildStats.NamespaceIndexBuilds;
			ModuleAnalysisInternal::RecordLookupIndexNamespaceBuild();
		}
		return NamespaceLookup;
	}

	std::shared_ptr<const VeroScriptParser::FForwardTypeLookup> FParserLookupContext::GetFragmentForwardLookup(
	    const std::string& ModulePath) const
	{
		auto DeclLookup = GetDeclarationLookup();
		auto& Slot = Forward[ModulePath];
		if (!Slot || Slot->Declarations != DeclLookup)
		{
			auto Built = std::make_shared<VeroScriptParser::FForwardTypeLookup>();
			Built->Declarations = DeclLookup;
			Built->Module = ModulePath;
			const auto Add = [&](const auto& Decls, const bool bIsInterface)
			{
				for (std::size_t Position = 0; Position < Decls.size(); ++Position)
				{
					if ((Position & 255u) == 0u)
					{
						CheckAnalysisCancellation();
					}
					const auto& D = Decls[Position];
					if (ModuleVisibility::CanAccessSymbol(Program, D.ModulePath, D.bExported, Built->Module, &ImportIndex))
					{
						Built->Names.insert(D.Name);
						if (!D.Scope.DisplayName.empty())
						{
							Built->Names.insert(D.Scope.DisplayName);
						}
						if (bIsInterface)
						{
							Built->Interfaces.insert(D.Name);
						}
					}
				}
			};
			Add(Program.Structs, false);
			Add(Program.Classes, false);
			Add(Program.Interfaces, true);
			Add(Program.Enums, false);
			Add(Program.TypeAliases, false);
			Slot = std::move(Built);
			++IndexBuildStats.ForwardIndexBuilds;
			ModuleAnalysisInternal::RecordLookupIndexForwardBuild();
		}
		return Slot;
	}

	void FParserLookupContext::Attach(VeroScriptParser& Parser)
	{
		if (Parser.ExternalTypeProgram != &Program)
		{
			throw std::logic_error("parser lookup program mismatch");
		}
		Parser.ExternalTypeLookup = GetDeclarationLookup();
		Parser.ExternalForwardTypeLookup = GetFragmentForwardLookup(std::string(Parser.FileLabel));
		Parser.SetHostTypeNames(HostNames);
	}

	namespace
	{
		constexpr std::size_t MaxScopedTypeProofDepth = 32;
		constexpr std::size_t MaxScopedTypeProofNodes = 512;
		constexpr std::size_t MaxScopedTypeLocalAliases = 256;

		std::string_view TrimAsciiView(std::string_view Text) noexcept
		{
			while (!Text.empty() && std::isspace(static_cast<unsigned char>(Text.front())))
			{
				Text.remove_prefix(1);
			}
			while (!Text.empty() && std::isspace(static_cast<unsigned char>(Text.back())))
			{
				Text.remove_suffix(1);
			}
			return Text;
		}

		bool IsSimpleValueLiteral(std::string_view Text) noexcept
		{
			Text = TrimAsciiView(Text);
			if (Text.empty()) return false;
			if (Text == "true" || Text == "false") return true;
			if (Text.size() >= 3 && Text.front() == '\'' && Text.back() == '\'')
			{
				return true;
			}
			std::size_t Pos = 0;
			if (Text[Pos] == '+' || Text[Pos] == '-')
			{
				++Pos;
				if (Pos >= Text.size()) return false;
			}
			if (Pos + 2 <= Text.size() && Text[Pos] == '0' && (Text[Pos + 1] == 'x' || Text[Pos + 1] == 'X'))
			{
				Pos += 2;
				if (Pos >= Text.size()) return false;
				bool bHasDigit = false;
				while (Pos < Text.size() && (std::isxdigit(static_cast<unsigned char>(Text[Pos])) || Text[Pos] == '_'))
				{
					if (Text[Pos] != '_') bHasDigit = true;
					++Pos;
				}
				if (!bHasDigit) return false;
			}
			else
			{
				bool bHasDigit = false;
				while (Pos < Text.size() && (std::isdigit(static_cast<unsigned char>(Text[Pos])) || Text[Pos] == '_'))
				{
					if (Text[Pos] != '_') bHasDigit = true;
					++Pos;
				}
				if (!bHasDigit) return false;
			}
			while (Pos < Text.size() && (Text[Pos] == 'u' || Text[Pos] == 'U' || Text[Pos] == 'l' || Text[Pos] == 'L'))
			{
				++Pos;
			}
			return Pos == Text.size();
		}

		bool IsPrimitiveOrBuiltinScalarName(const std::string_view Name) noexcept
		{
			return ParserDetail::IsTypeKeyword(Name) ||
			    Runtime::IsPrimitiveValueTypeName(Name) ||
			    Name == "unsigned char" || Name == "unsigned short" ||
			    Name == "unsigned int" || Name == "unsigned long" ||
			    Name == "variant";
		}

		bool IsSoftYieldBuiltinName(const std::string_view Name) noexcept
		{
			return Name == "pair" || Name == "std.pair" ||
			    Name == "handle" || Name == "std.handle" ||
			    Name == "shared" || Name == "std.shared" ||
			    Name == "delegate" || Name == "std.delegate" ||
			    Name == "multicast_delegate" || Name == "std.multicast_delegate";
		}

		bool CheckContainerArity(const std::string_view Name, const bool bApplication, const std::size_t ArgCount) noexcept
		{
			if (!bApplication) return false;
			if (Name == "map" || Name == "multimap" || Name == "ordered_map" || Name == "ordered_multimap")
			{
				return ArgCount == 2;
			}
			if (Name == "priority_queue")
			{
				return ArgCount == 1 || ArgCount == 2;
			}
			if (ParserDetail::IsContainerTypeKeyword(Name))
			{
				return ArgCount == 1;
			}
			return false;
		}

		bool CheckSoftBuiltinArity(const std::string_view Name, const bool bApplication, const std::size_t ArgCount) noexcept
		{
			if (Name == "weak" || Name == "std.weak" ||
			    Name == "optional" || Name == "std.optional" ||
			    Name == "handle" || Name == "std.handle" ||
			    Name == "shared" || Name == "std.shared")
			{
				return bApplication && ArgCount == 1;
			}
			if (Name == "pair" || Name == "std.pair")
			{
				return bApplication && ArgCount == 2;
			}
			if (Name == "delegate" || Name == "std.delegate")
			{
				return bApplication && ArgCount >= 1 && ArgCount <= 4;
			}
			if (Name == "multicast_delegate" || Name == "std.multicast_delegate")
			{
				return (!bApplication && ArgCount == 0) || (bApplication && ArgCount <= 3);
			}
			if (Name == "type" || Name == "field_info" || Name == "method_info" ||
			    Name == "module_info" || Name == "function_info" || Name == "global_info" ||
			    Name == "enum_member_info" || Name == "source_node_info" || Name == "annotation_info" ||
			    Name == "annotation_argument_info" || Name == "comment_info" ||
			    Name == "annotation_definition_info" || Name == "parameter_info" ||
			    Name == "declaration_info")
			{
				return !bApplication && ArgCount == 0;
			}
			return false;
		}

		bool FindTopLevelTrailingBracket(const std::string_view View, std::size_t& OutOpenBracket) noexcept
		{
			if (View.size() < 3 || View.back() != ']') return false;
			int AngleDepth = 0;
			int ParenDepth = 0;
			int BracketDepth = 0;
			std::size_t LastTopOpen = std::string_view::npos;
			for (std::size_t I = 0; I < View.size(); ++I)
			{
				const char C = View[I];
				if (C == '<') ++AngleDepth;
				else if (C == '>' && (I == 0 || View[I - 1] != '-') && AngleDepth > 0) --AngleDepth;
				else if (C == '(') ++ParenDepth;
				else if (C == ')' && ParenDepth > 0) --ParenDepth;
				else if (C == '[')
				{
					if (AngleDepth == 0 && ParenDepth == 0 && BracketDepth == 0)
					{
						LastTopOpen = I;
					}
					++BracketDepth;
				}
				else if (C == ']')
				{
					if (BracketDepth == 0) return false;
					--BracketDepth;
					if (I + 1 == View.size() && AngleDepth == 0 && ParenDepth == 0 && BracketDepth == 0 && LastTopOpen != std::string_view::npos)
					{
						OutOpenBracket = LastTopOpen;
						return true;
					}
				}
			}
			return false;
		}

		bool TryParseScopedFunctionType(
		    const std::string_view View,
		    std::vector<std::string>& OutParamTypes,
		    std::string& OutReturnType)
		{
			if (Runtime::IsFunctionTypeName(View) && Runtime::ParseFunctionType(View, OutParamTypes, OutReturnType))
			{
				return true;
			}
			std::size_t PrefixLen = 0;
			if (View.rfind("fn", 0) == 0 && View.size() > 2 &&
			    (View[2] == '(' || std::isspace(static_cast<unsigned char>(View[2]))))
			{
				PrefixLen = 2;
			}
			else if (View.rfind("function", 0) == 0 && View.size() > 8 &&
			    (View[8] == '(' || std::isspace(static_cast<unsigned char>(View[8]))))
			{
				PrefixLen = 8;
			}
			else
			{
				return false;
			}
			std::size_t Pos = PrefixLen;
			while (Pos < View.size() && std::isspace(static_cast<unsigned char>(View[Pos]))) ++Pos;
			if (Pos >= View.size() || View[Pos] != '(') return false;
			const std::size_t OpenParen = Pos;
			int ParenDepth = 0;
			int AngleDepth = 0;
			int BracketDepth = 0;
			std::size_t CloseParen = std::string_view::npos;
			std::size_t ParamStart = OpenParen + 1;
			OutParamTypes.clear();
			OutReturnType.clear();
			for (std::size_t I = OpenParen; I < View.size(); ++I)
			{
				const char C = View[I];
				if (C == '(') ++ParenDepth;
				else if (C == ')')
				{
					--ParenDepth;
					if (ParenDepth == 0)
					{
						const std::string_view Tail = TrimAsciiView(View.substr(ParamStart, I - ParamStart));
						if (!Tail.empty()) OutParamTypes.emplace_back(Tail);
						CloseParen = I;
						break;
					}
				}
				else if (C == '<') ++AngleDepth;
				else if (C == '>' && (I == 0 || View[I - 1] != '-') && AngleDepth > 0) --AngleDepth;
				else if (C == '[') ++BracketDepth;
				else if (C == ']' && BracketDepth > 0) --BracketDepth;
				else if (C == ',' && ParenDepth == 1 && AngleDepth == 0 && BracketDepth == 0)
				{
					const std::string_view Part = TrimAsciiView(View.substr(ParamStart, I - ParamStart));
					if (Part.empty()) return false;
					OutParamTypes.emplace_back(Part);
					ParamStart = I + 1;
				}
			}
			if (CloseParen == std::string_view::npos) return false;
			std::size_t After = CloseParen + 1;
			while (After < View.size() && std::isspace(static_cast<unsigned char>(View[After]))) ++After;
			if (After + 2 > View.size() || View[After] != '-' || View[After + 1] != '>') return false;
			const std::string_view Ret = TrimAsciiView(View.substr(After + 2));
			if (Ret.empty()) return false;
			OutReturnType.assign(Ret);
			return true;
		}

		bool HasBalancedOuterParens(const std::string_view View) noexcept
		{
			if (View.size() < 2 || View.front() != '(' || View.back() != ')') return false;
			int Depth = 0;
			for (std::size_t I = 0; I < View.size(); ++I)
			{
				if (View[I] == '(') ++Depth;
				else if (View[I] == ')')
				{
					--Depth;
					if (Depth == 0 && I + 1 < View.size()) return false;
				}
			}
			return Depth == 0;
		}

		void AddTemplateParamBinding(
		    std::vector<FScopedTypeTemplateParamBinding>& Out,
		    const std::string& Name,
		    const ETemplateParameterKind Kind,
		    const bool bIsPack,
		    const std::string& ValueTypeName)
		{
			if (Name.empty()) return;
			for (const auto& Existing : Out)
			{
				if (Existing.Name == Name) return;
			}
			Out.push_back({Name, Kind, bIsPack, ValueTypeName});
		}

		const FScopedTypeTemplateParamBinding* FindTemplateParamBinding(
		    const FScopedTypeUseScopeSnapshot& Scope,
		    const std::string_view Name) noexcept
		{
			for (const auto& Param : Scope.TemplateParameters)
			{
				if (Param.Name == Name) return &Param;
			}
			return nullptr;
		}

		template<typename TDecl>
		void AppendTemplateParamSignature(const TDecl& Decl, std::string& Out)
		{
			if constexpr (std::is_same_v<TDecl, FEnumDecl>)
			{
				const auto& Enclosing = Decl.Scope.EnclosingTemplateParameters.GetParameters();
				Out += "E";
				Out += std::to_string(Enclosing.size());
				for (const auto& P : Enclosing)
				{
					Out += (P.Kind == ETemplateParameterKind::Value ? ":V" : ":T");
					Out += (P.bIsParameterPack ? "P" : "S");
					if (P.Kind == ETemplateParameterKind::Value)
					{
						Out += "(" + P.ValueTypeName + ")";
					}
				}
			}
			else
			{
				const auto& Params = Decl.TemplateParameters.GetParameters();
				if (!Params.empty())
				{
					Out += "P";
					Out += std::to_string(Params.size());
					Out += "/";
					Out += std::to_string(Decl.TemplateParameters.GetOwnCount());
					for (const auto& P : Params)
					{
						Out += (P.Kind == ETemplateParameterKind::Value ? ":V" : ":T");
						Out += (P.bIsParameterPack ? "P" : "S");
						if (P.HasDefault()) Out += "D";
						if (P.Kind == ETemplateParameterKind::Value)
						{
							Out += "(" + P.ValueTypeName + ")";
						}
					}
				}
				else
				{
					Out += "N";
					Out += std::to_string(Decl.TypeParams.size());
					Out += "/";
					Out += std::to_string(Decl.TypeParamDefaults.size());
				}
			}
		}

		template<typename TDecl>
		bool DeclarationAcceptsArity(const TDecl& Decl, const std::size_t SegmentArgs, const std::size_t TotalArgs)
		{
			if constexpr (std::is_same_v<TDecl, FEnumDecl>)
			{
				const std::size_t Enclosing = EnclosingTemplateParameterNames(Decl.Scope).size();
				return SegmentArgs == 0 && (TotalArgs == 0 || TotalArgs == Enclosing);
			}
			else
			{
				const auto& Params = Decl.TemplateParameters.GetParameters();
				const auto CheckRange = [](const std::size_t Count, const std::size_t Min, const std::size_t Max)
				{
					return Count >= Min && Count <= Max;
				};
				if (!Params.empty())
				{
					const std::size_t EnclosingCount = Decl.TemplateParameters.GetEnclosingCount();
					bool bTotalPack = false;
					std::size_t TotalRequired = 0;
					for (std::size_t I = 0; I < Params.size(); ++I)
					{
						if (Params[I].bIsParameterPack)
						{
							bTotalPack = true;
						}
						else if (!Params[I].HasDefault() &&
						    (I >= Decl.TypeParamDefaults.size() || Decl.TypeParamDefaults[I].empty()))
						{
							++TotalRequired;
						}
					}
					const std::size_t TotalMax = bTotalPack ? static_cast<std::size_t>(-1) : Params.size();
					if (CheckRange(TotalArgs, TotalRequired, TotalMax)) return true;

					bool bOwnPack = false;
					std::size_t OwnRequired = 0;
					for (std::size_t I = EnclosingCount; I < Params.size(); ++I)
					{
						if (Params[I].bIsParameterPack)
						{
							bOwnPack = true;
						}
						else if (!Params[I].HasDefault() &&
						    (I >= Decl.TypeParamDefaults.size() || Decl.TypeParamDefaults[I].empty()))
						{
							++OwnRequired;
						}
					}
					const std::size_t OwnMax = bOwnPack ? static_cast<std::size_t>(-1) : (Params.size() - EnclosingCount);
					return CheckRange(SegmentArgs, OwnRequired, OwnMax);
				}
				const std::size_t TotalCount = Decl.TypeParams.size();
				std::size_t Required = TotalCount;
				while (Required > 0 && Required <= Decl.TypeParamDefaults.size() &&
				    !Decl.TypeParamDefaults[Required - 1].empty())
				{
					--Required;
				}
				if (CheckRange(TotalArgs, Required, TotalCount)) return true;
				const std::size_t OwnCount = OwnTemplateParameterCount(Decl.Scope);
				return CheckRange(SegmentArgs, OwnCount < Required ? 0 : (Required - (TotalCount - OwnCount)), OwnCount);
			}
		}

		struct FScopedDeclMatch
		{
			ETypeMemberDeclarationKind Kind = ETypeMemberDeclarationKind::Struct;
			std::size_t Index = 0;
			std::size_t ImportRank = 0;
			std::string Fingerprint;
			const FTypeAliasDecl* AliasDecl = nullptr;
			bool bMatchesArity = true;
		};
	} // namespace

	class FParserLookupContext::FScopedTypeProofEvaluator
	{
	public:
			FScopedTypeProofEvaluator(
			    const FProgram& InProgram,
			    const std::unordered_set<std::string>& InHostNames,
			    const ModuleVisibility::FImportIndex* InImportIndex,
			    const FParserLookupContext* InLookupContext)
			    : Program(InProgram)
			    , HostNames(InHostNames)
			    , ImportIndex(InImportIndex)
			    , LookupContext(InLookupContext)
			{
				if (!LookupContext)
				{
					LookupContext = FParserLookupContext::FindActiveForProgram(&Program, ImportIndex);
				}
				if (LookupContext && &LookupContext->GetProgram() != &Program)
				{
					LookupContext = nullptr;
				}
				if (LookupContext)
				{
					SharedDeclLookup = LookupContext->GetDeclarationLookup();
					DeclLookup = SharedDeclLookup.get();
					if (&HostNames == &LookupContext->GetHostNames() || HostNames == LookupContext->GetHostNames())
					{
						SharedNsLookup = LookupContext->GetNamespaceLookup();
						NsLookup = SharedNsLookup.get();
					}
				}
				else
				{
					LocalDeclLookup.Append(Program);
					DeclLookup = &LocalDeclLookup;
				}
			}

			const FNamespaceLookup& GetNsLookup()
			{
				if (!NsLookup)
				{
					LocalNsLookup = std::make_unique<FNamespaceLookup>(Program);
					for (const auto& HostName : HostNames)
					{
						LocalNsLookup->Add(HostName, {}, true, false);
					}
					NsLookup = LocalNsLookup.get();
				}
				return *NsLookup;
			}

			FTypeMemberLookupView MakeLookupView() const
			{
				return {DeclLookup,
				    [](const void* Ctx, const FProgram&, const ETypeMemberDeclarationKind Kind,
				        const std::string& Name) -> const std::vector<std::size_t>&
				    {
					    return static_cast<const VeroScriptParser::FParsedTypeLookup*>(Ctx)->Names(Kind, Name);
				    },
				    [](const void* Ctx, const FProgram&, const ETypeMemberDeclarationKind Kind,
				        const std::string& Module, const std::string& Scope, const std::string& Owner,
				        const std::string& Member) -> const std::vector<std::size_t>&
				    {
					    return static_cast<const VeroScriptParser::FParsedTypeLookup*>(Ctx)->Nested(
					        Kind, Module, Scope, Owner, Member);
				    }};
			}

			std::size_t GetImportRank(const std::string& RefModule, const std::string& TargetModule)
			{
				if (TargetModule == RefModule || TargetModule.empty() || RefModule.empty())
				{
					return 0;
				}
				auto& Ranks = ImportRankCache[RefModule];
				if (Ranks.empty())
				{
					Ranks.emplace(RefModule, 0);
					std::size_t NextDirect = 1;
					std::vector<std::string> Queue;
					for (const auto& Imp : Program.Imports)
					{
						if (Imp.ImporterModulePath == RefModule && !Imp.ResolvedPath.empty())
						{
							if (Ranks.emplace(Imp.ResolvedPath, NextDirect).second)
							{
								++NextDirect;
							}
							Queue.push_back(Imp.ResolvedPath);
						}
					}
					std::size_t NextTransitive = 100000;
					std::unordered_set<std::string> Visited;
					for (std::size_t Head = 0; Head < Queue.size(); ++Head)
					{
						const std::string Current = Queue[Head];
						if (!Visited.insert(Current).second) continue;
						for (const auto& Imp : Program.Imports)
						{
							if (Imp.bReExport && Imp.ImporterModulePath == Current && !Imp.ResolvedPath.empty())
							{
								if (Ranks.emplace(Imp.ResolvedPath, NextTransitive).second)
								{
									++NextTransitive;
								}
								Queue.push_back(Imp.ResolvedPath);
							}
						}
					}
				}
				const auto It = Ranks.find(TargetModule);
				return It != Ranks.end() ? It->second : 200000u;
			}

			std::vector<FScopedDeclMatch> FindVisibleDeclarations(
			    const std::string& Name,
			    const std::string& RefModule,
			    const bool bCheckArity,
			    const std::size_t SegmentArgs,
			    const std::size_t TotalArgs)
			{
				std::vector<FScopedDeclMatch> Matches;
				const auto CollectKind = [&](const auto& Decls, const ETypeMemberDeclarationKind Kind)
				{
					std::unordered_set<std::size_t> Seen;
					const auto VisitIndices = [&](const std::vector<std::size_t>& Indices)
					{
						for (const std::size_t Idx : Indices)
						{
							if (Idx >= Decls.size() || !Seen.insert(Idx).second) continue;
							const auto& D = Decls[Idx];
							if (!ModuleVisibility::CanAccessSymbol(Program, D.ModulePath, D.bExported, RefModule, ImportIndex))
							{
								continue;
							}
							FScopedDeclMatch Match;
							Match.Kind = Kind;
							Match.Index = Idx;
							Match.ImportRank = GetImportRank(RefModule, D.ModulePath);
							Match.bMatchesArity = !bCheckArity || DeclarationAcceptsArity(D, SegmentArgs, TotalArgs);
							std::string Fp;
							Fp.reserve(D.ModulePath.size() + D.Name.size() + 64);
							Fp += std::to_string(static_cast<unsigned>(Kind));
							Fp += '|';
							Fp += std::to_string(Match.ImportRank);
							Fp += '|';
							Fp += D.ModulePath;
							Fp += '|';
							Fp += D.bExported ? '1' : '0';
							Fp += '|';
							Fp += D.Name;
							Fp += '|';
							Fp += D.Scope.Id;
							Fp += '|';
							Fp += D.Scope.ScopeId;
							Fp += '|';
							Fp += D.Scope.OwnerTypeName;
							Fp += '|';
							Fp += D.Scope.DisplayName;
							Fp += '|';
							Fp += std::to_string(static_cast<unsigned>(D.Scope.Access));
							Fp += '|';
							AppendTemplateParamSignature(D, Fp);
							if constexpr (std::is_same_v<std::decay_t<decltype(D)>, FTypeAliasDecl>)
							{
								Fp += '|';
								Fp += D.TypeName;
								Match.AliasDecl = &D;
							}
							Match.Fingerprint = std::move(Fp);
							Matches.push_back(std::move(Match));
						}
					};
					VisitIndices(DeclLookup->Names(Kind, Name));
					VisitIndices(DeclLookup->ByDisplayName(Kind, Name));
				};
				CollectKind(Program.Structs, ETypeMemberDeclarationKind::Struct);
				CollectKind(Program.Classes, ETypeMemberDeclarationKind::Class);
				CollectKind(Program.Interfaces, ETypeMemberDeclarationKind::Interface);
				CollectKind(Program.Enums, ETypeMemberDeclarationKind::Enum);
				CollectKind(Program.TypeAliases, ETypeMemberDeclarationKind::Alias);

				std::sort(Matches.begin(), Matches.end(), [](const FScopedDeclMatch& A, const FScopedDeclMatch& B)
				{
					if (A.ImportRank != B.ImportRank) return A.ImportRank < B.ImportRank;
					return A.Fingerprint < B.Fingerprint;
				});
				return Matches;
			}

			FScopedTypeUseScopeSnapshot MakeAliasScope(const FTypeAliasDecl& Alias) const
			{
				FScopedTypeUseScopeSnapshot Child;
				Child.bValid = true;
				Child.ModulePath = Alias.ModulePath;
				if (Alias.DeclarationContext)
				{
					Child.Namespace = Alias.DeclarationContext->Namespace;
					Child.TypeOwner = Alias.DeclarationContext->TypeOwner;
					if (Alias.DeclarationContext->TypeScope)
					{
						Child.TypeScopeId = Alias.DeclarationContext->TypeScope->Id;
						Child.TypeScopeOwnerName = Alias.DeclarationContext->TypeScope->OwnerTypeName;
						Child.TypeScopeModulePath = Alias.DeclarationContext->TypeScope->ModulePath;
					}
					Child.bAllowInternalBuiltins = Alias.DeclarationContext->bAllowInternalBuiltins;
				}
				else
				{
					Child.TypeOwner = Alias.Scope.OwnerTypeName;
					Child.TypeScopeId = Alias.Scope.ScopeId;
					Child.TypeScopeOwnerName = Alias.Scope.OwnerTypeName;
					Child.TypeScopeModulePath = Alias.Scope.ModulePath;
				}
				for (const auto& P : Alias.TemplateParameters.GetParameters())
				{
					AddTemplateParamBinding(Child.TemplateParameters, P.Name, P.Kind, P.bIsParameterPack, P.ValueTypeName);
				}
				for (const auto& P : Alias.Scope.EnclosingTemplateParameters.GetParameters())
				{
					AddTemplateParamBinding(Child.TemplateParameters, P.Name, P.Kind, P.bIsParameterPack, P.ValueTypeName);
				}
				for (const auto& Name : Alias.TypeParams)
				{
					AddTemplateParamBinding(Child.TemplateParameters, Name, ETemplateParameterKind::Type, false, {});
				}
				for (const auto& Name : Alias.Scope.EnclosingTypeParameters)
				{
					AddTemplateParamBinding(Child.TemplateParameters, Name, ETemplateParameterKind::Type, false, {});
				}
				return Child;
			}

			bool ResolveType(
			    std::string_view Raw,
			    const FScopedTypeUseScopeSnapshot& Scope,
			    const bool bAllowValueArg,
			    const bool bInsidePackExpansion,
			    bool& bOutUsedPack,
			    const std::size_t Depth,
			    std::unordered_set<std::string>& ActiveAliases,
			    std::size_t& VisitedNodes,
			    std::string& OutSig)
			{
				if (Depth >= MaxScopedTypeProofDepth || ++VisitedNodes > MaxScopedTypeProofNodes)
				{
					return false;
				}
				std::string_view View = TrimAsciiView(Raw);
				if (View.empty()) return false;

				bool bPackExpansion = false;
				if (View.size() >= 3 && View.substr(View.size() - 3) == "...")
				{
					View = TrimAsciiView(View.substr(0, View.size() - 3));
					bPackExpansion = true;
				}
				bool bRef = false;
				if (!View.empty() && View.back() == '&')
				{
					View = TrimAsciiView(View.substr(0, View.size() - 1));
					bRef = true;
				}
				bool bTrailingConst = false;
				if (Runtime::HasTrailingConstQualifier(View))
				{
					View = TrimAsciiView(Runtime::StripTrailingConstQualifier(View));
					bTrailingConst = true;
				}
				bool bLeadingConst = false;
				if (Runtime::HasLeadingConstQualifier(View))
				{
					View = TrimAsciiView(Runtime::StripLeadingConstQualifier(View));
					bLeadingConst = true;
				}
				if (View.empty()) return false;

				OutSig += "Q(";
				OutSig += bLeadingConst ? '1' : '0';
				OutSig += bTrailingConst ? '1' : '0';
				OutSig += bRef ? '1' : '0';
				OutSig += bPackExpansion ? '1' : '0';
				OutSig += "):";

				if (bPackExpansion)
				{
					bool bLocalUsedPack = false;
					if (!ResolveType(View, Scope, bAllowValueArg, true, bLocalUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig))
					{
						return false;
					}
					if (!bLocalUsedPack)
					{
						return false;
					}
					return true;
				}

				while (HasBalancedOuterParens(View))
				{
					View = TrimAsciiView(View.substr(1, View.size() - 2));
					if (View.empty()) return false;
				}

				// Function types: fn(...) -> R or function(...) -> R
				{
					std::vector<std::string> ParamTypes;
					std::string ReturnType;
					if (TryParseScopedFunctionType(View, ParamTypes, ReturnType))
					{
						OutSig += "FN(";
						for (std::size_t I = 0; I < ParamTypes.size(); ++I)
						{
							if (I != 0) OutSig += ',';
							if (!ResolveType(ParamTypes[I], Scope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig))
							{
								return false;
							}
						}
						OutSig += ")->";
						return ResolveType(ReturnType, Scope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig);
					}
				}

				if (Runtime::IsScriptArgsArrayTypeName(View))
				{
					OutSig += "PRIM(string[])";
					return true;
				}

				// Array suffixes: T[], T[N], T[2][3]
				std::size_t OpenBracket = std::string_view::npos;
				if (FindTopLevelTrailingBracket(View, OpenBracket))
				{
					const std::string_view ElemView = TrimAsciiView(View.substr(0, OpenBracket));
					const std::string_view DimView = TrimAsciiView(View.substr(OpenBracket + 1, View.size() - OpenBracket - 2));
					if (ElemView.empty()) return false;
					if (DimView.empty())
					{
						OutSig += "DYNARR[";
						if (!ResolveType(ElemView, Scope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig))
						{
							return false;
						}
						OutSig += ']';
						return true;
					}
					std::string ParsedElem;
					std::uint32_t ParsedLen = 0;
					if (Runtime::ParseNativeArrayType(View, ParsedElem, ParsedLen))
					{
						OutSig += "ARR[" + std::to_string(ParsedLen) + "](";
						if (!ResolveType(ParsedElem, Scope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig))
						{
							return false;
						}
						OutSig += ')';
						return true;
					}
					// Symbolic array dimension: only provable if it is a known non-pack value template parameter.
					const auto* ValParam = FindTemplateParamBinding(Scope, DimView);
					if (ValParam && ValParam->Kind == ETemplateParameterKind::Value && !ValParam->bIsParameterPack)
					{
						OutSig += "ARR[VPARAM:" + ValParam->Name + ":" + ValParam->ValueTypeName + "](";
						if (!ResolveType(ElemView, Scope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig))
						{
							return false;
						}
						OutSig += ')';
						return true;
					}
					return false;
				}

				// Template value arguments (literals or value template parameters)
				if (bAllowValueArg)
				{
					if (!bLeadingConst && !bTrailingConst && !bRef && IsSimpleValueLiteral(View))
					{
						OutSig += "VLIT(";
						OutSig += View;
						OutSig += ')';
						return true;
					}
					if (const auto* Param = FindTemplateParamBinding(Scope, View);
					    Param && Param->Kind == ETemplateParameterKind::Value)
					{
						if (Param->bIsParameterPack)
						{
							if (!bInsidePackExpansion) return false;
							bOutUsedPack = true;
						}
						OutSig += "VPARAM(" + Param->Name + ":" + Param->ValueTypeName + ":" + (Param->bIsParameterPack ? "P" : "S") + ")";
						return true;
					}
				}

				if (IsPrimitiveOrBuiltinScalarName(View))
				{
					OutSig += "PRIM(";
					OutSig += View;
					OutSig += ')';
					return true;
				}

				const bool bRootQualified = (View.rfind("::", 0) == 0);
				std::vector<FTypePathSegment> Segments;
				if (!ParseTypePath(View, Segments) || Segments.empty())
				{
					return false;
				}

				// Template type parameter in scope
				if (!bRootQualified && Segments.size() == 1)
				{
					if (const auto* Param = FindTemplateParamBinding(Scope, Segments[0].Name))
					{
						if (Param->Kind != ETemplateParameterKind::Type || Segments[0].bApplication)
						{
							return false;
						}
						if (Param->bIsParameterPack)
						{
							if (!bInsidePackExpansion) return false;
							bOutUsedPack = true;
						}
						OutSig += "TPARAM(" + Param->Name + ":" + (Param->bIsParameterPack ? "P" : "S") + ")";
						return true;
					}
				}

				// Local type alias in scope
				if (!bRootQualified)
				{
					for (const auto& [AliasName, AliasTarget] : Scope.LocalAliases)
					{
						if (AliasName == Segments[0].Name)
						{
							const std::string CycleKey = "$local:" + Scope.ModulePath + ":" + AliasName;
							if (!ActiveAliases.insert(CycleKey).second)
							{
								return false;
							}
							OutSig += "LALIAS(" + AliasName + "->" + AliasTarget + ")[";
							std::string Expanded = AliasTarget;
							if (Segments[0].bApplication)
							{
								Expanded += '<';
								for (std::size_t A = 0; A < Segments[0].Arguments.size(); ++A)
								{
									if (A != 0) Expanded += ',';
									Expanded += Segments[0].Arguments[A];
								}
								Expanded += '>';
							}
							for (std::size_t S = 1; S < Segments.size(); ++S)
							{
								Expanded += '.';
								Expanded += Segments[S].Name;
								if (Segments[S].bApplication)
								{
									Expanded += '<';
									for (std::size_t A = 0; A < Segments[S].Arguments.size(); ++A)
									{
										if (A != 0) Expanded += ',';
										Expanded += Segments[S].Arguments[A];
									}
									Expanded += '>';
								}
							}
							const bool bOk = ResolveType(Expanded, Scope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig);
							ActiveAliases.erase(CycleKey);
							OutSig += ']';
							return bOk;
						}
					}
				}

				const std::string& RefModule = Scope.ModulePath;
				std::string Path;
				std::vector<std::string> AccumulatedArgs;
				if (bRootQualified)
				{
					OutSig += "ROOT:";
				}

				for (std::size_t SegIdx = 0; SegIdx < Segments.size(); ++SegIdx)
				{
					const auto& Seg = Segments[SegIdx];
					const std::string ParentPath = Path;
					if (!Path.empty()) Path += '.';
					Path += Seg.Name;

					if (Seg.bApplication)
					{
						OutSig += "ARGS<";
						for (std::size_t A = 0; A < Seg.Arguments.size(); ++A)
						{
							if (A != 0) OutSig += ',';
							if (!ResolveType(Seg.Arguments[A], Scope, true, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig))
							{
								return false;
							}
						}
						OutSig += ">";
					}

					const std::size_t TotalArgsHere = AccumulatedArgs.size() + Seg.Arguments.size();

					if (SegIdx + 1 < Segments.size())
					{
						auto MidMatches = FindVisibleDeclarations(Path, RefModule, Seg.bApplication, Seg.Arguments.size(), TotalArgsHere);
						if (MidMatches.empty() && !ParentPath.empty())
						{
							const auto ViewLookup = MakeLookupView();
							const auto Binding = FindTypeMember(Program, nullptr, ParentPath, AccumulatedArgs, Seg.Name, RefModule, nullptr, &ViewLookup);
							if (Binding.bAmbiguous) return false;
							if (!Binding.Name.empty())
							{
								OutSig += "INHERIT(" + Binding.Name + ")";
								Path = Binding.Name;
								AccumulatedArgs = Binding.OwnerArguments;
								MidMatches = FindVisibleDeclarations(Path, RefModule, Seg.bApplication, Seg.Arguments.size(), AccumulatedArgs.size() + Seg.Arguments.size());
							}
						}
						if (!MidMatches.empty())
						{
							OutSig += "MID[";
							for (const auto& M : MidMatches)
							{
								OutSig += M.Fingerprint;
								OutSig += ';';
							}
							OutSig += ']';
							if (MidMatches.front().AliasDecl)
							{
								const auto& Alias = *MidMatches.front().AliasDecl;
								const std::string CycleKey = "$alias:" + Alias.ModulePath + "|" + Alias.Scope.Id + "|" + Alias.Name;
								if (!ActiveAliases.insert(CycleKey).second) return false;
								std::string Expanded = Alias.TypeName;
								for (std::size_t Rest = SegIdx + 1; Rest < Segments.size(); ++Rest)
								{
									Expanded += '.';
									Expanded += Segments[Rest].Name;
									if (Segments[Rest].bApplication)
									{
										Expanded += '<';
										for (std::size_t A = 0; A < Segments[Rest].Arguments.size(); ++A)
										{
											if (A != 0) Expanded += ',';
											Expanded += Segments[Rest].Arguments[A];
										}
										Expanded += '>';
									}
								}
								const auto AliasScope = MakeAliasScope(Alias);
								const bool bOk = ResolveType(Expanded, AliasScope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig);
								ActiveAliases.erase(CycleKey);
								return bOk;
							}
						}
						else if (!Seg.bApplication &&
						    (StandardLibrary::IsNamespace(Path) || GetNsLookup().Contains(Program, Path, RefModule, ImportIndex)))
						{
							OutSig += "NS(" + Path + ").";
						}
						AccumulatedArgs.insert(AccumulatedArgs.end(), Seg.Arguments.begin(), Seg.Arguments.end());
						continue;
					}

					// Final segment
					auto FinalMatches = FindVisibleDeclarations(Path, RefModule, Seg.bApplication, Seg.Arguments.size(), TotalArgsHere);
					if (FinalMatches.empty() && !bRootQualified && Segments.size() == 1)
					{
						if (!Scope.TypeOwner.empty())
						{
							FinalMatches = FindVisibleDeclarations(Scope.TypeOwner + "." + Path, RefModule, Seg.bApplication, Seg.Arguments.size(), TotalArgsHere);
						}
						if (FinalMatches.empty() && !Scope.Namespace.empty())
						{
							FinalMatches = FindVisibleDeclarations(Scope.Namespace + "." + Path, RefModule, Seg.bApplication, Seg.Arguments.size(), TotalArgsHere);
						}
					}
					if (FinalMatches.empty() && !ParentPath.empty())
					{
						const auto ViewLookup = MakeLookupView();
						const auto Binding = FindTypeMember(Program, nullptr, ParentPath, AccumulatedArgs, Seg.Name, RefModule, nullptr, &ViewLookup);
						if (Binding.bAmbiguous) return false;
						if (!Binding.Name.empty())
						{
							OutSig += "INHERIT(" + Binding.Name + ")";
							Path = Binding.Name;
							AccumulatedArgs = Binding.OwnerArguments;
							FinalMatches = FindVisibleDeclarations(Path, RefModule, Seg.bApplication, Seg.Arguments.size(), AccumulatedArgs.size() + Seg.Arguments.size());
						}
					}
					const std::string_view StdCanon = StandardLibrary::ResolveTypeName(Path);
					if (FinalMatches.empty() && !StdCanon.empty() && StdCanon != Path)
					{
						FinalMatches = FindVisibleDeclarations(std::string(StdCanon), RefModule, Seg.bApplication, Seg.Arguments.size(), TotalArgsHere);
					}

					// Check whether any visible script declaration matches the arity.
					const bool bHasArityMatch = std::any_of(FinalMatches.begin(), FinalMatches.end(),
					    [](const FScopedDeclMatch& M) { return M.bMatchesArity; });

					if (!FinalMatches.empty() && (!Seg.bApplication || bHasArityMatch))
					{
						OutSig += "DECL[";
						for (const auto& M : FinalMatches)
						{
							OutSig += M.Fingerprint;
							OutSig += ';';
						}
						OutSig += ']';
						for (const auto& M : FinalMatches)
						{
							if (M.AliasDecl && M.bMatchesArity)
							{
								const auto& Alias = *M.AliasDecl;
								const std::string CycleKey = "$alias:" + Alias.ModulePath + "|" + Alias.Scope.Id + "|" + Alias.Name;
								if (!ActiveAliases.insert(CycleKey).second)
								{
									return false;
								}
								OutSig += "->ALIAS(";
								const auto AliasScope = MakeAliasScope(Alias);
								const bool bOk = ResolveType(Alias.TypeName, AliasScope, false, bInsidePackExpansion, bOutUsedPack, Depth + 1, ActiveAliases, VisitedNodes, OutSig);
								ActiveAliases.erase(CycleKey);
								OutSig += ')';
								if (!bOk) return false;
							}
						}
						return true;
					}

					// Record non-matching script decls (if any) so shadowing changes invalidate.
					OutSig += "DECL[";
					for (const auto& M : FinalMatches)
					{
						OutSig += M.Fingerprint;
						OutSig += ';';
					}
					OutSig += ']';

					if (!FinalMatches.empty() && Seg.bApplication && !bHasArityMatch && !IsSoftYieldBuiltinName(Path))
					{
						return false;
					}

					const std::string CanonicalShell = StdCanon.empty() ? Path : std::string(StdCanon);
					if (HostNames.count(Path) != 0 || (!StdCanon.empty() && HostNames.count(CanonicalShell) != 0))
					{
						OutSig += "HOST(" + Path + ")";
						return true;
					}
					if (CheckContainerArity(CanonicalShell, Seg.bApplication, Seg.Arguments.size()))
					{
						OutSig += "CONTAINER(" + CanonicalShell + ")";
						return true;
					}
					if (CheckSoftBuiltinArity(Path, Seg.bApplication, Seg.Arguments.size()) ||
					    (!StdCanon.empty() && CheckSoftBuiltinArity(StdCanon, Seg.bApplication, Seg.Arguments.size())))
					{
						OutSig += "SOFT(" + CanonicalShell + ")";
						return true;
					}
					// Unknown shell or unresolved type -> safely abandon reuse.
					return false;
				}
				return false;
			}

			void AppendSourceShadowProbe(
			    const std::string& SourceName,
			    const FScopedTypeUseScopeSnapshot& Scope,
			    std::string& OutSig)
			{
				std::string_view View = TrimAsciiView(SourceName);
				if (View.empty() || View.rfind("::", 0) == 0) return;
				if (Runtime::HasLeadingConstQualifier(View))
				{
					View = TrimAsciiView(Runtime::StripLeadingConstQualifier(View));
				}
				std::string Normalized(View);
				for (std::size_t At = 0; (At = Normalized.find("::", At)) != std::string::npos;)
				{
					Normalized.replace(At, 2, ".");
					++At;
				}
				std::size_t End = 0;
				while (End < Normalized.size() &&
				    (std::isalnum(static_cast<unsigned char>(Normalized[End])) || Normalized[End] == '_'))
				{
					++End;
				}
				if (End == 0) return;
				const std::string Head = Normalized.substr(0, End);
				if (IsPrimitiveOrBuiltinScalarName(Head)) return;

				OutSig += "|SHADOW(" + Head + "):";
				const auto EmitScopeProbe = [&](const std::string& Query)
				{
					const auto Decls = FindVisibleDeclarations(Query, Scope.ModulePath, false, 0, 0);
					OutSig += Query + "=";
					for (const auto& D : Decls)
					{
						OutSig += D.Fingerprint + ';';
					}
					OutSig += '|';
				};
				EmitScopeProbe(Head);
				if (!Scope.TypeOwner.empty())
				{
					EmitScopeProbe(Scope.TypeOwner + "." + Head);
				}
				if (!Scope.Namespace.empty())
				{
					std::string Ns = Scope.Namespace;
					while (!Ns.empty())
					{
						EmitScopeProbe(Ns + "." + Head);
						const auto Dot = Ns.rfind('.');
						if (Dot == std::string::npos) break;
						Ns.resize(Dot);
					}
				}
				OutSig += "H=";
				OutSig += (HostNames.count(Head) != 0 ? '1' : '0');
				OutSig += "|UN=";
				for (const auto& U : Program.UsingNamespaces)
				{
					if (U.ModulePath == Scope.ModulePath)
					{
						OutSig += U.ScopeNamespace + ":" + U.NamespaceName + ";";
					}
				}
			}

		private:
			const FProgram& Program;
			const std::unordered_set<std::string>& HostNames;
			const ModuleVisibility::FImportIndex* ImportIndex = nullptr;
			const FParserLookupContext* LookupContext = nullptr;
			std::shared_ptr<const VeroScriptParser::FParsedTypeLookup> SharedDeclLookup;
			VeroScriptParser::FParsedTypeLookup LocalDeclLookup;
			const VeroScriptParser::FParsedTypeLookup* DeclLookup = nullptr;
			std::shared_ptr<const FNamespaceLookup> SharedNsLookup;
			std::unique_ptr<FNamespaceLookup> LocalNsLookup;
			const FNamespaceLookup* NsLookup = nullptr;
		std::unordered_map<std::string, std::unordered_map<std::string, std::size_t>> ImportRankCache;
	};

	bool FParserLookupContext::EvaluateScopedTypeResolution(
	    const std::string& Name,
	    const std::string& SourceName,
	    const FScopedTypeUseScopeSnapshot& Scope,
	    const FProgram& Program,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const ModuleVisibility::FImportIndex* ImportIndex,
	    const FParserLookupContext* LookupContext,
	    std::string& OutSignature)
	{
		FScopedTypeProofEvaluator Evaluator(Program, HostTypeNames, ImportIndex, LookupContext);
		std::unordered_set<std::string> ActiveAliases;
		std::size_t VisitedNodes = 0;
		bool bUsedPack = false;
		OutSignature.clear();
		if (!Evaluator.ResolveType(Name, Scope, false, false, bUsedPack, 0, ActiveAliases, VisitedNodes, OutSignature))
		{
			return false;
		}
		Evaluator.AppendSourceShadowProbe(SourceName, Scope, OutSignature);
		return true;
	}

	FScopedTypeUseScopeSnapshot CaptureScopedTypeUseScope(
	    const FScopedTypeUse& Use,
	    const FDeferredSyntax* FallbackContext)
	{
		FScopedTypeUseScopeSnapshot Snapshot;
		const FDeferredSyntax* Ctx = Use.Context ? Use.Context.get() : FallbackContext;
		if (!Ctx && Use.ContextModule.empty() && Use.Location.FileLabel.empty())
		{
			return Snapshot;
		}
		Snapshot.bValid = true;
		Snapshot.ModulePath = (Ctx && !Ctx->ModulePath.empty())
		    ? Ctx->ModulePath
		    : (!Use.ContextModule.empty() ? Use.ContextModule : std::string(Use.Location.FileLabel));
		if (Ctx)
		{
			Snapshot.Namespace = Ctx->Namespace;
			Snapshot.TypeOwner = !Ctx->TypeOwner.empty() ? Ctx->TypeOwner : Use.ContextType;
			Snapshot.bAllowInternalBuiltins = Ctx->bAllowInternalBuiltins;
			if (Ctx->TypeScope)
			{
				Snapshot.TypeScopeId = Ctx->TypeScope->Id;
				Snapshot.TypeScopeOwnerName = Ctx->TypeScope->OwnerTypeName;
				Snapshot.TypeScopeModulePath = Ctx->TypeScope->ModulePath;
			}
			for (const auto& P : Ctx->CallableTemplateParameters.GetParameters())
			{
				AddTemplateParamBinding(Snapshot.TemplateParameters, P.Name, P.Kind, P.bIsParameterPack, P.ValueTypeName);
			}
			std::vector<std::string> ValueNames;
			ValueNames.reserve(Ctx->ValueParameters.size());
			for (const auto& [Name, _] : Ctx->ValueParameters) ValueNames.push_back(Name);
			std::sort(ValueNames.begin(), ValueNames.end());
			for (const auto& Name : ValueNames)
			{
				const auto& P = Ctx->ValueParameters.at(Name);
				AddTemplateParamBinding(Snapshot.TemplateParameters, P.Name.empty() ? Name : P.Name,
				    ETemplateParameterKind::Value, P.bIsParameterPack, P.ValueTypeName);
			}
			if (Ctx->TypeScope)
			{
				for (const auto& P : Ctx->TypeScope->EnclosingTemplateParameters.GetParameters())
				{
					AddTemplateParamBinding(Snapshot.TemplateParameters, P.Name, P.Kind, P.bIsParameterPack, P.ValueTypeName);
				}
			}
			for (const auto& Name : Ctx->TypeParameters)
			{
				AddTemplateParamBinding(Snapshot.TemplateParameters, Name, ETemplateParameterKind::Type, false, {});
			}
			for (const auto& Name : Ctx->FunctionTypeParameters)
			{
				AddTemplateParamBinding(Snapshot.TemplateParameters, Name, ETemplateParameterKind::Type, false, {});
			}
			if (Ctx->TypeScope)
			{
				for (const auto& Name : Ctx->TypeScope->EnclosingTypeParameters)
				{
					AddTemplateParamBinding(Snapshot.TemplateParameters, Name, ETemplateParameterKind::Type, false, {});
				}
			}
			std::sort(Snapshot.TemplateParameters.begin(), Snapshot.TemplateParameters.end(),
			    [](const FScopedTypeTemplateParamBinding& A, const FScopedTypeTemplateParamBinding& B)
			    {
				    return A.Name < B.Name;
			    });

			if (Ctx->Bindings && Ctx->Bindings->Arena)
			{
				const auto& Bindings = *Ctx->Bindings;
				std::unordered_set<std::string> SeenAliases;
				for (auto It = Bindings.Aliases.rbegin(); It != Bindings.Aliases.rend(); ++It)
				{
					for (auto Head = *It; Head != EmptyBindingHead && Head < Bindings.RecordCount;)
					{
						const auto& Record = Bindings.Arena->Get(Head);
						if (!Record.Name.empty() && SeenAliases.insert(Record.Name).second)
						{
							if (Snapshot.LocalAliases.size() >= MaxScopedTypeLocalAliases)
							{
								Snapshot.bValid = false;
								return Snapshot;
							}
							Snapshot.LocalAliases.emplace_back(Record.Name, Record.Type);
						}
						if (Record.Previous != EmptyBindingHead && Record.Previous >= Head)
						{
							break;
						}
						Head = Record.Previous;
					}
				}
			}
		}
		else
		{
			Snapshot.TypeOwner = Use.ContextType;
		}
		return Snapshot;
	}

	FScopedTypeUseProof CaptureScopedTypeUseProof(
	    const FScopedTypeUse& Use,
	    const FDeferredSyntax* FallbackContext,
	    const FProgram& Program,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const ModuleVisibility::FImportIndex* ImportIndex,
	    const FParserLookupContext* LookupContext)
	{
		FScopedTypeUseProof Proof;
		Proof.Name = Use.Name;
		Proof.SourceName = Use.SourceName;
		Proof.Scope = CaptureScopedTypeUseScope(Use, FallbackContext);
		if (!Proof.Scope.bValid || Proof.Name.empty())
		{
			return Proof;
		}
		if (Proof.Scope.ModulePath.empty())
		{
			Proof.Scope.ModulePath = CurrentModulePath;
		}
		std::string Signature;
		if (!FParserLookupContext::EvaluateScopedTypeResolution(
		        Proof.Name, Proof.SourceName, Proof.Scope, Program, HostTypeNames, ImportIndex, LookupContext, Signature))
		{
			return Proof;
		}
		Proof.ResolutionSignature = std::move(Signature);
		Proof.bValid = true;
		return Proof;
	}

	bool VerifyScopedTypeUseProof(
	    const FScopedTypeUseProof& Proof,
	    const FProgram& Program,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const ModuleVisibility::FImportIndex* ImportIndex,
	    const FParserLookupContext* LookupContext)
	{
		if (!Proof.bValid || !Proof.Scope.bValid || Proof.Name.empty())
		{
			return false;
		}
		FScopedTypeUseScopeSnapshot EffectiveScope = Proof.Scope;
		if (EffectiveScope.ModulePath.empty())
		{
			EffectiveScope.ModulePath = CurrentModulePath;
		}
		std::string Signature;
		if (!FParserLookupContext::EvaluateScopedTypeResolution(
		        Proof.Name, Proof.SourceName, EffectiveScope, Program, HostTypeNames, ImportIndex, LookupContext, Signature))
		{
			return false;
		}
		return Signature == Proof.ResolutionSignature;
	}

	bool VerifyScopedTypeUseProofs(
	    const std::vector<FScopedTypeUseProof>& Proofs,
	    const FProgram& Program,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const ModuleVisibility::FImportIndex* ImportIndex,
	    const FParserLookupContext* LookupContext)
	{
		if (Proofs.empty()) return true;
		for (const auto& Proof : Proofs)
		{
			if (!VerifyScopedTypeUseProof(Proof, Program, CurrentModulePath, HostTypeNames, ImportIndex, LookupContext))
			{
				return false;
			}
		}
		return true;
	}
}
