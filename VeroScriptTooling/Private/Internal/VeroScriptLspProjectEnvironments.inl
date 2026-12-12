// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Included inside FLspStdioSession. Only the protocol worker mutates projects,
// overlays and indexes. The preparation worker receives owned input snapshots.

			using FProjectInputs = std::map<std::string, FBindingCatalogStamp>;

			struct FProjectState
			{
				FLspProjectEnvironmentSelection Selection;
				VeroScriptWorkspace Workspace;
				FProjectInputs Inputs, DiscoveryInputs;
				std::set<std::string> IndexRoots;
				std::shared_ptr<std::atomic<bool>> CancelLoad;
				FLspProjectEnvironmentSnapshot Snapshot;
				std::string CompileFingerprint;
				std::uint64_t Revision = 0;
				bool bInitializing = false;
				std::chrono::steady_clock::time_point RetryAt{};
				std::chrono::milliseconds TimeoutRetryDelay{};
			};

			struct FProjectLoad
			{
				std::string Key;
				std::uint64_t Revision;
				FLspProjectEnvironmentSelection Selection;
				FProjectInputs Inputs;
				FWorkspaceOptions Options;
				std::shared_ptr<const FHostBindingRegistry> Bindings;
				std::vector<std::string> BindingCatalogPaths;
				std::shared_ptr<std::atomic<bool>> Cancelled;
				std::chrono::milliseconds Budget;
				FLspProjectEnvironmentSnapshot Result;
				std::string CompileFingerprint;
			};

			struct FProjectSource
			{
				std::string Key, Path;
				std::uint64_t Revision;
				std::shared_ptr<const std::string> LibrarySource;
				std::string LibraryLabel, LibraryOwnerId, ContentIdentity;
			};

			struct FProjectScope
			{
				FProjectScope(FLspStdioSession& InSession, FProjectState* Project)
				    : Session(InSession), Previous(Session.ActiveProject), ImportOverlays(
				        Project ? MakePhysicalDraftLookup(Session.PhysicalDrafts, ProjectKey(Project->Selection))
				            : FPhysicalImportOverlayScope::FLookup{})
				{
					Session.ActiveProject = Project;
				}
				~FProjectScope()
				{
					Session.ActiveProject = Previous;
				}

				FLspStdioSession& Session;
				FProjectState* Previous;
				FPhysicalImportOverlayScope ImportOverlays;
			};

			bool UsesProjectEnvironments() const
			{
				return RunOptions.SelectProjectEnvironment && !RunOptions.ModuleEnvironment;
			}

			VeroScriptWorkspace& CurrentWorkspace()
			{
				return ActiveProject ? ActiveProject->Workspace : BaseWorkspace;
			}

			const VeroScriptWorkspace& CurrentWorkspace() const
			{
				return ActiveProject ? ActiveProject->Workspace : BaseWorkspace;
			}

			static std::string PhysicalPath(const std::string& Path)
			{
				const auto Native = PathUtil::FromUtf8(Path);
				if (!Native.is_absolute() || Path.find('\0') != std::string::npos) return {};
				std::error_code Error;
				const auto Canonical = std::filesystem::weakly_canonical(Native, Error);
				return PathUtil::ToUtf8(Error ? Native.lexically_normal() : Canonical);
			}

			static bool IsWithin(const std::string& Path, const std::string& Root)
			{
				const auto Key = PathUtil::LexicalIdentityKey(Path);
				auto Parent = PathUtil::LexicalIdentityKey(Root);
				if (Parent.empty()) return false;
				if (Key == Parent) return true;
				if (Parent.back() != '/') Parent.push_back('/');
				return Key.compare(0, Parent.size(), Parent) == 0;
			}

			static FProjectInputs CaptureInputs(const std::vector<std::string>& Paths)
			{
				FProjectInputs Result;
				for (const auto& Path : Paths)
				{
					Result.try_emplace(Path, BindingCatalogStamp(Path));
				}
				return Result;
			}

			static bool InputsCurrent(const FProjectInputs& Inputs)
			{
				return std::all_of(Inputs.begin(), Inputs.end(), [](const auto& Entry)
				{
					return !(Entry.second != BindingCatalogStamp(Entry.first));
				});
			}

			bool ProjectCurrent(const FProjectState* Project) const
			{
				if (!Project) return true;
				if (!InputsCurrent(Project->Inputs) || !InputsCurrent(Project->DiscoveryInputs) ||
				    MatchesChangedProjectInput(Project->DiscoveryInputs, PendingProjectDiscoveryChanges))
				{
					return false;
				}
				if (PendingWorkspaceRoots)
				{
					const auto Key = ProjectKey(Project->Selection);
					for (const auto& [Route, Owner] : ProjectRoutes)
					{
						if (Owner != Key) continue;
						const auto Split = Route.find('\0');
						const auto Boundary = WorkspaceBoundary(Route.substr(0, Split), *PendingWorkspaceRoots);
						if (PathUtil::LexicalIdentityKey(Boundary) != Route.substr(Split + 1)) return false;
					}
				}
				return true;
			}

			struct FProjectRouteAddress
			{
				std::string Path, Directory, Boundary, Key;
			};

			struct FStagedProject
			{
				FLspProjectEnvironmentSelection Selection;
				FProjectInputs DiscoveryInputs;
				std::set<std::string> IndexRoots;
			};

			struct FProjectRoutePlan
			{
				std::map<std::string, std::string> Routes;
				std::map<std::string, FStagedProject> Projects;
			};

			static std::string WorkspaceBoundary(const std::string& Path, const std::vector<std::string>& Roots)
			{
				std::string Boundary;
				for (const auto& Root : Roots)
				{
					if (Root.size() > Boundary.size() && IsWithin(Path, Root)) Boundary = Root;
				}
				return Boundary;
			}

			static FProjectRouteAddress ProjectRouteAddress(const std::string& Physical,
			    const std::vector<std::string>& Roots)
			{
				if (Physical.empty()) return {};
				FProjectRouteAddress Address;
				Address.Path = Physical;
				Address.Boundary = WorkspaceBoundary(Physical, Roots);
				Address.Directory = PathUtil::ToUtf8(PathUtil::FromUtf8(Physical).parent_path());
				Address.Key = PathUtil::LexicalIdentityKey(Address.Directory) + '\0' +
				    PathUtil::LexicalIdentityKey(Address.Boundary);
				return Address;
			}

			FProjectState* FindProject(const std::string& Key)
			{
				const auto Found = Projects.find(Key);
				return Found == Projects.end() ? nullptr : &Found->second;
			}

			static std::string ProjectKey(const FLspProjectEnvironmentSelection& Selection)
			{
				return PathUtil::LexicalIdentityKey(Selection.Root) + '\0' + Selection.Identity;
			}

			static void AddProjectIndexRoot(const FLspProjectEnvironmentSelection& Selection,
			    std::set<std::string>& Roots, const FProjectRouteAddress& Address, bool bIndex)
			{
				if (Address.Boundary.empty()) return;
				Roots.insert(bIndex ? Address.Directory : IsWithin(Selection.Root, Address.Boundary)
				    ? Selection.Root : Address.Boundary);
			}

			std::string StageProjectRoute(FProjectRoutePlan& Plan, const FProjectRouteAddress& Address,
			    bool bIndex, const std::function<void()>& Check)
			{
				if (Address.Path.empty()) return {};
				Check();
				auto Route = Plan.Routes.find(Address.Key);
				if (Route == Plan.Routes.end())
				{
					FProjectInputs Discovery;
					const auto Observe = [&](const std::string& Input)
					{
						Check();
						if (!Discovery.count(Input)) Discovery.emplace(Input, BindingCatalogStamp(Input));
					};
					FLspProjectEnvironmentSelection Selection;
					try
					{
						Selection = RunOptions.SelectProjectEnvironment({Address.Path, Address.Boundary,
						    ExplicitProjectPath, bSelectProjectComponent, Check, Observe});
					}
					catch (const std::exception&)
					{
						throw;
					}
					catch (...)
					{
						throw std::runtime_error("The project environment selector failed.");
					}
					// Package discovery and SDK hosts may translate a thrown
					// cancellation into a failed selection or return without polling.
					Check();
					if (Selection.Root.empty())
					{
						Selection.Root = Address.Boundary.empty() ? Address.Directory : Address.Boundary;
					}
					// Package layout paths can use Win32 extended spelling internally.
					// Project status and virtual sources use the public path spelling.
					Selection.Root = PathUtil::Normalize(std::move(Selection.Root));
					for (const auto& Input : Selection.DiscoveryInputs) Observe(Input);
					const auto Key = ProjectKey(Selection);
					auto& Staged = Plan.Projects[Key];
					Staged.DiscoveryInputs.merge(Discovery);
					Staged.Selection = std::move(Selection);
					Route = Plan.Routes.emplace(Address.Key, Key).first;
				}
				auto& Staged = Plan.Projects.at(Route->second);
				AddProjectIndexRoot(Staged.Selection, Staged.IndexRoots, Address, bIndex);
				return Route->second;
			}

			std::function<void()> MakeProjectSelectionCheck() const
			{
				const auto Deadline = std::chrono::steady_clock::now() + AnalysisTimeout;
				return [Deadline]()
				{
					CheckAnalysisCancellation();
					if (std::chrono::steady_clock::now() >= Deadline) throw FAnalysisCancelled();
				};
			}

			static void ValidateProjectRoutePlan(const FProjectRoutePlan& Plan, const std::function<void()>& Check)
			{
				for (const auto& [Key, Staged] : Plan.Projects)
				{
					Check();
					if (!InputsCurrent(Staged.DiscoveryInputs)) throw FAnalysisCancelled();
				}
				Check();
			}

			std::string PhysicalForUri(const std::string& Uri) const
			{
				if (Uri.compare(0, 7, "file://") != 0) return {};
				const auto Open = OpenDocumentPhysicalPaths.find(Uri);
				return Open == OpenDocumentPhysicalPaths.end() ? PhysicalPath(UriToPath(Uri)) : Open->second;
			}

			bool IsOpenDocumentTargetCurrent(const std::string& Uri) const
			{
				const auto Open = OpenDocumentPhysicalPaths.find(Uri);
				return Open == OpenDocumentPhysicalPaths.end() ||
				    PathUtil::LexicalIdentityKey(PhysicalPath(UriToPath(Uri))) == PathUtil::LexicalIdentityKey(Open->second);
			}

			void PinOpenDocument(const std::string& Uri)
			{
				if (!UsesProjectEnvironments() || Uri.compare(0, 7, "file://") != 0 ||
				    OpenDocumentPhysicalPaths.count(Uri) != 0)
				{
					return;
				}
				auto Physical = PhysicalForUri(Uri);
				if (!Physical.empty()) OpenDocumentPhysicalPaths.emplace(Uri, std::move(Physical));
			}

			FProjectState* ProjectForPhysicalPath(const std::string& Physical, bool bIndex = false,
			    bool bSelect = true)
			{
				if (!UsesProjectEnvironments() || Physical.empty()) return nullptr;
				const auto Address = ProjectRouteAddress(Physical, BaseWorkspace.GetOptions().WorkspaceRoots);
				const auto Route = ProjectRoutes.find(Address.Key);
				if (Route != ProjectRoutes.end())
				{
					auto* Project = FindProject(Route->second);
					if (Project && bSelect)
					{
						const auto PreviousSize = Project->IndexRoots.size();
						AddProjectIndexRoot(Project->Selection, Project->IndexRoots, Address, bIndex);
						if (Project->IndexRoots.size() != PreviousSize) UpdateProjectIndexRoots();
					}
					return Project;
				}
				if (!bSelect) return nullptr;

				FProjectRoutePlan Plan;
				const auto Check = MakeProjectSelectionCheck();
				const auto Key = StageProjectRoute(Plan, Address, bIndex, Check);
				ValidateProjectRoutePlan(Plan, Check);
				auto& Staged = Plan.Projects.at(Key);
				auto [Found, Inserted] = Projects.try_emplace(Key);
				auto& Project = Found->second;
				Project.DiscoveryInputs.merge(Staged.DiscoveryInputs);
				Project.IndexRoots.merge(Staged.IndexRoots);
				Project.Selection = std::move(Staged.Selection);
				ProjectRoutes.merge(Plan.Routes);
				if (Inserted) StartProjectLoad(Key, Project);
				UpdateProjectIndexRoots();
				return &Project;
			}

			FProjectState* ProjectForUri(const std::string& Uri, bool bSelect = true)
			{
				if (!UsesProjectEnvironments()) return nullptr;
				if (const auto Source = ProjectSources.find(Uri); Source != ProjectSources.end())
				{
					return FindProject(Source->second.Key);
				}
				return ProjectForPhysicalPath(PhysicalForUri(Uri), false, bSelect);
			}

			std::string DocumentPath(const std::string& Uri) const
			{
				if (const auto Source = ProjectSources.find(Uri); Source != ProjectSources.end())
				{
					return Source->second.Path;
				}
				return UriToPath(Uri);
			}

			std::string DocumentKey(const std::string& Path) const
			{
				if (ActiveProject && Path.rfind("veroscript-module:", 0) == 0)
				{
					return ProjectKey(ActiveProject->Selection) + '\0' + Path;
				}
				return PathUtil::Normalize(Path);
			}

			std::string DocumentUri(const std::string& Path) const
			{
				const auto Open = OpenDocumentUris.find(DocumentKey(Path));
				return Open == OpenDocumentUris.end() ? PathToUri(Path) : Open->second;
			}

			void SetProjectOptions(FProjectState& Project)
			{
				auto Options = BaseWorkspace.GetOptions();
				Options.WorkspaceRoots.assign(Project.IndexRoots.begin(), Project.IndexRoots.end());
				for (const auto& [Key, Other] : Projects)
				{
					if (&Project == &Other) continue;
					for (const auto& Root : Other.IndexRoots)
					{
						if (std::any_of(Options.WorkspaceRoots.begin(), Options.WorkspaceRoots.end(), [&](const auto& Parent)
						    {
							    return !PathUtil::Equal(Parent, Root) && IsWithin(Root, Parent);
						    }))
						{
							Options.ExcludedWorkspaceRoots.push_back(Root);
						}
					}
				}
				Options.ModuleEnvironment = Project.Snapshot.ModuleEnvironment;
				if (Options.ModuleEnvironment)
				{
					// The installed snapshot owns the composed binding catalog and
					// supplies the same canonical stdlib roots to every query.
					Options.Bindings = nullptr;
					Options.StdlibSearchPaths.clear();
				}
				Project.Workspace.SetOptions(Options);
			}

			void UpdateProjectIndexRoots()
			{
				for (auto& [Key, Project] : Projects)
				{
					SetProjectOptions(Project);
				}
			}

			void StartProjectLoad(const std::string& Key, FProjectState& Project, bool bRetryAfterTimeout = false)
			{
				if (Project.CancelLoad) Project.CancelLoad->store(true);
				Project.Revision = ++NextProjectRevision;
				Project.Snapshot = {};
				Project.CompileFingerprint.clear();
				Project.Inputs = CaptureInputs(Project.Selection.EnvironmentInputs);
				const auto ExplicitInputs = CaptureInputs(ActiveBindingCatalogPaths);
				Project.Inputs.insert(ExplicitInputs.begin(), ExplicitInputs.end());
				Project.bInitializing = static_cast<bool>(Project.Selection.Load);
				Project.RetryAt = {};
				if (!bRetryAfterTimeout) Project.TimeoutRetryDelay = {};
				SetProjectOptions(Project);
				if (!Project.bInitializing) return;
				auto Job = std::make_shared<FProjectLoad>();
				Job->Key = Key;
				Job->Revision = Project.Revision;
				Job->Selection = Project.Selection;
				Job->Inputs = Project.Inputs;
				Job->Options = BaseWorkspace.GetOptions();
				Job->Options.Bindings = nullptr;
				Job->Budget = AnalysisTimeout;
				if (bBindingCatalogFresh) Job->BindingCatalogPaths = ActiveBindingCatalogPaths;
				if (HasBindingCatalogContent())
				{
					Job->Bindings = std::make_shared<const FHostBindingRegistry>(BindingCatalog);
				}
				Project.CancelLoad = Job->Cancelled = std::make_shared<std::atomic<bool>>(false);
				{
					std::lock_guard<std::mutex> Lock(IncomingMutex);
					ProjectLoads.push_back(std::move(Job));
				}
				IncomingCondition.notify_all();
			}

			static std::string ProjectCompileFingerprint(const FModuleEnvironment& Environment,
			    const FWorkspaceOptions& Options)
			{
				const auto StringList = [](const std::vector<std::string>& Values)
				{
					FJson::FArray Result;
					for (const auto& Value : Values) Result.push_back(FJson::String(Value));
					return FJson::Array(std::move(Result));
				};
				FJson::FArray Macros;
				for (const auto& Macro : Options.PredefinedMacros)
				{
					Macros.push_back(FJson::Object({{"name", FJson::String(Macro.Name)}, {"body", FJson::String(Macro.Body)},
					    {"parameters", StringList(Macro.Parameters)}, {"variadic", FJson::Bool(Macro.bVariadic)}}));
				}
				auto Identity = Environment.GetCompileFingerprint();
				Identity.push_back('\0');
				Identity += ToJsonString(FJson::Object({
				    {"imports", StringList(Options.ImportPaths)}, {"implicitImports", StringList(Options.ImplicitImportPaths)},
				    {"defines", StringList(Options.Defines)}, {"macros", FJson::Array(std::move(Macros))},
				    {"allowCircularImports", FJson::Bool(Options.bAllowCircularImports)},
				    {"allowProjectWideAccess", FJson::Bool(Options.bAllowProjectWideAccess)}}));
				std::string Digest;
				if (!ExecutionSupport::Sha256(reinterpret_cast<const std::uint8_t*>(Identity.data()), Identity.size(), Digest))
				{
					throw std::runtime_error("Unable to identify the project compile snapshot.");
				}
				return Digest;
			}

			void RunProjectWorker()
			{
				for (;;)
				{
					std::shared_ptr<FProjectLoad> Job;
					{
						std::unique_lock<std::mutex> Lock(IncomingMutex);
						IncomingCondition.wait(Lock, [this]()
						{
							return bStopProjectWorker || !ProjectLoads.empty();
						});
						if (bStopProjectWorker) return;
						Job = std::move(ProjectLoads.front());
						ProjectLoads.pop_front();
					}
					if (Job->Cancelled->load()) continue;
					const auto Deadline = std::chrono::steady_clock::now() + Job->Budget;
					const auto Check = [&]()
					{
						if (Job->Cancelled->load() || bStopProjectWorker ||
						    std::chrono::steady_clock::now() >= Deadline)
						{
							throw FAnalysisCancelled();
						}
					};
					try
					{
							Job->Result = Job->Selection.Load(Job->Options, Job->Bindings.get(), Job->BindingCatalogPaths, Check);
						Check();
						if (Job->Result.ModuleEnvironment)
						{
							Job->CompileFingerprint = ProjectCompileFingerprint(*Job->Result.ModuleEnvironment, Job->Options);
							Check();
						}
					}
					catch (const FAnalysisCancelled&)
					{
						Job->Result = {};
						Job->Result.ErrorCode = "environment-timeout";
						Job->Result.ErrorMessage = Locale::FormatDiagnosticMessage(
						    "lsp.project_package_analysis_timeout", {}, "Project package analysis exceeded its preparation budget.");
					}
					catch (const std::exception& Error)
					{
						Job->Result = {};
						Job->Result.ErrorCode = "environment-load";
						Job->Result.ErrorMessage = Error.what();
					}
					if (Job->Cancelled->load()) continue;
					{
						std::lock_guard<std::mutex> Lock(IncomingMutex);
						CompletedProjectLoads.push_back(std::move(Job));
						bYieldDependentDiagnostics.store(true, std::memory_order_relaxed);
					}
					IncomingCondition.notify_all();
				}
			}

			void CompleteProjectLoad(FProjectLoad& Job)
			{
				if (bExit || bShutdownReceived) return;
				auto* Project = FindProject(Job.Key);
				if (!Project || Job.Revision != Project->Revision) return;
				if (!InputsCurrent(Job.Inputs) || !ProjectCurrent(Project))
				{
					TryPollProjects();
					return;
				}
				Project->bInitializing = false;
				Project->CancelLoad.reset();
				Project->Snapshot = std::move(Job.Result);
				Project->CompileFingerprint = std::move(Job.CompileFingerprint);
				if (Project->Snapshot.ErrorCode == "environment-timeout")
				{
					Project->TimeoutRetryDelay = std::clamp(Project->TimeoutRetryDelay * 2,
					    std::chrono::milliseconds(500), std::chrono::milliseconds(30000));
					Project->RetryAt = std::chrono::steady_clock::now() + Project->TimeoutRetryDelay;
				}
				else
				{
					Project->TimeoutRetryDelay = {};
					if (Project->Snapshot.ErrorCode == "environment-busy")
					{
						Project->RetryAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
					}
				}
				{
					FProjectScope Scope(*this, Project);
					SetProjectOptions(*Project);
					InvalidateProjectAnalysis(*Project);
					PublishProjectStatus(*Project);
				}
				ReanalyzeAllOpenDocuments(Project);
			}

			void PublishProjectStatus(const FProjectState& Project)
			{
				const auto& Snapshot = Project.Snapshot;
				const auto Root = PathToUri(Project.Selection.Root);
				const auto Previous = ReportedProjectErrors.find(Root);
				const std::string Message = Snapshot.ErrorCode.empty() ? std::string{} :
				    "[" + Snapshot.ErrorCode + "] " + Snapshot.ErrorMessage +
				        (Snapshot.ErrorPath.empty() ? "" : " (" + Snapshot.ErrorPath + ")");
				if (!Message.empty() && Previous != ReportedProjectErrors.end() && Previous->second == Message) return;
				if (!Message.empty() || Previous != ReportedProjectErrors.end())
				{
					if (Message.empty()) ReportedProjectErrors.erase(Previous);
					else ReportedProjectErrors[Root] = Message;
					WriteNotification("window/logMessage", FJson::Object({
					    {"type", FJson::Number(Message.empty() ? 3 : 2)},
					    {"message", FJson::String(Project.Selection.Root + ": " +
					        (Message.empty() ? "Project package analysis is current." : Message))}}));
				}
				WriteNotification("veroscript/projectEnvironment", FJson::Object({
				    {"project", FJson::String(Root)}, {"code", FJson::String(Snapshot.ErrorCode)},
				    {"message", FJson::String(Snapshot.ErrorMessage)}, {"path", FJson::String(Snapshot.ErrorPath)},
				    {"generation", FJson::String(Snapshot.Generation)}, {"compileFingerprint", FJson::String(Project.CompileFingerprint)},
				    {"snapshot", FJson::String(std::to_string(Project.Revision))}}));
			}

			void InvalidateProjectAnalysis(FProjectState& Project, std::set<std::string>* DeferredClears = nullptr)
			{
				for (const auto& Path : Project.Workspace.ListDocuments()) InvalidateSemanticAnalysis(Path);
				const auto Owner = ProjectKey(Project.Selection);
				std::set<std::string> Affected;
				RemoveProjectDiagnosticContributions(Owner, DeferredClears ? *DeferredClears : Affected);
				if (!DeferredClears) PublishDiagnosticUris(Affected);
				for (auto It = ProjectSources.begin(); It != ProjectSources.end();)
				{
					if (It->second.Key != Owner)
					{
						++It;
						continue;
					}
					const auto& Path = It->second.Path;
					Project.Workspace.CloseDocument(Path);
					const auto Key = DocumentKey(Path);
					OpenDocumentUris.erase(Key);
					GuiMarkupDocuments.erase(Key);
					DocumentVersions.erase(It->first);
					SemanticDocumentRevisions.erase(Key);
					SemanticTokenSnapshots.erase(Key);
					It = ProjectSources.erase(It);
				}
			}

			static bool MatchesChangedProjectInput(const FProjectInputs& Inputs,
			    const std::set<std::string>& Changes)
			{
				return std::any_of(Inputs.begin(), Inputs.end(), [&](const auto& Entry)
				{
					return Changes.count(PathUtil::LexicalIdentityKey(Entry.first)) != 0;
				});
			}

			void PollProjects()
			{
				if (!UsesProjectEnvironments() || bExit || bShutdownReceived) return;
				EnsureBindingCatalogFresh();
				if (bProjectRoutingPending || std::any_of(Projects.begin(), Projects.end(), [](const auto& Entry)
				    { return !InputsCurrent(Entry.second.DiscoveryInputs); }))
				{
					ReassignProjectDocuments();
				}
				const auto Now = std::chrono::steady_clock::now();
				for (auto& [Key, Project] : Projects)
				{
					if (!InputsCurrent(Project.Inputs))
					{
						FProjectScope Scope(*this, &Project);
						InvalidateProjectAnalysis(Project);
						StartProjectLoad(Key, Project);
					}
					else if (Project.RetryAt != std::chrono::steady_clock::time_point{} && Project.RetryAt <= Now)
					{
						const bool bRetryAfterTimeout = Project.Snapshot.ErrorCode == "environment-timeout";
						if (!bRetryAfterTimeout || !Project.Workspace.ListDocuments().empty())
						{
							StartProjectLoad(Key, Project, bRetryAfterTimeout);
						}
					}
				}
			}

			void TryPollProjects()
			{
				try
				{
					PollProjects();
					LastProjectSelectionFailure.clear();
				}
				catch (const FAnalysisCancelled&)
				{
					// Keep the old routes, proofs and retry trigger on the protocol worker.
				}
				catch (const std::exception& Error)
				{
					if (LastProjectSelectionFailure != Error.what())
					{
						LastProjectSelectionFailure = Error.what();
						std::cerr << "veroscript-lsp: project selection failed: " << Error.what() << '\n';
					}
				}
			}

			void ReassignProjectDocuments()
			{
				if (!UsesProjectEnvironments()) return;
				struct FDocumentRoute
				{
					FProjectState* Previous;
					FDocumentOverlay Document;
					std::string Project;
					FProjectState* Next = nullptr;
					bool bMoved = false;
				};
				const auto Roots = PendingWorkspaceRoots.value_or(BaseWorkspace.GetOptions().WorkspaceRoots);
				const auto Check = MakeProjectSelectionCheck();
				FProjectRoutePlan Plan;
				std::vector<FDocumentRoute> Documents;
				std::set<FProjectState*> Invalidated;
				for (const auto& Root : Roots)
				{
					const auto Seed = PathUtil::ToUtf8(PathUtil::FromUtf8(Root) / ".workspace.vs");
					(void)StageProjectRoute(Plan, ProjectRouteAddress(PhysicalPath(Seed), Roots), true, Check);
				}
				const auto StageDocuments = [&](FProjectState* Project)
				{
					FProjectScope Scope(*this, Project);
					for (auto& Document : CurrentWorkspace().SnapshotDocuments())
					{
						Check();
						if (!PathUtil::FromUtf8(Document.Path).is_absolute()) continue;
						const auto Physical = PhysicalForUri(DocumentUri(Document.Path));
						if (Physical.empty()) continue;
						auto Key = StageProjectRoute(Plan, ProjectRouteAddress(Physical, Roots), false, Check);
						Documents.push_back({Project, std::move(Document), std::move(Key)});
					}
				};
				StageDocuments(nullptr);
				for (auto& [Key, Project] : Projects)
				{
					if (!ProjectCurrent(&Project)) Invalidated.insert(&Project);
					StageDocuments(&Project);
				}

				// The SDK selector can throw, time out, or observe a changing
				// manifest. No live state changes until every route is verified.
				ValidateProjectRoutePlan(Plan, Check);
				if (PendingWorkspaceRoots)
				{
					auto Options = BaseWorkspace.GetOptions();
					Options.WorkspaceRoots = Roots;
					BaseWorkspace.SetOptions(Options);
				}
				PendingWorkspaceRoots.reset();
				PendingProjectDiscoveryChanges.clear();
				bProjectRoutingPending = false;
				bScannedProjectRoots = false;
				ProjectRoutes = std::move(Plan.Routes);

				std::set<FProjectState*> NewProjects;
				for (auto& [Key, Staged] : Plan.Projects)
				{
					auto [Found, Inserted] = Projects.try_emplace(Key);
					auto& Project = Found->second;
					Project.Selection = std::move(Staged.Selection);
					Project.DiscoveryInputs = std::move(Staged.DiscoveryInputs);
					Project.IndexRoots = std::move(Staged.IndexRoots);
					if (Inserted) NewProjects.insert(&Project);
				}
				for (auto& Route : Documents)
				{
					Route.Next = FindProject(Route.Project);
					Route.bMoved = Route.Next != Route.Previous;
					if (!Route.bMoved) continue;
					{
						FProjectScope Scope(*this, Route.Previous);
						CurrentWorkspace().CloseDocument(Route.Document.Path);
						InvalidateSemanticAnalysis(Route.Document.Path);
						if (Route.Previous) Invalidated.insert(Route.Previous);
					}
					FProjectScope Scope(*this, Route.Next);
					CurrentWorkspace().OpenDocument(Route.Document.Path, Route.Document.Source);
					SetPhysicalDraft(DocumentUri(Route.Document.Path), &Route.Document.Source);
				}

				std::set<std::string> RetiredDiagnosticUris;
				std::vector<FProjectState*> ReadyProjects;
				for (auto It = Projects.begin(); It != Projects.end();)
				{
					auto& Project = It->second;
					FProjectScope Scope(*this, &Project);
					if (!Plan.Projects.count(It->first))
					{
						InvalidateProjectAnalysis(Project, &RetiredDiagnosticUris);
						if (Project.CancelLoad) Project.CancelLoad->store(true);
						ReportedProjectErrors.erase(PathToUri(Project.Selection.Root));
						It = Projects.erase(It);
					}
					else
					{
						if (NewProjects.count(&Project) || Invalidated.count(&Project))
						{
							if (Invalidated.count(&Project)) InvalidateProjectAnalysis(Project, &RetiredDiagnosticUris);
							StartProjectLoad(It->first, Project);
							if (!Project.bInitializing) ReadyProjects.push_back(&Project);
						}
						++It;
					}
				}
				UpdateProjectIndexRoots();
				PublishDiagnosticUris(RetiredDiagnosticUris);
				for (auto* Project : ReadyProjects) ReanalyzeAllOpenDocuments(Project);
				for (const auto& Route : Documents)
				{
					if (!Route.bMoved || Invalidated.count(Route.Next) || NewProjects.count(Route.Next)) continue;
					FProjectScope Scope(*this, Route.Next);
					PublishDiagnosticsForDocument(Route.Document.Path);
				}
			}

			void SeedWorkspaceProjects()
			{
				if (!UsesProjectEnvironments()) return;
				bProjectRoutingPending = true;
				TryPollProjects();
			}

			void ScanNestedProjectRoots()
			{
				if (!UsesProjectEnvironments() || bScannedProjectRoots || RunOptions.ProjectManifestName.empty()) return;
				std::size_t Remaining = BaseWorkspace.GetOptions().MaxWorkspaceFiles * 4;
				for (const auto& Root : BaseWorkspace.GetOptions().WorkspaceRoots)
				{
					std::error_code Error;
					std::filesystem::recursive_directory_iterator Entry(PathUtil::FromUtf8(Root),
					    std::filesystem::directory_options::skip_permission_denied, Error), End;
					while (!Error && Entry != End && Remaining)
					{
						CheckAnalysisCancellation();
						--Remaining;
						const auto Name = PathUtil::ToUtf8(Entry->path().filename());
						if (Entry->is_directory(Error))
						{
							if (Name == ".git" || Name == ".veroscript" || Name == ".verocache" ||
							    Name == "build" || Name == "dist" || Name == "Binaries" || Name == "Intermediate")
							{
								Entry.disable_recursion_pending();
							}
						}
						else if (!Error && Name == RunOptions.ProjectManifestName)
						{
							(void)ProjectForPhysicalPath(PhysicalPath(PathUtil::ToUtf8(Entry->path())), true);
						}
						Error.clear();
						Entry.increment(Error);
					}
				}
				bScannedProjectRoots = true;
			}

			bool HandleProjectInputsChanged(const FJson& Params)
			{
				if (!UsesProjectEnvironments()) return false;
				const FJson* Changes = Params.Find("changes");
				if (!Changes || !Changes->ArrayPtr() || Changes->ArrayPtr()->empty()) return false;
				bool bDiscoveryChanged = false;
				bool bOnlyEnvironmentInputs = true;
				std::set<std::string> Changed;
				for (const auto& Change : *Changes->ArrayPtr())
				{
					const auto Path = DocumentPath(Change.GetString("uri"));
					const auto Key = PathUtil::LexicalIdentityKey(Path);
					Changed.insert(Key);
					const bool bManifest = !RunOptions.ProjectManifestName.empty() &&
					    PathUtil::Equal(PathUtil::ToUtf8(PathUtil::FromUtf8(Path).filename()), RunOptions.ProjectManifestName);
					const auto MatchesPath = [&](const FProjectInputs& Inputs)
					{
						return std::any_of(Inputs.begin(), Inputs.end(), [&](const auto& Entry)
						{
							return PathUtil::LexicalIdentityKey(Entry.first) == Key;
						});
					};
					bool bSelectionInput = bManifest;
					bool bEnvironmentInput = false;
					for (const auto& [ProjectKey, Project] : Projects)
					{
						bSelectionInput |= MatchesPath(Project.DiscoveryInputs);
						bEnvironmentInput |= MatchesPath(Project.Inputs);
					}
					bDiscoveryChanged |= bSelectionInput;
					bOnlyEnvironmentInputs &= bSelectionInput || bEnvironmentInput;
				}
				if (bDiscoveryChanged)
				{
					PendingProjectDiscoveryChanges.insert(Changed.begin(), Changed.end());
					bProjectRoutingPending = true;
					TryPollProjects();
				}
				for (auto& [Key, Project] : Projects)
				{
					if (MatchesChangedProjectInput(Project.Inputs, Changed) &&
					    (!Project.bInitializing || !InputsCurrent(Project.Inputs)))
					{
						FProjectScope Scope(*this, &Project);
						InvalidateProjectAnalysis(Project);
						StartProjectLoad(Key, Project);
						if (!Project.bInitializing) ReanalyzeAllOpenDocuments(&Project);
					}
					if (!bOnlyEnvironmentInputs) Project.Workspace.SetOptions(Project.Workspace.GetOptions());
				}
				return bOnlyEnvironmentInputs;
			}

			void ReloadProjectOptions(bool bReload)
			{
				for (auto& [Key, Project] : Projects)
				{
					FProjectScope Scope(*this, &Project);
					if (bReload)
					{
						InvalidateProjectAnalysis(Project);
						StartProjectLoad(Key, Project);
					}
					else SetProjectOptions(Project);
				}
			}

			std::map<std::string, FProjectState> Projects;
			std::map<std::string, std::string> ProjectRoutes;
			std::map<std::string, FProjectSource> ProjectSources;
			std::map<std::string, std::string> OpenDocumentUris;
			std::map<std::string, std::string> OpenDocumentPhysicalPaths;
			std::optional<std::vector<std::string>> PendingWorkspaceRoots;
			std::set<std::string> PendingProjectDiscoveryChanges;
			std::string LastProjectSelectionFailure;
			bool bProjectRoutingPending = false;
			std::map<std::string, std::string> ReportedProjectErrors;
			FProjectState* ActiveProject = nullptr;
			std::uint64_t NextProjectRevision = 0;
			bool bScannedProjectRoots = false;
			bool bClientSupportsDynamicModuleSources = false;
			std::string ProjectSourceSession, ExplicitProjectPath;
			bool bSelectProjectComponent = false;
			std::deque<std::shared_ptr<FProjectLoad>> ProjectLoads, CompletedProjectLoads;
			std::atomic<bool> bStopProjectWorker{false};
