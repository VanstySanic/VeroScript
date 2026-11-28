// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace VeroScript
{
	struct FCompileFileInput
	{
		std::string PhysicalPath;
		std::string Sha256;
		std::uint64_t Size = 0;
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

		std::vector<FCompileFileInput> Files;
		std::vector<FCompileInputResolution> Resolutions;
		std::vector<std::string> ReuseFailures;
		std::uint64_t ModuleResolutionFingerprint = 0;
		bool bComplete = true;
		bool bCacheable = false;
	};
}
