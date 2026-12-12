// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptLspStdio.h"
#include "Internal/VeroScriptToolingJson.h"
#include "Internal/VeroScriptLspThread.h"
#include "Internal/VeroScriptTypeDetail.h"
#include "ExecutionSupport/VeroScriptSha256.h"
#include "ModuleSupport/VeroScriptPhysicalImportOverlay.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "Internal/VeroScriptPreprocessorQuery.h"

#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptHover.h"
#include "Internal/VeroScriptMessageFraming.h"
#include "Internal/VeroScriptSourceFormats.h"
#include "Internal/VeroScriptToolingCompile.h"
#include "Internal/VeroScriptCompletion.h"
#include "Internal/VeroScriptSymbolQuery.h"
#include "VeroScriptLexer.h"
#include "Internal/VeroScriptImportPath.h"
#include "Internal/VeroScriptImportOrganizer.h"
#include "Internal/VeroScriptOperatorLex.h"
#include "VeroScriptPath.h"
#include "VeroScriptLocale.h"
#include "VeroScriptVersion.h"
#include "VeroScriptWorkspace.h"
#include "VeroScriptOverlayUtil.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/stat.h>
#endif

namespace VeroScript::Tooling
{
	namespace
	{
		#include "Internal/LspStdio/LspStdioProtocolHelpers.inl"
		#include "Internal/LspStdio/LspStdioSemanticAndQueryHelpers.inl"

		class FLspStdioSession
		{
		public:
			FLspStdioSession(
			    std::istream& In,
			    std::ostream& Out,
			    FLspStdioRunOptions Options)
			    : In(In), Out(Out), RunOptions(std::move(Options))
			{
				FWorkspaceOptions WorkspaceOptions;
				WorkspaceOptions.bDistinguishDocumentAliases = true;
				WorkspaceOptions.WorkspaceRoots = RunOptions.DefaultWorkspaceRoots;
				WorkspaceOptions.ImportPaths = RunOptions.DefaultImportPaths;
				WorkspaceOptions.ImplicitImportPaths =
				    RunOptions.DefaultImplicitImportPaths;
				WorkspaceOptions.bAllowCircularImports =
				    RunOptions.bDefaultAllowCircularImports;
				WorkspaceOptions.bAllowProjectWideAccess =
				    RunOptions.bDefaultAllowProjectWideAccess;
				WorkspaceOptions.StdlibSearchPaths = RunOptions.DefaultStdlibSearchPaths;
				WorkspaceOptions.Defines = RunOptions.DefaultDefines;
				WorkspaceOptions.PredefinedMacros = RunOptions.DefaultPredefinedMacros;
				WorkspaceOptions.AnnotationProcessing = RunOptions.AnnotationProcessing;
				WorkspaceOptions.CompileProcessing = RunOptions.CompileProcessing;
				WorkspaceOptions.ScriptCompileExtensions = RunOptions.ScriptCompileExtensions;
				WorkspaceOptions.ModuleEnvironment = RunOptions.ModuleEnvironment;
				ReloadBindingCatalogs(RunOptions.DefaultBindingCatalogPaths);
				ApplyBindingsToOptions(WorkspaceOptions);
				CurrentWorkspace().SetOptions(WorkspaceOptions);
			}

