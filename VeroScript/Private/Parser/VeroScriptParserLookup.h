// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptParser.h"
#include "VeroScriptModuleVisibility.h"
#include "TypeSupport/VeroScriptTypeMemberBinding.h"

namespace VeroScript
{
	class IHostBindingCatalog;
	class FNamespaceLookup;
	class FParserLookupContext;

	struct VeroScriptParser::FParsedTypeLookup
	{
		const FProgram* Owner = nullptr;
		FTypeNameIndex Structs;
		FTypeNameIndex Classes;
		FTypeNameIndex Interfaces;
		FTypeNameIndex Enums;
		FTypeNameIndex Aliases;
		FTypeNameIndex AliasPrefixes;
		// Only actual nested declarations populate these maps. Flat programs do
		// not pay for a child entry for every top-level declaration.
		FTypeNameIndex Children[5];
		// Indexed by Scope.DisplayName when it differs from Name (nested/scoped types).
		FTypeNameIndex DisplayNames[5];
		std::size_t StructCount = 0;
		std::size_t ClassCount = 0;
		std::size_t InterfaceCount = 0;
		std::size_t EnumCount = 0;
		std::size_t AliasCount = 0;

		bool Matches(const FProgram& Program) const;
		void Append(const FProgram& Program);
		const std::vector<std::size_t>& Names(ETypeMemberDeclarationKind Kind, const std::string& Name) const;
		const std::vector<std::size_t>& ByDisplayName(ETypeMemberDeclarationKind Kind, const std::string& DisplayName) const;
		const std::vector<std::size_t>& Nested(ETypeMemberDeclarationKind Kind,
			const std::string& Module, const std::string& Scope, const std::string& OwnerName,
			const std::string& Member) const;
	};

	struct VeroScriptParser::FForwardTypeLookup
	{
		std::shared_ptr<const FParsedTypeLookup> Declarations;
		std::string Module;
		std::unordered_set<std::string> Names;
		std::unordered_set<std::string> Interfaces;
	};

	struct VeroScriptParser::FLookupProof
	{
		static constexpr std::size_t MaxQueries = 4096;
		bool bComplete = true;
		std::unordered_map<std::string, bool> HostTypeQueries;
		std::unordered_map<std::string, bool> ExternalForwardTypeQueries;
		std::unordered_map<std::string, bool> ExternalForwardInterfaceQueries;
		std::unordered_map<std::string, bool> NamespaceQueries;
		std::unordered_map<std::string, std::vector<std::string>> ExternalTypeNameQueries;
		std::unordered_map<std::string, std::vector<std::string>> ExternalNestedTypeQueries;
		bool bQueriedExternalUsingNamespaces = false;
		std::vector<std::string> ExternalUsingNamespaces;

		std::size_t TotalQueries() const noexcept
		{
			return HostTypeQueries.size() + ExternalForwardTypeQueries.size() +
			    ExternalForwardInterfaceQueries.size() + NamespaceQueries.size() +
			    ExternalTypeNameQueries.size() + ExternalNestedTypeQueries.size();
		}
	};

	bool VerifyParserLookupProof(
	    const VeroScriptParser::FLookupProof& Proof,
	    const FProgram* ExternalProgram,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& VisibleModulePaths,
	    const std::unordered_set<std::string>& HostTypeNames,
	    bool bFragmentForwardLookup,
	    const ModuleVisibility::FImportIndex* ImportIndex = nullptr,
	    const FParserLookupContext* LookupContext = nullptr);

	struct FScopedTypeTemplateParamBinding
	{
		std::string Name;
		ETemplateParameterKind Kind = ETemplateParameterKind::Type;
		bool bIsParameterPack = false;
		std::string ValueTypeName;
	};

	// Minimal, stable, self-contained scope description captured for cached
	// scoped type uses without retaining FDeferredSyntax or binding arenas.
	struct FScopedTypeUseScopeSnapshot
	{
		bool bValid = false;
		bool bAllowInternalBuiltins = false;
		std::string ModulePath;
		std::string Namespace;
		std::string TypeOwner;
		std::string TypeScopeId;
		std::string TypeScopeOwnerName;
		std::string TypeScopeModulePath;
		std::vector<FScopedTypeTemplateParamBinding> TemplateParameters;
		// Innermost-first local type alias bindings (Name -> TargetType).
		std::vector<std::pair<std::string, std::string>> LocalAliases;
	};

	struct FScopedTypeUseProof
	{
		bool bValid = false;
		std::string Name;
		std::string SourceName;
		FScopedTypeUseScopeSnapshot Scope;
		std::string ResolutionSignature;
	};

	FScopedTypeUseScopeSnapshot CaptureScopedTypeUseScope(
	    const FScopedTypeUse& Use,
	    const FDeferredSyntax* FallbackContext = nullptr);

