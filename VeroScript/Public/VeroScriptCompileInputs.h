// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace VeroScript
{
	inline constexpr std::uint32_t CompileInputProofVersion = 3;

	enum class ECompileInputPurpose : std::uint32_t
	{
		None = 0,
		ScriptSource = 1u << 0,
		LibraryArtifact = 1u << 1,
		CompileExtension = 1u << 2,
		ProcessorDependency = 1u << 3,
		Resource = 1u << 4,
		Unknown = 1u << 5,
		RuntimeResourceReference = 1u << 6
	};

	inline constexpr std::uint32_t CompileInputPurposeMask(ECompileInputPurpose Purpose) noexcept
	{
		return static_cast<std::uint32_t>(Purpose);
	}

	inline constexpr bool IsPureRuntimeResourcePurposeMask(std::uint32_t PurposeMask) noexcept
	{
		return PurposeMask == CompileInputPurposeMask(ECompileInputPurpose::RuntimeResourceReference);
	}

	struct FCompileFileInput
	{
		std::string PhysicalPath;
		std::string Sha256;
		std::uint64_t Size = 0;
		std::uint32_t PurposeMask = 0;
	};

	struct FCompileInputResolution
	{
		std::string RequestedPath;
		// Empty for an absent candidate. A new file can shadow a later match.
		std::string PhysicalPath;
	};

	struct FCompileInputSnapshot
	{
		// Compare the build plan and compile options separately before reusing a result.
		bool AreInputsCurrent() const;
		// For callers that validate file digests as part of a larger transaction.
		bool AreResolutionsCurrent() const;
		// True when this snapshot carries the current proof version including generation phases.
		bool HasGenerationPhaseProof() const noexcept
		{
			return ProofVersion == CompileInputProofVersion && bIncludesGenerationPhases && bComplete && bCacheable &&
			    !Files.empty() && ReuseFailures.empty();
		}

		std::vector<FCompileFileInput> Files;
		std::vector<FCompileInputResolution> Resolutions;
		std::vector<std::string> ReuseFailures;
		std::uint64_t ModuleResolutionFingerprint = 0;
		std::uint32_t ProofVersion = CompileInputProofVersion;
		bool bComplete = true;
		bool bCacheable = false;
		bool bIncludesGenerationPhases = true;
	};
}
