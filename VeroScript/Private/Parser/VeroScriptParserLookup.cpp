// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptParserLookup.h"

#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptModuleVisibility.h"
#include "VeroScriptParserDetail.h"
#include "VeroScriptStandardLibrary.h"
#include "VeroScriptNamespaceLookup.h"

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

	bool VerifyParserLookupProof(
	    const VeroScriptParser::FLookupProof& Proof,
	    const FProgram* ExternalProgram,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& VisibleModulePaths,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const bool bFragmentForwardLookup,
	    const ModuleVisibility::FImportIndex* ImportIndex)
	{
		return VeroScriptParser::VerifyLookupProof(Proof, ExternalProgram, CurrentModulePath,
		    VisibleModulePaths, HostTypeNames, bFragmentForwardLookup, ImportIndex);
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
		VeroScriptParser::FParsedTypeLookup ExtLookup;
		if (ExternalProgram && (!Proof.ExternalTypeNameQueries.empty() ||
		    !Proof.ExternalNestedTypeQueries.empty() ||
		    (!bFragmentForwardLookup && (!Proof.ExternalForwardTypeQueries.empty() || !Proof.ExternalForwardInterfaceQueries.empty()))))
		{
			ExtLookup.Append(*ExternalProgram);
		}
		if (!Proof.ExternalForwardTypeQueries.empty() || !Proof.ExternalForwardInterfaceQueries.empty())
		{
			if (bFragmentForwardLookup)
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
					const bool Actual = HasExported(ExternalProgram->Structs, ExtLookup.Structs, Name) ||
					    HasExported(ExternalProgram->Classes, ExtLookup.Classes, Name) ||
					    HasExported(ExternalProgram->Interfaces, ExtLookup.Interfaces, Name) ||
					    HasExported(ExternalProgram->Enums, ExtLookup.Enums, Name) ||
					    HasExported(ExternalProgram->TypeAliases, ExtLookup.Aliases, Name);
					if (Actual != Expected) return false;
				}
				for (const auto& [Name, Expected] : Proof.ExternalForwardInterfaceQueries)
				{
					const bool Actual = HasExported(ExternalProgram->Interfaces, ExtLookup.Interfaces, Name);
					if (Actual != Expected) return false;
				}
			}
		}
		if (!Proof.NamespaceQueries.empty())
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
		for (const auto& [Key, Expected] : Proof.ExternalTypeNameQueries)
		{
			const auto Sep = Key.find('\x1F');
			if (Sep == std::string::npos) return false;
			const auto Kind = static_cast<ETypeMemberDeclarationKind>(std::stoul(Key.substr(0, Sep)));
			const std::string Name = Key.substr(Sep + 1);
			const auto Actual = CollectCandidateFingerprints(*ExternalProgram, Kind, ExtLookup.Names(Kind, Name));
			if (Actual != Expected) return false;
		}
		for (const auto& [Key, Expected] : Proof.ExternalNestedTypeQueries)
		{
			const auto Sep = Key.find('\x1F');
			if (Sep == std::string::npos) return false;
			const auto Kind = static_cast<ETypeMemberDeclarationKind>(std::stoul(Key.substr(0, Sep)));
			const std::string LookupKey = Key.substr(Sep + 1);
			const auto& Index = ExtLookup.Children[static_cast<unsigned>(Kind)];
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
	}

	void FParserLookupContext::Attach(VeroScriptParser& Parser)
	{
		if (Parser.ExternalTypeProgram != &Program)
		{
			throw std::logic_error("parser lookup program mismatch");
		}
		if (!Declarations || !Declarations->Matches(Program))
		{
			auto Built = std::make_shared<VeroScriptParser::FParsedTypeLookup>();
			Built->Append(Program);
			Declarations = std::move(Built);
			Forward.clear();
		}
		Parser.ExternalTypeLookup = Declarations;
		auto& Visible = Forward[std::string(Parser.FileLabel)];
		Parser.ExternalForwardTypeLookup = Visible;
		(void)Parser.GetExternalForwardTypeLookup(&ImportIndex);
		Visible = Parser.ExternalForwardTypeLookup;
		Parser.SetHostTypeNames(HostNames);
	}
}
