// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			// ---- Lifecycle

			std::vector<std::string> WorkspaceRootsFromInitialize(const FJson& Params) const
			{
				std::vector<std::string> Roots;
				bool bWorkspaceFoldersProvided = false;
				if (const FJson* const Folders = Params.Find("workspaceFolders"))
				{
					if (const FJson::FArray* const Array = Folders->ArrayPtr())
					{
						// An explicitly empty array means that the client currently has no
						// workspace folders. LSP says rootUri is the legacy fallback only
						// when workspaceFolders is absent/null, not when it is an empty list.
						bWorkspaceFoldersProvided = true;
						for (const FJson& Folder : *Array)
						{
							const std::string Path = UriToPath(Folder.GetString("uri"));
							if (!Path.empty())
							{
								Roots.push_back(Path);
							}
						}
					}
				}
				if (!bWorkspaceFoldersProvided)
				{
					const std::string Root = UriToPath(Params.GetString("rootUri"));
					if (!Root.empty())
					{
						Roots.push_back(Root);
					}
				}
				std::vector<std::string> UniqueRoots;
				for (const std::string& Root : Roots)
				{
					if (std::none_of(
					        UniqueRoots.begin(), UniqueRoots.end(), [&Root](const std::string& Existing)
					{
						return PathUtil::Equal(Existing, Root);
					}))
					{
						UniqueRoots.push_back(Root);
					}
				}
				return UniqueRoots;
			}

			std::vector<std::string> NormalizeWorkspaceRoots(std::vector<std::string> Roots) const
			{
				if (UsesProjectEnvironments())
				{
					for (auto& Root : Roots) Root = PhysicalPath(Root);
					Roots.erase(std::remove(Roots.begin(), Roots.end(), ""), Roots.end());
				}
				return Roots;
			}

			void SetWorkspaceRoots(std::vector<std::string> Roots)
			{
				FWorkspaceOptions NewOptions = BaseWorkspace.GetOptions();
				NewOptions.WorkspaceRoots = NormalizeWorkspaceRoots(std::move(Roots));
				BaseWorkspace.SetOptions(NewOptions);
			}

			void HandleDidChangeWorkspaceFolders(const FJson& Params)
			{
				const FJson* const Event = Params.Find("event");
				if (!Event)
				{
					return;
				}
				auto Roots = PendingWorkspaceRoots.value_or(BaseWorkspace.GetOptions().WorkspaceRoots);
				if (const FJson* const Removed = Event->Find("removed"))
				{
					if (const FJson::FArray* const Array = Removed->ArrayPtr())
					{
						for (const FJson& Folder : *Array)
						{
							const std::string RemovedPath = UriToPath(Folder.GetString("uri"));
							Roots.erase(
							    std::remove_if(
							        Roots.begin(), Roots.end(),
							        [&RemovedPath](const std::string& Root)
							{
								return PathUtil::Equal(Root, RemovedPath);
							}),
							    Roots.end());
						}
					}
				}
				if (const FJson* const Added = Event->Find("added"))
				{
					if (const FJson::FArray* const Array = Added->ArrayPtr())
					{
						for (const FJson& Folder : *Array)
						{
							const std::string AddedPath = UriToPath(Folder.GetString("uri"));
							if (!AddedPath.empty() && std::none_of(Roots.begin(), Roots.end(), [&AddedPath](const std::string& Root)
							{
								return PathUtil::Equal(Root, AddedPath);
							}))
							{
								Roots.push_back(AddedPath);
							}
						}
					}
				}
				if (UsesProjectEnvironments())
				{
					PendingWorkspaceRoots = NormalizeWorkspaceRoots(std::move(Roots));
					bProjectRoutingPending = true;
					TryPollProjects();
				}
				else
				{
					SetWorkspaceRoots(std::move(Roots));
					ReanalyzeAllOpenDocuments();
				}
			}

			void HandleInitialize(const FJson& Id, const FJson& Params)
			{
				if (const auto* Initialization = Params.Find("initializationOptions"))
				{
					if (const auto* Settings = Initialization->Find("veroscript"))
					{
						ExplicitProjectPath = Settings->GetString("packageEnvironmentPath");
						bSelectProjectComponent = Settings->GetBool("packageComponentRoot", false);
					}
				}
				if (const FJson* const ClientCapabilities = Params.Find("capabilities"))
				{
					if (const FJson* const TextDocument = ClientCapabilities->Find("textDocument"))
					{
						if (const auto* Diagnostics = TextDocument->Find("publishDiagnostics"))
						{
							bClientSupportsDiagnosticRelatedInformation = Diagnostics->GetBool("relatedInformation", false);
						}
						if (const FJson* const Completion = TextDocument->Find("completion"))
						{
							if (const FJson* const CompletionItem = Completion->Find("completionItem"))
							{
								bClientSupportsCompletionSnippets =
								    CompletionItem->GetBool("snippetSupport", false);
							}
						}
					}
					if (const auto* Experimental = ClientCapabilities->Find("experimental"))
					{
						if (const auto* Modules = Experimental->Find("veroscriptModuleEnvironment"))
						{
							bClientSupportsDynamicModuleSources = Modules->GetBool("dynamicModuleSources", false);
						}
					}
					if (const FJson* const WorkspaceCapabilities =
					        ClientCapabilities->Find("workspace"))
					{
						if (const FJson* const WorkspaceEdit =
						        WorkspaceCapabilities->Find("workspaceEdit"))
						{
							bClientSupportsDocumentChanges =
							    WorkspaceEdit->GetBool("documentChanges", false);
						}
						if (const FJson* const WatchedFiles =
						        WorkspaceCapabilities->Find("didChangeWatchedFiles"))
						{
							bClientSupportsWatchedFilesDynamicRegistration =
							    WatchedFiles->GetBool("dynamicRegistration", false);
							bClientSupportsRelativeWatchPatterns =
							    WatchedFiles->GetBool("relativePatternSupport", false);
						}
					}
				}
				const std::string RequestedLocale = Params.GetString("locale");
				if (!RequestedLocale.empty())
				{
					// LSP 3.16 initialize.locale is a BCP 47 preference. An
					// unsupported preference leaves the environment-selected catalog intact.
					(void)Locale::TrySetLanguageFromTag(RequestedLocale);
				}
				if (const FJson* InitializationOptions = Params.Find("initializationOptions"))
				{
					ApplySettingsRoot(*InitializationOptions);
				}
				if (Params.Find("workspaceFolders") || !Params.GetString("rootUri").empty())
				{
					SetWorkspaceRoots(WorkspaceRootsFromInitialize(Params));
				}

				FJson::FObject CompletionProvider;
				CompletionProvider["resolveProvider"] = FJson::Bool(true);
				FJson::FArray CompletionTriggers;
				CompletionTriggers.push_back(FJson::String("."));
				CompletionTriggers.push_back(FJson::String(":"));
				CompletionTriggers.push_back(FJson::String("@"));
				CompletionProvider["triggerCharacters"] = FJson::Array(std::move(CompletionTriggers));

				FJson::FArray SignatureTriggers;
				SignatureTriggers.push_back(FJson::String("("));
				SignatureTriggers.push_back(FJson::String(","));
				FJson::FObject SignatureHelpProvider;
				SignatureHelpProvider["triggerCharacters"] = FJson::Array(std::move(SignatureTriggers));

				FJson::FObject TextDocumentSync;
				TextDocumentSync["openClose"] = FJson::Bool(true);
				TextDocumentSync["change"] = FJson::Number(2); // Incremental document sync.
				TextDocumentSync["save"] = FJson::Object({{"includeText", FJson::Bool(true)}});

				FJson::FObject Capabilities;
				Capabilities["textDocumentSync"] = FJson::Object(std::move(TextDocumentSync));
				Capabilities["completionProvider"] = FJson::Object(std::move(CompletionProvider));
				Capabilities["hoverProvider"] = FJson::Bool(true);
				Capabilities["definitionProvider"] = FJson::Bool(true);
				Capabilities["declarationProvider"] = FJson::Bool(true);
				Capabilities["typeDefinitionProvider"] = FJson::Bool(true);
				Capabilities["implementationProvider"] = FJson::Bool(true);
				Capabilities["typeHierarchyProvider"] = FJson::Bool(true);
				Capabilities["documentSymbolProvider"] = FJson::Bool(true);
				Capabilities["selectionRangeProvider"] = FJson::Bool(true);
				Capabilities["documentLinkProvider"] = FJson::Object(
				    {{"resolveProvider", FJson::Bool(false)}});
				Capabilities["foldingRangeProvider"] = FJson::Bool(true);
				FJson::FArray SemanticTokenTypes;
				for (const char* Type : {
				         "namespace", "type", "class", "enum", "interface", "struct",
				         "variable", "property", "enumMember", "function", "method",
				         "macro", "keyword", "decorator", "decoratorArgument",
				         "constant", "label", "string", "number", "comment", "preprocessor"})
				{
					SemanticTokenTypes.push_back(FJson::String(Type));
				}
				FJson::FObject SemanticLegend;
				SemanticLegend["tokenTypes"] = FJson::Array(std::move(SemanticTokenTypes));
				SemanticLegend["tokenModifiers"] = FJson::Array({FJson::String("readonly")});
				FJson::FObject SemanticProvider;
				SemanticProvider["legend"] = FJson::Object(std::move(SemanticLegend));
				SemanticProvider["full"] = FJson::Object({{"delta", FJson::Bool(true)}});
				SemanticProvider["range"] = FJson::Bool(false);
				Capabilities["semanticTokensProvider"] =
				    FJson::Object(std::move(SemanticProvider));
				Capabilities["signatureHelpProvider"] = FJson::Object(std::move(SignatureHelpProvider));
				Capabilities["referencesProvider"] = FJson::Bool(true);
				Capabilities["documentHighlightProvider"] = FJson::Bool(true);
				Capabilities["renameProvider"] = FJson::Object(
				    {{"prepareProvider", FJson::Bool(true)}});
				Capabilities["documentFormattingProvider"] = FJson::Bool(true);
				Capabilities["documentRangeFormattingProvider"] = FJson::Bool(true);
				Capabilities["documentOnTypeFormattingProvider"] = FJson::Object({{"firstTriggerCharacter", FJson::String(";")},
				    {"moreTriggerCharacter", FJson::Array({FJson::String("}"), FJson::String("\n")})}});
				Capabilities["workspaceSymbolProvider"] = FJson::Object(
				    {{"resolveProvider", FJson::Bool(true)}});
				Capabilities["workspace"] = FJson::Object({{"workspaceFolders", FJson::Object({{"supported", FJson::Bool(true)}, {"changeNotifications", FJson::Bool(true)}})}});
				Capabilities["codeActionProvider"] = FJson::Object(
				    {{"codeActionKinds", FJson::Array({FJson::String("source.formatDocument"), FJson::String("source.organizeImports"), FJson::String("refactor.rewrite")})},
				        {"resolveProvider", FJson::Bool(true)}});

				if (UsesProjectEnvironments() && bClientSupportsDynamicModuleSources)
				{
					std::random_device Random;
					ProjectSourceSession = std::to_string(Random()) + "-" + std::to_string(Random());
					Capabilities["experimental"] = FJson::Object({
					    {"veroscriptModuleEnvironment", FJson::Object({
					        {"dynamicModuleSources", FJson::Bool(true)},
					        {"moduleSourceMethod", FJson::String("veroscript/moduleSource")}})}});
				}

				FJson::FObject ServerInfo;
				if (RunOptions.ModuleEnvironment)
				{
					Capabilities["experimental"] = FJson::Object({{"veroscriptModuleEnvironment", FJson::Object({{"compileFingerprint", FJson::String(RunOptions.ModuleEnvironment->GetCompileFingerprint())}, {"executionFingerprint", FJson::String(RunOptions.ModuleEnvironment->GetExecutionFingerprint())}, {"moduleSourceMethod", FJson::String("veroscript/moduleSource")}})}});
				}
				ServerInfo["name"] = FJson::String("veroscript-lsp");
				ServerInfo["version"] = FJson::String(VeroScript::GetVersionString());
				ServerInfo["platform"] = FJson::String(VeroScript::GetHostPlatformString());
				ServerInfo["jitCapability"] = FJson::String(VeroScript::GetJitCapabilityString());

				FJson::FObject Result;
				Result["capabilities"] = FJson::Object(std::move(Capabilities));
				Result["serverInfo"] = FJson::Object(std::move(ServerInfo));
				WriteResponseResult(Id, FJson::Object(std::move(Result)));
				bInitializeResponseSent = true;
				if (!bBindingCatalogFresh)
				{
					PublishBindingCatalogStatus();
				}
			}

			// ---- Document sync

			std::unordered_set<std::string> GuiMarkupDocuments;

			void HandleDidOpen(const FJson& Params)
			{
				const FJson* TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					return;
				}
				const std::string Uri = TextDocument->GetString("uri");
				const std::string Path = DocumentPath(Uri);
				std::string Text = TextDocument->GetString("text");
				if (ActiveProject && Uri.rfind("veroscript-module:", 0) == 0)
				{
					const auto& Environment = ActiveProject->Snapshot.ModuleEnvironment;
					const auto* Module = Environment ? Environment->FindSource(Path) : nullptr;
					if (!Module || !Module->Source) return;
					Text = *Module->Source;
				}
				InvalidateSemanticAnalysis(Path);
				if (!ActiveProject || Uri.rfind("veroscript-module:", 0) != 0) InvalidateDiagnosticTarget(Uri);
				CurrentWorkspace().OpenDocument(Path, Text);
				SetPhysicalDraft(Uri, &Text);
				const auto Key = DocumentKey(Path);
				OpenDocumentUris[Key] = Uri;
				if (!Detail::IsGuiMarkupSourcePath(Path) &&
				    TextDocument->GetString("languageId") == "veroscript-gui-markup")
					GuiMarkupDocuments.insert(Key);
				else
					GuiMarkupDocuments.erase(Key);
				// A repeated didOpen starts a new document lifetime; do not carry a
				// stable snapshot from a previous lifetime of the same URI.
				SemanticTokenSnapshots.erase(Key);
				DocumentOpenGenerations[Uri] = NextDocumentOpenGeneration++;
				DocumentVersions[Uri] =
				    TextDocument->GetInt("version", 0);
				QueueDependentDiagnostics(Uri, Path);
				PublishDiagnosticsForDocument(Path);
			}

			void HandleDidChange(const FJson& Params)
			{
				const FJson* TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					return;
				}
				const std::string Uri = TextDocument->GetString("uri");
				const std::string Path = DocumentPath(Uri);
				const std::int64_t Version = TextDocument->GetInt("version", -1);
				if (const auto Found = DocumentVersions.find(Uri);
				    Version >= 0 && Found != DocumentVersions.end() && Version <= Found->second)
				{
					return;
				}
				std::string LatestText = SourceForPath(Path);
				bool bHaveText = false;
				if (const FJson* Changes = Params.Find("contentChanges"))
				{
					if (const FJson::FArray* Array = Changes->ArrayPtr())
					{
						for (const FJson& Change : *Array)
						{
							if (const FJson* TextField = Change.Find("text"))
							{
								if (const std::string* Text = std::get_if<std::string>(&TextField->Value))
								{
									if (const FJson* Range = Change.Find("range"))
									{
										const FJson* Start = Range->Find("start");
										const FJson* End = Range->Find("end");
										if (!Start || !End)
										{
											return;
										}
										const std::size_t StartOffset = LspPositionToSourceOffset(LatestText, *Start);
										const std::size_t EndOffset = LspPositionToSourceOffset(LatestText, *End);
										if (EndOffset < StartOffset)
										{
											return;
										}
										LatestText.replace(StartOffset, EndOffset - StartOffset, *Text);
									}
									else
									{
										LatestText = *Text;
									}
									bHaveText = true;
								}
							}
						}
					}
				}
				if (!bHaveText)
				{
					return;
				}
				InvalidateSemanticAnalysis(Path);
				InvalidateDiagnosticTarget(Uri);
				CurrentWorkspace().UpdateDocument(Path, LatestText);
				SetPhysicalDraft(Uri, &LatestText);
				OpenDocumentUris[DocumentKey(Path)] = Uri;
				if (Version >= 0)
				{
					DocumentVersions[Uri] = Version;
				}
				QueueDependentDiagnostics(Uri, Path);
				PublishDiagnosticsForDocument(Path);
			}

			void HandleDidSave(const FJson& Params)
			{
				const FJson* TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					return;
				}
				const std::string Uri = TextDocument->GetString("uri");
				const std::string Path = DocumentPath(Uri);
				InvalidateSemanticAnalysis(Path);
				InvalidateDiagnosticTarget(Uri);
				if (const FJson* TextField = Params.Find("text"))
				{
					if (const std::string* Text = std::get_if<std::string>(&TextField->Value))
					{
						CurrentWorkspace().UpdateDocument(Path, *Text);
						SetPhysicalDraft(Uri, Text);
						OpenDocumentUris[DocumentKey(Path)] = Uri;
					}
				}
				QueueDependentDiagnostics(Uri, Path);
				PublishDiagnosticsForDocument(Path);
			}

			void HandleDidClose(const FJson& Params)
			{
				const FJson* TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					return;
				}
				const std::string Uri = TextDocument->GetString("uri");
				const std::string Path = DocumentPath(Uri);
				InvalidateSemanticAnalysis(Path);
				if (!ActiveProject || Uri.rfind("veroscript-module:", 0) != 0) InvalidateDiagnosticTarget(Uri);
				SemanticDocumentRevisions.erase(DocumentKey(Path));
				CurrentWorkspace().CloseDocument(Path);
				SetPhysicalDraft(Uri, nullptr);
				DocumentVersions.erase(Uri);
				DocumentOpenGenerations.erase(Uri);
				SemanticTokenSnapshots.erase(DocumentKey(Path));
				if (!ActiveProject || Uri.rfind("veroscript-module:", 0) != 0)
				{
					ReplaceDiagnosticContributions(Path, nullptr);
				}
				const auto Key = DocumentKey(Path);
				OpenDocumentUris.erase(Key);
				GuiMarkupDocuments.erase(Key);
				PendingDependentDiagnostics.erase(Uri);
				PendingBackgroundDiagnostics.erase(Uri);
				QueueDependentDiagnostics(Uri, Path);
				OpenDocumentPhysicalPaths.erase(Uri);
			}
