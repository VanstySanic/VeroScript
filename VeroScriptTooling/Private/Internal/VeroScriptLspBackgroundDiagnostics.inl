// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Included inside FLspStdioSession. Only the ordered worker selects jobs and
// publishes results. One additional worker owns at most one analysis snapshot.

			struct FBackgroundDiagnosticJob
			{
				std::string Uri, Path, Project;
				std::uint64_t ProjectRevision = 0, Configuration = 0, Version = 0, DocumentGeneration = 0;
				std::shared_ptr<const std::atomic<std::uint64_t>> DocumentRevision;
				std::shared_ptr<const FSemanticWorkspaceSnapshot> Snapshot;
				std::chrono::milliseconds Budget;
				std::atomic<bool> Cancelled{false};
				std::optional<FAnalyzeResult> Result;
				std::optional<FReadySemanticTokens> SemanticTokens;
				Detail::FToolingCompileFileObservation::FStamps FileStamps;
				bool bProcessorInputsChanged = false;
				std::string Error;
			};

			static bool UsesBackgroundDiagnostics(const FProjectState* Project)
			{
				return Project && Project->Snapshot.bBackgroundDiagnostics;
			}

			void InvalidateBackgroundDiagnostics(std::string_view Path)
			{
				if (!ActiveBackgroundDiagnostic) return;
				if (Path.empty() || (ActiveProject && Path.rfind("veroscript-module:", 0) != 0 &&
				    ProjectKey(ActiveProject->Selection) == ActiveBackgroundDiagnostic->Project))
				{
					// The first compilation may not have reported its dependencies yet.
					// Any overlay change in its own project can change import resolution.
					ActiveBackgroundDiagnostic->Cancelled.store(true, std::memory_order_relaxed);
				}
			}

			void QueueBackgroundDiagnostics(const std::string& Path)
			{
				if (!CanPublishDocumentDiagnostics(Path) || !CurrentWorkspace().HasDocument(Path)) return;
				PendingBackgroundDiagnostics.try_emplace(DocumentUri(Path), NextBackgroundDiagnostic++);
			}

			void StartBackgroundDiagnostic()
			try
			{
				const auto Next = std::min_element(PendingBackgroundDiagnostics.begin(),
				    PendingBackgroundDiagnostics.end(), [](const auto& A, const auto& B) { return A.second < B.second; });
				auto Uri = Next->first;
				PendingBackgroundDiagnostics.erase(Next);
				auto* Project = ProjectForUri(Uri, false);
				if (!UsesBackgroundDiagnostics(Project) || !ProjectReadyForDiagnostics(Project)) return;
				FProjectScope Scope(*this, Project);
				const auto Path = DocumentPath(Uri);
				if (!CanPublishDocumentDiagnostics(Path) || DocumentUri(Path) != Uri || !CurrentWorkspace().HasDocument(Path)) return;

				auto Job = std::make_shared<FBackgroundDiagnosticJob>();
				Job->Uri = std::move(Uri);
				Job->Path = Path;
				Job->Project = ProjectKey(Project->Selection);
				Job->ProjectRevision = Project->Revision;
				Job->Configuration = SemanticConfiguration.load();
				auto& Version = SemanticDocumentRevisions[DocumentKey(Path)];
				if (!Version) Version = std::make_shared<std::atomic<std::uint64_t>>(0);
				Job->DocumentRevision = Version;
				Job->Version = Version->load();
				if (const auto Gen = DocumentOpenGenerations.find(Job->Uri); Gen != DocumentOpenGenerations.end())
				{
					Job->DocumentGeneration = Gen->second;
				}
				Job->Budget = BackgroundDiagnosticTimeout;
				const auto Revision = SemanticRevision.load();
				if (!BackgroundDiagnosticSnapshot || BackgroundSnapshotRevision != Revision ||
				    BackgroundSnapshotProject != Job->Project)
				{
					std::shared_ptr<const FSemanticWorkspaceSnapshot> SharedSnapshot;
					if (QueuedSnapshotRevision == Revision && QueuedSnapshotProject == Job->Project)
					{
						SharedSnapshot = QueuedSnapshot.lock();
					}
					BackgroundDiagnosticSnapshot = SharedSnapshot
					    ? std::move(SharedSnapshot)
					    : MakeAnalysisWorkspaceSnapshot();
					BackgroundSnapshotRevision = Revision;
					BackgroundSnapshotProject = Job->Project;
					QueuedSnapshot = BackgroundDiagnosticSnapshot;
					QueuedSnapshotRevision = Revision;
					QueuedSnapshotProject = Job->Project;
				}
				Job->Snapshot = BackgroundDiagnosticSnapshot;
				if (!BackgroundDiagnosticWorker)
				{
					BackgroundDiagnosticWorker.emplace([this]() { RunBackgroundDiagnostics(); });
				}
				{
					std::lock_guard<std::mutex> Lock(IncomingMutex);
					if (bStopBackgroundDiagnostics.load(std::memory_order_relaxed)) return;
					ActiveBackgroundDiagnostic = Job;
					ReadyBackgroundDiagnostic = std::move(Job);
				}
				IncomingCondition.notify_all();
			}
			catch (const std::exception& Error)
			{
				std::cerr << "veroscript-lsp: could not queue background diagnostics: " << Error.what() << '\n';
			}

			void RunBackgroundDiagnostics()
			{
				for (;;)
				{
					std::shared_ptr<FBackgroundDiagnosticJob> Job;
					{
						std::unique_lock<std::mutex> Lock(IncomingMutex);
						IncomingCondition.wait(Lock, [this]()
						{
							return bStopBackgroundDiagnostics.load(std::memory_order_relaxed) || ReadyBackgroundDiagnostic;
						});
						if (bStopBackgroundDiagnostics.load(std::memory_order_relaxed)) return;
						Job = std::move(ReadyBackgroundDiagnostic);
					}
					const auto Deadline = std::chrono::steady_clock::now() + Job->Budget;
					const auto Cancelled = [&]()
					{
						return Job->Cancelled.load(std::memory_order_relaxed) ||
						    bStopBackgroundDiagnostics.load(std::memory_order_relaxed);
					};
					try
					{
						const auto ShouldCancel = [&]() { return Cancelled() || std::chrono::steady_clock::now() >= Deadline; };
						FAnalysisControlScope Control(ShouldCancel);
						FPhysicalImportOverlayScope ImportOverlays(MakePhysicalDraftLookup(Job->Snapshot->ImportDrafts, Job->Project));
						Detail::FToolingCompileFileObservation ObserveFiles(Job->FileStamps, Job->bProcessorInputsChanged, Job->Snapshot);
						CheckAnalysisCancellation();
						const auto Analyzed = Job->Snapshot->Workspace.AnalyzeDocument(Job->Path, {});
						if (Analyzed.bCancelled)
						{
							throw FAnalysisCancelled();
						}
						CheckAnalysisCancellation();
						Job->Result.emplace(std::move(Analyzed.Result));
						if (Detail::FToolingCompileFileObservation::PreparedQueryInput())
						{
							FDocumentOverlay Document;
							if (Job->Snapshot->Workspace.TryGetDocument(Job->Path, Document))
							{
								FSemanticTokensOptions Options;
								Options.ShouldCancel = ShouldCancel;
								auto Tokens = Job->Snapshot->Workspace.SemanticTokensDocument(Job->Path, Options);
								if (Tokens.bSuccess && Detail::IsSemanticQuerySnapshotCacheable(Tokens.Snapshot))
								{
									auto Data = std::make_shared<const FJson::FArray>(BuildSemanticTokenData(Document.Source, Tokens));
									CheckAnalysisCancellation();
									Job->SemanticTokens = FReadySemanticTokens{0, std::move(Data), std::move(Tokens.Dependencies), std::move(Tokens.Snapshot)};
								}
							}
						}
					}
					catch (const FAnalysisCancelled&)
					{
						if (!Cancelled()) Job->Error = std::chrono::steady_clock::now() >= Deadline
						    ? "Diagnostic analysis timed out." : "Diagnostic analysis was cancelled.";
					}
					catch (const std::exception& Error)
					{
						Job->Error = Error.what();
					}
					{
						std::lock_guard<std::mutex> Lock(IncomingMutex);
						if (bStopBackgroundDiagnostics.load(std::memory_order_relaxed)) return;
						CompletedBackgroundDiagnostic = std::move(Job);
					}
					IncomingCondition.notify_all();
				}
			}

			void StopBackgroundDiagnostics()
			{
				{
					std::lock_guard<std::mutex> Lock(IncomingMutex);
					bStopBackgroundDiagnostics.store(true, std::memory_order_relaxed);
					ReadyBackgroundDiagnostic.reset();
					CompletedBackgroundDiagnostic.reset();
				}
				PendingBackgroundDiagnostics.clear();
				ActiveBackgroundDiagnostic.reset();
				BackgroundDiagnosticSnapshot.reset();
				IncomingCondition.notify_all();
			}

			static bool BackgroundDiagnosticFilesCurrent(
			    const Detail::FToolingCompileFileObservation::FStamps& Stamps,
			    const FModuleEnvironment* Environment)
			{
				try
				{
					return Detail::AreVerifiedDiskFileStampsCurrent(Stamps, Environment, true);
				}
				catch (...)
				{
					return false;
				}
			}

			void CompleteBackgroundDiagnostic(const FBackgroundDiagnosticJob& Job)
			try
			{
				ActiveBackgroundDiagnostic.reset();
				if (PendingBackgroundDiagnostics.empty()) BackgroundDiagnosticSnapshot.reset();
				if (bStopBackgroundDiagnostics.load(std::memory_order_relaxed)) return;
				auto* Project = ProjectForUri(Job.Uri, false);
				if (!UsesBackgroundDiagnostics(Project) || Job.Project != ProjectKey(Project->Selection) ||
				    Job.ProjectRevision != Project->Revision || !ProjectReadyForDiagnostics(Project)) return;
				FProjectScope Scope(*this, Project);
				if (!CanPublishDocumentDiagnostics(Job.Path) || DocumentUri(Job.Path) != Job.Uri ||
				    !CurrentWorkspace().HasDocument(Job.Path)) return;

				const auto GenIt = DocumentOpenGenerations.find(Job.Uri);
				const bool bGenerationMismatch = Job.DocumentGeneration != 0 &&
				    (GenIt == DocumentOpenGenerations.end() || GenIt->second != Job.DocumentGeneration);
				if (Job.Cancelled.load(std::memory_order_relaxed) || Job.Configuration != SemanticConfiguration.load() ||
				    Job.Version != Job.DocumentRevision->load() || bGenerationMismatch || Job.bProcessorInputsChanged ||
				    (Job.Result && (!BackgroundDiagnosticFilesCurrent(Job.FileStamps,
				        Job.Snapshot ? Job.Snapshot->Workspace.GetOptions().ModuleEnvironment.get() : nullptr) ||
				        !PhysicalDraftsCurrent(Job.Snapshot->ImportDrafts, Job.Result->LoadedModulePaths, Job.Result->Diagnostics))))
				{
					QueueBackgroundDiagnostics(Job.Path);
					return;
				}
				if (Job.SemanticTokens)
				{
					const auto Key = DocumentKey(Job.Path);
					constexpr std::size_t MaxBackgroundSnapshots = 2;
					std::size_t OtherSnapshots = 0;
					auto Oldest = ReadySemanticTokens.end();
					for (auto It = ReadySemanticTokens.begin(); It != ReadySemanticTokens.end(); ++It)
					{
						if (!It->second.BackgroundUse || It->first == Key) continue;
						++OtherSnapshots;
						if (Oldest == ReadySemanticTokens.end() || It->second.BackgroundUse < Oldest->second.BackgroundUse) Oldest = It;
					}
					if (OtherSnapshots >= MaxBackgroundSnapshots) ReadySemanticTokens.erase(Oldest);
					auto Ready = *Job.SemanticTokens;
					Ready.Revision = SemanticRevision.load();
					Ready.BackgroundUse = ++NextBackgroundSemanticUse;
					Ready.BackgroundProject = Job.Project;
					StoreReadySemanticTokens(Key, std::move(Ready));
				}
				if (Job.Result) ReplaceDiagnosticContributions(Job.Path, &*Job.Result);
				else if (!Job.Error.empty())
				{
					WriteNotification("window/logMessage", FJson::Object({{"type", FJson::Number(2)},
					    {"message", FJson::String(Job.Path + ": " + Job.Error)}}));
				}
			}
			catch (const std::exception& Error)
			{
				std::cerr << "veroscript-lsp: could not publish background diagnostics: " << Error.what() << '\n';
			}

			// Pending URIs have no snapshots. Queue order lets an invalidated job
			// retry behind already queued documents, even within the same project.
			std::map<std::string, std::uint64_t> PendingBackgroundDiagnostics;
			std::uint64_t NextBackgroundDiagnostic = 0;
			std::optional<Detail::FLspThread> BackgroundDiagnosticWorker;
			std::shared_ptr<FBackgroundDiagnosticJob> ActiveBackgroundDiagnostic;
			std::shared_ptr<const FSemanticWorkspaceSnapshot> BackgroundDiagnosticSnapshot;
			std::uint64_t BackgroundSnapshotRevision = 0;
			std::string BackgroundSnapshotProject;
			std::uint64_t NextBackgroundSemanticUse = 0;
			// Shared worker handoff uses IncomingMutex.
			std::shared_ptr<FBackgroundDiagnosticJob> ReadyBackgroundDiagnostic, CompletedBackgroundDiagnostic;
			std::atomic<bool> bStopBackgroundDiagnostics{false};
			// Cold installed GUI analysis has been measured above the interactive
			// timeout. Keep a finite, separate default and honor explicit settings.
			std::chrono::milliseconds BackgroundDiagnosticTimeout{60000};