	FScopedTypeUseProof CaptureScopedTypeUseProof(
	    const FScopedTypeUse& Use,
	    const FDeferredSyntax* FallbackContext,
	    const FProgram& Program,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const ModuleVisibility::FImportIndex* ImportIndex = nullptr,
	    const FParserLookupContext* LookupContext = nullptr);

	bool VerifyScopedTypeUseProof(
	    const FScopedTypeUseProof& Proof,
	    const FProgram& Program,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const ModuleVisibility::FImportIndex* ImportIndex = nullptr,
	    const FParserLookupContext* LookupContext = nullptr);

	bool VerifyScopedTypeUseProofs(
	    const std::vector<FScopedTypeUseProof>& Proofs,
	    const FProgram& Program,
	    const std::string& CurrentModulePath,
	    const std::unordered_set<std::string>& HostTypeNames,
	    const ModuleVisibility::FImportIndex* ImportIndex = nullptr,
	    const FParserLookupContext* LookupContext = nullptr);

	// One deferred-resolution stage owns this cache after imports are resolved.
	// A new stage takes a fresh snapshot of the import graph.
	class FParserLookupContext
	{
	public:
		struct FIndexBuildStats
		{
			std::size_t DeclarationIndexBuilds = 0;
			std::size_t NamespaceIndexBuilds = 0;
			std::size_t ForwardIndexBuilds = 0;
		};

		FParserLookupContext(const FProgram& Program, const IHostBindingCatalog* Bindings);
		~FParserLookupContext() noexcept;
		FParserLookupContext(const FParserLookupContext&) = delete;
		FParserLookupContext& operator=(const FParserLookupContext&) = delete;
		FParserLookupContext(FParserLookupContext&&) = delete;
		FParserLookupContext& operator=(FParserLookupContext&&) = delete;

		void Attach(VeroScriptParser& Parser);
		const FProgram& GetProgram() const noexcept { return Program; }
		const std::unordered_set<std::string>& GetHostNames() const noexcept { return HostNames; }
		const ModuleVisibility::FImportIndex& GetImportIndex() const noexcept { return ImportIndex; }
		const FIndexBuildStats& GetIndexBuildStats() const noexcept { return IndexBuildStats; }

		std::shared_ptr<const VeroScriptParser::FParsedTypeLookup> GetDeclarationLookup() const;
		std::shared_ptr<const FNamespaceLookup> GetNamespaceLookup() const;
		std::shared_ptr<const VeroScriptParser::FForwardTypeLookup> GetFragmentForwardLookup(
		    const std::string& ModulePath) const;

		static const FParserLookupContext* FindActiveForProgram(
		    const FProgram* TargetProgram,
		    const ModuleVisibility::FImportIndex* TargetImportIndex = nullptr) noexcept;

		static bool VerifyLookupProofWithContext(
		    const VeroScriptParser::FLookupProof& Proof,
		    const FProgram* ExternalProgram,
		    const std::string& CurrentModulePath,
		    const std::unordered_set<std::string>& VisibleModulePaths,
		    const std::unordered_set<std::string>& HostTypeNames,
		    bool bFragmentForwardLookup,
		    const ModuleVisibility::FImportIndex* ImportIndex,
		    const FParserLookupContext* LookupContext);

		static bool EvaluateScopedTypeResolution(
		    const std::string& Name,
		    const std::string& SourceName,
		    const FScopedTypeUseScopeSnapshot& Scope,
		    const FProgram& Program,
		    const std::unordered_set<std::string>& HostTypeNames,
		    const ModuleVisibility::FImportIndex* ImportIndex,
		    const FParserLookupContext* LookupContext,
		    std::string& OutSignature);

	private:
		class FScopedTypeProofEvaluator;
		struct FNamespaceCounts
		{
			std::size_t Namespaces = 0;
			std::size_t Structs = 0;
			std::size_t Classes = 0;
			std::size_t Interfaces = 0;
			std::size_t Enums = 0;
			std::size_t TypeAliases = 0;
			std::size_t Functions = 0;
			std::size_t TopLevelStatements = 0;
			bool bValid = false;

			bool Matches(const FProgram& Target) const noexcept;
			void Capture(const FProgram& Target) noexcept;
		};

		const FProgram& Program;
		const ModuleVisibility::FImportIndex ImportIndex;
		mutable std::shared_ptr<const VeroScriptParser::FParsedTypeLookup> Declarations;
		mutable std::shared_ptr<const FNamespaceLookup> NamespaceLookup;
		mutable FNamespaceCounts NamespaceCounts;
		mutable std::unordered_map<std::string, std::shared_ptr<const VeroScriptParser::FForwardTypeLookup>> Forward;
		std::unordered_set<std::string> HostNames;
		mutable FIndexBuildStats IndexBuildStats;
		const FParserLookupContext* PreviousActive = nullptr;
	};
}