			int Run()
			{
				// Read cancellation independently. The protocol worker applies updates
				// in wire order; a separate worker computes semantic-token snapshots.
				Detail::FLspThread AnalysisWorker([this]()
				{
					RunSemanticWorker();
				});
				std::optional<Detail::FLspThread> ProjectWorker;
				if (UsesProjectEnvironments())
				{
					ProjectWorker.emplace([this]() { RunProjectWorker(); });
				}
				Detail::FLspThread Worker([this]()
				{
					RunWorker();
				});

				bool bStopReading = false;
				while (!bStopReading)
				{
					bool bInvalidFrame = false;
					std::optional<std::string> Body = ReadMessage(bInvalidFrame);
					if (!Body)
					{
						std::lock_guard<std::mutex> Lock(IncomingMutex);
						bFramingError = bInvalidFrame;
						break;
					}
					FJson Root;
					try
					{
						Root = ParseJson(*Body);
					}
					catch (const std::exception& Exception)
					{
						std::cerr << "veroscript-lsp: invalid JSON-RPC message: "
						          << Exception.what() << "\n";
						QueueIncomingMessage(FJson::Null(), true);
						continue;
					}
					bStopReading = QueueIncomingMessage(std::move(Root));
				}
				{
					std::lock_guard<std::mutex> Lock(IncomingMutex);
					bInputClosed = true;
					bYieldDependentDiagnostics.store(true, std::memory_order_relaxed);
					bStopBackgroundDiagnostics.store(true, std::memory_order_relaxed);
				}
				IncomingCondition.notify_all();
				Worker.join();
				{
					std::lock_guard<std::mutex> Lock(IncomingMutex);
					bStopSemanticWorker = true;
					bStopProjectWorker = true;
				}
				IncomingCondition.notify_all();
				AnalysisWorker.join();
				if (ProjectWorker) ProjectWorker->join();
				if (BackgroundDiagnosticWorker) BackgroundDiagnosticWorker->join();
				// LSP requires a non-zero process exit when the client sends `exit`
				// without first completing the `shutdown` request.
				return bFramingError ? 1 : (bExit && !bShutdownReceived ? 1 : 0);
			}

		private:
			enum class ERequestStopReason : std::uint8_t
			{
				None,
				Cancelled,
				TimedOut,
			};

			#include "Internal/VeroScriptLspPhysicalDrafts.inl"
			#include "Internal/VeroScriptLspSemanticAnalysis.inl"

			struct FBindingCatalogStamp
			{
				bool operator!=(const FBindingCatalogStamp& Other) const
				{
					return WriteTime != Other.WriteTime || Size != Other.Size ||
					    ChangeIdentity != Other.ChangeIdentity;
				}

				std::optional<std::filesystem::file_time_type> WriteTime;

				std::optional<std::uintmax_t> Size;
				std::array<std::uint64_t, 4> ChangeIdentity{};
			};

			#include "Internal/VeroScriptLspProjectEnvironments.inl"
			#include "Internal/VeroScriptLspBackgroundDiagnostics.inl"


			#include "Internal/LspStdio/LspStdioTransportAndDispatch.inl"
			#include "Internal/LspStdio/LspStdioLifecycleAndDocuments.inl"
			#include "Internal/LspStdio/LspStdioNavigationAndSymbols.inl"
			#include "Internal/LspStdio/LspStdioEditingAndWorkspace.inl"
			#include "Internal/LspStdio/LspStdioSettingsAndDiagnostics.inl"

