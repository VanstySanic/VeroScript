// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "Compiler/VeroScriptEmissionCache.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace VeroScript::DiskIncrementalCache
{
	inline constexpr char Magic[4] = {'V', 'S', 'I', 'C'};
	inline constexpr std::uint32_t FormatVersion = 2;
	inline constexpr std::size_t DefaultMaxCacheBytes = 64u * 1024u * 1024u;

	struct FDiskCacheStats
	{
		std::size_t Hits = 0;
		std::size_t Misses = 0;
		std::size_t Writes = 0;
		std::size_t Invalidations = 0;
	};

	// Returns the deterministic shard filename for a normalized module path.
	std::string MakeModuleCacheFileName(const std::string& ModulePath);

	// Loads persisted FRelocatableFunctionRecord entries for the given module paths into Cache.
	// Any I/O error, version/contract mismatch, or SHA-256 checksum failure is silently handled
	// (recording Invalidations / Misses) and never fails or throws.
	void LoadModulesIntoCache(
	    const std::string& CacheDirectory,
	    const std::vector<std::string>& ModulePaths,
	    FCompileEmissionCache& Cache,
	    std::size_t MaxThreads,
	    FDiskCacheStats& OutStats) noexcept;

	// Persists newly captured records (merged with existing records for each touched module)
	// using atomic temp-file + rename writes and bounded capacity eviction.
	// Read-only directories, permission errors, or disk write failures silently fall back
	// without throwing or failing compilation.
	void SaveRecordsToDisk(
	    const std::string& CacheDirectory,
	    const std::vector<std::shared_ptr<const FRelocatableFunctionRecord>>& NewRecords,
	    const FCompileEmissionCache& Cache,
	    std::size_t MaxCacheBytes,
	    FDiskCacheStats& OutStats) noexcept;
}
