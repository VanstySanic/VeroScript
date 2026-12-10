// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	bool FContext::SetTheme(std::shared_ptr<const FStyleSheet> Value, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (bUpdating || FWidget::IsInLifecycle())
		{
			Error = "gui.theme_during_update";
			return false;
		}
		if (Theme != Value)
		{
			FFlagGuard Guard(bUpdating);
			Theme = std::move(Value);
			bDirty = true;
			bReady = false;
		}
		return true;
	}

	bool FContext::SetResourceReader(FResourceReader Reader, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (bUpdating || bDispatching || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		FFlagGuard Guard(bUpdating);
		if (!Backend->SetResourceReader(Reader, Error))
		{
			return false;
		}
		ResourceReader = std::move(Reader);
		RequestFrame();
		return true;
	}

	FResourceReader FContext::GetResourceReader() const
	{
		if (Thread != std::this_thread::get_id() || !Backend)
		{
			return {};
		}
		return ResourceReader;
	}

	bool FContext::SwitchResourceSnapshot(FResourceSnapshotSwitch Candidate, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (bUpdating || bDispatching || bDraining || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		if (!Candidate.Reader)
		{
			Error = "gui.invalid_resource_snapshot: candidate resource reader is required";
			return false;
		}
		// Phase 1: Validate all affected required resources and candidate styles while mounted tree is read-only.
		const bool bResourcesValid = ValidateCandidate([&](std::string& Failure)
		{
			for (const auto& Identity : Candidate.RequiredResources)
			{
				if (Identity.empty())
				{
					Failure = "gui.invalid_resource_identity: empty required resource identity";
					return false;
				}
				std::vector<std::uint8_t> Bytes;
				if (!Candidate.Reader(Identity, Bytes, Failure))
				{
					if (Failure.empty())
					{
						Failure = "gui.resource_read_failed: " + Identity;
					}
					return false;
				}
				if (Bytes.empty())
				{
					Failure = "gui.resource_empty: " + Identity;
					return false;
				}
				if (Candidate.ValidateResource && !Candidate.ValidateResource(Identity, Bytes, Failure))
				{
					if (Failure.empty())
					{
						Failure = "gui.resource_validation_failed: " + Identity;
					}
					return false;
				}
			}
			for (const auto& Style : Candidate.StyleReplacements)
			{
				if (!Style.Scope || Style.SourceIdentity.empty() || !Style.Sheet)
				{
					Failure = "gui.invalid_style_scope: candidate style replacement is incomplete";
					return false;
				}
			}
			return true;
		}, Error);
		if (!bResourcesValid)
		{
			return false;
		}
		// Phase 2: Apply candidate style replacements (each validates against the live tree before mutating).
		// Snapshot prior styles for rollback if any subsequent replacement or backend switch fails.
		std::vector<std::pair<std::size_t, std::shared_ptr<const FStyleSheet>>> Applied;
		const auto RollbackStyles = [&]()
		{
			for (auto It = Applied.rbegin(); It != Applied.rend(); ++It)
			{
				const auto& Entry = Candidate.StyleReplacements[It->first];
				std::string Ignored;
				(void)ReplaceStyleSheet(Entry.Scope, Entry.SourceIdentity, It->second, Ignored);
			}
		};
		for (std::size_t I = 0; I < Candidate.StyleReplacements.size(); ++I)
		{
			const auto& Entry = Candidate.StyleReplacements[I];
			std::shared_ptr<const FStyleSheet> PreviousSheet;
			std::vector<std::shared_ptr<FWidget>> Widgets;
			if (Gather(Widgets, Error))
			{
				for (const auto& Widget : Widgets)
				{
					if (const auto Found = Widget->StyleSheets.find(Entry.Scope); Found != Widget->StyleSheets.end())
					{
						for (const auto& Sheet : Found->second)
						{
							if (Sheet && Sheet->Data && Sheet->Data->Source.Identity == Entry.SourceIdentity)
							{
								PreviousSheet = Sheet;
								break;
							}
						}
					}
					if (PreviousSheet) break;
				}
			}
			if (!ReplaceStyleSheet(Entry.Scope, Entry.SourceIdentity, Entry.Sheet, Error))
			{
				RollbackStyles();
				return false;
			}
			if (PreviousSheet)
			{
				Applied.emplace_back(I, std::move(PreviousSheet));
			}
		}
		// Phase 3: Commit new resource reader atomically to backend and context.
		{
			FFlagGuard Guard(bUpdating);
			if (!Backend->SetResourceReader(Candidate.Reader, Error))
			{
				RollbackStyles();
				return false;
			}
			ResourceReader = std::move(Candidate.Reader);
			bDirty = true;
			bReady = false;
			RequestFrame();
		}
		Error.clear();
		return true;
	}

	bool FContext::LoadFont(const FFontFace& Font, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error) || !ValidateFontFace(Font, Error))
		{
			return false;
		}
		if (bUpdating || bDispatching || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		FFlagGuard Guard(bUpdating);
		RequestFrame();
		if (!Backend->LoadFont(Font, Error))
		{
			return false;
		}
		bReady = false;
		bDirty = true;
		return true;
	}

	bool FContext::SetFrameService(std::string Id, std::shared_ptr<IFrameService> Service, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (Id.empty() || bUpdating || FWidget::IsInLifecycle())
		{
			Error = "gui.invalid_frame_service_operation";
			return false;
		}
		FFlagGuard Guard(bUpdating);
		if (Service)
		{
			FrameServices[std::move(Id)] = std::move(Service);
		}
		else
		{
			FrameServices.erase(Id);
		}
		bDirty = true;
		bReady = false;
		return true;
	}

	std::shared_ptr<IFrameService> FContext::GetFrameService(const std::string& Id, std::string& Error) const
	{
		Error.clear();
		if (Thread != std::this_thread::get_id() || !IsOpen())
		{
			Error = Thread != std::this_thread::get_id() ? "gui.wrong_thread" : "gui.context_closed";
			return {};
		}
		const auto Found = FrameServices.find(Id);
		return Found == FrameServices.end() ? nullptr : Found->second;
	}
