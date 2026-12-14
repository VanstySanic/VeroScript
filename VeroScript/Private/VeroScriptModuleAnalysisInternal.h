// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptAst.h"
#include "VeroScriptModuleAnalysis.h"
#include "VeroScriptModuleVisibility.h"
#include "Parser/VeroScriptParserLookup.h"

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace VeroScript::ModuleAnalysisInternal
{
	struct FDeferredFragmentStats
	{
		std::size_t ParsedFragments = 0;
		std::size_t ReusedFragments = 0;
		std::size_t MissNotWritten = 0;
		std::size_t MissEvicted = 0;
		std::size_t ProofFailed = 0;
		std::size_t CloneFailed = 0;
		std::size_t NotWrittenTooLarge = 0;
		std::size_t NotWrittenIncompleteProof = 0;
		std::size_t Evictions = 0;
		std::size_t ScopedTypeProofHits = 0;
		std::size_t ScopedTypeProofFailed = 0;
		std::size_t LookupIndexDeclarationBuilds = 0;
		std::size_t LookupIndexNamespaceBuilds = 0;
		std::size_t LookupIndexForwardBuilds = 0;
		std::size_t ParsedGeneratedDeclarations = 0;
		std::size_t ReusedGeneratedDeclarations = 0;
		std::size_t GeneratedDeclCacheProofFailed = 0;
		std::size_t GeneratedDeclCacheEvictions = 0;
	};

	struct FGeneratedDeclarationRequest
	{
		std::string Key;
		std::string ModulePath;
		const FProgram* Program = nullptr;
		const std::unordered_set<std::string>* HostNames = nullptr;
		const ModuleVisibility::FImportIndex* ImportIndex = nullptr;
		const FParserLookupContext* LookupContext = nullptr;
		const FDeferredSyntax* OwnerContext = nullptr;
		std::size_t SourceBytes = 0;
	};

	struct FDeferredFragmentRequest
	{
		const FDeferredSyntax* Deferred = nullptr;
		const FProgram* Program = nullptr;
		const std::unordered_set<std::string>* HostNames = nullptr;
		const ModuleVisibility::FImportIndex* ImportIndex = nullptr;
		const FParserLookupContext* LookupContext = nullptr;
		bool bBody = false;
		bool bOutlineOnly = false;
	};

	bool HasActiveSession();

	bool TryReuseDeferredBody(
	    const FDeferredFragmentRequest& Request,
	    std::unique_ptr<FBlockStmt>& OutBody,
	    std::vector<std::shared_ptr<const void>>& OutAnchors);

	bool TryReuseDeferredExpr(
	    const FDeferredFragmentRequest& Request,
	    std::unique_ptr<FExpr>& OutExpr,
	    std::vector<std::shared_ptr<const void>>& OutAnchors);

	void StoreDeferredBody(
	    const FDeferredFragmentRequest& Request,
	    const FBlockStmt& Body,
	    std::shared_ptr<const VeroScriptParser::FLookupProof> Proof,
	    std::vector<std::shared_ptr<const void>> Anchors);

	void StoreDeferredExpr(
	    const FDeferredFragmentRequest& Request,
	    const FExpr& Expr,
	    std::shared_ptr<const VeroScriptParser::FLookupProof> Proof,
	    std::vector<std::shared_ptr<const void>> Anchors);

	void RecordDeferredFragmentParsed();
	void RecordDeferredFragmentReused();
	void RecordLookupIndexDeclarationBuild();
	void RecordLookupIndexNamespaceBuild();
	void RecordLookupIndexForwardBuild();

	bool TryReuseGeneratedDeclaration(
	    const FGeneratedDeclarationRequest& Request,
	    std::unique_ptr<FProgram>& OutPart,
	    std::vector<std::shared_ptr<const void>>& OutAnchors);

	void StoreGeneratedDeclaration(
	    const FGeneratedDeclarationRequest& Request,
	    const FProgram& Part,
	    std::shared_ptr<const VeroScriptParser::FLookupProof> Proof,
	    std::vector<std::shared_ptr<const void>> Anchors);

	void RecordGeneratedDeclarationParsed();
	void RecordGeneratedDeclarationReused();

	FDeferredFragmentStats ConsumeActiveDeferredStats();
	void GetActiveSessionMemory(std::size_t& OutCurrentBytes, std::size_t& OutPeakBytes);
}
