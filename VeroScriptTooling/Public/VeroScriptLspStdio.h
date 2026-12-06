// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCompileProcessing.h"
#include "VeroScriptScriptCompileExtensions.h"

#include "VeroScriptPreprocessor.h"
#include "VeroScriptAnnotationProcessing.h"

#include <functional>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace VeroScript
{
	class FHostBindingRegistry;
}

namespace VeroScript::Tooling
{
	struct FWorkspaceOptions;

	struct FLspProjectEnvironmentSnapshot
	{
		std::shared_ptr<const VeroScript::FModuleEnvironment> ModuleEnvironment;
		std::string Generation;
		std::string ErrorCode, ErrorMessage, ErrorPath;
		// For an installed environment with expensive, thread-safe source processors.
		bool bBackgroundDiagnostics = false;
	};

	struct FLspProjectEnvironmentRequest
	{
		std::string DocumentPath, WorkspaceBoundary;
		// Relative paths use the host's original startup directory.
		std::string ExplicitPath;
		bool bSelectComponent = false;
		std::function<void()> CheckCancelled;
		// Snapshot the candidate before reading it, including absent manifests.
		std::function<void(const std::string&)> ObserveDiscoveryInput;
	};

	struct FLspProjectEnvironmentSelection
	{
		// Canonical source root and host-specific target/environment identity.
		std::string Root, Identity;
		// Include absent paths so an install or recovery can create them later.
		std::vector<std::string> DiscoveryInputs, EnvironmentInputs;
		// Runs on a preparation worker. The result must not retain CheckCancelled.
		std::function<FLspProjectEnvironmentSnapshot(const FWorkspaceOptions&,
			const VeroScript::FHostBindingRegistry*, const std::vector<std::string>& BindingCatalogPaths,
			const std::function<void()>& CheckCancelled)> Load;
	};

	/**
	 * Optional CLI/host defaults applied before the client sends workspace/didChangeConfiguration.
	 */
	struct FLspStdioRunOptions
	{
		std::vector<std::string> DefaultImportPaths;
		std::vector<std::string> DefaultStdlibSearchPaths;
		std::vector<std::string> DefaultDefines;
		std::vector<VeroScript::FPredefinedMacro> DefaultPredefinedMacros;
		// Ordered catalogs merged for Analyze/Complete/…; duplicate definitions fail.
		std::vector<std::string> DefaultBindingCatalogPaths;
		// Appended to preserve positional aggregate initialization of older callers.
		std::vector<std::string> DefaultImplicitImportPaths;
		bool bDefaultAllowCircularImports = true;
		bool bDefaultAllowProjectWideAccess = false;
		// Initial closed-file indexing roots. initialize.rootUri/workspaceFolders,
		// when supplied by the client, replace these defaults. Appended to preserve
		// positional aggregate initialization of older callers.
		std::vector<std::string> DefaultWorkspaceRoots;
		// Native embedding hosts supply the same frozen registry as compilation.
		// Factories/readers may run on the analysis and protocol workers concurrently;
		// provide thread-safe host snapshots and cooperative cancellation callbacks.
		VeroScript::FAnnotationProcessingOptions AnnotationProcessing;
		VeroScript::FCompileProcessingOptions CompileProcessing;
		VeroScript::FScriptCompileExtensionsOptions ScriptCompileExtensions;
		std::shared_ptr<const VeroScript::FModuleEnvironment> ModuleEnvironment;
		// Optional metadata-only selector for an absolute document and its nearest
		// workspace boundary (empty outside folders). A fixed environment wins.
		std::function<FLspProjectEnvironmentSelection(const FLspProjectEnvironmentRequest&)>
		    SelectProjectEnvironment;
		std::string ProjectManifestName;
		std::vector<std::string> ProjectWatcherPatterns;
	};

	/**
	 * Stdio LSP host: Content-Length framing + JSON-RPC over istream/ostream.
	 * Wraps VeroScriptWorkspace: tracks open documents, publishes diagnostics after
	 * open/change, and answers language-feature requests (completion, hover,
	 * definition/declaration/type-definition/implementation, type hierarchy,
	 * document symbols/links/folding/selection ranges, signature help, references,
	 * document highlights, rename, semantic tokens with delta, formatting and safe
	 * source actions, plus workspace symbols with resolve).
	 */
	class VeroScriptLspStdio
	{
	public:
		// 0 on clean shutdown or EOF; exit-before-shutdown is non-zero.
		static int Run(
			std::istream& In,
			std::ostream& Out,
			const FLspStdioRunOptions& Options = {});
	};
}
