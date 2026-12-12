// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			static FBindingCatalogStamp BindingCatalogStamp(const std::string& Path)
			{
				FBindingCatalogStamp Stamp;
				const auto NativePath = PathUtil::FromUtf8(Path);
				std::error_code Ec;
				const auto Time = std::filesystem::last_write_time(NativePath, Ec);
				if (!Ec)
				{
					Stamp.WriteTime = Time;
				}

				const auto Size = std::filesystem::file_size(NativePath, Ec);
				if (!Ec)
				{
					Stamp.Size = Size;
				}

				// Detect writes that preserve mtime and same-sized atomic replacements.
				#if defined(_WIN32)
				const auto File = CreateFileW(NativePath.c_str(), FILE_READ_ATTRIBUTES,
				    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				    FILE_FLAG_BACKUP_SEMANTICS, nullptr);
				if (File != INVALID_HANDLE_VALUE)
				{
					BY_HANDLE_FILE_INFORMATION Identity{};
					FILE_BASIC_INFO State{};
					if (GetFileInformationByHandle(File, &Identity) &&
					    GetFileInformationByHandleEx(File, FileBasicInfo, &State, sizeof(State)))
					{
						Stamp.ChangeIdentity = {Identity.dwVolumeSerialNumber, Identity.nFileIndexHigh,
						    Identity.nFileIndexLow, static_cast<std::uint64_t>(State.ChangeTime.QuadPart)};
					}
					CloseHandle(File);
				}
				#elif defined(__unix__) || defined(__APPLE__)
				struct stat State{};
				if (stat(NativePath.c_str(), &State) == 0)
				{
					#if defined(__APPLE__)
					const auto& Change = State.st_ctimespec;
					#else
					const auto& Change = State.st_ctim;
					#endif
					Stamp.ChangeIdentity = {static_cast<std::uint64_t>(State.st_dev),
					    static_cast<std::uint64_t>(State.st_ino), static_cast<std::uint64_t>(Change.tv_sec),
					    static_cast<std::uint64_t>(Change.tv_nsec)};
				}
				#endif
				return Stamp;
			}

			bool HasBindingCatalogChange(const FJson& Params) const
			{
				const FJson* Changes = Params.Find("changes");
				if (!Changes || !Changes->ArrayPtr()) return false;
				for (const FJson& Change : *Changes->ArrayPtr())
				{
					const std::string Path = UriToPath(Change.GetString("uri"));
					for (const std::string& CatalogPath : ActiveBindingCatalogPaths)
					{
						if (PathUtil::Equal(Path, CatalogPath)) return true;
					}
				}
				return false;
			}

			static std::vector<std::string> NormalizeBindingCatalogPaths(const std::vector<std::string>& CatalogPaths)
			{
				std::vector<std::string> NormalizedPaths;
				std::unordered_set<std::string> Identities;
				for (const std::string& Path : CatalogPaths)
				{
					if (Path.empty())
					{
						continue;
					}

					std::error_code Ec;
					const auto Absolute = std::filesystem::absolute(PathUtil::FromUtf8(Path), Ec);
					const std::string Normalized = Ec ? PathUtil::Normalize(Path) : PathUtil::ToUtf8(Absolute.lexically_normal());
					if (Identities.insert(PathUtil::IdentityKey(Normalized)).second)
					{
						NormalizedPaths.push_back(Normalized);
					}
				}
				return NormalizedPaths;
			}

			void ReloadBindingCatalogs(const std::vector<std::string>& CatalogPaths)
			{
				ActiveBindingCatalogPaths = NormalizeBindingCatalogPaths(CatalogPaths);
				BindingCatalogStamps.clear();
				if (ActiveBindingCatalogPaths.empty())
				{
					BindingCatalog.Clear();
					bHasLoadedBindingCatalog = false;
					bBindingCatalogFresh = true;
					BindingCatalogError.clear();
					return;
				}
				VeroScript::FHostBindingRegistry NewCatalog;
				for (const std::string& CatalogPath : ActiveBindingCatalogPaths)
				{
					BindingCatalogStamps.emplace(CatalogPath, BindingCatalogStamp(CatalogPath));
				}
				for (std::size_t Index = 0; Index < ActiveBindingCatalogPaths.size(); ++Index)
				{
					const std::string& CatalogPath = ActiveBindingCatalogPaths[Index];
					std::string Error;
					if (!VeroScript::LoadBindingCatalogFile(
					        CatalogPath, NewCatalog, Error, Index == 0))
					{
						std::cerr << "veroscript-lsp: binding catalog '" << CatalogPath
						          << "': " << Error << "\n";
						bBindingCatalogFresh = false;
						BindingCatalogError = "binding catalog '" + CatalogPath + "': " + Error;
						return;
					}
				}
				BindingCatalog.Swap(NewCatalog);
				bHasLoadedBindingCatalog = true;
				bBindingCatalogFresh = true;
				BindingCatalogError.clear();
			}

			void PublishBindingCatalogStatus()
			{
				if (!bInitializeResponseSent) return;
				if (!LastReportedBindingFresh && bBindingCatalogFresh)
				{
					LastReportedBindingFresh = true;
					return;
				}
				if (LastReportedBindingFresh == bBindingCatalogFresh)
				{
					return;
				}
				LastReportedBindingFresh = bBindingCatalogFresh;
				if (ActiveBindingCatalogPaths.empty()) return;
				const std::string Message = bBindingCatalogFresh
				    ? Locale::TranslateId("lsp.host_bindings_current")
				    : Locale::TranslateId(
				          bHasLoadedBindingCatalog
				              ? "lsp.host_bindings_last_snapshot"
				              : "lsp.host_bindings_unavailable",
				          {BindingCatalogError});
				WriteNotification("window/logMessage", FJson::Object({{"type", FJson::Number(bBindingCatalogFresh ? 3 : 2)}, {"message", FJson::String(Message)}}));
			}

			bool EnsureBindingCatalogFresh(const bool bForce = false)
			{
				if (ActiveBindingCatalogPaths.empty())
				{
					return false;
				}
				bool bChanged = bForce || BindingCatalogStamps.size() != ActiveBindingCatalogPaths.size();
				for (const std::string& CatalogPath : ActiveBindingCatalogPaths)
				{
					const auto Existing = BindingCatalogStamps.find(CatalogPath);
					if (Existing == BindingCatalogStamps.end() || Existing->second != BindingCatalogStamp(CatalogPath))
					{
						bChanged = true;
						break;
					}
				}
				if (!bChanged)
				{
					return false;
				}
				const std::vector<std::string> Paths = ActiveBindingCatalogPaths;
				ReloadBindingCatalogs(Paths);
				PublishBindingCatalogStatus();
				FWorkspaceOptions Options = CurrentWorkspace().GetOptions();
				ApplyBindingsToOptions(Options);
				CurrentWorkspace().SetOptions(Options);
				ReloadProjectOptions(true);
				InvalidateSemanticAnalysis();
				ReanalyzeAllOpenDocuments();
				return true;
			}

			bool HasBindingCatalogContent() const
			{
				return !BindingCatalog.GetFunctions().empty() || !BindingCatalog.GetTypes().empty() || !BindingCatalog.GetTypeAliases().empty() || !BindingCatalog.GetGenericTypeTemplates().empty() || !BindingCatalog.GetAnnotations().empty();
			}

			void ApplyBindingsToOptions(FWorkspaceOptions& Options)
			{
				Options.Bindings = HasBindingCatalogContent() ? &BindingCatalog : nullptr;
			}

			std::string SourceForPath(const std::string_view Path) const
			{
				FDocumentOverlay Document;
				if (CurrentWorkspace().TryGetDocument(Path, Document))
				{
					return std::move(Document.Source);
				}
				const auto& Environment = CurrentWorkspace().GetOptions().ModuleEnvironment;
				if (const auto* Draft = FPhysicalImportOverlayScope::Find(std::string(Path), Environment.get()))
				{
					return Draft->Source;
				}
				if (Environment)
				{
					if (const auto* Module = Environment->FindSource(std::string(Path));
					    Module && Module->Source)
					{
						return *Module->Source;
					}
				}

				std::ifstream File(PathUtil::FromUtf8(Path), std::ios::binary);
				if (!File)
				{
					return {};
				}
				return std::string(
				    std::istreambuf_iterator<char>(File),
				    std::istreambuf_iterator<char>());
			}

			std::string_view SourceForPath(const std::string_view Path,
			    std::unordered_map<std::string, std::string>& Sources) const
			{
				const auto [Entry, bInserted] = Sources.try_emplace(std::string(Path));
				if (bInserted)
				{
					Entry->second = SourceForPath(Path);
				}
				return Entry->second;
			}

			// ---- Framing / wire I/O

			void WriteMessage(FJson::FObject Message)
			{
				Message["jsonrpc"] = FJson::String("2.0");
				Internal::WriteContentLengthMessage(Out, ToJsonString(FJson::Object(std::move(Message))));
			}

			void WriteResponseResultRaw(const FJson& Id, FJson Result)
			{
				FJson::FObject Message;
				Message["id"] = Id;
				Message["result"] = std::move(Result);
				WriteMessage(std::move(Message));
			}

			void WriteResponseErrorRaw(const FJson& Id, const int Code, const std::string& ErrorMessage)
			{
				FJson::FObject ErrorObject;
				ErrorObject["code"] = FJson::Number(static_cast<double>(Code));
				ErrorObject["message"] = FJson::String(ErrorMessage);
				FJson::FObject Message;
				Message["id"] = Id;
				Message["error"] = FJson::Object(std::move(ErrorObject));
				WriteMessage(std::move(Message));
			}

			static std::string RequestStopMessage(const ERequestStopReason Reason)
			{
				return Locale::TranslateId(Reason == ERequestStopReason::TimedOut
				        ? "lsp.request_timed_out"
				        : "lsp.request_cancelled");
			}

			ERequestStopReason CompleteRequestAndConsumeCancellation(const FJson& Id)
			{
				const std::string Key = ToJsonString(Id);
				std::lock_guard<std::mutex> Lock(IncomingMutex);
				const auto Deadline = ActiveRequestDeadlines.find(Key);
				const bool bTimedOut = Deadline != ActiveRequestDeadlines.end() && std::chrono::steady_clock::now() >= Deadline->second;
				const bool bCancelled = CancelledRequestIds.erase(Key) != 0;
				ActiveRequestDeadlines.erase(Key);
				ActiveRequestIds.erase(Key);
				PendingRequestIds.erase(Key);
				return bTimedOut ? ERequestStopReason::TimedOut
				                 : (bCancelled ? ERequestStopReason::Cancelled : ERequestStopReason::None);
			}

			bool IsRequestCancellationRequested(const FJson& Id)
			{
				const std::string Key = ToJsonString(Id);
				std::lock_guard<std::mutex> Lock(IncomingMutex);
				if (CancelledRequestIds.find(Key) != CancelledRequestIds.end())
				{
					return true;
				}
				const auto Deadline = ActiveRequestDeadlines.find(Key);
				return Deadline != ActiveRequestDeadlines.end() && std::chrono::steady_clock::now() >= Deadline->second;
			}

			void WriteResponseResult(const FJson& Id, FJson Result)
			{
				const ERequestStopReason Reason = CompleteRequestAndConsumeCancellation(Id);
				if (Reason != ERequestStopReason::None)
				{
					WriteResponseErrorRaw(Id,
					    Reason == ERequestStopReason::TimedOut ? -32001 : -32800,
					    RequestStopMessage(Reason));
					return;
				}
				if (!ProjectCurrent(ActiveProject))
				{
					WriteResponseErrorRaw(Id, -32801, Locale::TranslateId("lsp.content_modified"));
					return;
				}
				WriteResponseResultRaw(Id, std::move(Result));
			}

			void WriteResponseError(const FJson& Id, const int Code, const std::string& ErrorMessage)
			{
				const ERequestStopReason Reason = CompleteRequestAndConsumeCancellation(Id);
				if (Reason != ERequestStopReason::None)
				{
					WriteResponseErrorRaw(Id,
					    Reason == ERequestStopReason::TimedOut ? -32001 : -32800,
					    RequestStopMessage(Reason));
					return;
				}
				WriteResponseErrorRaw(Id, Code, ErrorMessage);
			}

			void WriteNotification(const std::string& Method, FJson Params)
			{
				FJson::FObject Message;
				Message["method"] = FJson::String(Method);
				Message["params"] = std::move(Params);
				WriteMessage(std::move(Message));
			}

			void RegisterWorkspaceWatcherIfSupported()
			{
				if (!bClientSupportsWatchedFilesDynamicRegistration || (bWorkspaceWatcherRegistered && RegisteredBindingCatalogPaths == ActiveBindingCatalogPaths))
				{
					return;
				}
				FJson::FObject SourceWatcher;
				SourceWatcher["globPattern"] = FJson::String("**/*.vs");
				FJson::FObject PackageWatcher;
				PackageWatcher["globPattern"] = FJson::String("**/*.[vV][sS][lL][iI][bB]");
				FJson::FArray Watchers{FJson::Object(std::move(SourceWatcher)),
				    FJson::Object(std::move(PackageWatcher))};
				if (UsesProjectEnvironments())
				{
					for (const auto& Pattern : RunOptions.ProjectWatcherPatterns)
					{
						Watchers.push_back(FJson::Object({{"globPattern", FJson::String(Pattern)}}));
					}
				}
				for (const std::string& Path : ActiveBindingCatalogPaths)
				{
					const auto NativePath = PathUtil::FromUtf8(Path);
					const std::string MatchPath = bClientSupportsRelativeWatchPatterns
					    ? PathUtil::ToUtf8(NativePath.filename())
					    : Path;
					std::string Pattern;
					for (const char C : MatchPath)
					{
						// Glob metacharacters in a filename must match literally.
						if (C == '*' || C == '?' || C == '[' || C == ']' || C == '{' || C == '}')
						{
							Pattern += std::string("[") + C + "]";
						}

						else
						{
							Pattern += C;
						}
					}
					FJson Glob = bClientSupportsRelativeWatchPatterns
					    ? FJson::Object({{"baseUri", FJson::String(PathToUri(PathUtil::ToUtf8(NativePath.parent_path())))},
					          {"pattern", FJson::String(std::move(Pattern))}})
					    : FJson::String(std::move(Pattern));
					Watchers.push_back(FJson::Object({{"globPattern", std::move(Glob)}}));
				}
				if (bWorkspaceWatcherRegistered)
				{
					WriteMessage({{"id", FJson::String("veroscript-unregister-workspace-watchers-" + std::to_string(NextWatcherRequestId++))},
					    {"method", FJson::String("client/unregisterCapability")},
					    {"params", FJson::Object({{"unregisterations", FJson::Array({FJson::Object({{"id", FJson::String(RegisteredWatcherId)}, {"method", FJson::String("workspace/didChangeWatchedFiles")}})})}})}});
				}
				FJson::FObject RegisterOptions;
				RegisterOptions["watchers"] = FJson::Array(std::move(Watchers));
				RegisteredWatcherId = "veroscript-workspace-vs-files-" + std::to_string(NextWatcherRequestId);
				FJson::FObject Registration;
				Registration["id"] = FJson::String(RegisteredWatcherId);
				Registration["method"] = FJson::String("workspace/didChangeWatchedFiles");
				Registration["registerOptions"] = FJson::Object(std::move(RegisterOptions));
				FJson::FObject Params;
				Params["registrations"] = FJson::Array({FJson::Object(std::move(Registration))});
				FJson::FObject Message;
				Message["id"] = FJson::String("veroscript-register-workspace-watchers-" + std::to_string(NextWatcherRequestId++));
				Message["method"] = FJson::String("client/registerCapability");
				Message["params"] = FJson::Object(std::move(Params));
				WriteMessage(std::move(Message));
				bWorkspaceWatcherRegistered = true;
				RegisteredBindingCatalogPaths = ActiveBindingCatalogPaths;
			}

			std::optional<std::string> ReadMessage(bool& OutFramingError)
			{
				Internal::FMessageReadResult Result =
				    Internal::ReadContentLengthMessage(In);
				OutFramingError = Result.Status == Internal::EMessageReadStatus::InvalidFrame;
				if (Result.Status != Internal::EMessageReadStatus::Message)
				{
					return std::nullopt;
				}
				return std::move(Result.Body);
			}

			bool QueueIncomingMessage(FJson Root, const bool bParseError = false)
			{
				const std::string Method = Root.GetString("method");
				if (Method == "$/cancelRequest")
				{
					const FJson* const Params = Root.Find("params");
					if (Params)
					{
						if (const FJson* const CancelledId = Params->Find("id"))
						{
							const std::string Key = ToJsonString(*CancelledId);
							std::lock_guard<std::mutex> Lock(IncomingMutex);
							if (PendingRequestIds.find(Key) != PendingRequestIds.end() || ActiveRequestIds.find(Key) != ActiveRequestIds.end())
							{
								CancelledRequestIds.insert(Key);
							}
						}
					}
					// Wake the protocol worker too: a cancelled queued analysis must
					// not wait for the active analysis or its original deadline.
					IncomingCondition.notify_all();
					return false;
				}

				const FJson* const Id = Root.Find("id");
				{
					std::unique_lock<std::mutex> Lock(IncomingMutex);
					// Preserve transport backpressure rather than allowing an unbounded
					// queue when a client sends requests faster than semantic analysis can
					// consume them. Cancellation does not wait for semantic work once its
					// notification has been read.
					IncomingCondition.wait(Lock, [this]()
					{
						return IncomingMessages.size() < MaxQueuedMessages;
					});
					// JSON-RPC responses to server-originated requests also carry an id,
					// but they are not client requests and must not enter cancellation state.
					if (Id && !Method.empty())
					{
						PendingRequestIds.insert(ToJsonString(*Id));
					}
					IncomingMessages.emplace_back(std::move(Root), bParseError);
					bYieldDependentDiagnostics.store(true, std::memory_order_relaxed);
				}
				IncomingCondition.notify_all();
				// `exit` is ordered after the earlier queued messages.  Stop accepting
				// new input, then let the worker perform the ordered shutdown sequence.
				return Method == "exit";
			}

			void RunWorker()
			{
				std::size_t IncomingBurst = 0;
				auto NextProjectPoll = std::chrono::steady_clock::now();
				for (;;)
				{
					FJson Root;
					bool bParseError = false;
					std::shared_ptr<FSemanticAnalysisJob> Completed;
					std::shared_ptr<FProjectLoad> PreparedProject;
					std::shared_ptr<FBackgroundDiagnosticJob> FinishedDiagnostics;
					std::string RefreshDiagnosticsUri;
					bool bPollProjects = false;
					bool bStartBackgroundDiagnostic = false;
					{
						std::unique_lock<std::mutex> Lock(IncomingMutex);
						for (;;)
						{
							ExpireQueuedSemanticJobs();
							const auto Now = std::chrono::steady_clock::now();
							const bool bMayPollProjects = !bInputClosed && !bShutdownReceived && UsesProjectEnvironments();
							if (bMayPollProjects && Now >= NextProjectPoll)
							{
								bPollProjects = true;
								break;
							}
							if (!IncomingMessages.empty() || !CompletedSemanticJobs.empty() || !CompletedProjectLoads.empty() ||
							    (bInputClosed && PendingSemanticJobs == 0))
							{
								break;
							}
							if (!bInputClosed && !bShutdownReceived && CompletedBackgroundDiagnostic)
							{
								FinishedDiagnostics = std::move(CompletedBackgroundDiagnostic);
								break;
							}
							auto Wake = bMayPollProjects
							    ? NextProjectPoll : std::chrono::steady_clock::time_point::max();
							if (!bInputClosed && !bShutdownReceived && PendingSemanticJobs == 0 &&
							    !PendingDependentDiagnostics.empty())
							{
								const auto Next = std::min_element(PendingDependentDiagnostics.begin(),
								    PendingDependentDiagnostics.end(), [](const auto& Left, const auto& Right)
								    {
									    return Left.second < Right.second;
								    });
								if (Next->second <= Now)
								{
									RefreshDiagnosticsUri = Next->first;
									PendingDependentDiagnostics.erase(Next);
									bYieldDependentDiagnostics.store(false, std::memory_order_relaxed);
									IncomingBurst = 0;
									break;
								}
								Wake = (std::min)(Wake, Next->second);
							}
							if (!bInputClosed && !bShutdownReceived && !ActiveBackgroundDiagnostic &&
							    !PendingBackgroundDiagnostics.empty())
							{
								bStartBackgroundDiagnostic = true;
								break;
							}
							for (const auto& Job : SemanticJobs)
							{
								const auto Deadline = ActiveRequestDeadlines.find(ToJsonString(Job->Id));
								if (Deadline != ActiveRequestDeadlines.end())
								{
									Wake = (std::min)(Wake, Deadline->second);
								}
							}
							if (Wake == std::chrono::steady_clock::time_point::max())
							{
								IncomingCondition.wait(Lock);
							}
							else
							{
								IncomingCondition.wait_until(Lock, Wake);
							}
						}
						const bool bDeferredWork = bPollProjects || !RefreshDiagnosticsUri.empty() ||
						    FinishedDiagnostics || bStartBackgroundDiagnostic;
						if (!bDeferredWork && !IncomingMessages.empty() &&
						    ((CompletedSemanticJobs.empty() && CompletedProjectLoads.empty()) || IncomingBurst < 8))
						{
							++IncomingBurst;
							Root = std::move(IncomingMessages.front().first);
							bParseError = IncomingMessages.front().second;
							IncomingMessages.pop_front();
						}
						else if (!bDeferredWork && !CompletedProjectLoads.empty())
						{
							IncomingBurst = 0;
							PreparedProject = std::move(CompletedProjectLoads.front());
							CompletedProjectLoads.pop_front();
						}
						else if (!bDeferredWork && !CompletedSemanticJobs.empty())
						{
							IncomingBurst = 0;
							Completed = std::move(CompletedSemanticJobs.front());
							CompletedSemanticJobs.pop_front();
							--PendingSemanticJobs;
						}
						else if (!bDeferredWork)
						{
							return;
						}
					}
					IncomingCondition.notify_all();
					if (bPollProjects)
					{
						TryPollProjects();
						NextProjectPoll = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
					}
					else if (PreparedProject)
					{
						CompleteProjectLoad(*PreparedProject);
					}
					else if (Completed)
					{
						CompleteSemanticJob(*Completed);
					}
					else if (!RefreshDiagnosticsUri.empty())
					{
						RefreshDependentDiagnostics(RefreshDiagnosticsUri);
					}
					else if (FinishedDiagnostics)
					{
						CompleteBackgroundDiagnostic(*FinishedDiagnostics);
					}
					else if (bStartBackgroundDiagnostic)
					{
						StartBackgroundDiagnostic();
					}
					else if (bParseError)
					{
						WriteResponseErrorRaw(FJson::Null(), -32700, "Parse error");
					}
					else
					{
						ProcessMessage(Root);
					}
				}
			}

			bool BeginRequest(const FJson& Id, const std::string& Method)
			{
				const std::string Key = ToJsonString(Id);
				std::lock_guard<std::mutex> Lock(IncomingMutex);
				PendingRequestIds.erase(Key);
				ActiveRequestIds.insert(Key);
				const bool bAnalysis = Method == "textDocument/semanticTokens/full" || Method == "textDocument/semanticTokens/full/delta";
				ActiveRequestDeadlines[Key] = std::chrono::steady_clock::now() + (bAnalysis ? AnalysisTimeout : RequestTimeout);
				if (CancelledRequestIds.erase(Key) != 0)
				{
					ActiveRequestIds.erase(Key);
					ActiveRequestDeadlines.erase(Key);
					return false;
				}
				return true;
			}

			// ---- Dispatch

			bool IsGuiMarkupDocument(const std::string& Path) const
			{
				return Detail::IsGuiMarkupSourcePath(Path) ||
				    (!GuiMarkupDocuments.empty() && GuiMarkupDocuments.count(DocumentKey(Path)) != 0);
			}

			bool DispatchGuiMarkupEdit(const FJson& Id, std::string_view Method, const std::string& Uri)
			{
				const bool bList = Method == "textDocument/formatting" || Method == "textDocument/rangeFormatting" ||
				    Method == "textDocument/onTypeFormatting" || Method == "textDocument/codeAction";
				if (!bList && Method != "textDocument/completion" &&
				    Method != "textDocument/prepareRename" && Method != "textDocument/rename")
				{
					return false;
				}
				if (!IsGuiMarkupDocument(DocumentPath(Uri))) return false;

				if (bList) WriteResponseResult(Id, FJson::Array());
				else if (Method == "textDocument/completion")
					WriteResponseResult(Id, FJson::Object({{"isIncomplete", FJson::Bool(false)}, {"items", FJson::Array()}}));
				else if (Method == "textDocument/prepareRename")
					WriteResponseResult(Id, FJson::Null());
				else
					WriteResponseError(Id, -32602, "Script rename cannot modify GUI markup.");
				return true;
			}

			void ProcessMessage(const FJson& Root)
			try
			{
				const std::string Method = Root.GetString("method");
				if (Method.empty())
				{
					// Response to a client-bound registration request. Registration is a
					// best-effort cache invalidation aid and has no response payload to apply.
					return;
				}

				// Pick up bindings.json edits without requiring didChangeConfiguration.
				if (Method != "initialize" && Method != "shutdown" && Method != "exit" && Method != "$/cancelRequest" && Method != "workspace/didChangeWatchedFiles")
				{
					EnsureBindingCatalogFresh();
				}

				const FJson* IdField = Root.Find("id");
				if (Method == "workspace/didChangeWatchedFiles" || Method == "workspace/didChangeWorkspaceFolders")
				{
					InvalidateSemanticAnalysis();
				}
				const FJson* ParamsField = Root.Find("params");
				const FJson EmptyParams = FJson::Object();
				const FJson& Params = ParamsField ? *ParamsField : EmptyParams;
				const bool bIsRequest = IdField != nullptr;
				const FJson RequestId = IdField ? *IdField : FJson::Null();
				if (bIsRequest)
				{
					if (!BeginRequest(RequestId, Method))
					{
						WriteResponseErrorRaw(RequestId, -32800,
						    Locale::TranslateId("lsp.request_cancelled"));
						return;
					}
				}
				// Foreground AST queries must observe cancellation/deadlines while
				// loading and parsing, rather than only when serializing a response.
				std::optional<FAnalysisControlScope> RequestControl;
				if (bIsRequest)
				{
					RequestControl.emplace([this, RequestId]()
					{
						return IsRequestCancellationRequested(RequestId);
					});
					CheckAnalysisCancellation();
				}
				const auto* RoutedDocument = Method.rfind("textDocument/", 0) == 0 ? Params.Find("textDocument") : nullptr;
				const auto* HierarchyItem = Method.rfind("typeHierarchy/", 0) == 0 ? Params.Find("item") : nullptr;
				const auto* CodeActionData = Method == "codeAction/resolve" ? Params.Find("data") : nullptr;
				const auto Uri = RoutedDocument ? RoutedDocument->GetString("uri") :
				    HierarchyItem ? HierarchyItem->GetString("uri") :
				    CodeActionData ? CodeActionData->GetString("uri") : std::string{};
				const bool bClosingDocument = Method == "textDocument/didClose";
				const bool bDocumentSync = !bIsRequest && (Method == "textDocument/didOpen" ||
				    Method == "textDocument/didChange" || Method == "textDocument/didSave");
				if (bDocumentSync) PinOpenDocument(Uri);
				if (bIsRequest && !IsOpenDocumentTargetCurrent(Uri))
				{
					WriteResponseError(RequestId, -32801, "The open document now points to a different file. Reopen it.");
					return;
				}

				auto* Project = ProjectForUri(Uri, false);
				const bool bUnroutedOpenDocument = !Project && bProjectRoutingPending &&
				    OpenDocumentPhysicalPaths.count(Uri) && BaseWorkspace.HasDocument(DocumentPath(Uri));
				if (!bClosingDocument && ((Project && !ProjectCurrent(Project)) || bUnroutedOpenDocument))
				{
					if (bIsRequest) PollProjects();
					else TryPollProjects();
					Project = ProjectForUri(Uri, false);
				}
				if (!bClosingDocument && !Project)
				{
					if (bDocumentSync)
					{
						try
						{
							Project = ProjectForUri(Uri);
						}
						catch (const std::exception&)
						{
							// Retain the notification's buffer in the base workspace
							// until a later routing attempt can migrate its overlay.
							bProjectRoutingPending = true;
						}
					}
					else Project = ProjectForUri(Uri);
				}
				FProjectScope ProjectScope(*this, Project);
				if (UsesProjectEnvironments() && Uri.rfind("veroscript-module:", 0) == 0)
				{
					const auto Module = ProjectSources.find(Uri);
					if (Module == ProjectSources.end() || !Project || Module->second.Revision != Project->Revision)
					{
						if (bIsRequest) WriteResponseError(RequestId, -32801, "Module source changed. Navigate to it again.");
						return;
					}
					if (Method == "textDocument/didChange" || Method == "textDocument/didSave") return;
					if (Method == "textDocument/rename" || Method == "textDocument/prepareRename" ||
					    Method == "textDocument/formatting" || Method == "textDocument/rangeFormatting" ||
					    Method == "textDocument/onTypeFormatting" || Method == "textDocument/codeAction")
					{
						if (bIsRequest) WriteResponseError(RequestId, -32602, "Module source is read-only.");
						return;
					}
				}
				// GUI markup overlays still participate in document sync and analysis.
				// Only the script editor's edit-producing requests are declined.
				if (bIsRequest && RoutedDocument && DispatchGuiMarkupEdit(RequestId, Method, Uri)) return;
				std::shared_ptr<const Detail::FSemanticQuerySnapshot> QuerySnapshot;
				if (bIsRequest)
				{
					if (const FJson* Document = Params.Find("textDocument"))
					{
						const auto Ready = ReadySemanticTokens.find(DocumentKey(DocumentPath(Document->GetString("uri"))));
						if (Ready != ReadySemanticTokens.end() && ReadySemanticTokensCurrent(Ready->second))
						{
							QuerySnapshot = Ready->second.Snapshot;
							if (Ready->second.BackgroundUse) Ready->second.BackgroundUse = ++NextBackgroundSemanticUse;
						}
					}
				}
				// The ready result was admitted for this ordered request's workspace.
				Detail::FSemanticQueryScope QueryScope(std::move(QuerySnapshot),
				    Method == "textDocument/documentSymbol" ? &CurrentWorkspace() : nullptr);
				std::optional<Detail::FQueryLibrarySourceScope> LibrarySources;
				if (bIsRequest && (Method == "textDocument/definition" || Method == "textDocument/declaration" ||
				    Method == "textDocument/typeDefinition"))
				{
					LibrarySources.emplace([this](const FProgram& Program, const Detail::FSymbolQueryHit& Hit)
					{
						return CaptureLibrarySource(Program, Hit);
					}, ModuleSourceFrameBudget);
				}

				if (Method == "initialize")
				{
					HandleInitialize(RequestId, Params);
					return;
				}
				if (Method == "initialized")
				{
					RegisterWorkspaceWatcherIfSupported();
					SeedWorkspaceProjects();
					return;
				}
				if (Method == "shutdown")
				{
					bShutdownReceived = true;
					StopBackgroundDiagnostics();
					WriteResponseResult(RequestId, FJson::Null());
					return;
				}
				if (Method == "exit")
				{
					bExit = true;
					// The client has ended the session. Retire queued snapshots and stop
					// active analysis instead of delaying process exit until its deadline.
					{
						std::lock_guard<std::mutex> Lock(IncomingMutex);
						CancelledRequestIds.insert(ActiveRequestIds.begin(), ActiveRequestIds.end());
					}
					IncomingCondition.notify_all();
					return;
				}
				if (Method == "textDocument/didOpen")
				{
					HandleDidOpen(Params);
					return;
				}
				if (Method == "textDocument/didChange")
				{
					HandleDidChange(Params);
					return;
				}
				if (Method == "textDocument/didSave")
				{
					HandleDidSave(Params);
					return;
				}
				if (Method == "textDocument/didClose")
				{
					HandleDidClose(Params);
					return;
				}
				if (Method == "textDocument/completion")
				{
					HandleCompletion(RequestId, Params);
					return;
				}
				if (Method == "completionItem/resolve")
				{
					HandleCompletionResolve(RequestId, Params);
					return;
				}
				if (Method == "textDocument/hover")
				{
					HandleHover(RequestId, Params);
					return;
				}
				if (Method == "textDocument/definition")
				{
					HandleDefinition(RequestId, Params);
					return;
				}
				if (Method == "textDocument/declaration")
				{
					// This request targets the original declaration, including prototypes.
					HandleDefinition(RequestId, Params);
					return;
				}
				if (Method == "textDocument/typeDefinition")
				{
					HandleTypeDefinition(RequestId, Params);
					return;
				}
				if (Method == "textDocument/implementation")
				{
					HandleImplementation(RequestId, Params);
					return;
				}
				if (Method == "textDocument/prepareTypeHierarchy")
				{
					HandlePrepareTypeHierarchy(RequestId, Params);
					return;
				}
				if (Method == "typeHierarchy/supertypes")
				{
					HandleTypeHierarchySupertypes(RequestId, Params);
					return;
				}
				if (Method == "typeHierarchy/subtypes")
				{
					HandleTypeHierarchySubtypes(RequestId, Params);
					return;
				}
				if (Method == "textDocument/documentSymbol")
				{
					HandleDocumentSymbol(RequestId, Params);
					return;
				}
				if (Method == "textDocument/selectionRange")
				{
					HandleSelectionRange(RequestId, Params);
					return;
				}
				if (Method == "textDocument/documentLink")
				{
					HandleDocumentLink(RequestId, Params);
					return;
				}
				if (Method == "veroscript/moduleSource")
				{
					HandleModuleSource(RequestId, Params);
					return;
				}
				if (Method == "textDocument/foldingRange")
				{
					HandleFoldingRange(RequestId, Params);
					return;
				}
				if (Method == "textDocument/semanticTokens/full")
				{
					HandleSemanticTokens(RequestId, Params);
					return;
				}
				if (Method == "textDocument/signatureHelp")
				{
					HandleSignatureHelp(RequestId, Params);
					return;
				}
				if (Method == "textDocument/references")
				{
					HandleReferences(RequestId, Params);
					return;
				}
				if (Method == "textDocument/documentHighlight")
				{
					HandleDocumentHighlight(RequestId, Params);
					return;
				}
				if (Method == "textDocument/rename")
				{
					HandleRename(RequestId, Params);
					return;
				}
				if (Method == "textDocument/semanticTokens/full/delta")
				{
					HandleSemanticTokensDelta(RequestId, Params);
					return;
				}
				if (Method == "textDocument/prepareRename")
				{
					HandlePrepareRename(RequestId, Params);
					return;
				}
				if (Method == "textDocument/formatting")
				{
					HandleFormatting(RequestId, Params);
					return;
				}
				if (Method == "workspace/symbol")
				{
					HandleWorkspaceSymbol(RequestId, Params);
					return;
				}
				if (Method == "workspaceSymbol/resolve")
				{
					HandleWorkspaceSymbolResolve(RequestId, Params);
					return;
				}
				if (Method == "workspace/didChangeConfiguration")
				{
					HandleDidChangeConfiguration(Params);
					return;
				}
				if (Method == "textDocument/rangeFormatting")
				{
					HandleRangeFormatting(RequestId, Params);
					return;
				}
				if (Method == "textDocument/onTypeFormatting")
				{
					HandleOnTypeFormatting(RequestId, Params);
					return;
				}
				if (Method == "textDocument/codeAction")
				{
					HandleCodeAction(RequestId, Params);
					return;
				}
				if (Method == "codeAction/resolve")
				{
					HandleCodeActionResolve(RequestId, Params);
					return;
				}
				if (Method == "workspace/didChangeWorkspaceFolders")
				{
					HandleDidChangeWorkspaceFolders(Params);
					return;
				}
				if (Method == "workspace/didChangeWatchedFiles")
				{
					// An explicit event is authoritative even when timestamps and size
					// were preserved by the writer. Reload once, then invalidate queries.
					const bool bBindingsChanged = EnsureBindingCatalogFresh(HasBindingCatalogChange(Params));
					const bool bOnlyProjectInputs = HandleProjectInputsChanged(Params);
					if (bOnlyProjectInputs || (bBindingsChanged && !UsesProjectEnvironments())) return;
					// Workspace symbols include closed files on disk. A file watcher event
					// must invalidate the incremental index even when no open overlay changed.
					CurrentWorkspace().SetOptions(CurrentWorkspace().GetOptions());
					ReanalyzeAllOpenDocuments();
					return;
				}

				if (bIsRequest)
				{
					WriteResponseError(
					    RequestId,
					    -32601,
					    Locale::TranslateId("lsp.protocol.method_not_found", {Method}));
				}
				// Unknown notifications are intentionally no-ops.
			}
			catch (const FAnalysisCancelled&)
			{
				if (const FJson* Id = Root.Find("id"))
				{
					WriteResponseError(*Id, -32800, Locale::TranslateId("lsp.request_cancelled"));
				}
			}
			catch (const std::exception& Error)
			{
				// A query failure must not escape the ordered worker and terminate
				// the process while its reader/analysis threads are still joinable.
				if (const FJson* Id = Root.Find("id"))
				{
					WriteResponseError(*Id, -32603, Error.what());
				}
				else
				{
					std::cerr << "veroscript-lsp: notification failed: " << Error.what() << '\n';
				}
			}
