// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Included inside FLspStdioSession. These buffers are import inputs, so each
// workspace still indexes and analyzes its own open documents.

			struct FPhysicalDraft
			{
				std::shared_ptr<const FSourceOverlay> Overlay;
				std::string Project;

				bool operator==(const FPhysicalDraft& Other) const
				{
					return Overlay == Other.Overlay && Project == Other.Project;
				}
			};

			using FPhysicalDraftAliases = std::map<std::string, FPhysicalDraft>;
			using FPhysicalDrafts = std::map<std::string, FPhysicalDraftAliases>;

			static std::string PhysicalDraftKey(const std::string& Path)
			{
				if (Path.empty() || Path.front() == '<' || Path.find('\0') != std::string::npos ||
				    Path.rfind("veroscript-module:", 0) == 0) return {};
				std::error_code Error;
				auto Absolute = std::filesystem::absolute(PathUtil::FromUtf8(Path), Error);
				if (Error) return {};
				return PathUtil::LexicalIdentityKey(PhysicalPath(PathUtil::ToUtf8(Absolute)));
			}

			static const FPhysicalDraftAliases::value_type* FindPhysicalDraft(
			    const FPhysicalDrafts& Drafts, const std::string& Path, const std::string& Project)
			{
				if (Drafts.empty()) return nullptr;
				const auto Key = PhysicalDraftKey(Path);
				const auto Found = Drafts.find(Key);
				if (Found == Drafts.end()) return nullptr;
				const auto ExactUri = PathToUri(Path);
				const auto Exact = Found->second.find(ExactUri);
				if (Exact != Found->second.end() && Exact->second.Project != Project) return &*Exact;
				const auto Alias = std::find_if(Found->second.begin(), Found->second.end(),
				    [&](const auto& Entry)
				    {
					    return Entry.second.Project != Project && PhysicalDraftKey(Entry.second.Overlay->Path) == Key;
				    });
				return Alias == Found->second.end() ? nullptr : &*Alias;
			}

			static FPhysicalImportOverlayScope::FLookup MakePhysicalDraftLookup(
			    const FPhysicalDrafts& Drafts, const std::string& Project)
			{
				const auto HasForeignDraft = [&](const auto& File)
				{
					return std::any_of(File.second.begin(), File.second.end(),
					    [&](const auto& Entry) { return Entry.second.Project != Project; });
				};
				if (std::none_of(Drafts.begin(), Drafts.end(), HasForeignDraft)) return {};
				return [&Drafts, Project](const std::string& Path) -> const FSourceOverlay*
				{
					const auto* Draft = FindPhysicalDraft(Drafts, Path, Project);
					return Draft ? Draft->second.Overlay.get() : nullptr;
				};
			}

			std::string ImportSourceUri(const std::string& Path) const
			{
				if (OpenDocumentUris.count(DocumentKey(Path))) return DocumentUri(Path);
				const auto& Environment = CurrentWorkspace().GetOptions().ModuleEnvironment;
				if (ActiveProject && FPhysicalImportOverlayScope::Find(Path, Environment.get()))
				{
					if (const auto* Draft = FindPhysicalDraft(PhysicalDrafts, Path, ProjectKey(ActiveProject->Selection));
					    Draft && IsOpenDocumentTargetCurrent(Draft->first)) return Draft->first;
				}
				return DocumentUri(Path);
			}

			std::string RenameEditUri(const std::string& Path) const
			{
				const auto& Environment = CurrentWorkspace().GetOptions().ModuleEnvironment;
				if (ActiveProject && FPhysicalImportOverlayScope::Find(Path, Environment.get()))
				{
					const auto Key = PhysicalDraftKey(Path);
					const auto Found = PhysicalDrafts.find(Key);
					// Multiple editor buffers for the same file may have diverged.
					// A write needs one current, unambiguous recipient.
					if (Found == PhysicalDrafts.end() || Found->second.size() != 1) return {};
					const auto& Uri = Found->second.begin()->first;
					return IsOpenDocumentTargetCurrent(Uri) ? Uri : std::string{};
				}
				auto Uri = DocumentUri(Path);
				return IsOpenDocumentTargetCurrent(Uri) ? Uri : std::string{};
			}

			void SetPhysicalDraft(const std::string& Uri, const std::string* Text)
			{
				const auto Pinned = OpenDocumentPhysicalPaths.find(Uri);
				if (Pinned == OpenDocumentPhysicalPaths.end()) return;
				const auto Key = PathUtil::LexicalIdentityKey(Pinned->second);
				if (Text)
				{
					auto& Draft = PhysicalDrafts[Key][Uri];
					if (!Draft.Overlay || Draft.Overlay->Source != *Text)
					{
						Draft.Overlay = std::make_shared<const FSourceOverlay>(FSourceOverlay{UriToPath(Uri), *Text});
					}
					Draft.Project = ActiveProject ? ProjectKey(ActiveProject->Selection) : std::string{};
				}
				else if (const auto Found = PhysicalDrafts.find(Key); Found != PhysicalDrafts.end())
				{
					Found->second.erase(Uri);
					if (Found->second.empty()) PhysicalDrafts.erase(Found);
				}
			}

			bool PhysicalDraftsCurrent(const FPhysicalDrafts& Previous,
			    const std::vector<std::string>& Dependencies, const std::vector<FDiagnostic>& Diagnostics = {}) const
			{
				if (Previous == PhysicalDrafts) return true;
				const auto Unchanged = [&](const std::string& Dependency)
				{
					const auto Key = PhysicalDraftKey(Dependency);
					if (Key.empty()) return true;
					const auto Before = Previous.find(Key);
					const auto Now = PhysicalDrafts.find(Key);
					if (Before == Previous.end()) return Now == PhysicalDrafts.end();
					return Now != PhysicalDrafts.end() && Before->second == Now->second;
				};
				return std::all_of(Dependencies.begin(), Dependencies.end(), Unchanged) &&
				    std::all_of(Diagnostics.begin(), Diagnostics.end(),
				        [&](const FDiagnostic& Diagnostic) { return Unchanged(Diagnostic.FileLabel); });
			}

			FPhysicalDrafts PhysicalDrafts;
