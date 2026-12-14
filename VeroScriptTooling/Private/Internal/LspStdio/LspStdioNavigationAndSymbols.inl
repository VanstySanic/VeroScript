// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			// ---- Language queries

			bool ExtractDocumentPosition(
			    const FJson& Params,
			    std::string& OutPath,
			    FTextPosition& OutPosition)
			{
				const FJson* TextDocument = Params.Find("textDocument");
				const FJson* PositionField = Params.Find("position");
				if (!TextDocument || !PositionField)
				{
					return false;
				}
				OutPath = DocumentPath(TextDocument->GetString("uri"));
				OutPosition = PositionFromJson(*PositionField, SourceForPath(OutPath));
				return true;
			}

			void HandleCompletion(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Null());
					return;
				}

				const std::string Source = SourceForPath(Path);
				if (HasBareCarriageReturn(Source))
				{
					WriteResponseResult(Id, FJson::Object({{"isIncomplete", FJson::Bool(false)}, {"items", FJson::Array()}}));
					return;
				}
				// LSP can only register one-character triggers, so `:` fires after both
				// colons. Suppress single-colon contexts (`public:`, `case ...:` etc.)
				// and retain automatic completion only after a complete `::`.
				if (const FJson* Context = Params.Find("context");
				    Context && Context->GetString("triggerCharacter") == ":")
				{
					const std::string_view Line = SourceLine(Source, Position.Line);
					const std::size_t CaretOffset =
					    Position.Column > 0 ? static_cast<std::size_t>(Position.Column - 1) : 0;
					if (CaretOffset < 2 || CaretOffset > Line.size() || Line.substr(CaretOffset - 2, 2) != "::")
					{
						FJson::FObject EmptyCompletionList;
						EmptyCompletionList["isIncomplete"] = FJson::Bool(false);
						EmptyCompletionList["items"] = FJson::Array();
						WriteResponseResult(Id, FJson::Object(std::move(EmptyCompletionList)));
						return;
					}
				}

				const FCompletionResult Result = CurrentWorkspace().CompleteAtDocument(Path, Position);
				FJson::FArray Items;
				Items.reserve(std::min(Result.Items.size(), MaxCompletionItems));
				const bool bPreselectFirst = !Result.Prefix.empty() && !Result.Items.empty() && Result.Items.front().MatchQuality <= 2u && (Result.Items.size() == 1u || Result.Items[1].MatchQuality > Result.Items.front().MatchQuality);
				for (std::size_t ItemIndex = 0;
				    ItemIndex < Result.Items.size() && Items.size() < MaxCompletionItems;
				    ++ItemIndex)
				{
					const FCompletionItem& Item = Result.Items[ItemIndex];
					const bool bUseSnippet = Item.bInsertTextSnippet && bClientSupportsCompletionSnippets;
					std::string InsertText = Item.bInsertTextSnippet && !bUseSnippet
					    ? Item.Label
					    : Item.InsertText.empty() ? Item.Label
					                              : Item.InsertText;
					if (Item.bInsertTextSnippet && !bUseSnippet && Item.InsertText.rfind("std::", 0) == 0 && (Item.Kind == EOutlineSymbolKind::Function || Item.Kind == EOutlineSymbolKind::Method))
					{
						// Keep a required namespace when the client cannot apply snippets.
						InsertText = Item.InsertText.substr(0, Item.InsertText.find_first_of("(<"));
					}
					if (Item.bOverrideMember && !bUseSnippet)
					{
						InsertText = Item.InsertText;
						const std::size_t Stub = InsertText.find("${0:throw 0;}");
						if (Stub != std::string::npos)
						{
							InsertText.replace(Stub, 13, "throw 0;");
						}
					}

					FJson::FObject ItemObject;
					ItemObject["label"] = FJson::String(Item.Label);
					if (!Item.LabelDescription.empty())
					{
						ItemObject["labelDetails"] = FJson::Object({{"description", FJson::String(Item.LabelDescription)}});
						// Optional Valence display metadata. Standard LSP clients ignore
						// this field and still receive the leaf label and exact textEdit.
						ItemObject["$valencePresentation"] =
						    BuildQualifiedCompletionPresentation(Item);
					}
					// Keep filtering stable when label presentation contains overload/type
					// decoration.  The raw identifier is what a client should fuzzy-match.
					ItemObject["filterText"] = FJson::String(Item.FilterText.empty() ? Item.Label : Item.FilterText);
					if (ItemIndex == 0 && bPreselectFirst)
					{
						ItemObject["preselect"] = FJson::Bool(true);
					}
					const bool bAnnotation = Item.Detail.rfind("annotation", 0) == 0;
					ItemObject["kind"] = FJson::Number(static_cast<double>(
					    bAnnotation ? 15 : OutlineKindToCompletionItemKind(Item.Kind)));
					if (Item.Kind == EOutlineSymbolKind::Annotation || Item.Kind == EOutlineSymbolKind::AnnotationArgument || Item.Kind == EOutlineSymbolKind::Macro || Item.Kind == EOutlineSymbolKind::Namespace)
					{
						FJson::FObject Data;
						Data["veroscriptKind"] = FJson::String(
						    Item.Kind == EOutlineSymbolKind::AnnotationArgument
						        ? "annotationArgument"
						        : Item.Kind == EOutlineSymbolKind::Macro
						        ? "macro"
						        : Item.Kind == EOutlineSymbolKind::Namespace
						        ? "namespace"
						        : "annotation");
						ItemObject["data"] = FJson::Object(std::move(Data));
					}
					if (!Item.Detail.empty())
					{
						ItemObject["detail"] = FJson::String(Item.Detail);
					}
					if (!Item.Documentation.empty())
					{
						ItemObject["documentation"] = FJson::String(Item.Documentation);
					}
					else if (Item.bSoftBuiltin)
					{
						// Prefer richer soft-type blurbs ("soft builtin (delegate.vs…)") when
						// Detail already carries them; otherwise emit the standard tag.
						const std::string Documentation =
						    Item.Detail.rfind("soft builtin", 0) == 0 || bAnnotation
						    ? Item.Detail
						    : "soft builtin";
						ItemObject["documentation"] = FJson::String(Documentation);
					}
					ItemObject["insertText"] = FJson::String(InsertText);
					if (bUseSnippet)
					{
						ItemObject["insertTextFormat"] = FJson::Number(2); // Snippet
					}
					{
						// Match quality is the primary key and contextual priority is the
						// secondary key. Label/detail/insert text exactly mirror the final
						// server comparator so client-side sortText ordering cannot reshuffle it.
						char SortBuf[24];
						std::snprintf(
						    SortBuf,
						    sizeof(SortBuf),
						    "%02u_%04u_",
						    static_cast<unsigned>(Item.MatchQuality),
						    static_cast<unsigned>(Item.SortPriority));
						ItemObject["sortText"] = FJson::String(
						    std::string(SortBuf) + Item.Label + '\x1f' + Item.Detail + '\x1f' + InsertText);
					}
					if (Result.bHasReplaceRange || Item.bOverrideMember)
					{
						FTextRange EditRange = Result.ReplaceRange;
						if (!Result.bHasReplaceRange)
						{
							EditRange.StartLine = Position.Line;
							EditRange.StartColumn = Position.Column;
							EditRange.EndLine = Position.Line;
							EditRange.EndColumn = Position.Column;
						}
						FJson::FObject TextEdit;
						TextEdit["range"] = RangeToJson(EditRange, Source);
						TextEdit["newText"] = FJson::String(InsertText);
						ItemObject["textEdit"] = FJson::Object(std::move(TextEdit));
					}
					Items.push_back(FJson::Object(std::move(ItemObject)));
				}

				FJson::FObject CompletionList;
				CompletionList["isIncomplete"] = FJson::Bool(
				    Items.size() < Result.Items.size());
				CompletionList["items"] = FJson::Array(std::move(Items));
				WriteResponseResult(Id, FJson::Object(std::move(CompletionList)));
			}

			void HandleCompletionResolve(const FJson& Id, const FJson& Params)
			{
				// Completion is intentionally light-weight. Resolve keeps the original
				// item shape and promotes its detail into Markdown documentation only
				// when the client asks for it, so initial lists remain compact.
				FJson::FObject Item = Params.ObjectPtr() ? *Params.ObjectPtr() : FJson::FObject{};
				if (Item.find("documentation") == Item.end())
				{
					if (const auto Detail = Item.find("detail"); Detail != Item.end())
					{
						if (const std::string* const Text = std::get_if<std::string>(&Detail->second.Value))
						{
							Item["documentation"] = FJson::Object(
							    {{"kind", FJson::String("markdown")}, {"value", FJson::String(*Text)}});
						}
					}
				}
				WriteResponseResult(Id, FJson::Object(std::move(Item)));
			}

			void HandleHover(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Null());
					return;
				}

				// Recovery belongs to the live query. Matching token text alone cannot
				// validate an older receiver, declaration, import or binding catalog.
				const FHoverResult Result = CurrentWorkspace().HoverDocument(Path, Position);
				if (!Result.bHasToken || Result.Contents.empty())
				{
					WriteResponseResult(Id, FJson::Null());
					return;
				}

				FJson::FObject Contents;
				Contents["kind"] = FJson::String("markdown");
				Contents["value"] = FJson::String(VeroScriptHover::FormatMarkdown(Result));

				FJson::FObject HoverObject;
				HoverObject["contents"] = FJson::Object(std::move(Contents));
				HoverObject["range"] = RangeToJson(Result.TokenRange, SourceForPath(Path));
				WriteResponseResult(Id, FJson::Object(std::move(HoverObject)));
			}

			static constexpr std::size_t ModuleSourceFrameBudget = 64u * 1024u * 1024u;

			Detail::FQueryLibrarySourceScope::FSource CaptureLibrarySource(const FProgram& Program, const Detail::FSymbolQueryHit& Hit)
			{
				const auto& Label = Hit.FileLabel;
				// A package template is lexed and parsed directly from its retained text.
				// Without a module line map these ordinary AST coordinates remain in that
				// preprocessed document. Physical macros and generated origins do not.
				if (!ActiveProject || !bClientSupportsDynamicModuleSources || Hit.bPhysicalLocation || Hit.bSoftBuiltin ||
				    Hit.Kind == Detail::EDocumentSymbolKind::Macro || Hit.Detail.rfind("#define", 0) == 0 ||
				    Hit.Detail.rfind("#export define ", 0) == 0 ||
				    !Hit.DefLine || !Hit.DefColumn || Detail::ProgramPreprocessorLineMap(Program, Label)) return {};
				const auto& Environment = CurrentWorkspace().GetOptions().ModuleEnvironment;
				if (!Environment || Program.ModuleEnvironment != Environment || !ProjectCurrent(ActiveProject)) return {};
				const auto HasLocation = [&](const auto& Declarations)
				{
					return std::any_of(Declarations.begin(), Declarations.end(), [&](const auto& Declaration)
					{
						return Declaration.ModulePath == Label && Declaration.Location.FileLabel == Label &&
						    Declaration.Location.Line == Hit.DefLine && Declaration.Location.Column == Hit.DefColumn;
					});
				};
				const bool DirectType = Hit.Kind == Detail::EDocumentSymbolKind::Class ? HasLocation(Program.Classes) :
				    Hit.Kind == Detail::EDocumentSymbolKind::Struct ? HasLocation(Program.Structs) :
				    Hit.Kind == Detail::EDocumentSymbolKind::Interface ? HasLocation(Program.Interfaces) :
				    Hit.Kind == Detail::EDocumentSymbolKind::Enum ? HasLocation(Program.Enums) :
				    Hit.Kind == Detail::EDocumentSymbolKind::TypeAlias && HasLocation(Program.TypeAliases);
				if (!DirectType) return {};
				const auto Module = std::find_if(Program.PackageSourceModules.begin(), Program.PackageSourceModules.end(),
				    [&](const auto& Source) { return Source.bFromPackage && Source.ModulePath == Label; });
				if (Module == Program.PackageSourceModules.end() || Module->Source.empty() ||
				    Module->Source.size() > (ModuleSourceFrameBudget - 4096u) / 6u) return {};
				Detail::FQueryLibrarySourceScope::FSource Result;
				Result.Environment = Environment;
				Result.OwnerId = Module->SourceOwnerId;
				CheckAnalysisCancellation();
				if (!ExecutionSupport::Sha256(reinterpret_cast<const std::uint8_t*>(Module->Source.data()),
				        Module->Source.size(), Result.ContentIdentity)) return {};
				CheckAnalysisCancellation();
				for (const auto& Entry : ProjectSources)
				{
					const auto& Source = Entry.second;
					if (Source.Key == ProjectKey(ActiveProject->Selection) && Source.Revision == ActiveProject->Revision &&
					    Source.LibraryOwnerId == Result.OwnerId && Source.ContentIdentity == Result.ContentIdentity)
					{ Result.Text = Source.LibrarySource; break; }
				}
				// This request owns accepted bytes before a cold query releases its loader.
				// Only an emitted location is later retained in the project URI registry.
				if (!Result.Text) Result.Text = std::make_shared<const std::string>(Module->Source);
				return Result;
			}

			std::string PublishLibrarySource(const std::string& Label, const FTextRange& Range)
			{
				const auto* Source = Detail::FQueryLibrarySourceScope::Find(Label, Range.StartLine, Range.StartColumn);
				if (!ActiveProject || !Source || !Source->Text || !bClientSupportsDynamicModuleSources ||
				    Source->Environment != CurrentWorkspace().GetOptions().ModuleEnvironment || !ProjectCurrent(ActiveProject)) return {};
				const auto& Project = *ActiveProject;
				std::string LabelIdentity;
				if (!ExecutionSupport::Sha256(reinterpret_cast<const std::uint8_t*>(Label.data()), Label.size(), LabelIdentity)) return {};
				const auto Path = "veroscript-module:/vslib/" + LabelIdentity + '/' + Source->ContentIdentity + ".vs";
				const auto Uri = PathToUri(Path) + "?project=" + PercentEncodePath(Project.Selection.Root)
				    + "&generation=" + PercentEncodePath(Project.Snapshot.Generation)
				    + "&compileFingerprint=" + Project.CompileFingerprint
				    + "&snapshot=" + std::to_string(Project.Revision) + "&session=" + ProjectSourceSession;
				if (const auto Existing = ProjectSources.find(Uri); Existing != ProjectSources.end())
				{
					return Existing->second.ContentIdentity == Source->ContentIdentity && Existing->second.LibraryLabel == Label &&
					    Existing->second.LibraryOwnerId == Source->OwnerId ? Uri : std::string{};
				}
				if (ProjectSources.size() >= 4096) return {};
				std::size_t RetainedBytes = 0;
				bool AlreadyRetained = false;
				for (const auto& Entry : ProjectSources)
				{
					if (Entry.second.LibrarySource) RetainedBytes += Entry.second.LibrarySource->size();
					AlreadyRetained |= Entry.second.LibrarySource == Source->Text;
				}
				if (!AlreadyRetained && Source->Text->size() > ModuleSourceFrameBudget - std::min(RetainedBytes, ModuleSourceFrameBudget)) return {};
				ProjectSources.try_emplace(Uri, FProjectSource{ProjectKey(Project.Selection), Path, Project.Revision,
				    Source->Text, Label, Source->OwnerId, Source->ContentIdentity});
				return Uri;
			}

			std::string NavigationUri(const std::string& Path, const FTextRange* LibraryDefinition = nullptr)
			{
				if (Path.rfind("<vslib:", 0) == 0) return LibraryDefinition ? PublishLibrarySource(Path, *LibraryDefinition) : std::string{};
				const auto& Environment = CurrentWorkspace().GetOptions().ModuleEnvironment;
				if (Path.rfind("veroscript-module:/", 0) != 0 || !Environment || !Environment->FindSource(Path))
				{
					return ImportSourceUri(Path);
				}
				if (!ActiveProject)
				{
					PublishedModuleSources.insert(PathUtil::IdentityKey(Path));
					return PathToUri(Path);
				}
				if (!bClientSupportsDynamicModuleSources) return {};
				const auto& Project = *ActiveProject;
				std::string Uri = PathToUri(Path) + "?project=" + PercentEncodePath(Project.Selection.Root)
				    + "&generation=" + PercentEncodePath(Project.Snapshot.Generation)
				    + "&compileFingerprint=" + Project.CompileFingerprint
				    + "&snapshot=" + std::to_string(Project.Revision) + "&session=" + ProjectSourceSession;
				if (ProjectSources.size() >= 4096 && !ProjectSources.count(Uri)) return {};
				ProjectSources.try_emplace(Uri, FProjectSource{ProjectKey(Project.Selection), Path, Project.Revision});
				return Uri;
			}

			std::string NavigationSource(const std::string& Uri, const std::string& Label) const
			{
				const auto Source = ProjectSources.find(Uri);
				if (Source != ProjectSources.end() && ActiveProject && Source->second.Revision == ActiveProject->Revision &&
				    Source->second.Key == ProjectKey(ActiveProject->Selection) && Source->second.LibrarySource) return *Source->second.LibrarySource;
				return SourceForPath(Label);
			}

			FJson NavigationLocations(const std::vector<FNavigationHit>& Hits, const bool bAllowLibraryDefinition = true)
			{
				FJson::FArray Locations;
				Locations.reserve(Hits.size());
				std::set<std::string> Seen;
				for (const FNavigationHit& Hit : Hits)
				{
					FJson::FObject Location;
					// Standard LSP clients cannot display arbitrary virtual source. Keep
					// navigation usable by targeting the annotation that generated it.
					// The query already retained the generating annotation from this
					// prepared program. Navigation must not recompile or rerun a host
					// processor just to find it, especially in a buffer with errors.
					const bool bGenerated = Hit.FileLabel.rfind("veroscript-generated:", 0) == 0 && !Hit.GeneratedOrigin.FileLabel.empty();
					const auto& Label = bGenerated ? Hit.GeneratedOrigin.FileLabel : Hit.FileLabel;
					const auto Range = !bGenerated ? Hit.DefinitionRange : FTextRange{Hit.GeneratedOrigin.Line, Hit.GeneratedOrigin.Column, Hit.GeneratedOrigin.Line, Hit.GeneratedOrigin.Column + 1};
					const auto Uri = NavigationUri(Label, bAllowLibraryDefinition && !bGenerated ? &Range : nullptr);
					if (Uri.empty()) continue;
					Location["uri"] = FJson::String(Uri);
					Location["range"] = RangeToJson(Range, NavigationSource(Uri, Label));
					auto Mapped = FJson::Object(std::move(Location));
					// Distinct generated overloads can project to the same physical location.
					if (Hits.size() == 1 || Seen.insert(ToJsonString(Mapped)).second)
					{
						Locations.push_back(std::move(Mapped));
					}
				}
				return FJson::Array(std::move(Locations));
			}

			void HandleDefinition(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}

				const FNavigationResult Result = CurrentWorkspace().NavigateDocument(Path, Position);
				WriteResponseResult(Id, NavigationLocations(Result.Definitions));
			}

			void HandleImplementation(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				FWorkspaceSymbolsOptions SymbolOptions;
				SymbolOptions.ShouldCancel = [this, Id]()
				{
					return IsRequestCancellationRequested(Id);
				};
				const FNavigationResult Result =
				    CurrentWorkspace().ImplementationDocument(Path, Position, SymbolOptions);
				if (Result.bCancelled || IsRequestCancellationRequested(Id))
				{
					WriteResponseError(Id, -32800,
					    RequestStopMessage(ERequestStopReason::Cancelled));
					return;
				}
				WriteResponseResult(Id, NavigationLocations(Result.Definitions, false));
			}

			std::optional<FJson> MakeTypeHierarchyItem(const FWorkspaceSymbol& Symbol)
			{
				const auto Uri = NavigationUri(Symbol.FileLabel);
				if (Uri.empty()) return {};
				const std::string Source = NavigationSource(Uri, Symbol.FileLabel);
				const FTextRange SelectionRange = SelectionRangeForOutlineSymbol(
				    Symbol.Range, Symbol.Name, Symbol.Kind, Source);
				const FJson Range = RangeToJson(SelectionRange, Source);
				FJson::FObject Item;
				Item["name"] = FJson::String(Symbol.Name);
				Item["kind"] = FJson::Number(
				    static_cast<double>(OutlineKindToSymbolKind(Symbol.Kind)));
				Item["detail"] = FJson::String(Symbol.Detail);
				Item["uri"] = FJson::String(Uri);
				Item["range"] = Range;
				Item["selectionRange"] = Range;
				Item["data"] = FJson::Object(
				    {{"veroscriptTypeSymbolId", FJson::String(WorkspaceSymbolId(Symbol))}});
				return FJson::Object(std::move(Item));
			}

			std::optional<FWorkspaceSymbol> FindWorkspaceTypeForNavigation(
			    const FNavigationHit& Hit,
			    const FWorkspaceSymbolsResult& Symbols) const
			{
				if (!IsHierarchyTypeKind(Hit.Kind))
				{
					return std::nullopt;
				}
				const auto Found = std::find_if(
				    Symbols.Symbols.begin(), Symbols.Symbols.end(), [&Hit](const FWorkspaceSymbol& Symbol)
				{
					return IsHierarchyTypeKind(Symbol.Kind) && PathUtil::Equal(Symbol.FileLabel, Hit.FileLabel) && Symbol.Range.StartLine == Hit.DefinitionRange.StartLine && Symbol.Range.StartColumn == Hit.DefinitionRange.StartColumn && SameTypeStem(Symbol.Name, Hit.Name);
				});
				return Found == Symbols.Symbols.end()
				    ? std::optional<FWorkspaceSymbol>{}
				    : std::optional<FWorkspaceSymbol>{*Found};
			}

			std::optional<FWorkspaceSymbol> FindTypeHierarchyItemSymbol(
			    const FJson& Params,
			    const FWorkspaceSymbolsResult& Symbols) const
			{
				const FJson* const Item = Params.Find("item");
				const FJson* const Data = Item ? Item->Find("data") : nullptr;
				const std::string Id = Data ? Data->GetString("veroscriptTypeSymbolId") : std::string{};
				if (Id.empty())
				{
					return std::nullopt;
				}
				const auto Found = std::find_if(
				    Symbols.Symbols.begin(), Symbols.Symbols.end(), [&Id](const FWorkspaceSymbol& Symbol)
				{
					return IsHierarchyTypeKind(Symbol.Kind) && WorkspaceSymbolId(Symbol) == Id;
				});
				return Found == Symbols.Symbols.end()
				    ? std::optional<FWorkspaceSymbol>{}
				    : std::optional<FWorkspaceSymbol>{*Found};
			}

			FWorkspaceSymbolsResult GetHierarchySymbols(const FJson& Id)
			{
				FWorkspaceSymbolsOptions Options;
				Options.ShouldCancel = [this, Id]()
				{
					return IsRequestCancellationRequested(Id);
				};
				return CurrentWorkspace().WorkspaceSymbols(Options);
			}

			void HandlePrepareTypeHierarchy(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const FNavigationResult Navigation = CurrentWorkspace().NavigateDocument(Path, Position);
				const FWorkspaceSymbolsResult Symbols = GetHierarchySymbols(Id);
				if (Symbols.bCancelled)
				{
					WriteResponseError(Id, -32800,
					    RequestStopMessage(ERequestStopReason::Cancelled));
					return;
				}
				for (const FNavigationHit& Hit : Navigation.Definitions)
				{
					if (const std::optional<FWorkspaceSymbol> Symbol =
					        FindWorkspaceTypeForNavigation(Hit, Symbols))
					{
						if (auto Item = MakeTypeHierarchyItem(*Symbol))
						{
							WriteResponseResult(Id, FJson::Array({std::move(*Item)}));
							return;
						}
					}
				}
				WriteResponseResult(Id, FJson::Array());
			}

			void HandleTypeHierarchySupertypes(const FJson& Id, const FJson& Params)
			{
				const FWorkspaceSymbolsResult Symbols = GetHierarchySymbols(Id);
				if (Symbols.bCancelled)
				{
					WriteResponseError(Id, -32800,
					    RequestStopMessage(ERequestStopReason::Cancelled));
					return;
				}
				const std::optional<FWorkspaceSymbol> Current =
				    FindTypeHierarchyItemSymbol(Params, Symbols);
				if (!Current)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				FJson::FArray Parents;
				for (const std::string& Base : Detail::BaseTypesFromDetail(Current->Detail))
				{
					std::vector<const FWorkspaceSymbol*> Candidates;
					for (const FWorkspaceSymbol& Symbol : Symbols.Symbols)
					{
						if (IsHierarchyTypeKind(Symbol.Kind) && SameTypeStem(Symbol.Name, Base))
						{
							Candidates.push_back(&Symbol);
						}
					}
					// The compact cross-file outline does not retain full namespace identity
					// for every declaration. Never choose an arbitrary same-named base.
					if (Candidates.size() == 1u)
					{
						if (auto Item = MakeTypeHierarchyItem(*Candidates.front())) Parents.push_back(std::move(*Item));
					}
				}
				WriteResponseResult(Id, FJson::Array(std::move(Parents)));
			}

			void HandleTypeHierarchySubtypes(const FJson& Id, const FJson& Params)
			{
				const FWorkspaceSymbolsResult Symbols = GetHierarchySymbols(Id);
				if (Symbols.bCancelled)
				{
					WriteResponseError(Id, -32800,
					    RequestStopMessage(ERequestStopReason::Cancelled));
					return;
				}
				const std::optional<FWorkspaceSymbol> Current =
				    FindTypeHierarchyItemSymbol(Params, Symbols);
				if (!Current)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::size_t SameNameCount = static_cast<std::size_t>(std::count_if(
				    Symbols.Symbols.begin(), Symbols.Symbols.end(), [Current](const FWorkspaceSymbol& Symbol)
				{
					return IsHierarchyTypeKind(Symbol.Kind) && SameTypeStem(Symbol.Name, Current->Name);
				}));
				if (SameNameCount != 1u)
				{
					// Without a unique qualified identity there is no sound way to decide
					// which declaration a written base name targets.
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				FJson::FArray Children;
				for (const FWorkspaceSymbol& Candidate : Symbols.Symbols)
				{
					if (!IsHierarchyTypeKind(Candidate.Kind) || SameTypeStem(Candidate.Name, Current->Name))
					{
						continue;
					}
					const std::vector<std::string> Bases = Detail::BaseTypesFromDetail(Candidate.Detail);
					if (std::any_of(Bases.begin(), Bases.end(), [Current](const std::string& Base)
					{
						return SameTypeStem(Base, Current->Name);
					}))
					{
						if (auto Item = MakeTypeHierarchyItem(Candidate)) Children.push_back(std::move(*Item));
					}
				}
				WriteResponseResult(Id, FJson::Array(std::move(Children)));
			}

			void HandleTypeDefinition(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::string Source = SourceForPath(Path);
				const std::string Token = IdentifierAtPosition(Source, Position);
				if (Token.empty())
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const auto IsTypeKind = [](const EOutlineSymbolKind Kind)
				{
					return Kind == EOutlineSymbolKind::Class || Kind == EOutlineSymbolKind::Struct || Kind == EOutlineSymbolKind::Interface || Kind == EOutlineSymbolKind::Enum || Kind == EOutlineSymbolKind::TypeAlias;
				};
				FJson::FArray Locations;
				// Prefer semantic navigation: it preserves qualified names, imports and
				// same-name types in different namespaces. The local-outline recovery
				// below is only for temporarily broken/incomplete buffers.
				const FNavigationResult Navigation = CurrentWorkspace().NavigateDocument(Path, Position);
				for (const FNavigationHit& Hit : Navigation.Definitions)
				{
					if (!IsTypeKind(Hit.Kind))
					{
						continue;
					}
					const auto Uri = NavigationUri(Hit.FileLabel, &Hit.DefinitionRange);
					if (Uri.empty()) continue;
					FJson::FObject Location;
					Location["uri"] = FJson::String(Uri);
					Location["range"] = RangeToJson(Hit.DefinitionRange, NavigationSource(Uri, Hit.FileLabel));
					Locations.push_back(FJson::Object(std::move(Location)));
				}
				const auto AppendMatchingTypes = [&](const auto& Self, const std::vector<FOutlineSymbol>& Symbols) -> void
				{
					for (const FOutlineSymbol& Symbol : Symbols)
					{
						if (IsTypeKind(Symbol.Kind) && Symbol.Name == Token)
						{
							const auto& Label = Symbol.FileLabel.empty() ? Path : Symbol.FileLabel;
							const auto Uri = NavigationUri(Label);
							if (!Uri.empty())
							{
								FJson::FObject Location;
								Location["uri"] = FJson::String(Uri);
								Location["range"] = RangeToJson(Symbol.Range, NavigationSource(Uri, Label));
								Locations.push_back(FJson::Object(std::move(Location)));
							}
						}
						Self(Self, Symbol.Children);
					}
				};
				if (Locations.empty())
				{
					AppendMatchingTypes(AppendMatchingTypes, CurrentWorkspace().OutlineDocument(Path).Symbols);
				}
				if (Locations.empty())
				{
					// Keep type navigation available while an unrelated import or the
					// declaration body is incomplete. Use lexer tokens rather than textual
					// prefix search so a declaration-shaped string/comment cannot become a
					// false navigation target.
					VeroScript::VeroScriptLexer Lexer(Source, Path);
					const std::vector<VeroScript::FToken> Tokens = Lexer.Tokenize();
					for (std::size_t Index = 0; Index + 1u < Tokens.size(); ++Index)
					{
						const std::string_view Head = Tokens[Index].Lexeme;
						if (Head != "class" && Head != "struct" && Head != "interface" && Head != "enum" && Head != "using")
						{
							continue;
						}
						std::size_t NameIndex = Index + 1u;
						if (Head == "enum" && Tokens[NameIndex].Lexeme == "class")
						{
							++NameIndex;
						}
						if (NameIndex >= Tokens.size() || Tokens[NameIndex].Kind != VeroScript::ETokenKind::Identifier || Tokens[NameIndex].Lexeme != Token)
						{
							continue;
						}
						const VeroScript::FToken& NameToken = Tokens[NameIndex];
						FTextRange Range;
						Range.StartLine = Range.EndLine = NameToken.Location.Line;
						Range.StartColumn = NameToken.Location.Column;
						Range.EndColumn = NameToken.Location.Column + static_cast<std::uint32_t>(NameToken.Lexeme.size());
						const auto Uri = NavigationUri(Path);
						if (Uri.empty()) break;
						FJson::FObject Location;
						Location["uri"] = FJson::String(Uri);
						Location["range"] = RangeToJson(Range, Source);
						Locations.push_back(FJson::Object(std::move(Location)));
						break;
					}
				}
				WriteResponseResult(Id, FJson::Array(std::move(Locations)));
			}

			static FJson OutlineSymbolToDocumentSymbol(
			    const FOutlineSymbol& Symbol,
			    const std::string_view Source,
			    FTextRange* OutRange = nullptr)
			{
				CheckAnalysisCancellation();
				const auto Contains = [](const FTextRange& Outer, const FTextRange& Inner)
				{
					return (Outer.StartLine < Inner.StartLine || (Outer.StartLine == Inner.StartLine && Outer.StartColumn <= Inner.StartColumn)) && (Outer.EndLine > Inner.EndLine || (Outer.EndLine == Inner.EndLine && Outer.EndColumn >= Inner.EndColumn));
				};
				const FTextRange Selection = SelectionRangeForOutlineSymbol(Symbol.Range, Symbol.Name, Symbol.Kind, Source);
				const bool bHasDeclarationRange = Symbol.DeclarationRange.StartLine != 0 && Contains(Symbol.DeclarationRange, Selection);
				FTextRange Range = bHasDeclarationRange ? Symbol.DeclarationRange : Selection;

				FJson::FObject Object;
				Object["name"] = FJson::String(Symbol.Name.empty() ? std::string("<anonymous>") : Symbol.Name);
				Object["kind"] = FJson::Number(static_cast<double>(OutlineKindToSymbolKind(Symbol.Kind)));
				if (!Symbol.Detail.empty())
				{
					Object["detail"] = FJson::String(Symbol.Detail);
				}
				Object["selectionRange"] = RangeToJson(Selection, Source);
				if (!Symbol.Children.empty())
				{
					FJson::FArray Children;
					Children.reserve(Symbol.Children.size());
					for (const FOutlineSymbol& Child : Symbol.Children)
					{
						// Generated and separately supplied bodies live in other
						// documents. Their virtual ranges cannot be children in this
						// document's LSP outline; completion/navigation still expose them.
						if (Child.FileLabel != Symbol.FileLabel)
						{
							continue;
						}

						FTextRange ChildRange;
						FJson ChildObject = OutlineSymbolToDocumentSymbol(Child, Source, &ChildRange);
						// A separately defined body can be in this same document but
						// outside the parent's declaration (for example an out-of-class
						// method's labels). It is not a lexical outline child there.
						if (bHasDeclarationRange && !Contains(Range, ChildRange))
						{
							continue;
						}
						if (!bHasDeclarationRange)
						{
							if (ChildRange.StartLine < Range.StartLine || (ChildRange.StartLine == Range.StartLine && ChildRange.StartColumn < Range.StartColumn))
							{
								Range.StartLine = ChildRange.StartLine;
								Range.StartColumn = ChildRange.StartColumn;
							}
							if (ChildRange.EndLine > Range.EndLine || (ChildRange.EndLine == Range.EndLine && ChildRange.EndColumn > Range.EndColumn))
							{
								Range.EndLine = ChildRange.EndLine;
								Range.EndColumn = ChildRange.EndColumn;
							}
						}
						Children.push_back(std::move(ChildObject));
					}
					Object["children"] = FJson::Array(std::move(Children));
				}
				Object["range"] = RangeToJson(Range, Source);
				if (OutRange)
				{
					*OutRange = Range;
				}
				return FJson::Object(std::move(Object));
			}

			void HandleDocumentSymbol(const FJson& Id, const FJson& Params)
			{
				const FJson* TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::string Path = DocumentPath(TextDocument->GetString("uri"));
				const FCancellableOutlineResult Outlined = CurrentWorkspace().OutlineDocument(Path, {});
				if (Outlined.bCancelled)
				{
					CurrentWorkspace().RecordQueryStaleVersion(EWorkspaceQueryKind::Outline);
					WriteResponseResult(Id, FJson::Null());
					return;
				}
				const FOutlineResult& Result = Outlined.Result;
				if (!Result.bSuccess)
				{
					// A null result distinguishes a transient parse failure from a
					// successfully parsed document that legitimately has no symbols.
					WriteResponseResult(Id, FJson::Null());
					return;
				}
				const std::string Source = SourceForPath(Path);

				FJson::FArray Symbols;
				Symbols.reserve(Result.Symbols.size());
				for (const FOutlineSymbol& Symbol : Result.Symbols)
				{
					// Generated top-level declarations belong to their virtual source,
					// just as generated members do. Their positions cannot describe
					// symbols in this physical document's outline.
					if (!PathUtil::Equal(Symbol.FileLabel, Path))
					{
						continue;
					}
					Symbols.push_back(OutlineSymbolToDocumentSymbol(Symbol, Source));
				}
				WriteResponseResult(Id, FJson::Array(std::move(Symbols)));
			}

			void HandleSelectionRange(const FJson& Id, const FJson& Params)
			{
				const FJson* const TextDocument = Params.Find("textDocument");
				const FJson* const Positions = Params.Find("positions");
				if (!TextDocument || !Positions || !Positions->ArrayPtr())
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::string Path = DocumentPath(TextDocument->GetString("uri"));
				const std::string Source = SourceForPath(Path);
				const FJson DocumentRange = FullDocumentRangeToJson(Source);
				FJson::FArray Results;
				for (const FJson& PositionJson : *Positions->ArrayPtr())
				{
					const FTextPosition Position = PositionFromJson(PositionJson, Source);
					FTextRange TokenRange;
					(void)IdentifierAtPosition(Source, Position, &TokenRange);
					if (TokenRange.StartLine == 0)
					{
						TokenRange.StartLine = Position.Line;
						TokenRange.EndLine = Position.Line;
						TokenRange.StartColumn = Position.Column;
						TokenRange.EndColumn = Position.Column;
					}
					const std::string_view Line = SourceLine(Source, Position.Line);
					FTextRange LineRange;
					LineRange.StartLine = Position.Line;
					LineRange.EndLine = Position.Line;
					LineRange.StartColumn = 1;
					LineRange.EndColumn = static_cast<std::uint32_t>(Line.size()) + 1u;
					FJson::FObject DocumentNode;
					DocumentNode["range"] = DocumentRange;
					FJson::FObject LineNode;
					LineNode["range"] = RangeToJson(LineRange, Source);
					LineNode["parent"] = FJson::Object(std::move(DocumentNode));
					FJson::FObject TokenNode;
					TokenNode["range"] = RangeToJson(TokenRange, Source);
					TokenNode["parent"] = FJson::Object(std::move(LineNode));
					Results.push_back(FJson::Object(std::move(TokenNode)));
				}
				WriteResponseResult(Id, FJson::Array(std::move(Results)));
			}

			void HandleModuleSource(const FJson& Id, const FJson& Params)
			{
				const std::string Uri = Params.GetString("uri");
				const auto Published = ProjectSources.find(Uri);
				auto* Project = Published == ProjectSources.end() ? nullptr : FindProject(Published->second.Key);
				FProjectScope Scope(*this, Project);
				const auto& Environment = CurrentWorkspace().GetOptions().ModuleEnvironment;
				if (UsesProjectEnvironments() && (!Project || !Environment ||
				    Published->second.Revision != Project->Revision || !ProjectCurrent(Project)))
				{
					WriteResponseError(Id, -32801, "Module source changed. Navigate to it again.");
					return;
				}
				const auto* Module = Environment ? Environment->FindSource(DocumentPath(Uri)) : nullptr;
				const auto LibrarySource = Published == ProjectSources.end() ? nullptr : Published->second.LibrarySource;
				const std::string* Source = LibrarySource ? LibrarySource.get() : Module && Module->Source ? &*Module->Source : nullptr;
				if (!Source || (!Project &&
				    !Environment->CanAccessOwner(Environment->GetDescription().EntryOwnerId, Module->OwnerId) &&
				    !PublishedModuleSources.count(PathUtil::IdentityKey(Module->Path))))
				{
					WriteResponseResult(Id, FJson::Null());
					return;
				}
				// A JSON string can expand each byte to six bytes.
				const auto& Fingerprint = Project ? Project->CompileFingerprint : Environment->GetCompileFingerprint();
				const std::size_t Budget = (ModuleSourceFrameBudget - 4096u) / 6u;
				const auto MetadataBytes = Uri.size() + Fingerprint.size() +
				    (Project ? Project->Selection.Root.size() + Project->Snapshot.Generation.size() : 0u);
				if (MetadataBytes > Budget || Source->size() > Budget - MetadataBytes)
				{
					WriteResponseError(Id, -32602, "module source exceeds protocol response budget");
					return;
				}
				FJson::FObject Result{{"uri", FJson::String(Project ? Uri : PathToUri(Module->Path))},
				    {"languageId", FJson::String("veroscript")}, {"text", FJson::String(*Source)},
				    {"readOnly", FJson::Bool(true)},
				    {"compileFingerprint", FJson::String(Fingerprint)}};
				if (Project)
				{
					Result["project"] = FJson::String(Project->Selection.Root);
					Result["generation"] = FJson::String(Project->Snapshot.Generation);
					if (LibrarySource)
					{
						Result["contentIdentity"] = FJson::String(Published->second.ContentIdentity);
						Result["sourceView"] = FJson::String("preprocessed");
					}
				}
				WriteResponseResult(Id, FJson::Object(std::move(Result)));
			}

			void HandleDocumentLink(const FJson& Id, const FJson& Params)
			{
				const FJson* const TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::string Path = DocumentPath(TextDocument->GetString("uri"));
				const std::string Source = SourceForPath(Path);
				VeroScriptModuleLoader Loader(Path, CurrentWorkspace().GetOptions().ModuleEnvironment);
				ApplyModuleLoadingOptions(Loader, CurrentWorkspace().GetOptions());
				for (std::string DocumentPath : CurrentWorkspace().ListDocuments())
				{
					// Path resolution only needs overlay keys, not copies of every buffer.
					Loader.SetSourceOverlay(std::move(DocumentPath), {});
				}
				const std::string Directory = PathUtil::ToUtf8(PathUtil::FromUtf8(Path).parent_path());
				FJson::FArray Links;
				VeroScriptLexer Lexer(Source, Path);
				const auto& Tokens = Lexer.Tokenize();
				for (std::size_t I = 0; I + 1 < Tokens.size(); ++I)
				{
					CheckAnalysisCancellation();
					std::size_t Target = I + 1;
					bool CompilerExtension = false;
					if (Tokens[I].Lexeme == "import" && Tokens[I].Kind == ETokenKind::Keyword)
					{
						if (Target < Tokens.size() && Tokens[Target].Lexeme == "compiler")
						{
							CompilerExtension = true;
							++Target;
						}
					}
					else if (Tokens[I].Lexeme == "#" && Tokens[Target].Lexeme == "include")
					{
						++Target;
					}

					else
					{
						continue;
					}

					if (Target >= Tokens.size() || Tokens[Target].Kind != ETokenKind::StringLiteral)
					{
						continue;
					}

					const auto& Token = Tokens[Target];
					std::string TargetPath;
					if (!Detail::DecodeImportPathLiteral(Token.Lexeme, CompilerExtension, TargetPath))
					{
						continue;
					}

					std::string ResolvedPath;
					bool Resolved = false;
					try
					{
						Resolved = Loader.ResolveImportPath(TargetPath, Directory, ResolvedPath, Path);
					}
					catch (const FAnalysisCancelled&)
					{
						throw;
					}
					catch (const std::exception&)
					{
						continue;
					}
					if (!Resolved)
					{
						// Preserve the local link while an imported file is being created.
						ResolvedPath = PathUtil::ToUtf8((PathUtil::FromUtf8(Directory) / PathUtil::FromUtf8(TargetPath)).lexically_normal());
					}
					FTextRange Range;
					Range.StartLine = Range.EndLine = Token.Location.Line;
					// The lexer ignores the leading UTF-8 BOM when counting columns;
					// the editor buffer and its LSP positions still contain that character.
					const auto BomBytes = Token.Location.Line == 1 && Source.substr(0, 3) == "\xef\xbb\xbf" ? 3u : 0u;
					const std::size_t HeaderSize = Token.Lexeme.substr(0, 2) == "r\"" ? 2 : 1;
					Range.StartColumn = Range.EndColumn = Token.Location.Column + BomBytes + static_cast<std::uint32_t>(HeaderSize);
					for (std::size_t J = HeaderSize; J + 1 < Token.Lexeme.size(); ++J)
					{
						if ((J & 255u) == 0)
						{
							CheckAnalysisCancellation();
						}

						if (Token.Lexeme[J] == '\n')
						{
							++Range.EndLine;
							Range.EndColumn = 1;
						}
						else
						{
							++Range.EndColumn;
						}
					}
					FJson::FObject Link;
					Link["range"] = RangeToJson(Range, Source);
					const auto Uri = NavigationUri(ResolvedPath);
					if (Uri.empty()) continue;
					Link["target"] = FJson::String(Uri);
					Link["tooltip"] = FJson::String(Locale::TranslateId("lsp.document_link.open_import"));
					Links.push_back(FJson::Object(std::move(Link)));
					I = Target;
				}
				WriteResponseResult(Id, FJson::Array(std::move(Links)));
			}

			void HandleFoldingRange(const FJson& Id, const FJson& Params)
			{
				const FJson* const TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::string Path = DocumentPath(TextDocument->GetString("uri"));
				const std::string Source = SourceForPath(Path);
				FJson::FArray Ranges;
				const auto AddRange = [&Ranges](
				                          const std::uint32_t StartLine,
				                          const std::uint32_t EndLine,
				                          const char* const Kind)
				{
					if (EndLine <= StartLine)
					{
						return;
					}
					FJson::FObject Range;
					Range["startLine"] = FJson::Number(static_cast<double>(StartLine - 1u));
					Range["endLine"] = FJson::Number(static_cast<double>(EndLine - 1u));
					Range["kind"] = FJson::String(Kind);
					Ranges.push_back(FJson::Object(std::move(Range)));
				};

				// Lexer tokens keep braces in strings and comments out of the fold stack.
				VeroScript::VeroScriptLexer Lexer(Source, Path);
				const std::vector<VeroScript::FToken>& Tokens = Lexer.Tokenize();
				std::vector<std::uint32_t> BlockStarts;
				for (const VeroScript::FToken& Token : Tokens)
				{
					if (Token.Kind != VeroScript::ETokenKind::Symbol)
					{
						continue;
					}
					if (Token.Lexeme == "{")
					{
						BlockStarts.push_back(Token.Location.Line);
					}
					else if (Token.Lexeme == "}" && !BlockStarts.empty())
					{
						const std::uint32_t StartLine = BlockStarts.back();
						BlockStarts.pop_back();
						AddRange(StartLine, Token.Location.Line, "region");
					}
				}

				std::size_t Offset = 0;
				std::uint32_t LineNumber = 1;
				std::uint32_t CommentStart = 0;
				std::uint32_t ImportStart = 0;
				const auto FlushLineGroups = [&]()
				{
					if (CommentStart != 0)
					{
						AddRange(CommentStart, LineNumber - 1u, "comment");
						CommentStart = 0;
					}
					if (ImportStart != 0)
					{
						AddRange(ImportStart, LineNumber - 1u, "imports");
						ImportStart = 0;
					}
				};
				while (Offset <= Source.size())
				{
					const std::size_t End = Source.find('\n', Offset);
					std::string_view Line = std::string_view(Source).substr(
					    Offset, (End == std::string::npos ? Source.size() : End) - Offset);
					while (!Line.empty() && std::isspace(static_cast<unsigned char>(Line.front())) != 0)
					{
						Line.remove_prefix(1);
					}
					const bool bComment = Line.rfind("//", 0) == 0;
					const bool bImport = Line.rfind("import ", 0) == 0 || Line.rfind("export import ", 0) == 0;
					if (bComment)
					{
						if (CommentStart == 0)
						{
							CommentStart = LineNumber;
						}
					}
					else if (CommentStart != 0)
					{
						AddRange(CommentStart, LineNumber - 1u, "comment");
						CommentStart = 0;
					}
					if (bImport)
					{
						if (ImportStart == 0)
						{
							ImportStart = LineNumber;
						}
					}
					else if (ImportStart != 0)
					{
						AddRange(ImportStart, LineNumber - 1u, "imports");
						ImportStart = 0;
					}
					if (End == std::string::npos)
					{
						if (CommentStart != 0)
						{
							AddRange(CommentStart, LineNumber, "comment");
							CommentStart = 0;
						}
						if (ImportStart != 0)
						{
							AddRange(ImportStart, LineNumber, "imports");
							ImportStart = 0;
						}
						break;
					}
					Offset = End + 1;
					++LineNumber;
				}
				FlushLineGroups();
				WriteResponseResult(Id, FJson::Array(std::move(Ranges)));
			}