			std::istream& In;
			std::ostream& Out;
			FLspStdioRunOptions RunOptions;
			VeroScript::FHostBindingRegistry BindingCatalog;
			bool bHasLoadedBindingCatalog = false;
			bool bBindingCatalogFresh = true;
			std::string BindingCatalogError;
			std::optional<bool> LastReportedBindingFresh;
			bool bInitializeResponseSent = false;
			std::vector<std::string> ActiveBindingCatalogPaths;
			std::map<std::string, FBindingCatalogStamp> BindingCatalogStamps;
			VeroScriptWorkspace BaseWorkspace;
			bool bExit = false;
			bool bFramingError = false;
			bool bShutdownReceived = false;
			bool bClientSupportsCompletionSnippets = false;
			bool bClientSupportsDiagnosticRelatedInformation = false;
			bool bClientSupportsDocumentChanges = false;
			bool bClientSupportsWatchedFilesDynamicRegistration = false;
			bool bClientSupportsRelativeWatchPatterns = false;
			bool bWorkspaceWatcherRegistered = false;
			std::vector<std::string> RegisteredBindingCatalogPaths;
			std::string RegisteredWatcherId;
			std::uint64_t NextWatcherRequestId = 0;
			std::uint64_t NextDocumentOpenGeneration = 1;
			std::mutex IncomingMutex;
			std::condition_variable IncomingCondition;
			// Parse errors share the ordered protocol worker and its output stream.
			std::deque<std::pair<FJson, bool>> IncomingMessages;
			static constexpr std::size_t MaxQueuedMessages = 256;
			bool bInputClosed = false;
			// Set when protocol work becomes ready. The worker resets it under
			// IncomingMutex before starting an idle diagnostics refresh.
			std::atomic<bool> bYieldDependentDiagnostics{false};
			// Last accepted LSP version per open document. Stale/out-of-order changes
			// are ignored so delayed IDE work cannot roll an overlay backwards.
			std::map<std::string, std::int64_t> DocumentVersions;
			// Monotonic open generation per URI to detect close+reopen at the same version.
			std::map<std::string, std::uint64_t> DocumentOpenGenerations;
			// Request lifecycle is protected because the input thread may receive
			// $/cancelRequest while the worker is analysing an earlier request.
			std::set<std::string> PendingRequestIds;
			std::set<std::string> ActiveRequestIds;
			std::set<std::string> CancelledRequestIds;
			std::map<std::string, std::chrono::steady_clock::time_point> ActiveRequestDeadlines;
			std::size_t MaxCompletionItems = 512;
			std::size_t MaxWorkspaceSymbolResults = 2000;
			std::size_t MaxReferenceResults = 5000;
			std::chrono::milliseconds RequestTimeout{2000};
			// Weak ownership releases large buffers when queued work finishes.
			std::weak_ptr<const FSemanticWorkspaceSnapshot> QueuedSnapshot;
			std::uint64_t QueuedSnapshotRevision = 0;
			std::string QueuedSnapshotProject;
			// semanticTokens/full/delta is lossless: on a cache hit we replace the
			// prior integer stream atomically rather than attempting fragile token
			// coordinate diffs while a buffer is incomplete.
			std::map<std::string, std::pair<std::string, FJson::FArray>> SemanticTokenSnapshots;
			std::uint64_t NextSemanticTokenResultId = 1;

			std::atomic<std::uint64_t> SemanticRevision{1};
			std::atomic<std::uint64_t> SemanticConfiguration{1};
			std::map<std::string, std::shared_ptr<std::atomic<std::uint64_t>>> SemanticDocumentRevisions;
			std::map<std::string, FReadySemanticTokens> ReadySemanticTokens;
			// These queues/counters share IncomingMutex with request lifecycle state.
			std::deque<std::shared_ptr<FSemanticAnalysisJob>> SemanticJobs;
			std::deque<std::shared_ptr<FSemanticAnalysisJob>> CompletedSemanticJobs;
			std::size_t PendingSemanticJobs = 0;
			// Keep separate storage: the worker stop flag uses IncomingMutex,
			// while tracing is written only by the protocol worker.
			bool bStopSemanticWorker = false;
			bool bTraceAnalysis = false;
			std::chrono::milliseconds AnalysisTimeout{5000};

			// Each open analysis entry owns its contribution to itself and its imports.
			// Updating one entry cannot erase another entry's independent diagnostics.
			std::map<std::string, FRootDiagnostics> DiagnosticContributionsByRoot;
			static constexpr auto DependentDiagnosticDelay = std::chrono::milliseconds(150);
			std::map<std::string, std::chrono::steady_clock::time_point> PendingDependentDiagnostics;
			std::set<std::string> PublishedModuleSources;
		};
	}

	int VeroScriptLspStdio::Run(
	    std::istream& In,
	    std::ostream& Out,
	    const FLspStdioRunOptions& Options)
	{
		const Internal::FScopedProtocolStreamTies StreamTies(In, Out);
		Locale::InitializeModuleFromEnvironment("VeroScriptTooling");
		return FLspStdioSession(In, Out, Options).Run();
	}
}
