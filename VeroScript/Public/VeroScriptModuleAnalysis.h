// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <memory>

namespace VeroScript
{
	class VeroScriptModuleLoader;

	struct FModuleAnalysisStatistics
	{
		std::size_t ParsedModules = 0;
		std::size_t ReusedParsedModules = 0;
		std::size_t PreprocessedModules = 0;
		std::size_t ReusedPreprocessedModules = 0;
		std::size_t ParsedDeferredFragments = 0;
		std::size_t ReusedDeferredFragments = 0;
		std::size_t CacheMemoryBytes = 0;
		std::size_t PeakCacheMemoryBytes = 0;
	};

	struct FModuleAnalysisSessionOptions
	{
		std::size_t MaxDeferredFragments = 512;
		std::size_t MaxDeferredFragmentBytes = 8u * 1024u * 1024u;
		// 0 uses MaxDeferredFragmentBytes as the single-entry ceiling.
		std::size_t MaxDeferredSingleEntryBytes = 0;
		std::size_t MaxGeneratedDeclarations = 512;
		std::size_t MaxGeneratedDeclarationBytes = 8u * 1024u * 1024u;
		// 0 uses MaxGeneratedDeclarationBytes as the single-entry ceiling.
		std::size_t MaxGeneratedDeclarationSingleEntryBytes = 0;
	};

	// Bounded, shareable cache of module syntax artifacts. Each load still owns
	// its inputs, import resolution, diagnostics and mutable program.
	class FModuleAnalysisSession
	{
	public:
		FModuleAnalysisSession();
		explicit FModuleAnalysisSession(const FModuleAnalysisSessionOptions& Options);
		~FModuleAnalysisSession();
		FModuleAnalysisSession(const FModuleAnalysisSession&) = delete;
		FModuleAnalysisSession& operator=(const FModuleAnalysisSession&) = delete;

	private:
		friend class VeroScriptModuleLoader;
		friend struct FModuleAnalysisInternalAccess;
		struct FImpl;
		std::unique_ptr<FImpl> Impl;
	};

	// A synchronous tooling request can pass its session through the existing
	// query/load entry points. An empty session opts out for this request.
	class FModuleAnalysisScope
	{
	public:
		explicit FModuleAnalysisScope(std::shared_ptr<FModuleAnalysisSession> Session);
		~FModuleAnalysisScope();
		FModuleAnalysisScope(const FModuleAnalysisScope&) = delete;
		FModuleAnalysisScope& operator=(const FModuleAnalysisScope&) = delete;

	private:
		friend class VeroScriptModuleLoader;
		friend struct FModuleAnalysisInternalAccess;
		static thread_local const FModuleAnalysisScope* Current;
		std::shared_ptr<FModuleAnalysisSession> Session;
		const FModuleAnalysisScope* Previous;
	};
}
