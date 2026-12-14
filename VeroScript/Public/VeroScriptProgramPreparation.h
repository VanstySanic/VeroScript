// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptAnnotationProcessing.h"
#include "VeroScriptCompileProcessing.h"
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace VeroScript
{
	struct FProgram;
	struct FNativeFunction;
	class FPreparedProgram;

	class IHostBindingCatalog;
	struct FProgramPreparationResult
	{
		bool Succeeded() const
		{
			return bool(Prepared);
		}

		std::shared_ptr<const FPreparedProgram> Prepared;
		std::vector<FScriptError> Diagnostics;
		std::vector<FAnnotationDependency> Dependencies;
	};

	enum class EBodyDeltaRejectReason : std::uint8_t
	{
		None = 0,
		InvalidInput,
		CandidateNotReusable,
		CandidateHasDiagnostics,
		HostMismatch,
		ConfigOrLimitsMismatch,
		ProcessorIncompatible,
		DependenciesChanged,
		ModuleGraphChanged,
		NonBodyRegionChanged,
		UnsupportedDeclarationShape,
		BodyParseFailed,
		GeneratedOpRelocationFailed,
		UnprovableShift,
		ScopeOrValidationFailed,
		Cancelled
	};

	struct FBodyOnlyDeltaOptions
	{
		FAnnotationProcessingOptions Annotation;
		FCompileProcessingOptions Processing;
		const std::vector<FNativeFunction>* Natives = nullptr;
		const IHostBindingCatalog* Bindings = nullptr;
		// When true, allows rebinding to a different host catalog instance ONLY when
		// strict semantic equivalence is proven (matching canonical catalog digest,
		// native signatures, host types/aliases/annotations, and no unprovable
		// compile-time callback divergence).
		bool bAllowEquivalentHostRebind = false;
		// Previous candidate must have been produced without diagnostics.
		bool bPreviousDiagnosticFree = true;
	};

	struct FBodyOnlyDeltaResult
	{
		bool bApplied = false;
		EBodyDeltaRejectReason RejectReason = EBodyDeltaRejectReason::None;
		std::string RejectDetail;
		FProgramPreparationResult Preparation;
		std::vector<std::string> ModifiedModules;
		std::size_t ReplacedBodies = 0;
		bool bHostRebound = false;
	};

	class FProgramPreparationSeal
	{
		friend class VeroScriptProgramPreparation;
		FProgramPreparationSeal(std::string Host, std::string Configuration)
		    : HostFingerprint(std::move(Host)), ConfigurationFingerprint(std::move(Configuration))
		{
		}
		std::string HostFingerprint, ConfigurationFingerprint;
	};
	class FPreparedProgram
	{
	public:
		const FProgram &GetProgram() const
		{
			return *Program;
		}
		const std::vector<FAnnotationDeclarationView> &GetDeclarations() const
		{
			return Declarations;
		}
		const std::vector<FAnnotationDependency> &GetDependencies() const
		{
			return Dependencies;
		}
		const std::vector<FCompileGenerationOperation> &GetGeneratedOperations() const
		{
			return GetCompileGeneratedOperations();
		}
		const std::vector<FGeneratedDeclarationDocument> &GetGeneratedDocuments() const;
		const std::string &GetFingerprint() const
		{
			return Fingerprint;
		}
		bool IsCacheable() const
		{
			return bCacheable;
		}
		bool MatchesHost(const std::vector<FNativeFunction> *, const IHostBindingCatalog *) const;
		const FSourceMetadataSnapshot &GetSourceMetadata() const;
		const std::vector<FCompileGenerationOperation> &GetCompileGeneratedOperations() const;
		bool MatchesProcessing(const FCompileProcessingOptions &, const IHostBindingCatalog * = nullptr) const;
		bool MatchesDependencies(const FCompileProcessingOptions &) const;

	private:
		friend class VeroScriptProgramPreparation;
		std::shared_ptr<const FProgram> Program;
		std::vector<FAnnotationDeclarationView> Declarations;
		std::vector<FAnnotationDependency> Dependencies;
		std::vector<FAnnotationGenerationOperation> Operations;
		std::string Fingerprint, HostFingerprint, SemanticHostFingerprint;
		std::unordered_map<std::string, std::string> RawModuleSources;
		std::unordered_map<std::string, std::uint64_t> SourceDocumentHashes;
		bool bCacheable = true;
	};
	class VeroScriptProgramPreparation
	{
	public:
		// Eligibility/identity for a cache lookup before declaration preparation.
		// Combine with the loader's complete source/resolution fingerprints and the
		// compiler build identity. Processor, package replay and host-bound inputs
		// require the normal prepared-program dependency/identity validation.
		static bool TryGetCacheInputFingerprint(const FProgram &, const FAnnotationProcessingOptions &,
		    std::string &OutFingerprint, const std::vector<FNativeFunction> * = nullptr,
		    const IHostBindingCatalog * = nullptr);
		static bool MatchesHost(const FProgram &, const std::vector<FNativeFunction> *,
		    const IHostBindingCatalog *);
		static FProgramPreparationResult Prepare(std::unique_ptr<FProgram>,
		    const FAnnotationProcessingOptions & = {},
		    const std::vector<FNativeFunction> * = nullptr,
		    const IHostBindingCatalog * = nullptr);
		static FProgramPreparationResult Prepare(const FProgram &, const FAnnotationProcessingOptions & = {},
		    const std::vector<FNativeFunction> * = nullptr,
		    const IHostBindingCatalog * = nullptr);
		static FProgramPreparationResult PrepareWithProcessing(std::unique_ptr<FProgram>,
		    const FCompileProcessingOptions &, const std::vector<FNativeFunction> * = nullptr,
		    const IHostBindingCatalog * = nullptr);
		// UP-05 shared body-only incremental preparation. Leaves CurrentProgram untouched
		// and performs zero extension-task side effects on rejection.
		static FBodyOnlyDeltaResult TryPrepareBodyOnlyDelta(
		    const FPreparedProgram &PreviousPrepared,
		    const FProgram &CurrentProgram,
		    const FBodyOnlyDeltaOptions &Options = {});
	};
} // namespace VeroScript
