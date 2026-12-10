// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	bool FContext::SetFocus(std::shared_ptr<FWidget> Value, std::string& Error)
	{
		return SetFocusTarget(std::move(Value), true, Error);
	}

	std::shared_ptr<FWidget> FContext::GetFocus() const
	{
		const auto KeepAlive = weak_from_this().lock();
		if (Thread != std::this_thread::get_id())
		{
			return {};
		}
		const auto Value = Focus.lock();
		return Eligible(Value, false, true) ? Value : nullptr;
	}

	bool FContext::RegisterCommand(FCommandBinding Binding, std::uint64_t& RegistrationId, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		RegistrationId = 0;
		if (!Check(Error))
		{
			return false;
		}
		if (Binding.Command.empty() || !ValidateGuiText(Binding.Command) || !Binding.Execute)
		{
			Error = "gui.invalid_command";
			return false;
		}
		RegistrationId = NextCommandId++;
		Binding.bHasScope = !Binding.Scope.expired();
		CommandBindings.emplace(RegistrationId, std::move(Binding));
		Error.clear();
		return true;
	}

	bool FContext::UnregisterCommand(std::uint64_t RegistrationId, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		CommandBindings.erase(RegistrationId);
		Error.clear();
		return true;
	}

	bool FContext::ExecuteCommand(const std::string& Command, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (Command.empty())
		{
			Error = "gui.invalid_command";
			return false;
		}
		const auto Modal = GetModalRoot();
		const auto IsWithinNode = [](std::shared_ptr<FWidget> Node, const std::shared_ptr<FWidget>& Ancestor)
		{
			for (; Node; Node = Node->Parent.lock())
			{
				if (Node == Ancestor) return true;
			}
			return false;
		};
		const auto Focused = GetFocus();
		std::vector<std::shared_ptr<FWidget>> ScopeChain;
		for (auto Cursor = Focused; Cursor; Cursor = Cursor->Parent.lock())
		{
			if (!Modal || IsWithinNode(Cursor, Modal))
			{
				ScopeChain.push_back(Cursor);
			}
			if (Cursor == Modal) break;
		}
		if (Modal && (ScopeChain.empty() || ScopeChain.back() != Modal))
		{
			ScopeChain.push_back(Modal);
		}
		auto TryRun = [&](const std::shared_ptr<FWidget>& RequiredScope, bool bWindowScope) -> int
		{
			for (const auto& Entry : CommandBindings)
			{
				const auto& Binding = Entry.second;
				if (Binding.Command != Command) continue;
				const auto ScopeWidget = Binding.Scope.lock();
				if (bWindowScope)
				{
					if (Binding.bHasScope || Modal) continue;
				}
				else
				{
					if (!Binding.bHasScope || ScopeWidget != RequiredScope) continue;
				}
				if (Binding.CanExecute && !Binding.CanExecute()) continue;
				auto Action = Binding.Execute;
				return Action(Error) ? 1 : -1;
			}
			return 0;
		};
		for (const auto& ScopeWidget : ScopeChain)
		{
			const int Status = TryRun(ScopeWidget, false);
			if (Status != 0) return Status > 0;
		}
		if (!Modal)
		{
			const int Status = TryRun(nullptr, true);
			if (Status != 0) return Status > 0;
		}
		Error.clear();
		return true;
	}

	bool FContext::TryExecuteShortcut(const Platform::FEvent& Input, bool& bHandled, std::string& Error)
	{
		if (!Backend)
		{
			return true;
		}
		const auto Focused = GetFocus();
		if (Focused && Backend->IsTextComposing(Focused->Identity))
		{
			return true;
		}
		const auto Modal = GetModalRoot();
		const auto IsWithinNode = [](std::shared_ptr<FWidget> Node, const std::shared_ptr<FWidget>& Ancestor)
		{
			for (; Node; Node = Node->Parent.lock())
			{
				if (Node == Ancestor) return true;
			}
			return false;
		};
		constexpr std::uint32_t PrimaryMask =
#if defined(__APPLE__)
		    8u;
#else
		    2u;
#endif
		const auto MatchesShortcut = [&](const FShortcut& Shortcut)
		{
			if (Shortcut.Key == Platform::EKey::Unknown || Shortcut.Key != Input.Key)
			{
				return false;
			}
			if (Input.bRepeat && !Shortcut.bAllowRepeat)
			{
				return false;
			}
			std::uint32_t ExpectedMods = Shortcut.Modifiers & 0xFu;
			if (Shortcut.bPrimaryModifier)
			{
				ExpectedMods |= PrimaryMask;
			}
			return (Input.Modifiers & 0xFu) == ExpectedMods;
		};

		std::vector<std::shared_ptr<FWidget>> ScopeChain;
		for (auto Cursor = Focused; Cursor; Cursor = Cursor->Parent.lock())
		{
			if (!Modal || IsWithinNode(Cursor, Modal))
			{
				ScopeChain.push_back(Cursor);
			}
			if (Cursor == Modal) break;
		}
		if (Modal && (ScopeChain.empty() || ScopeChain.back() != Modal))
		{
			ScopeChain.push_back(Modal);
		}
		auto TryScope = [&](const std::shared_ptr<FWidget>& RequiredScope, bool bWindowScope) -> int
		{
			for (const auto& Entry : CommandBindings)
			{
				const auto& Binding = Entry.second;
				if (!MatchesShortcut(Binding.Shortcut)) continue;
				const auto ScopeWidget = Binding.Scope.lock();
				if (bWindowScope)
				{
					if (Binding.bHasScope || Modal) continue;
				}
				else
				{
					if (!Binding.bHasScope || ScopeWidget != RequiredScope) continue;
				}
				if (Binding.CanExecute && !Binding.CanExecute()) continue;
				auto Action = Binding.Execute;
				bHandled = true;
				return Action(Error) ? 1 : -1;
			}
			return 0;
		};
		for (const auto& ScopeWidget : ScopeChain)
		{
			const int Status = TryScope(ScopeWidget, false);
			if (Status != 0) return Status > 0;
		}
		if (!Modal)
		{
			const int Status = TryScope(nullptr, true);
			if (Status != 0) return Status > 0;
		}
		return true;
	}

	bool FContext::TryExecuteModalKeyAction(const Platform::FEvent& Input, bool& bHandled, std::string& Error)
	{
		if (!Backend || Input.bRepeat)
		{
			return true;
		}
		const auto Focused = GetFocus();
		if (Focused && Backend->IsTextComposing(Focused->Identity))
		{
			return true;
		}
		const auto Modal = GetModalRoot();
		if (!Modal)
		{
			return true;
		}
		const auto IsWithinModal = [&](std::shared_ptr<FWidget> Node)
		{
			for (; Node; Node = Node->Parent.lock())
			{
				if (Node == Modal) return true;
			}
			return false;
		};
		if (Input.Key == Platform::EKey::Enter && (Input.Modifiers & 0xFu) == 0)
		{
			// Do not steal Enter from a focused button (which activates on KeyUp) or text controls.
			if (Focused && (Focused->Control.Kind == EControlKind::Button || IsTextControl(Focused->Control.Kind)))
			{
				return true;
			}
			const auto DefaultTarget = Modal->DefaultAction.lock();
			if (DefaultTarget && IsWithinModal(DefaultTarget) && Eligible(DefaultTarget, false, false))
			{
				bHandled = true;
				return DefaultTarget->Activate(Error);
			}
		}
		else if (Input.Key == Platform::EKey::Escape && (Input.Modifiers & 0xFu) == 0)
		{
			const auto CancelTarget = Modal->CancelAction.lock();
			if (CancelTarget && IsWithinModal(CancelTarget) && Eligible(CancelTarget, false, false))
			{
				bHandled = true;
				return CancelTarget->Activate(Error);
			}
		}
		return true;
	}

	bool FContext::OpenContextMenu(const std::shared_ptr<FWidget>& MenuPopup, const std::shared_ptr<FWidget>& Target,
	    std::optional<std::pair<double, double>> Position, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (!MenuPopup || MenuPopup->bDisposed || MenuPopup->Control.Kind != EControlKind::Popup ||
		    MenuPopup->Control.bModal)
		{
			Error = "gui.invalid_context_menu";
			return false;
		}
		const auto Modal = GetModalRoot();
		const auto IsWithinModal = [&](std::shared_ptr<FWidget> Node)
		{
			if (!Modal) return true;
			for (; Node; Node = Node->Parent.lock())
			{
				if (Node == Modal) return true;
			}
			return false;
		};
		if (Target && (!Target->IsMounted() || Target->bDisposed || !IsWithinModal(Target)))
		{
			Error = "gui.invalid_context_menu_target";
			return false;
		}
		if (Modal && !IsWithinModal(MenuPopup))
		{
			Error = "gui.modal_scope_violation";
			return false;
		}
		// Close any previously active context menu first.
		if (const auto Prev = ActiveContextMenu.lock(); Prev && Prev != MenuPopup && Prev->Control.bOpen)
		{
			Prev->Control.bOpen = false;
			Prev->MarkDirty();
		}
		// Clamp position to logical viewport bounds relative to the menu's parent anchor.
		double AnchorX = 0.0, AnchorY = 0.0;
		if (const auto Parent = MenuPopup->Parent.lock(); Parent && Parent->bHasLayout)
		{
			AnchorX = Parent->Layout.Border.X;
			AnchorY = Parent->Layout.Border.Y;
		}
		double TargetX = AnchorX, TargetY = AnchorY;
		if (Position.has_value())
		{
			TargetX = Position->first;
			TargetY = Position->second;
		}
		else if (Target && Target->bHasLayout)
		{
			TargetX = Target->Layout.Border.X;
			TargetY = Target->Layout.Border.Y + Target->Layout.Border.Height;
		}
		const double Scale = Viewport.DisplayScale > 0.0 ? Viewport.DisplayScale : 1.0;
		const double MaxX = std::max(0.0, static_cast<double>(Viewport.PixelWidth) / Scale - 1.0);
		const double MaxY = std::max(0.0, static_cast<double>(Viewport.PixelHeight) / Scale - 1.0);
		TargetX = std::clamp(TargetX, 0.0, MaxX);
		TargetY = std::clamp(TargetY, 0.0, MaxY);
		MenuPopup->Control.OffsetX = TargetX - AnchorX;
		MenuPopup->Control.OffsetY = TargetY - AnchorY;
		MenuPopup->Control.bOpen = true;
		MenuPopup->MarkDirty();
		ActiveContextMenu = MenuPopup;
		ContextMenuTarget = Target;
		auto& State = FloatingStates[MenuPopup->Identity];
		State.Widget = MenuPopup;
		if (!State.bOpen)
		{
			RememberFloatingFocus(State);
			State.bOpen = true;
		}
		FControlChange Change;
		Change.Action = EControlAction::OpenChanged;
		Change.bChecked = true;
		Change.X = TargetX;
		Change.Y = TargetY;
		return NotifyControl(MenuPopup, std::move(Change), Error);
	}

	std::shared_ptr<FWidget> FContext::GetContextMenuTarget() const
	{
		return Thread == std::this_thread::get_id() ? ContextMenuTarget.lock() : nullptr;
	}

	bool FContext::TryOpenContextMenuFromInput(const FEvent& Event, bool& bHandled, std::string& Error)
	{
		if (!Backend)
		{
			return true;
		}
		using Platform::EEventType;
		using Platform::EKey;
		const auto& I = Event.Input;
		bool bTriggered = false;
		std::optional<std::pair<double, double>> Position;
		std::shared_ptr<FWidget> Start;
		if (I.Type == EEventType::PointerDown && I.PointerKind == Platform::EPointerKind::Mouse && I.Button == 2)
		{
			bTriggered = true;
			Position = std::make_pair(I.X, I.Y);
			Start = Event.Target;
		}
		else if (I.Type == EEventType::KeyDown && !I.bRepeat &&
		    (I.Key == EKey::F10 && (I.Modifiers & 0xFu) == 1u))
		{
			const auto Focused = GetFocus();
			if (Focused && Backend->IsTextComposing(Focused->Identity))
			{
				return true;
			}
			bTriggered = true;
			Start = Focused ? Focused : GetModalRoot();
		}
		if (!bTriggered || !Start)
		{
			return true;
		}
		const auto Modal = GetModalRoot();
		for (auto Cursor = Start; Cursor; Cursor = Cursor->Parent.lock())
		{
			if (const auto Menu = Cursor->ContextMenu.lock())
			{
				bHandled = true;
				return OpenContextMenu(Menu, Cursor, Position, Error);
			}
			if (Cursor == Modal)
			{
				break;
			}
		}
		return true;
	}

	bool FContext::Eligible(const std::shared_ptr<FWidget>& Value, bool bPointer, bool bFocus) const
	{
		if (!Value || Value->bDisposed || Value->bDisposing || Value->Context.lock().get() != this)
		{
			return false;
		}
		if (bPointer || bFocus)
		{
			if (const auto Modal = GetModalRoot())
			{
				auto Ancestor = Value;
				while (Ancestor && Ancestor != Modal)
				{
					Ancestor = Ancestor->Parent.lock();
				}
				if (!Ancestor) return false;
			}
		}
		for (auto Node = Value; Node; Node = Node->Parent.lock())
		{
			if (!Node->bContentVisible || (IsFloatingControl(Node->Control.Kind) && !Node->Control.bOpen) ||
			    ((bPointer || bFocus) && Node->Control.Kind == EControlKind::ToolTip))
			{
				return false;
			}
			FPropertyValue Enabled, Visibility, HitTest;
			std::string Error;
			if (!Node->Get(EProperty::Enabled, Enabled, Error) || !std::get<bool>(Enabled) ||
			    !Node->Get(EProperty::Visibility, Visibility, Error) ||
			    std::get<EVisibility>(Visibility) != EVisibility::Visible)
			{
				return false;
			}
			if (bPointer)
			{
				if (!Node->Get(EProperty::HitTest, HitTest, Error))
				{
					return false;
				}
				const auto Mode = std::get<EHitTestMode>(HitTest);
				if (Mode == EHitTestMode::None || (Node != Value && Mode == EHitTestMode::SelfOnly) ||
				    (Node == Value && Mode == EHitTestMode::ChildrenOnly))
				{
					return false;
				}
			}
		}
		if (bFocus)
		{
			FPropertyValue Focusable;
			std::string Error;
			return Value->Get(EProperty::Focusable, Focusable, Error) && std::get<bool>(Focusable);
		}
		return true;
	}

	std::shared_ptr<FWidget> FContext::GetModalRoot() const
	{
		if (!bHasModalControls) return {};
		std::shared_ptr<FWidget> Result;
		const auto Priority = [&](const std::shared_ptr<FWidget>& Widget)
		{
			std::vector<std::uint64_t> Result;
			for (auto Node = Widget; Node; Node = Node->Parent.lock())
			{
				if (Node->Control.bModal && Node->Control.bOpen)
				{
					Result.push_back(FloatingStates.at(Node->Identity).ModalOrder);
				}
			}
			std::sort(Result.rbegin(), Result.rend());
			return Result;
		};
		for (const auto& Entry : FloatingStates)
		{
			const auto Candidate = Entry.second.Widget.lock();
			if (!Candidate || !Candidate->Control.bModal || !Candidate->Control.bOpen ||
			    Candidate->Context.lock().get() != this)
			{
				continue;
			}
			bool bVisible = true;
			for (auto Node = Candidate; Node; Node = Node->Parent.lock())
			{
				// Modal routing reads the completed property snapshot, never a getter.
				const auto& Visibility = Node->Properties[static_cast<std::size_t>(EProperty::Visibility)];
				const auto& Current = !Visibility.Getter && Visibility.Local ? *Visibility.Local : Visibility.Value;
				if (Node->bDisposed || !Node->bContentVisible ||
				    std::get<EVisibility>(Current) != EVisibility::Visible ||
				    (IsFloatingControl(Node->Control.Kind) && !Node->Control.bOpen))
				{
					bVisible = false;
					break;
				}
			}
			if (bVisible && (!Result || Priority(Candidate) > Priority(Result)))
			{
				Result = Candidate;
			}
		}
		return Result;
	}

	bool FContext::RefreshModalFocus(std::string& Error)
	{
		const auto Modal = bInputActive ? GetModalRoot() : nullptr;
		if (!Modal || Eligible(Focus.lock(), false, true)) return true;
		for (const auto& Weak : LayoutNodes)
		{
			const auto Node = Weak.lock();
			if (Node != Modal && Eligible(Node, false, true)) return SetFocusTarget(Node, false, Error);
		}
		return !Eligible(Modal, false, true) || SetFocusTarget(Modal, false, Error);
	}

	bool FContext::SetFocusTarget(std::shared_ptr<FWidget> Value, bool bReveal, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (Value && !Eligible(Value, false, true))
		{
			Error = "gui.invalid_focus_target";
			return false;
		}
		const auto Previous = Focus.lock();
		if (Previous != Value && !CommitNumber(Previous, false, Error))
		{
			return false;
		}
		// Committing a draft can invoke user code that closes the context or removes the target.
		if (!Check(Error))
		{
			return false;
		}
		if (Value && !Eligible(Value, false, true))
		{
			Error = "gui.invalid_focus_target";
			return false;
		}
		if (Previous != Value)
		{
			RequestFrame();
		}
		Focus = Value;
		ActiveControl.reset();
		ControlKey = Platform::EKey::Unknown;
		return (!bReveal || RevealFocus(Value, Error)) && RefreshInputServices(Error);
	}
