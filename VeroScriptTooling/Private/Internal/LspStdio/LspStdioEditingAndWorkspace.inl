// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			void HandleSemanticTokens(const FJson& Id, const FJson& Params)
			{
				QueueSemanticTokens(Id, Params, false);
			}

			void HandleSemanticTokensDelta(const FJson& Id, const FJson& Params)
			{
				QueueSemanticTokens(Id, Params, true);
			}

			void ReplySemanticTokens(const FJson& Id, const FJson& Params,
			    const FJson::FArray& Data, bool bDelta)
			{
				if (IsRequestCancellationRequested(Id))
				{
					WriteResponseResult(Id, FJson::Null());
					return;
				}
				const std::string Path = DocumentPath(Params.Find("textDocument")->GetString("uri"));
				const std::string PreviousResultId = Params.GetString("previousResultId");
				const std::string SnapshotKey = DocumentKey(Path);
				const auto Previous = SemanticTokenSnapshots.find(SnapshotKey);
				const std::string ResultId = std::to_string(NextSemanticTokenResultId++);
				FJson::FObject Response;
				Response["resultId"] = FJson::String(ResultId);
				if (!bDelta || Previous == SemanticTokenSnapshots.end() || Previous->second.first != PreviousResultId)
				{
					Response["data"] = FJson::Array(Data);
				}
				else
				{
					const FJson::FArray& PreviousData = Previous->second.second;
					// Semantic-token deltas operate on the integer stream, but keeping
					// edit boundaries aligned to complete five-integer token records avoids
					// transient malformed tuples in strict clients.
					std::size_t Prefix = 0;
					while (Prefix + 5u <= PreviousData.size() && Prefix + 5u <= Data.size())
					{
						if (Prefix % 1280u == 0 && IsRequestCancellationRequested(Id))
						{
							WriteResponseResult(Id, FJson::Null());
							return;
						}
						bool bSameToken = true;
						for (std::size_t Field = 0; Field < 5u; ++Field)
						{
							bSameToken &= std::get<double>(PreviousData[Prefix + Field].Value) == std::get<double>(Data[Prefix + Field].Value);
						}
						if (!bSameToken)
						{
							break;
						}
						Prefix += 5u;
					}
					std::size_t Suffix = 0;
					while (Suffix + 5u <= PreviousData.size() - Prefix && Suffix + 5u <= Data.size() - Prefix)
					{
						if (Suffix % 1280u == 0 && IsRequestCancellationRequested(Id))
						{
							WriteResponseResult(Id, FJson::Null());
							return;
						}
						bool bSameToken = true;
						for (std::size_t Field = 0; Field < 5u; ++Field)
						{
							bSameToken &= std::get<double>(PreviousData[PreviousData.size() - 5u - Suffix + Field].Value) == std::get<double>(Data[Data.size() - 5u - Suffix + Field].Value);
						}
						if (!bSameToken)
						{
							break;
						}
						Suffix += 5u;
					}
					FJson::FArray Inserted;
					Inserted.insert(
					    Inserted.end(), Data.begin() + Prefix, Data.end() - Suffix);
					FJson::FObject Edit;
					Edit["start"] = FJson::Number(static_cast<double>(Prefix));
					Edit["deleteCount"] = FJson::Number(
					    static_cast<double>(PreviousData.size() - Prefix - Suffix));
					if (!Inserted.empty())
					{
						Edit["data"] = FJson::Array(std::move(Inserted));
					}
					if (Prefix != PreviousData.size() || Prefix != Data.size())
					{
						Response["edits"] = FJson::Array({FJson::Object(std::move(Edit))});
					}
					else
					{
						Response["edits"] = FJson::Array();
					}
				}
				const ERequestStopReason Reason = CompleteRequestAndConsumeCancellation(Id);
				if (Reason != ERequestStopReason::None)
				{
					WriteResponseErrorRaw(Id, Reason == ERequestStopReason::TimedOut ? -32001 : -32800,
					    RequestStopMessage(Reason));
					return;
				}
				if (!ProjectCurrent(ActiveProject) || !IsOpenDocumentTargetCurrent(Params.Find("textDocument")->GetString("uri")))
				{
					WriteResponseErrorRaw(Id, -32801, Locale::TranslateId("lsp.content_modified"));
					return;
				}
				SemanticTokenSnapshots[SnapshotKey] = std::make_pair(ResultId, Data);
				WriteResponseResultRaw(Id, FJson::Object(std::move(Response)));
			}

			void HandleSignatureHelp(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Null());
					return;
				}

				const FSignatureHelpResult Result = CurrentWorkspace().SignatureHelpDocument(Path, Position);
				if (!Result.bActive || Result.Signatures.empty())
				{
					WriteResponseResult(Id, FJson::Null());
					return;
				}

				FJson::FArray Signatures;
				Signatures.reserve(Result.Signatures.size());
				for (const FSignatureInformation& Signature : Result.Signatures)
				{
					FJson::FArray Parameters;
					Parameters.reserve(Signature.Parameters.size());
					for (const FSignatureParameter& Parameter : Signature.Parameters)
					{
						FJson::FObject ParameterObject;
						ParameterObject["label"] = FJson::String(Parameter.Label);
						Parameters.push_back(FJson::Object(std::move(ParameterObject)));
					}

					FJson::FObject SignatureObject;
					SignatureObject["label"] = FJson::String(Signature.Label);
					SignatureObject["parameters"] = FJson::Array(std::move(Parameters));
					if (!Signature.Documentation.empty())
					{
						SignatureObject["documentation"] = FJson::String(Signature.Documentation);
					}
					Signatures.push_back(FJson::Object(std::move(SignatureObject)));
				}

				FJson::FObject HelpObject;
				HelpObject["signatures"] = FJson::Array(std::move(Signatures));
				HelpObject["activeSignature"] = FJson::Number(static_cast<double>(Result.ActiveSignature));
				HelpObject["activeParameter"] = FJson::Number(static_cast<double>(Result.ActiveParameter));
				WriteResponseResult(Id, FJson::Object(std::move(HelpObject)));
			}

			void HandleReferences(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}

				bool bIncludeDeclaration = true;
				if (const FJson* Context = Params.Find("context"))
				{
					bIncludeDeclaration = Context->GetBool("includeDeclaration", true);
				}

				const FReferencesResult Result = CurrentWorkspace().FindReferencesDocument(Path, Position);
				// One request owns one source snapshot per file. Re-reading/copying a
				// complete file for each reference is costly and can mix disk revisions.
				std::unordered_map<std::string, std::string> Sources;
				FJson::FArray Locations;
				Locations.reserve(Result.References.size());
				for (const FReferenceHit& Hit : Result.References)
				{
					if (Locations.size() >= MaxReferenceResults || IsRequestCancellationRequested(Id))
					{
						break;
					}
					if (!bIncludeDeclaration && Hit.bIsDefinition)
					{
						continue;
					}
					const auto Uri = NavigationUri(Hit.FileLabel);
					if (Uri.empty()) continue;
					const auto [Source, Inserted] = Sources.try_emplace(Uri);
					if (Inserted) Source->second = NavigationSource(Uri, Hit.FileLabel);
					FJson::FObject Location;
					Location["uri"] = FJson::String(Uri);
					Location["range"] = RangeToJson(Hit.Range, Source->second);
					Locations.push_back(FJson::Object(std::move(Location)));
				}
				WriteResponseResult(Id, FJson::Array(std::move(Locations)));
			}

			void HandleDocumentHighlight(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}

				const FDocumentHighlightResult Result = CurrentWorkspace().HighlightDocument(Path, Position);
				const std::string Source = SourceForPath(Path);
				FJson::FArray Highlights;
				Highlights.reserve(Result.Highlights.size());
				for (const FDocumentHighlight& Highlight : Result.Highlights)
				{
					FJson::FObject Item;
					Item["range"] = RangeToJson(Highlight.Range, Source);
					Item["kind"] = FJson::Number(
					    static_cast<double>(DocumentHighlightKindToLsp(Highlight.Kind)));
					Highlights.push_back(FJson::Object(std::move(Item)));
				}
				WriteResponseResult(Id, FJson::Array(std::move(Highlights)));
			}

			bool TryGetOpenDocumentState(
			    const std::string& Uri,
			    std::int64_t& OutVersion,
			    std::uint64_t& OutGeneration) const
			{
				const auto VersionIt = DocumentVersions.find(Uri);
				const auto GenIt = DocumentOpenGenerations.find(Uri);
				if (VersionIt == DocumentVersions.end() || GenIt == DocumentOpenGenerations.end())
				{
					return false;
				}
				OutVersion = VersionIt->second;
				OutGeneration = GenIt->second;
				return true;
			}

			static bool ReadDiskFileExact(const std::string& Path, std::string& OutContent)
			{
				if (Path.empty())
				{
					return false;
				}
				std::ifstream Input(PathUtil::FromUtf8(Path), std::ios::binary);
				if (!Input)
				{
					return false;
				}
				std::ostringstream Buffer;
				Buffer << Input.rdbuf();
				if (!Input.good() && !Input.eof())
				{
					return false;
				}
				OutContent = Buffer.str();
				return true;
			}

			static std::string ContentSha256Hex(const std::string_view Content)
			{
				std::string Hex;
				VeroScript::ExecutionSupport::Sha256(
				    reinterpret_cast<const std::uint8_t*>(Content.data()), Content.size(), Hex);
				return Hex;
			}

			FJson MakeWorkspaceEditForSingleDocument(
			    const std::string& Uri,
			    FJson::FArray Edits,
			    const std::optional<std::int64_t>& Version) const
			{
				if (bClientSupportsDocumentChanges)
				{
					FJson::FObject TextDocumentId;
					TextDocumentId["uri"] = FJson::String(Uri);
					TextDocumentId["version"] = Version
					    ? FJson::Number(static_cast<double>(*Version))
					    : FJson::Null();
					FJson::FObject TextDocumentEdit;
					TextDocumentEdit["textDocument"] = FJson::Object(std::move(TextDocumentId));
					TextDocumentEdit["edits"] = FJson::Array(std::move(Edits));
					return FJson::Object(
					    {{"documentChanges", FJson::Array({FJson::Object(std::move(TextDocumentEdit))})}});
				}
				FJson::FObject Changes;
				Changes[Uri] = FJson::Array(std::move(Edits));
				return FJson::Object({{"changes", FJson::Object(std::move(Changes))}});
			}

			static FJson::FObject MakeCodeActionSnapshotData(
			    const std::string& ActionName,
			    const std::string& Uri,
			    const bool bOpen,
			    const std::int64_t Version,
			    const std::uint64_t OpenGeneration,
			    const std::string& SourceSha256)
			{
				FJson::FObject Data;
				Data["veroscriptAction"] = FJson::String(ActionName);
				Data["uri"] = FJson::String(Uri);
				Data["isOpen"] = FJson::Bool(bOpen);
				if (bOpen)
				{
					Data["version"] = FJson::Number(static_cast<double>(Version));
					Data["openGeneration"] = FJson::Number(static_cast<double>(OpenGeneration));
				}
				Data["sourceSha256"] = FJson::String(SourceSha256);
				return Data;
			}

			void HandleRename(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseError(
					    Id, -32602, Locale::TranslateId("lsp.rename.missing_document_position"));
					return;
				}

				std::string EntrySource = SourceForPath(Path);
				if (HasBareCarriageReturn(EntrySource))
				{
					WriteResponseError(Id, -32602, Locale::TranslateId("lsp.rename.unsupported_line_endings"));
					return;
				}
				const std::string NewName = Params.GetString("newName");
				const FRenameResult Result = CurrentWorkspace().RenameDocument(Path, Position, NewName);
				if (!Result.bCanRename)
				{
					WriteResponseError(
					    Id,
					    -32602,
					    Result.Reason.empty()
					        ? Locale::TranslateId("lsp.rename.symbol_cannot_be_renamed")
					        : Result.Reason);
					return;
				}

				struct FRenameDocument
				{
					std::string Uri;
					std::string DiskPath;
					std::string Source;
					std::string SourceSha256;
					bool bOpen = false;
					std::int64_t Version = 0;
					std::uint64_t OpenGeneration = 0;
				};
				std::unordered_map<std::string, FRenameDocument> Documents;
				std::map<std::string, FJson::FArray> EditsByUri;
				std::map<std::string, std::optional<std::int64_t>> VersionsByUri;
				for (const FTextEdit& Edit : Result.Edits)
				{
					CheckAnalysisCancellation();
					const auto [Target, bInserted] = Documents.try_emplace(Edit.FileLabel);
					auto& Document = Target->second;
					if (bInserted)
					{
						Document.Uri = RenameEditUri(Edit.FileLabel);
						if (Document.Uri.empty())
						{
							WriteResponseError(Id, -32602, "Rename target has no unambiguous current document URI.");
							return;
						}
						Document.DiskPath = DocumentPath(Document.Uri);
						if (IsGuiMarkupDocument(Edit.FileLabel) || IsGuiMarkupDocument(Document.DiskPath))
						{
							WriteResponseError(Id, -32602, "Script rename cannot modify GUI markup.");
							return;
						}
						Document.bOpen = TryGetOpenDocumentState(
						    Document.Uri, Document.Version, Document.OpenGeneration);
						if (Document.bOpen)
						{
							Document.Source = Edit.FileLabel == Path
							    ? EntrySource
							    : SourceForPath(Edit.FileLabel);
						}
						else
						{
							std::string DiskSource;
							if (ReadDiskFileExact(Document.DiskPath, DiskSource))
							{
								Document.Source = std::move(DiskSource);
							}
							else
							{
								Document.Source = Edit.FileLabel == Path
								    ? EntrySource
								    : SourceForPath(Edit.FileLabel);
							}
						}
						Document.SourceSha256 = ContentSha256Hex(Document.Source);
						VersionsByUri[Document.Uri] = Document.bOpen
						    ? std::optional<std::int64_t>(Document.Version)
						    : std::nullopt;
						// Decline the entire rename if any target uses a newline that shifts AST positions.
						if (HasBareCarriageReturn(Document.Source))
						{
							WriteResponseError(Id, -32602, Locale::TranslateId("lsp.rename.unsupported_line_endings"));
							return;
						}
					}
					FJson::FObject TextEdit;
					TextEdit["range"] = RangeToJson(Edit.Range, Document.Source);
					TextEdit["newText"] = FJson::String(Edit.NewText);
					EditsByUri[Document.Uri].push_back(FJson::Object(std::move(TextEdit)));
				}

				// Re-verify open document state and closed-file disk contents before returning edits.
				for (const auto& [FileLabel, Document] : Documents)
				{
					std::int64_t CurrentVersion = 0;
					std::uint64_t CurrentGen = 0;
					const bool bCurrentlyOpen = TryGetOpenDocumentState(
					    Document.Uri, CurrentVersion, CurrentGen);
					if (Document.bOpen)
					{
						if (!bCurrentlyOpen || CurrentVersion != Document.Version
						    || CurrentGen != Document.OpenGeneration)
						{
							WriteResponseError(Id, -32801, Locale::TranslateId("lsp.content_modified"));
							return;
						}
					}
					else
					{
						std::string CurrentDisk;
						if (bCurrentlyOpen || !ReadDiskFileExact(Document.DiskPath, CurrentDisk)
						    || ContentSha256Hex(CurrentDisk) != Document.SourceSha256)
						{
							WriteResponseError(Id, -32801, Locale::TranslateId("lsp.content_modified"));
							return;
						}
					}
				}

				FJson::FObject WorkspaceEdit;
				if (bClientSupportsDocumentChanges)
				{
					FJson::FArray DocumentChanges;
					DocumentChanges.reserve(EditsByUri.size());
					for (auto& [Uri, Edits] : EditsByUri)
					{
						FJson::FObject TextDocumentId;
						TextDocumentId["uri"] = FJson::String(Uri);
						const auto VerIt = VersionsByUri.find(Uri);
						TextDocumentId["version"] = (VerIt != VersionsByUri.end() && VerIt->second)
						    ? FJson::Number(static_cast<double>(*VerIt->second))
						    : FJson::Null();
						FJson::FObject TextDocumentEdit;
						TextDocumentEdit["textDocument"] = FJson::Object(std::move(TextDocumentId));
						TextDocumentEdit["edits"] = FJson::Array(std::move(Edits));
						DocumentChanges.push_back(FJson::Object(std::move(TextDocumentEdit)));
					}
					WorkspaceEdit["documentChanges"] = FJson::Array(std::move(DocumentChanges));
				}
				else
				{
					FJson::FObject Changes;
					for (auto& [Uri, Edits] : EditsByUri)
					{
						Changes[Uri] = FJson::Array(std::move(Edits));
					}
					WorkspaceEdit["changes"] = FJson::Object(std::move(Changes));
				}
				WriteResponseResult(Id, FJson::Object(std::move(WorkspaceEdit)));
			}

			void HandlePrepareRename(const FJson& Id, const FJson& Params)
			{
				std::string Path;
				FTextPosition Position;
				if (!ExtractDocumentPosition(Params, Path, Position))
				{
					WriteResponseError(
					    Id, -32602, Locale::TranslateId("lsp.rename.missing_document_position"));
					return;
				}

				const std::string Source = SourceForPath(Path);
				if (HasBareCarriageReturn(Source))
				{
					WriteResponseError(Id, -32602, Locale::TranslateId("lsp.rename.unsupported_line_endings"));
					return;
				}
				FTextRange TokenRange;
				const std::string Token = IdentifierAtPosition(Source, Position, &TokenRange);
				if (Token.empty())
				{
					WriteResponseError(
					    Id, -32602, Locale::TranslateId("lsp.rename.no_identifier_under_caret"));
					return;
				}
				// prepareRename is a target query, not a trial transformation.  In
				// particular, a synthetic replacement name could conflict in scope and
				// incorrectly reject an otherwise renameable symbol.
				const FRenameResult Validation = CurrentWorkspace().CanRenameDocument(Path, Position);
				if (!Validation.bCanRename)
				{
					WriteResponseError(
					    Id,
					    -32602,
					    Validation.Reason.empty()
					        ? Locale::TranslateId("lsp.rename.symbol_cannot_be_renamed")
					        : Validation.Reason);
					return;
				}
				if (std::any_of(PhysicalDrafts.begin(), PhysicalDrafts.end(),
				        [](const auto& Drafts) { return Drafts.second.size() > 1; }))
				{
					const auto Targets = CurrentWorkspace().NavigateDocument(Path, Position);
					for (const auto& Target : Targets.Definitions)
					{
						if (RenameEditUri(Target.FileLabel).empty())
						{
							WriteResponseError(Id, -32602, "Rename target has no unambiguous current document URI.");
							return;
						}
					}
				}

				FJson::FObject Result;
				Result["range"] = RangeToJson(TokenRange, Source);
				Result["placeholder"] = FJson::String(
				    Validation.OldName.empty() ? Token : Validation.OldName);
				WriteResponseResult(Id, FJson::Object(std::move(Result)));
			}

			std::uint32_t FormattingIndentWidth(const FJson& Params) const
			{
				const FJson* const FormattingOptions = Params.Find("options");
				if (!FormattingOptions)
				{
					return 0; // preserve the workspace default for incomplete client requests.
				}
				const std::int64_t TabSize = FormattingOptions->GetInt("tabSize", 0);
				if (TabSize <= 0)
				{
					return 0;
				}
				// Bound client input so a malformed request cannot generate
				// pathological indentation allocations.
				return static_cast<std::uint32_t>((std::min)(TabSize, std::int64_t{16}));
			}

			bool FormattingInsertSpaces(const FJson& Params) const
			{
				const FJson* const Options = Params.Find("options");
				return Options ? Options->GetBool("insertSpaces", true) : true;
			}

			void HandleFormatting(const FJson& Id, const FJson& Params)
			{
				const FJson* TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}

				const std::string Path = DocumentPath(TextDocument->GetString("uri"));
				const FFormatResult Result = CurrentWorkspace().FormatDocument(
				    Path, FormattingIndentWidth(Params), FormattingInsertSpaces(Params));
				if (!Result.bSuccess)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}

				const std::string Source = SourceForPath(Path);
				FJson::FObject TextEdit;
				TextEdit["range"] = FullDocumentRangeToJson(Source);
				TextEdit["newText"] = FJson::String(Result.FormattedSource);

				FJson::FArray Edits;
				Edits.push_back(FJson::Object(std::move(TextEdit)));
				WriteResponseResult(Id, FJson::Array(std::move(Edits)));
			}

			void HandleRangeFormatting(const FJson& Id, const FJson& Params)
			{
				const FJson* const TextDocument = Params.Find("textDocument");
				const FJson* const RequestedRange = Params.Find("range");
				if (!TextDocument || !RequestedRange)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::string Path = DocumentPath(TextDocument->GetString("uri"));
				const std::string Source = SourceForPath(Path);
				const FJson* const Start = RequestedRange->Find("start");
				const FJson* const End = RequestedRange->Find("end");
				// Fragment formatting uses core LF-based coordinates. Full-document
				// formatting can safely normalize a lone CR using its physical EOF.
				if (!Start || !End || HasBareCarriageReturn(Source))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const FTextPosition StartPosition = PositionFromJson(*Start, Source);
				const FTextPosition EndPosition = PositionFromJson(*End, Source);
				FTextRange Range;
				Range.StartLine = StartPosition.Line;
				Range.StartColumn = StartPosition.Column;
				Range.EndLine = EndPosition.Line;
				Range.EndColumn = EndPosition.Column;
				const FRangeFormatResult Result = CurrentWorkspace().FormatRangeDocument(
				    Path, Range, FormattingIndentWidth(Params), FormattingInsertSpaces(Params));
				if (!Result.bSuccess || !Result.bHasFormattedRange)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				FJson::FObject TextEdit;
				TextEdit["range"] = RangeToJson(Result.FormattedRange, Source);
				TextEdit["newText"] = FJson::String(Result.FormattedSource);
				WriteResponseResult(Id, FJson::Array({FJson::Object(std::move(TextEdit))}));
			}

			void HandleOnTypeFormatting(const FJson& Id, const FJson& Params)
			{
				const FJson* const TextDocument = Params.Find("textDocument");
				const FJson* const PositionNode = Params.Find("position");
				const std::string Trigger = Params.GetString("ch");
				if (!TextDocument || !PositionNode || (Trigger != ";" && Trigger != "}" && Trigger != "\n"))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::string Path = DocumentPath(TextDocument->GetString("uri"));
				const std::string Source = SourceForPath(Path);
				if (HasBareCarriageReturn(Source))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const FTextPosition Position = PositionFromJson(*PositionNode, Source);
				if (Trigger == "\n" && (Position.Line <= 1u || Position.Line > 1u + std::count(Source.begin(), Source.end(), '\n')))
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				const std::uint32_t TargetLine = Trigger == "\n"
				    ? Position.Line - 1u
				    : Position.Line;
				const std::string_view OriginalLine = SourceLine(Source, TargetLine);
				FTextRange LineRange;
				// Enter leaves the caret on the new line. Format only the completed
				// physical line, even when the client inserted indentation after Enter.
				LineRange.StartLine = TargetLine;
				LineRange.StartColumn = 1;
				LineRange.EndLine = TargetLine;
				LineRange.EndColumn = static_cast<std::uint32_t>(OriginalLine.size() + 1u);
				const FRangeFormatResult Result = CurrentWorkspace().FormatRangeDocument(
				    Path, LineRange, FormattingIndentWidth(Params), FormattingInsertSpaces(Params));
				if (!Result.bSuccess || !Result.bHasFormattedRange)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				std::string FormattedLine = Result.FormattedSource;
				if (!FormattedLine.empty() && FormattedLine.back() == '\n')
				{
					FormattedLine.pop_back();
				}
				// On-type edits must not replace the line ending (especially CRLF) or
				// create new lines while the user is typing an incomplete statement.
				if (FormattedLine.find_first_of("\r\n") != std::string::npos || FormattedLine == OriginalLine)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				FTextRange EditRange;
				EditRange.StartLine = TargetLine;
				EditRange.StartColumn = 1;
				EditRange.EndLine = TargetLine;
				EditRange.EndColumn = static_cast<std::uint32_t>(OriginalLine.size() + 1u);
				FJson::FObject Edit;
				Edit["range"] = RangeToJson(EditRange, Source);
				Edit["newText"] = FJson::String(std::move(FormattedLine));
				WriteResponseResult(Id, FJson::Array({FJson::Object(std::move(Edit))}));
			}

			void HandleCodeAction(const FJson& Id, const FJson& Params)
			{
				const FJson* const TextDocument = Params.Find("textDocument");
				if (!TextDocument)
				{
					WriteResponseResult(Id, FJson::Array());
					return;
				}
				bool bFormatRequested = true;
				bool bOrganizeImportsRequested = true;
				bool bOverrideRequested = true;
				if (const FJson* const Context = Params.Find("context"))
				{
					if (const FJson* const Only = Context->Find("only"))
					{
						if (const FJson::FArray* const Kinds = Only->ArrayPtr(); Kinds && !Kinds->empty())
						{
							bFormatRequested = false;
							bOrganizeImportsRequested = false;
							bOverrideRequested = false;
							for (const FJson& Kind : *Kinds)
							{
								const std::string* const RequestedKind = std::get_if<std::string>(&Kind.Value);
								if (!RequestedKind)
								{
									continue;
								}
								if (*RequestedKind == "source" || *RequestedKind == "source.formatDocument")
								{
									bFormatRequested = true;
								}
								if (*RequestedKind == "source" || *RequestedKind == "source.organizeImports")
								{
									bOrganizeImportsRequested = true;
								}
								if (*RequestedKind == "refactor" || *RequestedKind == "refactor.rewrite")
								{
									bOverrideRequested = true;
								}
							}
							if (!bFormatRequested && !bOrganizeImportsRequested && !bOverrideRequested)
							{
								WriteResponseResult(Id, FJson::Array());
								return;
							}
						}
					}
				}
				const std::string RequestUri = TextDocument->GetString("uri");
				const std::string Path = DocumentPath(RequestUri);
				std::string TargetUri = RequestUri;
				if (TargetUri.empty())
				{
					if (const auto OpenIt = OpenDocumentUris.find(DocumentKey(Path));
					    OpenIt != OpenDocumentUris.end())
					{
						TargetUri = OpenIt->second;
					}
					else
					{
						TargetUri = PathToUri(Path);
					}
				}
				std::int64_t OpenVersion = 0;
				std::uint64_t OpenGeneration = 0;
				const bool bTargetOpen = TryGetOpenDocumentState(TargetUri, OpenVersion, OpenGeneration);
				const std::optional<std::int64_t> TargetVersion = bTargetOpen
				    ? std::optional<std::int64_t>(OpenVersion)
				    : std::nullopt;
				std::string Source;
				if (bTargetOpen)
				{
					Source = SourceForPath(Path);
				}
				else if (!ReadDiskFileExact(Path, Source))
				{
					Source = SourceForPath(Path);
				}
				const std::string SourceSha256 = ContentSha256Hex(Source);
				// Structural actions use Core coordinates, which count lines by LF.
				if ((bOverrideRequested || bOrganizeImportsRequested) && HasBareCarriageReturn(Source))
				{
					bOverrideRequested = false;
					bOrganizeImportsRequested = false;
				}
				FJson::FArray Actions;
				const auto MakeFullDocumentEdit = [&](const std::string& NewText)
				{
					FJson::FObject TextEdit;
					TextEdit["range"] = FullDocumentRangeToJson(Source);
					TextEdit["newText"] = FJson::String(NewText);
					return MakeWorkspaceEditForSingleDocument(
					    TargetUri, FJson::FArray({FJson::Object(std::move(TextEdit))}), TargetVersion);
				};
				if (bOverrideRequested)
				{
					const FJson* const Range = Params.Find("range");
					const FJson* const Start = Range ? Range->Find("start") : nullptr;
					const FJson* const End = Range ? Range->Find("end") : nullptr;
					if (Start && End)
					{
						const FTextPosition Position = PositionFromJson(*Start, Source);
						const FTextPosition EndPosition = PositionFromJson(*End, Source);
						if (Position.Line == EndPosition.Line && Position.Column == EndPosition.Column &&
						    Detail::VeroScriptCompletion::CanOfferOverrideMemberAt(
						        Source, Detail::FTextPosition{Position.Line, Position.Column}, Path))
						{
							const FCompletionResult Completion =
							    CurrentWorkspace().CompleteAtDocument(Path, Position);
							if (Completion.Prefix.empty())
							{
								FTextRange InsertRange;
								InsertRange.StartLine = Position.Line;
								InsertRange.StartColumn = Position.Column;
								InsertRange.EndLine = Position.Line;
								InsertRange.EndColumn = Position.Column;
								for (const FCompletionItem& Item : Completion.Items)
								{
									if (!Item.bOverrideMember)
									{
										continue;
									}
									std::string NewText = Item.InsertText;
									const std::size_t Stub = NewText.find("${0:throw 0;}");
									if (Stub != std::string::npos)
									{
										NewText.replace(Stub, 13, "throw 0;");
									}
									FJson::FObject TextEdit;
									TextEdit["range"] = RangeToJson(InsertRange, Source);
									TextEdit["newText"] = FJson::String(std::move(NewText));
									FJson::FObject Action;
									Action["title"] = FJson::String(
									    Locale::TranslateId(Item.bImplementsInterfaceMember
									            ? "lsp.code_action.implement_interface_member"
									            : "lsp.code_action.override_inherited_member",
									        {Item.Detail}));
									Action["kind"] = FJson::String("refactor.rewrite");
									Action["edit"] = MakeWorkspaceEditForSingleDocument(
									    TargetUri,
									    FJson::FArray({FJson::Object(std::move(TextEdit))}),
									    TargetVersion);
									Action["data"] = FJson::Object(MakeCodeActionSnapshotData(
									    "overrideMember",
									    TargetUri,
									    bTargetOpen,
									    OpenVersion,
									    OpenGeneration,
									    SourceSha256));
									Actions.push_back(FJson::Object(std::move(Action)));
								}
							}
						}
					}
				}
				if (bFormatRequested)
				{
					const FFormatResult Format = CurrentWorkspace().FormatDocument(Path);
					if (Format.bSuccess)
					{
						FJson::FObject Action;
						Action["title"] = FJson::String(
						    Locale::TranslateId("lsp.code_action.format_document"));
						Action["kind"] = FJson::String("source.formatDocument");
						Action["edit"] = MakeFullDocumentEdit(Format.FormattedSource);
						Action["data"] = FJson::Object(MakeCodeActionSnapshotData(
						    "formatDocument",
						    TargetUri,
						    bTargetOpen,
						    OpenVersion,
						    OpenGeneration,
						    SourceSha256));
						Actions.push_back(FJson::Object(std::move(Action)));
					}
				}

				if (bOrganizeImportsRequested)
				{
					FJson::FArray Edits;
					for (const auto& Range : Detail::FindDuplicateImportLines(Source, Path, CurrentWorkspace()))
					{
						Edits.push_back(FJson::Object({{"range", RangeToJson(Range, Source)}, {"newText", FJson::String("")}}));
					}
					if (!Edits.empty())
					{
						FJson::FObject Action;
						Action["title"] = FJson::String(
						    Locale::TranslateId("lsp.code_action.remove_duplicate_imports"));
						Action["kind"] = FJson::String("source.organizeImports");
						Action["edit"] = MakeWorkspaceEditForSingleDocument(
						    TargetUri, std::move(Edits), TargetVersion);
						Action["data"] = FJson::Object(MakeCodeActionSnapshotData(
						    "removeDuplicateImports",
						    TargetUri,
						    bTargetOpen,
						    OpenVersion,
						    OpenGeneration,
						    SourceSha256));
						Actions.push_back(FJson::Object(std::move(Action)));
					}
				}
				if (!bTargetOpen && !Actions.empty())
				{
					std::string CurrentDisk;
					if (!ReadDiskFileExact(Path, CurrentDisk)
					    || ContentSha256Hex(CurrentDisk) != SourceSha256)
					{
						WriteResponseError(Id, -32801, Locale::TranslateId("lsp.content_modified"));
						return;
					}
				}
				WriteResponseResult(Id, FJson::Array(std::move(Actions)));
			}

			void HandleCodeActionResolve(const FJson& Id, const FJson& Params)
			{
				// Reject an action sent back with a GUI edit target, for example
				// after its document language changed.
				if (const auto* Edit = Params.Find("edit"))
				{
					const auto IsMarkupUri = [&](const std::string& Uri)
					{
						return !Uri.empty() && IsGuiMarkupDocument(DocumentPath(Uri));
					};
					if (const auto* Changes = Edit->Find("changes"); Changes && Changes->ObjectPtr())
					{
						for (const auto& Change : *Changes->ObjectPtr())
						{
							if (IsMarkupUri(Change.first))
							{
								WriteResponseError(Id, -32602, "Script code actions cannot modify GUI markup.");
								return;
							}
						}
					}
					if (const auto* Changes = Edit->Find("documentChanges"); Changes && Changes->ArrayPtr())
					{
						for (const auto& Change : *Changes->ArrayPtr())
						{
							const auto* Document = Change.Find("textDocument");
							if ((Document && IsMarkupUri(Document->GetString("uri"))) ||
							    IsMarkupUri(Change.GetString("uri")) || IsMarkupUri(Change.GetString("oldUri")) ||
							    IsMarkupUri(Change.GetString("newUri")))
							{
								WriteResponseError(Id, -32602, "Script code actions cannot modify GUI markup.");
								return;
							}
							if (Document)
							{
								const std::string DocUri = Document->GetString("uri");
								const FJson* const VersionNode = Document->Find("version");
								if (VersionNode && std::holds_alternative<double>(VersionNode->Value))
								{
									const std::int64_t ExpectedVersion = Document->GetInt("version", -1);
									std::int64_t CurrentVersion = 0;
									std::uint64_t CurrentGeneration = 0;
									if (!TryGetOpenDocumentState(DocUri, CurrentVersion, CurrentGeneration)
									    || CurrentVersion != ExpectedVersion)
									{
										WriteResponseError(
										    Id, -32801, Locale::TranslateId("lsp.content_modified"));
										return;
									}
								}
							}
						}
					}
				}
				if (const FJson* const Data = Params.Find("data"); Data && Data->ObjectPtr())
				{
					const std::string TargetUri = Data->GetString("uri");
					const std::string ExpectedSha = Data->GetString("sourceSha256");
					if (!TargetUri.empty() && !ExpectedSha.empty())
					{
						const bool bWasOpen = Data->GetBool("isOpen", false);
						std::int64_t CurrentVersion = 0;
						std::uint64_t CurrentGeneration = 0;
						const bool bCurrentlyOpen = TryGetOpenDocumentState(
						    TargetUri, CurrentVersion, CurrentGeneration);
						const std::string TargetPath = DocumentPath(TargetUri);
						if (bWasOpen)
						{
							const std::int64_t ExpectedVersion = Data->GetInt("version", -1);
							const std::int64_t ExpectedGen = Data->GetInt("openGeneration", -1);
							if (!bCurrentlyOpen
							    || CurrentVersion != ExpectedVersion
							    || ExpectedGen < 0
							    || CurrentGeneration != static_cast<std::uint64_t>(ExpectedGen)
							    || ContentSha256Hex(SourceForPath(TargetPath)) != ExpectedSha)
							{
								WriteResponseError(
								    Id, -32801, Locale::TranslateId("lsp.content_modified"));
								return;
							}
						}
						else
						{
							std::string CurrentDisk;
							if (bCurrentlyOpen
							    || !ReadDiskFileExact(TargetPath, CurrentDisk)
							    || ContentSha256Hex(CurrentDisk) != ExpectedSha)
							{
								WriteResponseError(
								    Id, -32801, Locale::TranslateId("lsp.content_modified"));
								return;
							}
						}
					}
				}
				const FJson::FObject Action = Params.ObjectPtr()
				    ? *Params.ObjectPtr()
				    : FJson::FObject{};
				WriteResponseResult(Id, FJson::Object(Action));
			}

			void HandleWorkspaceSymbol(const FJson& Id, const FJson& Params)
			{
				const std::string Query = Params.GetString("query");
				FWorkspaceSymbolsOptions QueryOptions;
				QueryOptions.ShouldCancel = [this, Id]()
				{
					return IsRequestCancellationRequested(Id);
				};
				ScanNestedProjectRoots();

				std::vector<std::pair<FProjectState*, FWorkspaceSymbolsResult>> ProjectSymbols;
				ProjectSymbols.emplace_back(nullptr, FWorkspaceSymbolsResult{});
				if (UsesProjectEnvironments())
				{
					// Base carries the folder configuration. Its scan would analyze those
					// folders a second time without the selected package environment.
					auto BaseOptions = BaseWorkspace.GetOptions();
					BaseOptions.WorkspaceRoots.clear();
					QueryOptions.WorkspaceRoots.clear();
					VeroScriptWorkspace ScopedBase = BaseWorkspace;
					ScopedBase.SetOptions(BaseOptions);
					ProjectSymbols.front().second = ScopedBase.WorkspaceSymbols(QueryOptions);
					for (auto& [Key, Project] : Projects)
					{
						if (!Project.IndexRoots.empty() || !Project.Workspace.ListDocuments().empty())
						{
							ProjectSymbols.emplace_back(&Project, Project.Workspace.WorkspaceSymbols(QueryOptions));
						}
					}
				}
				else ProjectSymbols.front().second = BaseWorkspace.WorkspaceSymbols(QueryOptions);
				if (std::any_of(ProjectSymbols.begin(), ProjectSymbols.end(),
				    [](const auto& Entry) { return Entry.second.bCancelled; }))
				{
					WriteResponseError(Id, -32800,
					    RequestStopMessage(ERequestStopReason::Cancelled));
					return;
				}

				struct FMatch
				{
					const FWorkspaceSymbol* Symbol;
					FProjectState* Project;
					int Score;
					std::size_t Order;
				};
				std::vector<FMatch> MatchingSymbols;
				std::size_t ScanIndex = 0;
				for (const auto& [Project, ProjectResult] : ProjectSymbols)
				{
					if (!ProjectCurrent(Project)) continue;
					for (const FWorkspaceSymbol& Symbol : ProjectResult.Symbols)
					{
						// Matching a large in-memory index can itself dominate a symbol
						// request after filesystem scanning has finished. Poll at a bounded
						// cadence so explicit cancellation and configured deadlines do not
						// wait for the whole candidate set to be filtered.
						if ((++ScanIndex & 0x7fu) == 0u && IsRequestCancellationRequested(Id))
						{
							WriteResponseError(Id, -32800,
							    RequestStopMessage(ERequestStopReason::Cancelled));
							return;
						}
						if (WorkspaceSymbolMatches(Symbol, Query))
						{
							MatchingSymbols.push_back({&Symbol, Project, WorkspaceSymbolMatchScore(Symbol, Query), ScanIndex});
						}
					}
				}
				std::size_t SortWork = 0;
				const auto MatchOrder = [&SortWork](const FMatch& A, const FMatch& B)
				{
					if ((++SortWork & 0x7fu) == 0u)
					{
						CheckAnalysisCancellation();
					}
					if (A.Score != B.Score)
					{
						return A.Score < B.Score;
					}
					const auto* Left = A.Symbol;
					const auto* Right = B.Symbol;
					if (Left->Name != Right->Name)
					{
						return Left->Name < Right->Name;
					}
					if (Left->ContainerName != Right->ContainerName)
					{
						return Left->ContainerName < Right->ContainerName;
					}
					if (Left->FileLabel != Right->FileLabel)
					{
						return Left->FileLabel < Right->FileLabel;
					}
					return A.Order < B.Order;
				};
				const auto Count = (std::min)(MatchingSymbols.size(), MaxWorkspaceSymbolResults);
				std::partial_sort(MatchingSymbols.begin(), MatchingSymbols.begin() + Count,
				    MatchingSymbols.end(), MatchOrder);

				FJson::FArray Symbols;
				Symbols.reserve(Count);
				std::unordered_map<std::string, std::string> SourceSnapshots;
				for (const FMatch& Match : MatchingSymbols)
				{
					if (Symbols.size() >= MaxWorkspaceSymbolResults || IsRequestCancellationRequested(Id))
					{
						break;
					}
					const FWorkspaceSymbol& Symbol = *Match.Symbol;
					FProjectScope Scope(*this, Match.Project);

					FJson::FObject Location;
					if (Symbol.FileLabel.empty())
					{
						// Soft builtins / host catalog entries have no source file.
						Location["uri"] = FJson::String("veroscript:host-bindings");
						FJson::FObject Zero;
						Zero["line"] = FJson::Number(0);
						Zero["character"] = FJson::Number(0);
						FJson::FObject Range;
						Range["start"] = FJson::Object(Zero);
						Range["end"] = FJson::Object(Zero);
						Location["range"] = FJson::Object(std::move(Range));
					}
					else
					{
						const auto Uri = NavigationUri(Symbol.FileLabel);
						if (Uri.empty() && (Symbol.FileLabel.rfind("veroscript-generated:", 0) != 0 || Symbol.GeneratedOrigin.FileLabel.empty())) continue;
						Location["uri"] = FJson::String(Uri);
						// One source snapshot per response: repeated symbols from a
						// closed file must not repeatedly read/copy its entire contents.
						const auto [Source, bInserted] = SourceSnapshots.try_emplace(Uri);
						if (bInserted)
						{
							Source->second = NavigationSource(Uri, Symbol.FileLabel);
						}
						const std::string& SymbolSource = Source->second;
						if (Symbol.FileLabel.rfind("veroscript-generated:", 0) == 0 &&
						    !Symbol.GeneratedOrigin.FileLabel.empty())
						{
								const auto& Origin = Symbol.GeneratedOrigin;
							const auto OriginUri = NavigationUri(Origin.FileLabel);
							if (OriginUri.empty()) continue;
							Location["uri"] = FJson::String(OriginUri);
							Location["range"] = RangeToJson({Origin.Line, Origin.Column,
							                                    Origin.Line, Origin.Column + 1},
							    NavigationSource(OriginUri, Origin.FileLabel));
						}
						else
						{
							Location["range"] = RangeToJson(
							    SelectionRangeForOutlineSymbol(Symbol.Range, Symbol.Name, Symbol.Kind, SymbolSource),
							    SymbolSource);
						}
					}

					FJson::FObject Item;
					Item["name"] = FJson::String(Symbol.Name);
					Item["detail"] = FJson::String(Symbol.Detail);
					Item["kind"] = FJson::Number(
					    static_cast<double>(OutlineKindToSymbolKind(Symbol.Kind)));
					Item["containerName"] = FJson::String(Symbol.ContainerName);
					Item["location"] = FJson::Object(std::move(Location));
					FJson::FObject Data{{"veroscriptSymbolId", FJson::String(WorkspaceSymbolId(Symbol))}};
					if (ActiveProject)
					{
						Data["veroscriptProject"] = FJson::String(ProjectKey(ActiveProject->Selection));
						Data["veroscriptSnapshot"] = FJson::String(std::to_string(ActiveProject->Revision));
					}
					Item["data"] = FJson::Object(std::move(Data));
					Symbols.push_back(FJson::Object(std::move(Item)));
				}
				if (std::any_of(ProjectSymbols.begin(), ProjectSymbols.end(),
				    [&](const auto& Entry) { return !ProjectCurrent(Entry.first); }))
				{
					WriteResponseError(Id, -32801, Locale::TranslateId("lsp.content_modified"));
					return;
				}
				WriteResponseResult(Id, FJson::Array(std::move(Symbols)));
			}

			void HandleWorkspaceSymbolResolve(const FJson& Id, const FJson& Params)
			{
				FJson::FObject Item = Params.ObjectPtr() ? *Params.ObjectPtr() : FJson::FObject{};
				const FJson* const Data = Params.Find("data");
				const std::string SymbolId = Data ? Data->GetString("veroscriptSymbolId") : std::string{};
				if (SymbolId.empty())
				{
					WriteResponseResult(Id, FJson::Object(std::move(Item)));
					return;
				}
				FWorkspaceSymbolsOptions QueryOptions;
				QueryOptions.ShouldCancel = [this, Id]()
				{
					return IsRequestCancellationRequested(Id);
				};
				const std::string SelectedProject = Data ? Data->GetString("veroscriptProject") : std::string{};
				auto* Project = FindProject(SelectedProject);
				if (!SelectedProject.empty() && (!Project || Data->GetString("veroscriptSnapshot") != std::to_string(Project->Revision)))
				{
					WriteResponseError(Id, -32801, Locale::TranslateId("lsp.content_modified"));
					return;
				}
				FProjectScope ProjectScope(*this, Project);
				const FWorkspaceSymbolsResult Symbols = CurrentWorkspace().WorkspaceSymbols(QueryOptions);
				if (Symbols.bCancelled)
				{
					WriteResponseError(Id, -32800,
					    RequestStopMessage(ERequestStopReason::Cancelled));
					return;
				}
				const auto Found = std::find_if(
				    Symbols.Symbols.begin(), Symbols.Symbols.end(), [&SymbolId](const FWorkspaceSymbol& Symbol)
				{
					return WorkspaceSymbolId(Symbol) == SymbolId;
				});
				if (Found != Symbols.Symbols.end())
				{
					Item["detail"] = FJson::String(Found->Detail);
					Item["containerName"] = FJson::String(Found->ContainerName);
				}
				WriteResponseResult(Id, FJson::Object(std::move(Item)));
			}
