// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptProgramPreparation.h"
#include "VeroScriptPreprocessor.h"
#include "VeroScriptToolingTypes.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace VeroScript::Tooling::Detail
{
	/**
	 * Immutable previous-version prepared snapshot held in the bounded cross-edit
	 * candidate container. Never returned as an exact current-version hit; only
	 * supplied as an immutable candidate input for cross-edit delta preparation (UP-05).
	 */
	struct FPreparedCandidateSnapshot
	{
		std::array<std::uint8_t, 32> ExactDigest{};
		std::array<std::uint8_t, 32> FamilyDigest{};
		std::string EntryModulePath;
		std::uint64_t WorkspaceVersion = 0;
		std::shared_ptr<const FPreparedProgram> Prepared;
		std::vector<FAnnotationDependency> Dependencies;
		std::vector<std::string> LoadedModulePaths;
		const IHostBindingCatalog* Bindings = nullptr;
		std::uint64_t BindingRevision = 0;
		std::size_t EstimatedBytes = 0;
		bool bThreadBound = false;
		bool bDiagnosticFree = false;
	};

	class FPreparedQuerySession
	{
	public:
		FPreparedQuerySession();
		~FPreparedQuerySession();
		FPreparedQuerySession(const FPreparedQuerySession&) = delete;
		FPreparedQuerySession& operator=(const FPreparedQuerySession&) = delete;

		// Creates the next workspace-version session sharing the bounded cross-edit
		// candidate container and telemetry store while isolating active requests.
		static std::shared_ptr<FPreparedQuerySession> CreateNextVersion(const FPreparedQuerySession& Previous);

		void Retire();
		bool IsRetired() const;
		std::uint64_t GetWorkspaceVersion() const;

		FPreparedQueryStatsSnapshot GetStats() const;
		void ResetStats() const;
		void RecordQueryKindMetrics(EWorkspaceQueryKind Kind, double QueryMilliseconds, bool bStale = false) const;

		// Cross-edit immutable candidate container management (UP-05 / J13).
		void SetCandidateLimits(std::size_t MaxEntries, std::size_t MaxEstimatedBytes);
		void RevokeCandidatesForPath(std::string_view Path);
		void RevokeCandidatesForHost(const IHostBindingCatalog* Bindings);
		void RevokeAllCandidates();
		std::size_t CandidateCount() const;

		std::shared_ptr<const FPreparedCandidateSnapshot> FindPreviousCandidate(
			const FProgram& Program,
			const FAnnotationProcessingOptions& Annotation,
			const FCompileProcessingOptions& Processing,
			const std::vector<std::string_view>& Defines,
			const std::vector<FPredefinedMacro>& PredefinedMacros,
			const IHostBindingCatalog* Bindings) const;

		// Computes the streaming vs-pqs-v3 exact key digest without mutating session state.
		static bool ComputeExactKeyDigest(
			const FProgram& Program,
			const FAnnotationProcessingOptions& Annotation,
			const FCompileProcessingOptions& Processing,
			const std::vector<std::string_view>& Defines,
			const std::vector<FPredefinedMacro>& PredefinedMacros,
			const IHostBindingCatalog* Bindings,
			std::array<std::uint8_t, 32>& OutDigest,
			EPreparedQuerySkipReason* OutSkipReason = nullptr);

	private:
		friend class FPreparedQueryScope;
		struct FImpl;
		explicit FPreparedQuerySession(std::unique_ptr<FImpl> InImpl);
		std::unique_ptr<FImpl> Impl;
	};

	class FPreparedQueryScope
	{
	public:
		explicit FPreparedQueryScope(
			std::shared_ptr<FPreparedQuerySession> Session,
			std::optional<EWorkspaceQueryKind> QueryKind = std::nullopt);
		~FPreparedQueryScope();
		FPreparedQueryScope(const FPreparedQueryScope&) = delete;
		FPreparedQueryScope& operator=(const FPreparedQueryScope&) = delete;

		// Takes ownership of Program only when it can safely share preparation.
		static std::optional<FProgramPreparationResult> TryPrepare(
			std::unique_ptr<FProgram>& Program,
			const FAnnotationProcessingOptions& Annotation,
			const FCompileProcessingOptions& Processing,
			const std::vector<std::string_view>& Defines,
			const std::vector<FPredefinedMacro>& PredefinedMacros,
			const IHostBindingCatalog* Bindings);
		static void CheckCurrent();
		static bool IsCurrentSessionRetired();

		static void RecordNotEntered(EPreparedQuerySkipReason Reason);
		static void RecordSkip(EPreparedQuerySkipReason Reason);
		static void RecordTerminal(EPreparedQueryTerminalOutcome Outcome);
		static void RecordDeltaRejected();
		static const char* SkipReasonStageName(EPreparedQuerySkipReason Reason);

	private:
		static thread_local const FPreparedQueryScope* Current;
		std::shared_ptr<FPreparedQuerySession> Session;
		std::optional<EWorkspaceQueryKind> QueryKind;
		const FPreparedQueryScope* Previous;
	};
}
