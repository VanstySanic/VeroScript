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

		// Phase 1: Resolve all candidate style slots across both direct and ML runtime scopes before any mutation.
		std::vector<std::shared_ptr<FWidget>> Widgets;
		std::vector<FStyleSheetSlot> StyleSlots;
		if (!Candidate.StyleReplacements.empty())
		{
			if (!Gather(Widgets, Error))
			{
				return false;
			}
			StyleSlots.reserve(Candidate.StyleReplacements.size());
			for (const auto& Style : Candidate.StyleReplacements)
			{
				if (!Style.Scope || Style.SourceIdentity.empty() || !Style.Sheet || !Style.Sheet->Data ||
				    Style.Sheet->Data->Source.Identity != Style.SourceIdentity)
				{
					Error = "gui.invalid_style_scope: candidate style replacement is incomplete";
					return false;
				}
				FStyleSheetSlot Slot;
				if (!FindStyleSheetSlot(Widgets, Style.Scope, Style.SourceIdentity, Slot, Error))
				{
					return false;
				}
				const bool bDuplicate = std::any_of(StyleSlots.begin(), StyleSlots.end(), [&](const FStyleSheetSlot& Existing)
				{
					return (Slot.Attached && Existing.Attached == Slot.Attached) ||
					    (Slot.Scoped && Existing.Scoped == Slot.Scoped);
				});
				if (bDuplicate)
				{
					Error = "gui.invalid_style_scope: duplicate candidate stylesheet replacement";
					return false;
				}
				StyleSlots.push_back(Slot);
			}
		}

		// Phase 2: Pre-validate all required resources and the full candidate style cascade while the mounted tree is read-only.
		const bool bCandidateValid = ValidateCandidate([&](std::string& Failure)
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

			if (StyleSlots.empty())
			{
				return true;
			}

			struct FStyleRollback
			{
				struct FSavedSlot
				{
					FStyleSheetSlot Slot;
					std::shared_ptr<const FStyleSheet> PrevAttached;
					std::shared_ptr<const FStyleSheetData> PrevScoped;
				};
				std::vector<FSavedSlot> Saved;
				~FStyleRollback()
				{
					for (auto It = Saved.rbegin(); It != Saved.rend(); ++It)
					{
						if (It->Slot.Attached)
						{
							*It->Slot.Attached = std::move(It->PrevAttached);
						}
						else if (It->Slot.Scoped)
						{
							*It->Slot.Scoped = std::move(It->PrevScoped);
						}
					}
				}
			};

			FStyleRollback Rollback;
			Rollback.Saved.reserve(StyleSlots.size());
			bool bTouchedScene = false;
			std::vector<FMarkupRuntime*> TouchedMarkups;
			for (std::size_t I = 0; I < StyleSlots.size(); ++I)
			{
				const auto& Slot = StyleSlots[I];
				const auto& Replacement = Candidate.StyleReplacements[I].Sheet;
				if (Slot.Attached)
				{
					Rollback.Saved.push_back({Slot, std::exchange(*Slot.Attached, Replacement), {}});
					bTouchedScene = true;
				}
				else
				{
					Rollback.Saved.push_back({Slot, {}, std::exchange(*Slot.Scoped, Replacement->Data)});
					if (std::find(TouchedMarkups.begin(), TouchedMarkups.end(), Slot.Markup) == TouchedMarkups.end())
					{
						TouchedMarkups.push_back(Slot.Markup);
					}
				}
			}

			if (bTouchedScene)
			{
				if (!FMarkupRuntime::BuildScene(Widgets, Theme)->Apply(*this, Round, Failure, true))
				{
					return false;
				}
			}
			for (FMarkupRuntime* Markup : TouchedMarkups)
			{
				FMarkupRuntime Preview;
				Preview.Nodes = Markup->Nodes;
				Preview.Scopes = Markup->Scopes;
				Preview.Theme = Markup->Theme;
				if (!Preview.Apply(*this, Round, Failure, true))
				{
					return false;
				}
			}
			return true;
		}, Error);
		if (!bCandidateValid)
		{
			return false;
		}

		// Phase 3: Commit backend resource reader first; only after it succeeds do we commit the validated style slots.
		{
			FFlagGuard Guard(bUpdating);
			bool bReaderSwitched = false;
			try
			{
				bReaderSwitched = Candidate.bInvalidateCachedResources
				    ? Backend->SwitchResourceReader(Candidate.Reader, true, Error)
				    : Backend->SetResourceReader(Candidate.Reader, Error);
			}
			catch (const std::exception& Exception)
			{
				Error = std::string("gui.backend_exception: ") + Exception.what();
				return false;
			}
			catch (...)
			{
				Error = "gui.backend_exception";
				return false;
			}
			if (!bReaderSwitched)
			{
				if (Error.empty())
				{
					Error = "gui.resource_reader_rejected";
				}
				return false;
			}

			bool bTouchedScene = false;
			for (std::size_t I = 0; I < StyleSlots.size(); ++I)
			{
				const auto& Slot = StyleSlots[I];
				const auto& Replacement = Candidate.StyleReplacements[I].Sheet;
				if (Slot.Attached)
				{
					*Slot.Attached = Replacement;
					bTouchedScene = true;
				}
				else
				{
					*Slot.Scoped = Replacement->Data;
					Slot.Markup->LastContext.reset();
				}
			}
			if (bTouchedScene)
			{
				SceneStyles.reset();
			}
			ResourceReader = std::move(Candidate.Reader);
			bDirty = true;
			bReady = false;
			RequestFrame();
		}
		Error.clear();
		return true;
	}

	bool FContext::SwitchResourceSnapshotAtomic(const std::vector<std::shared_ptr<FContext>>& Contexts,
	    FResourceSnapshotSwitch Candidate, std::string& Error)
	{
		Error.clear();
		if (Contexts.empty())
		{
			return true;
		}
		if (!Candidate.Reader)
		{
			Error = "gui.invalid_resource_snapshot: candidate resource reader is required";
			return false;
		}
		// Phase 1: Validate all contexts are open, idle, and resolve style slots across every context first.
		struct FContextPlan
		{
			std::shared_ptr<FContext> Context;
			std::vector<std::shared_ptr<FWidget>> Widgets;
			std::vector<FStyleSheetSlot> StyleSlots;
			FResourceReader PreviousReader;
			std::vector<std::shared_ptr<const FStyleSheet>> PreviousAttached;
			std::vector<std::shared_ptr<const FStyleSheetData>> PreviousScoped;
		};
		std::vector<FContextPlan> Plans;
		Plans.reserve(Contexts.size());
		for (const auto& Ctx : Contexts)
		{
			if (!Ctx || !Ctx->Check(Error))
			{
				if (Error.empty()) Error = "gui.context_closed";
				return false;
			}
			if (Ctx->bUpdating || Ctx->bDispatching || Ctx->bDraining || FWidget::IsInLifecycle())
			{
				Error = "gui.reentrant_operation";
				return false;
			}
			FContextPlan Plan;
			Plan.Context = Ctx;
			Plan.PreviousReader = Ctx->ResourceReader;
			if (!Candidate.StyleReplacements.empty())
			{
				if (!Ctx->Gather(Plan.Widgets, Error))
				{
					return false;
				}
				for (const auto& Style : Candidate.StyleReplacements)
				{
					if (!Style.Scope || Style.SourceIdentity.empty() || !Style.Sheet || !Style.Sheet->Data ||
					    Style.Sheet->Data->Source.Identity != Style.SourceIdentity)
					{
						Error = "gui.invalid_style_scope: candidate style replacement is incomplete";
						return false;
					}
					FStyleSheetSlot Slot;
					if (!Ctx->FindStyleSheetSlot(Plan.Widgets, Style.Scope, Style.SourceIdentity, Slot, Error))
					{
						return false;
					}
					Plan.StyleSlots.push_back(Slot);
				}
			}
			Plans.push_back(std::move(Plan));
		}

		// Phase 2: Pre-validate required resources once and style cascades on EVERY context before any commit.
		for (const auto& Identity : Candidate.RequiredResources)
		{
			if (Identity.empty())
			{
				Error = "gui.invalid_resource_identity: empty required resource identity";
				return false;
			}
			std::vector<std::uint8_t> Bytes;
			if (!Candidate.Reader(Identity, Bytes, Error))
			{
				if (Error.empty()) Error = "gui.resource_read_failed: " + Identity;
				return false;
			}
			if (Bytes.empty())
			{
				Error = "gui.resource_empty: " + Identity;
				return false;
			}
			if (Candidate.ValidateResource && !Candidate.ValidateResource(Identity, Bytes, Error))
			{
				if (Error.empty()) Error = "gui.resource_validation_failed: " + Identity;
				return false;
			}
		}
		for (auto& Plan : Plans)
		{
			if (Plan.StyleSlots.empty()) continue;
			auto& Ctx = *Plan.Context;
			const bool bValid = Ctx.ValidateCandidate([&](std::string& Failure)
			{
				struct FGuard
				{
					std::vector<std::tuple<FStyleSheetSlot, std::shared_ptr<const FStyleSheet>,
					                       std::shared_ptr<const FStyleSheetData>>> Saved;
					~FGuard()
					{
						for (auto It = Saved.rbegin(); It != Saved.rend(); ++It)
						{
							auto& Slot = std::get<0>(*It);
							if (Slot.Attached) *Slot.Attached = std::move(std::get<1>(*It));
							else if (Slot.Scoped) *Slot.Scoped = std::move(std::get<2>(*It));
						}
					}
				} Rollback;
				bool bTouchedScene = false;
				std::vector<FMarkupRuntime*> TouchedMarkups;
				for (std::size_t I = 0; I < Plan.StyleSlots.size(); ++I)
				{
					const auto& Slot = Plan.StyleSlots[I];
					const auto& Replacement = Candidate.StyleReplacements[I].Sheet;
					if (Slot.Attached)
					{
						Rollback.Saved.emplace_back(Slot, std::exchange(*Slot.Attached, Replacement), nullptr);
						bTouchedScene = true;
					}
					else
					{
						Rollback.Saved.emplace_back(Slot, nullptr, std::exchange(*Slot.Scoped, Replacement->Data));
						if (std::find(TouchedMarkups.begin(), TouchedMarkups.end(), Slot.Markup) == TouchedMarkups.end())
						{
							TouchedMarkups.push_back(Slot.Markup);
						}
					}
				}
				if (bTouchedScene && !FMarkupRuntime::BuildScene(Plan.Widgets, Ctx.Theme)->Apply(Ctx, Ctx.Round, Failure, true))
				{
					return false;
				}
				for (FMarkupRuntime* Markup : TouchedMarkups)
				{
					FMarkupRuntime Preview;
					Preview.Nodes = Markup->Nodes;
					Preview.Scopes = Markup->Scopes;
					Preview.Theme = Markup->Theme;
					if (!Preview.Apply(Ctx, Ctx.Round, Failure, true))
					{
						return false;
					}
				}
				return true;
			}, Error);
			if (!bValid)
			{
				return false;
			}
		}

		// Phase 3: Commit backend readers and styles across all contexts, rolling back previously committed contexts on failure.
		std::size_t CommittedCount = 0;
		for (auto& Plan : Plans)
		{
			auto& Ctx = *Plan.Context;
			FFlagGuard Guard(Ctx.bUpdating);
			bool bReaderSwitched = false;
			try
			{
				bReaderSwitched = Candidate.bInvalidateCachedResources
				    ? Ctx.Backend->SwitchResourceReader(Candidate.Reader, true, Error)
				    : Ctx.Backend->SetResourceReader(Candidate.Reader, Error);
			}
			catch (const std::exception& Exception)
			{
				Error = std::string("gui.backend_exception: ") + Exception.what();
				bReaderSwitched = false;
			}
			catch (...)
			{
				Error = "gui.backend_exception";
				bReaderSwitched = false;
			}
			if (!bReaderSwitched)
			{
				if (Error.empty()) Error = "gui.resource_reader_rejected";
				// Roll back all previously committed contexts.
				for (std::size_t R = CommittedCount; R > 0; --R)
				{
					auto& Prev = Plans[R - 1];
					auto& PrevCtx = *Prev.Context;
					FFlagGuard PrevGuard(PrevCtx.bUpdating);
					std::string Ignored;
					if (Candidate.bInvalidateCachedResources)
					{
						PrevCtx.Backend->SwitchResourceReader(Prev.PreviousReader, true, Ignored);
					}
					else
					{
						PrevCtx.Backend->SetResourceReader(Prev.PreviousReader, Ignored);
					}
					for (std::size_t S = 0; S < Prev.StyleSlots.size(); ++S)
					{
						if (Prev.StyleSlots[S].Attached) *Prev.StyleSlots[S].Attached = Prev.PreviousAttached[S];
						else if (Prev.StyleSlots[S].Scoped)
						{
							*Prev.StyleSlots[S].Scoped = Prev.PreviousScoped[S];
							Prev.StyleSlots[S].Markup->LastContext.reset();
						}
					}
					PrevCtx.SceneStyles.reset();
					PrevCtx.ResourceReader = Prev.PreviousReader;
					PrevCtx.bDirty = true;
					PrevCtx.bReady = false;
				}
				return false;
			}
			Plan.PreviousAttached.resize(Plan.StyleSlots.size());
			Plan.PreviousScoped.resize(Plan.StyleSlots.size());
			bool bTouchedScene = false;
			for (std::size_t S = 0; S < Plan.StyleSlots.size(); ++S)
			{
				const auto& Slot = Plan.StyleSlots[S];
				const auto& Replacement = Candidate.StyleReplacements[S].Sheet;
				if (Slot.Attached)
				{
					Plan.PreviousAttached[S] = std::exchange(*Slot.Attached, Replacement);
					bTouchedScene = true;
				}
				else
				{
					Plan.PreviousScoped[S] = std::exchange(*Slot.Scoped, Replacement->Data);
					Slot.Markup->LastContext.reset();
				}
			}
			if (bTouchedScene) Ctx.SceneStyles.reset();
			Ctx.ResourceReader = Candidate.Reader;
			Ctx.bDirty = true;
			Ctx.bReady = false;
			Ctx.RequestFrame();
			++CommittedCount;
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
