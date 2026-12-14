// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			// ---- Configuration

			bool ApplySettingsRoot(const FJson& SettingsRoot)
			{
				const FJson* VeroScriptSettings = SettingsRoot.Find("veroscript");
				if (!VeroScriptSettings)
				{
					return false;
				}
				const auto& PreviousOptions = BaseWorkspace.GetOptions();
				FWorkspaceOptions NewOptions = PreviousOptions;
				bool bBindingsChanged = false;
				// Keep request and indexing limits configurable per client while clamping
				// them to values that cannot accidentally disable server safeguards.
				const auto ReadLimit = [VeroScriptSettings](
				                           const char* const Name,
				                           const int Current,
				                           const int Minimum,
				                           const int Maximum)
				{
					return (std::max)(Minimum, (std::min)(Maximum, VeroScriptSettings->GetInt(Name, Current)));
				};
				RequestTimeout = std::chrono::milliseconds(ReadLimit(
				    "lspRequestTimeoutMs", static_cast<int>(RequestTimeout.count()), 50, 30000));
				// Preserve the legacy all-request override unless an analysis-specific
				// budget is supplied; defaults are 2s interactive / 5s analysis.
				AnalysisTimeout = std::chrono::milliseconds(ReadLimit("lspAnalysisTimeoutMs",
				    VeroScriptSettings->Find("lspRequestTimeoutMs")
				        ? static_cast<int>(RequestTimeout.count())
				        : static_cast<int>(AnalysisTimeout.count()),
				    50, 30000));
				if (VeroScriptSettings->Find("lspAnalysisTimeoutMs") || VeroScriptSettings->Find("lspRequestTimeoutMs"))
				{
					BackgroundDiagnosticTimeout = AnalysisTimeout;
				}
				bTraceAnalysis = VeroScriptSettings->GetBool("lspTraceAnalysis", bTraceAnalysis);
				MaxCompletionItems = static_cast<std::size_t>(ReadLimit(
				    "maxCompletionItems", static_cast<int>(MaxCompletionItems), 32, 5000));
				MaxWorkspaceSymbolResults = static_cast<std::size_t>(ReadLimit(
				    "maxWorkspaceSymbolResults", static_cast<int>(MaxWorkspaceSymbolResults), 64, 20000));
				MaxReferenceResults = static_cast<std::size_t>(ReadLimit(
				    "maxReferenceResults", static_cast<int>(MaxReferenceResults), 64, 50000));
				NewOptions.MaxWorkspaceFiles = static_cast<std::size_t>(ReadLimit(
				    "maxWorkspaceFiles", static_cast<int>(NewOptions.MaxWorkspaceFiles), 1, 100000));
				NewOptions.MaxWorkspaceFileBytes = static_cast<std::size_t>(ReadLimit(
				    "maxWorkspaceFileBytes", static_cast<int>(NewOptions.MaxWorkspaceFileBytes),
				    1024, 64 * 1024 * 1024));
				if (const FJson* ImportPaths = VeroScriptSettings->Find("importPaths"))
				{
					if (const FJson::FArray* Array = ImportPaths->ArrayPtr())
					{
						std::vector<std::string> Paths;
						Paths.reserve(Array->size());
						for (const FJson& Entry : *Array)
						{
							if (const std::string* Path = std::get_if<std::string>(&Entry.Value))
							{
								Paths.push_back(*Path);
							}
						}
						NewOptions.ImportPaths = std::move(Paths);
					}
				}
				if (const FJson* ImportPaths =
				        VeroScriptSettings->Find("implicitImportPaths"))
				{
					if (const FJson::FArray* Array = ImportPaths->ArrayPtr())
					{
						std::vector<std::string> Paths;
						Paths.reserve(Array->size());
						for (const FJson& Entry : *Array)
						{
							if (const std::string* Path =
							        std::get_if<std::string>(&Entry.Value))
							{
								Paths.push_back(*Path);
							}
						}
						NewOptions.ImplicitImportPaths = std::move(Paths);
					}
				}
				NewOptions.bAllowCircularImports = VeroScriptSettings->GetBool(
				    "allowCircularImports",
				    NewOptions.bAllowCircularImports);
				NewOptions.bAllowProjectWideAccess = VeroScriptSettings->GetBool(
				    "allowProjectWideAccess",
				    NewOptions.bAllowProjectWideAccess);
				if (const FJson* Defines = VeroScriptSettings->Find("defines"))
				{
					if (const FJson::FArray* Array = Defines->ArrayPtr())
					{
						std::vector<std::string> DefineList;
						DefineList.reserve(Array->size());
						for (const FJson& Entry : *Array)
						{
							if (const std::string* Define = std::get_if<std::string>(&Entry.Value))
							{
								DefineList.push_back(*Define);
							}
						}
						NewOptions.Defines = std::move(DefineList);
					}
				}
				if (const FJson* Macros = VeroScriptSettings->Find("predefinedMacros"))
				{
					if (const FJson::FArray* Array = Macros->ArrayPtr())
					{
						std::vector<VeroScript::FPredefinedMacro> Parsed;
						Parsed.reserve(Array->size());
						for (const FJson& Entry : *Array)
						{
							if (!Entry.ObjectPtr())
							{
								continue;
							}
							VeroScript::FPredefinedMacro Macro;
							Macro.Name = Entry.GetString("name");
							Macro.Body = Entry.GetString("body");
							Macro.SourceName = Entry.GetString("sourceName", "<host>");
							Macro.bVariadic = Entry.GetBool("variadic");
							if (const FJson* Parameters = Entry.Find("parameters"))
							{
								if (const FJson::FArray* ParamArray = Parameters->ArrayPtr())
								{
									for (const FJson& Parameter : *ParamArray)
									{
										if (const std::string* Name =
										        std::get_if<std::string>(&Parameter.Value))
										{
											Macro.Parameters.push_back(*Name);
										}
									}
								}
							}
							Parsed.push_back(std::move(Macro));
						}
						NewOptions.PredefinedMacros = std::move(Parsed);
					}
				}
				if (const FJson* StdlibPaths = VeroScriptSettings->Find("stdlibSearchPaths");
				    StdlibPaths && StdlibPaths->ArrayPtr())
				{
					NewOptions.StdlibSearchPaths.clear();
					for (const FJson& Entry : *StdlibPaths->ArrayPtr())
					{
						if (const std::string* Path = std::get_if<std::string>(&Entry.Value);
						    Path && !Path->empty())
						{
							NewOptions.StdlibSearchPaths.push_back(*Path);
						}
					}
				}
				else if (const FJson* StdlibPath = VeroScriptSettings->Find("stdlibPath"))
				{
					NewOptions.StdlibSearchPaths.clear();
					if (const std::string* Path = std::get_if<std::string>(&StdlibPath->Value);
					    Path != nullptr && !Path->empty())
					{
						NewOptions.StdlibSearchPaths.push_back(*Path);
					}
				}
				if (const FJson* CatalogPaths = VeroScriptSettings->Find("bindingCatalogPaths"))
				{
					std::vector<std::string> Paths;
					if (const FJson::FArray* Array = CatalogPaths->ArrayPtr())
					{
						for (const FJson& Entry : *Array)
						{
							if (const std::string* Path = std::get_if<std::string>(&Entry.Value);
							    Path != nullptr && !Path->empty())
							{
								Paths.push_back(*Path);
							}
						}
					}
					bBindingsChanged = NormalizeBindingCatalogPaths(Paths) != ActiveBindingCatalogPaths;
					if (bBindingsChanged)
					{
						ReloadBindingCatalogs(Paths);
						PublishBindingCatalogStatus();
						if (bWorkspaceWatcherRegistered) RegisterWorkspaceWatcherIfSupported();
					}
				}
				// Repeated effective settings and request-budget edits retain the
				// current project projection and semantic snapshots.
				const bool bNeedsAnalysis = bBindingsChanged ||
				    NewOptions.ImportPaths != PreviousOptions.ImportPaths ||
				    NewOptions.ImplicitImportPaths != PreviousOptions.ImplicitImportPaths ||
				    NewOptions.StdlibSearchPaths != PreviousOptions.StdlibSearchPaths ||
				    NewOptions.bAllowCircularImports != PreviousOptions.bAllowCircularImports ||
				    NewOptions.bAllowProjectWideAccess != PreviousOptions.bAllowProjectWideAccess ||
				    NewOptions.Defines != PreviousOptions.Defines ||
				    !std::equal(NewOptions.PredefinedMacros.begin(), NewOptions.PredefinedMacros.end(),
				        PreviousOptions.PredefinedMacros.begin(), PreviousOptions.PredefinedMacros.end(),
				        [](const FPredefinedMacro& Left, const FPredefinedMacro& Right)
				        {
					        return Left.Name == Right.Name && Left.Parameters == Right.Parameters &&
					            Left.bVariadic == Right.bVariadic && Left.Body == Right.Body && Left.SourceName == Right.SourceName;
				        });
				if (bNeedsAnalysis || NewOptions.MaxWorkspaceFiles != PreviousOptions.MaxWorkspaceFiles ||
				    NewOptions.MaxWorkspaceFileBytes != PreviousOptions.MaxWorkspaceFileBytes)
				{
					ApplyBindingsToOptions(NewOptions);
					BaseWorkspace.SetOptions(NewOptions);
					ReloadProjectOptions(bNeedsAnalysis);
				}
				if (bNeedsAnalysis) InvalidateSemanticAnalysis();
				return bNeedsAnalysis;
			}

			void HandleDidChangeConfiguration(const FJson& Params)
			{
				if (const FJson* Settings = Params.Find("settings"))
				{
					if (ApplySettingsRoot(*Settings))
					{
						ReanalyzeAllOpenDocuments();
					}
				}
			}

			// ---- Diagnostics

			using FDiagnosticContributions = std::map<std::string, FJson::FArray>;

			struct FRootDiagnostics
			{
				std::string Project;
				// Ranges use the version of each source that produced the diagnostic.
				FDiagnosticContributions Targets;
				std::unordered_set<std::string> Dependencies;
			};

			static std::string DiagnosticDependencyKey(const std::string& Path)
			{
				// Match pinned document identities even when the leaf exists only
				// as an editor buffer beneath a symlink or directory junction.
				const auto Key = PhysicalDraftKey(Path);
				return Key.empty() ? PathUtil::LexicalIdentityKey(Path) : Key;
			}

			void QueueDependentDiagnostics(const std::string& Uri, const std::string& Path)
			{
				if (Path.empty() || DiagnosticContributionsByRoot.empty()) return;
				const auto Pinned = OpenDocumentPhysicalPaths.find(Uri);
				const auto Dependency = Pinned == OpenDocumentPhysicalPaths.end() ? DiagnosticDependencyKey(Path)
				    : PathUtil::LexicalIdentityKey(Pinned->second);
				const auto Project = ActiveProject ? ProjectKey(ActiveProject->Selection) : std::string{};
				const auto ReadyAt = std::chrono::steady_clock::now() + DependentDiagnosticDelay;
				for (const auto& [Root, Contributions] : DiagnosticContributionsByRoot)
				{
					if (Root != Uri && (Pinned != OpenDocumentPhysicalPaths.end() || Contributions.Project == Project) &&
					    Contributions.Dependencies.count(Dependency))
					{
						PendingDependentDiagnostics.insert_or_assign(Root, ReadyAt);
					}
				}
			}

			void RefreshDependentDiagnostics(const std::string& Uri)
			{
				bool bYielded = false;
				try
				{
					FAnalysisControlScope Control([&]()
					{
						bYielded = bYieldDependentDiagnostics.load(std::memory_order_relaxed);
						return bYielded;
					});
					CheckAnalysisCancellation();
					const auto Existing = DiagnosticContributionsByRoot.find(Uri);
					if (Existing == DiagnosticContributionsByRoot.end()) return;

					auto* Project = ProjectForUri(Uri, false);
					if (Existing->second.Project != (Project ? ProjectKey(Project->Selection) : std::string{})) return;
					FProjectScope Scope(*this, Project);
					const auto Path = DocumentPath(Uri);
					if (DocumentUri(Path) == Uri && CurrentWorkspace().HasDocument(Path))
					{
						CheckAnalysisCancellation();
						PublishDiagnosticsForDocument(Path);
					}
				}
				catch (const FAnalysisCancelled&)
				{
					// Only preemption retries. Defer it behind already-ready roots;
					// a deadline expiry alone needs a fresh edit to retry.
					if (bYielded)
					{
						PendingDependentDiagnostics.emplace(Uri,
						    std::chrono::steady_clock::now() + DependentDiagnosticDelay);
					}
				}
				catch (const std::exception& Error)
				{
					std::cerr << "veroscript-lsp: dependent diagnostics failed: " << Error.what() << '\n';
				}
			}

			void InvalidateDiagnosticTarget(const std::string& Uri)
			{
				// Analyzer locations from an earlier overlay must not accompany the
				// new version of that buffer or an alias of the same physical file.
				for (auto& [Root, Contributions] : DiagnosticContributionsByRoot)
				{
					Contributions.Targets.erase(Uri);
				}
			}

			void WritePublishDiagnostics(const std::string& Uri, FJson::FArray Items)
			{
				FJson::FObject Params;
				Params["uri"] = FJson::String(Uri);
				if (const auto Version = DocumentVersions.find(Uri); Version != DocumentVersions.end())
				{
					Params["version"] = FJson::Number(static_cast<double>(Version->second));
				}
				Params["diagnostics"] = FJson::Array(std::move(Items));
				WriteNotification("textDocument/publishDiagnostics", FJson::Object(std::move(Params)));
			}

			static FTextRange ImportedDiagnosticAnchor(const std::string& EntryPath, std::string_view Source,
			    const FResolvedModule* Module)
			{
				if (Module)
				{
					VeroScriptLexer Lexer(Source, EntryPath);
					const auto& Tokens = Lexer.Tokenize();
					for (std::size_t I = 0; I + 1 < Tokens.size(); ++I)
					{
						CheckAnalysisCancellation();
						if (Tokens[I].Kind != ETokenKind::Keyword || Tokens[I].Lexeme != "import") continue;
						const auto& Target = Tokens[I + 1];
						std::string ImportPath;
						if (Target.Kind == ETokenKind::StringLiteral &&
						    Detail::DecodeImportPathLiteral(Target.Lexeme, false, ImportPath) && ImportPath == Module->Name)
						{
							const auto Line = Target.Location.Line;
							const auto BomBytes = Line == 1 && Source.substr(0, 3) == "\xef\xbb\xbf" ? 3u : 0u;
							const auto Column = Target.Location.Column + BomBytes;
							return {Line, Column, Line, Column + static_cast<std::uint32_t>(Target.Lexeme.size())};
						}
					}
				}
				return {1, 1, 1, 1};
			}

			FDiagnosticContributions CollectDiagnosticContributions(
			    const FAnalyzeResult& Result, const std::string& EntryPath)
			{
				FDiagnosticContributions Contributions;
				std::unordered_map<std::string, std::string> Sources;
				std::map<std::string, FJson> ImportAnchors;
				const std::string EntryUri = DocumentUri(EntryPath);
				const auto& Environment = CurrentWorkspace().GetOptions().ModuleEnvironment;
				for (const FDiagnostic& Diagnostic : Result.Diagnostics)
				{
					const bool bEntry = Diagnostic.FileLabel.empty() || Diagnostic.FileLabel.front() == '<' ||
					    PathUtil::Normalize(Diagnostic.FileLabel) == PathUtil::Normalize(EntryPath);
					const std::string& Path = bEntry ? EntryPath : Diagnostic.FileLabel;
					const auto* Module = Environment && !bEntry ? Environment->FindSource(Path) : nullptr;
					const bool bVirtualPackage = !bEntry && Path.rfind("veroscript-module:/", 0) == 0;
					bool bPhysicalPackage = false;
					if (ActiveProject && Environment && !bEntry && !bVirtualPackage)
					{
						const auto& Description = Environment->GetDescription();
						const auto Owner = Environment->GetSourceOwner(Path);
						bPhysicalPackage = !Owner.empty() && Owner != Description.EntryOwnerId &&
						    std::none_of(Description.Scopes.begin(), Description.Scopes.end(), [&](const FModuleScope& Scope)
						    {
							    return Scope.Id == Owner && Scope.bHostProvided;
						    });
					}

					std::string Uri = bEntry ? EntryUri : ImportSourceUri(Path);
					if (bVirtualPackage) Uri = Module && Module->Source ? NavigationUri(Path) : std::string{};
					const FJson Range = RangeToJson(Diagnostic.Range, SourceForPath(Path, Sources));
					FJson::FObject Item;
					if (Uri.empty() || bPhysicalPackage)
					{
						// Only the importer has a suitable URI when an installed file
						// is shared by several projects or the client lacks virtual sources.
						const std::string& Name = Module ? Module->Name : Path;
						Item["message"] = FJson::String("Imported module " + Name + " (" +
						    std::to_string(Diagnostic.Range.StartLine) + ":" +
						    std::to_string(Diagnostic.Range.StartColumn) + "): " + Diagnostic.Message);
						const auto [Anchor, Inserted] = ImportAnchors.try_emplace(Path);
						if (Inserted)
						{
							const auto Source = SourceForPath(EntryPath, Sources);
							Anchor->second = RangeToJson(ImportedDiagnosticAnchor(EntryPath, Source, Module), Source);
						}
						Item["range"] = Anchor->second;
						if (bPhysicalPackage && bClientSupportsDiagnosticRelatedInformation)
						{
							Item["relatedInformation"] = FJson::Array({FJson::Object({
							    {"location", FJson::Object({{"uri", FJson::String(Uri)}, {"range", Range}})},
							    {"message", FJson::String(Diagnostic.Message)}})});
						}
						Uri = EntryUri;
					}
					else
					{
						Item["range"] = Range;
						Item["message"] = FJson::String(Diagnostic.Message);
					}
					Item["severity"] = FJson::Number(DiagnosticSeverityToLsp(Diagnostic.Severity));
					if (!Diagnostic.Code.empty()) Item["code"] = FJson::String(Diagnostic.Code);
					Item["source"] = FJson::String("veroscript");
					Contributions[Uri].push_back(FJson::Object(std::move(Item)));
				}
				return Contributions;
			}

			static void AddDiagnosticUris(const FDiagnosticContributions& Contributions, std::set<std::string>& Uris)
			{
				for (const auto& [Uri, Items] : Contributions) Uris.insert(Uri);
			}

			FRootDiagnostics MakeRootDiagnostics(const FAnalyzeResult& Result, const std::string& Path)
			{
				const auto Project = ActiveProject ? ProjectKey(ActiveProject->Selection) : std::string{};
				FRootDiagnostics Root{Project, CollectDiagnosticContributions(Result, Path), {}};
				const auto Entry = DiagnosticDependencyKey(Path);
				const auto AddDependency = [&](const std::string& SourcePath)
				{
					if (SourcePath.empty() || SourcePath.front() == '<') return;
					CheckAnalysisCancellation();
					auto Key = DiagnosticDependencyKey(SourcePath);
					if (Key != Entry) Root.Dependencies.insert(std::move(Key));
				};
				for (const auto& Loaded : Result.LoadedModulePaths) AddDependency(Loaded);
				if (!Result.bSuccess)
				{
					// A broken overlay can fail before the loader records it as loaded.
					// Remember its source location and the last known imports so a fix
					// or reopening a temporarily missing buffer can still refresh us.
					for (const auto& Diagnostic : Result.Diagnostics) AddDependency(Diagnostic.FileLabel);
					const auto Previous = DiagnosticContributionsByRoot.find(DocumentUri(Path));
					if (Previous != DiagnosticContributionsByRoot.end() && Previous->second.Project == Project)
					{
						Root.Dependencies.insert(Previous->second.Dependencies.begin(), Previous->second.Dependencies.end());
					}
				}
				return Root;
			}

			bool ProjectReadyForDiagnostics(const FProjectState* Project) const
			{
				// The project status reports preparation timeouts. Until recovery,
				// document analysis could mistake unavailable packages for missing imports.
				return !Project || (!Project->bInitializing && Project->Snapshot.ErrorCode != "environment-timeout" &&
				    ProjectCurrent(Project));
			}

			bool ProjectDiagnosticsCurrent(const std::string& Key, std::map<std::string, bool>& Cache)
			{
				if (Key.empty()) return true;
				auto [Current, Inserted] = Cache.try_emplace(Key, false);
				if (Inserted)
				{
					const auto* Project = FindProject(Key);
					Current->second = Project && ProjectReadyForDiagnostics(Project);
				}
				return Current->second;
			}

			void PublishDiagnosticUris(const std::set<std::string>& Uris)
			{
				if (Uris.empty()) return;
				std::map<std::string, FJson::FArray> ItemsByUri;
				std::map<std::string, std::set<std::string>> SeenByUri;
				std::map<std::string, bool> CurrentProjects;
				for (const auto& [Root, Contributions] : DiagnosticContributionsByRoot)
				{
					for (const auto& [Uri, FileItems] : Contributions.Targets)
					{
						if (!Uris.count(Uri)) continue;
						if (!ProjectDiagnosticsCurrent(Contributions.Project, CurrentProjects)) continue;
						auto& Items = ItemsByUri[Uri];
						auto& Seen = SeenByUri[Uri];
						for (const FJson& Item : FileItems)
						{
							if (Seen.insert(ToJsonString(Item)).second) Items.push_back(Item);
						}
					}
				}
				for (const auto& Uri : Uris) WritePublishDiagnostics(Uri, std::move(ItemsByUri[Uri]));
			}

			void RemoveProjectDiagnosticContributions(const std::string& Project, std::set<std::string>& Affected)
			{
				for (auto It = DiagnosticContributionsByRoot.begin(); It != DiagnosticContributionsByRoot.end();)
				{
					if (It->second.Project == Project)
					{
						AddDiagnosticUris(It->second.Targets, Affected);
						PendingDependentDiagnostics.erase(It->first);
						It = DiagnosticContributionsByRoot.erase(It);
					}
					else ++It;
				}
			}

			void ReplaceDiagnosticContributions(const std::string& Path, const FAnalyzeResult* Result)
			{
				const auto Root = DocumentUri(Path);
				std::set<std::string> Affected{Root};
				auto Contributions = Result ? MakeRootDiagnostics(*Result, Path) : FRootDiagnostics{};
				if (Result && (!ProjectReadyForDiagnostics(ActiveProject) || !CanPublishDocumentDiagnostics(Path))) return;
				CheckAnalysisCancellation();
				PendingDependentDiagnostics.erase(Root);
				if (const auto Previous = DiagnosticContributionsByRoot.find(Root);
				    Previous != DiagnosticContributionsByRoot.end())
				{
					AddDiagnosticUris(Previous->second.Targets, Affected);
					DiagnosticContributionsByRoot.erase(Previous);
				}
				if (Result)
				{
					AddDiagnosticUris(Contributions.Targets, Affected);
					DiagnosticContributionsByRoot.emplace(Root, std::move(Contributions));
				}
				PublishDiagnosticUris(Affected);
			}

			FAnalysisControlScope MakeDiagnosticAnalysisControl() const
			{
				const auto Deadline = std::chrono::steady_clock::now() + AnalysisTimeout;
				const auto* const OuterControl = ActiveAnalysisControl;
				return FAnalysisControlScope([Deadline, OuterControl]()
				{
					return std::chrono::steady_clock::now() >= Deadline || (OuterControl && OuterControl->ShouldCancel && OuterControl->ShouldCancel());
				});
			}

			bool CanPublishDocumentDiagnostics(const std::string& Path) const
			{
				const auto Uri = DocumentUri(Path);
				if (!ActiveProject && OpenDocumentPhysicalPaths.count(Uri)) return false;
				return IsOpenDocumentTargetCurrent(Uri) &&
				    (!ActiveProject || Path.rfind("veroscript-module:", 0) != 0);
			}

			void PublishDiagnosticsForDocument(const std::string& Path)
			{
				if (!CanPublishDocumentDiagnostics(Path) || !ProjectReadyForDiagnostics(ActiveProject)) return;
				if (UsesBackgroundDiagnostics(ActiveProject))
				{
					QueueBackgroundDiagnostics(Path);
					return;
				}
				auto Control = MakeDiagnosticAnalysisControl();
				const FCancellableAnalyzeResult Analyzed = CurrentWorkspace().AnalyzeDocument(Path, {});
				if (Analyzed.bCancelled)
				{
					CurrentWorkspace().RecordQueryStaleVersion(EWorkspaceQueryKind::Diagnostics);
					return;
				}
				ReplaceDiagnosticContributions(Path, &Analyzed.Result);
			}

			void ReanalyzeAllOpenDocuments(FProjectState* OnlyProject = nullptr)
			try
			{
				const auto QueueProject = [&](FProjectState* Project)
				{
					if (!UsesBackgroundDiagnostics(Project)) return false;
					if (ProjectReadyForDiagnostics(Project))
					{
						FProjectScope Scope(*this, Project);
						for (const auto& Path : CurrentWorkspace().ListDocuments()) QueueBackgroundDiagnostics(Path);
					}
					return true;
				};
				if (OnlyProject && QueueProject(OnlyProject)) return;
				if (!OnlyProject)
				{
					for (auto& [Key, Project] : Projects) QueueProject(&Project);
				}
				auto Control = MakeDiagnosticAnalysisControl();
				std::map<std::string, FRootDiagnostics> Updated;
				bool bAnyCancelled = false;
				const auto Analyze = [&](FProjectState* Project)
				{
					if (bAnyCancelled) return;
					FProjectScope Scope(*this, Project);
					if (UsesBackgroundDiagnostics(Project) || !ProjectReadyForDiagnostics(Project)) return;
					const FCancellableAnalyzeResult Batch = CurrentWorkspace().AnalyzeAll(
						[&](const std::string_view Path, const FAnalyzeResult& Result)
						{
							const std::string EntryPath(Path);
							if (!CanPublishDocumentDiagnostics(EntryPath)) return;
							Updated.emplace(DocumentUri(EntryPath), MakeRootDiagnostics(Result, EntryPath));
						},
						{});
					if (Batch.bCancelled)
					{
						CurrentWorkspace().RecordQueryStaleVersion(EWorkspaceQueryKind::Diagnostics);
						bAnyCancelled = true;
					}
				};
				if (OnlyProject) Analyze(OnlyProject);
				else
				{
					Analyze(nullptr);
					for (auto& [Key, Project] : Projects) Analyze(&Project);
				}
				if (bAnyCancelled) return;
				CheckAnalysisCancellation();

				std::set<std::string> Affected;
				if (OnlyProject) RemoveProjectDiagnosticContributions(ProjectKey(OnlyProject->Selection), Affected);
				else
				{
					for (auto It = DiagnosticContributionsByRoot.begin(); It != DiagnosticContributionsByRoot.end();)
					{
						if (UsesBackgroundDiagnostics(FindProject(It->second.Project)))
						{
							++It;
							continue;
						}
						AddDiagnosticUris(It->second.Targets, Affected);
						PendingDependentDiagnostics.erase(It->first);
						It = DiagnosticContributionsByRoot.erase(It);
					}
				}
				std::map<std::string, bool> CurrentProjects;
				for (auto& [Uri, Contributions] : Updated)
				{
					if (!ProjectDiagnosticsCurrent(Contributions.Project, CurrentProjects)) continue;
					Affected.insert(Uri);
					AddDiagnosticUris(Contributions.Targets, Affected);
					DiagnosticContributionsByRoot.insert_or_assign(Uri, std::move(Contributions));
				}
				PublishDiagnosticUris(Affected);
			}
			catch (const FAnalysisCancelled&)
			{
				// Preserve an outer request's cancellation after the diagnostic
				// budget scope has unwound.
				CheckAnalysisCancellation();
			}
