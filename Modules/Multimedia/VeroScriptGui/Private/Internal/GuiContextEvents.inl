// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	bool FContext::ProcessEvent(const Platform::FEvent& Input, bool& bHandled, std::string& Error)
	{
		FEventResult Result;
		const bool bSuccess = ProcessEvent(Input, Result, Error);
		bHandled = Result.bHandled;
		return bSuccess;
	}

	bool FContext::ProcessEvent(const Platform::FEvent& Input, FEventResult& Result, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		Result = {};
		if (!Check(Error) || !Platform::ValidateEvent(Input, Error))
		{
			return false;
		}
		if (bUpdating || bDraining || bDispatching || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		if (WindowId && Input.WindowId && WindowId != Input.WindowId)
		{
			return true;
		}
		if (bIdleFrameReuseEnabled)
		{
			RequestFrame();
		}
		FFlagGuard Guard(bDispatching);
		using Platform::EEventType;
		const auto CancelTextPress = [&](std::uint64_t Identity, const Platform::FEvent& Cancel, std::string& Failure)
		{
			FTextEditResult Ignored;
			try
			{
				return Backend->EditText(Identity, Cancel, Ignored, Failure);
			}
			catch (const std::exception& Exception)
			{
				Failure = std::string("gui.callback_exception: ") + Exception.what();
			}
			catch (...)
			{
				Failure = "gui.callback_exception";
			}
			return false;
		};
		if (Input.Type == EEventType::InputDeviceRemoved)
		{
			const auto Kind = Platform::GetInputDeviceKind(Input);
			bool bCancellationSucceeded = true;
			// End selection dragging before dropping the removed device's capture.
			for (const auto& Press : ControlPresses)
			{
				if (Press.first.Kind == Kind && Press.first.DeviceId == Input.DeviceId)
				{
					if (const auto Widget = Press.second.Widget.lock(); Widget && Widget->Identity == TextFocus)
					{
						auto Cancel = Input;
						Cancel.Type = EEventType::PointerCancelled;
						Cancel.PointerKind = Kind == Platform::EInputDeviceKind::Touch ? Platform::EPointerKind::Touch
						                                                               : Platform::EPointerKind::Mouse;
						Cancel.PointerId = Press.first.PointerId;
						bCancellationSucceeded = CancelTextPress(Widget->Identity, Cancel, Error);
						break;
					}
				}
			}
			if (Kind == Platform::EInputDeviceKind::Keyboard && ControlKeyboardDevice == Input.DeviceId)
			{
				ActiveControl.reset();
				ControlKey = Platform::EKey::Unknown;
			}
			for (auto It = ScrollGestures.begin(); It != ScrollGestures.end();)
			{
				if (It->first.Kind == Kind && It->first.DeviceId == Input.DeviceId)
				{
					It = ScrollGestures.erase(It);
				}
				else
				{
					++It;
				}
			}

			const auto RemoveDevice = [&](auto& Values)
			{
				for (auto It = Values.begin(); It != Values.end();)
				{
					if (It->first.Kind == Kind && It->first.DeviceId == Input.DeviceId)
					{
						It = Values.erase(It);
					}
					else
					{
						++It;
					}
				}
			};
			RemoveDevice(Hovered);
			RemoveDevice(Captures);
			RemoveDevice(MousePositions);
			if (LastMouse && LastMouse->Kind == Kind && LastMouse->DeviceId == Input.DeviceId)
			{
				LastMouse.reset();
				MouseHit.reset();
				bMouseInside = false;
			}
			for (auto It = Pressed.begin(); It != Pressed.end();)
			{
				if (It->first.first.Kind == Kind && It->first.first.DeviceId == Input.DeviceId)
				{
					It = Pressed.erase(It);
				}
				else
				{
					++It;
				}
			}
			if (!bCancellationSucceeded)
			{
				// Physical removal still invalidates capture even when the host service fails.
				CleanInputState();
				std::string Ignored;
				RefreshPointerServices(Ignored);
				return false;
			}
		}
		if (Input.Type == EEventType::ThemeChanged)
		{
			CachedSystemTheme = Input.SystemTheme;
			bDirty = true;
			RequestFrame();
		}
		if (Input.Type == EEventType::MouseLeft)
		{
			bMouseInside = false;
			Hovered.clear();
		}
		else if (Input.Type == EEventType::MouseEntered)
		{
			bMouseInside =
			    FRect{0, 0, Viewport.PixelWidth / Viewport.DisplayScale, Viewport.PixelHeight / Viewport.DisplayScale}
			        .Contains(Input.X * WindowScaleX / Viewport.DisplayScale,
			            Input.Y * WindowScaleY / Viewport.DisplayScale);
			if (!LastMouse)
			{
				LastMouse = FPointerIdentity{Platform::EInputDeviceKind::Mouse, 0, 0};
			}
			MousePositions[*LastMouse] = {Input.X, Input.Y};
			RefreshHover();
		}
		const bool bPointer = Input.Type == EEventType::PointerMove || Input.Type == EEventType::PointerDown ||
		    Input.Type == EEventType::PointerUp || Input.Type == EEventType::PointerCancelled ||
		    Input.Type == EEventType::Wheel;
		const bool bKeyboard = Input.Type == EEventType::KeyDown || Input.Type == EEventType::KeyUp ||
		    Input.Type == EEventType::TextInput || Input.Type == EEventType::TextEditing;
		const bool bDrop = Input.Type >= EEventType::DropPosition && Input.Type <= EEventType::DropCancelled;
		const bool bGesture = Input.Type == EEventType::PinchGesture;
		if (Input.Type == EEventType::FocusGained || Input.Type == EEventType::Foreground ||
		    Input.Type == EEventType::PointerDown || Input.Type == EEventType::KeyDown ||
		    Input.Type == EEventType::Shown || Input.Type == EEventType::Restored)
		{
			bInputActive = true;
		}
		std::shared_ptr<FWidget> LostFocus;
		if (Input.Type == EEventType::FocusLost || Input.Type == EEventType::Hidden ||
		    Input.Type == EEventType::Minimized || Input.Type == EEventType::Background ||
		    Input.Type == EEventType::InputStateReset)
		{
			bInputActive = false;
			LostFocus = Focus.lock();
			Focus.reset();
			CancelControlPress();
			Captures.clear();
			Hovered.clear();
			DropHovered.reset();
			MousePositions.clear();
			LastMouse.reset();
			MouseHit.reset();
			bMouseInside = false;
			Pressed.clear();
		}
		// Input uses the last completed layout. Event handlers may dirty properties while a host drains its event
		// queue.
		if ((bPointer || bKeyboard || (bDrop && Input.bHasPosition) || (bGesture && Input.bHasPosition)) && Root && !Root->bHasLayout)
		{
			Error = "gui.update_required";
			return false;
		}
		CleanInputState();
		FEvent Event;
		Event.Input = Input;
		const auto Pointer = FPointerIdentity::FromEvent(Input);
		if (bPointer)
		{
			Event.Input.X *= WindowScaleX / Viewport.DisplayScale;
			Event.Input.Y *= WindowScaleY / Viewport.DisplayScale;
			if (Input.PointerKind == Platform::EPointerKind::Mouse && Input.Type != EEventType::PointerCancelled)
			{
				LastMouse = Pointer;
				bMouseInside = FRect{0, 0, Viewport.PixelWidth / Viewport.DisplayScale,
				    Viewport.PixelHeight / Viewport.DisplayScale}
				                   .Contains(Event.Input.X, Event.Input.Y);
				MousePositions[Pointer] = {Input.X, Input.Y};
				MouseHit = HitTest(Event.Input.X, Event.Input.Y);
				Hovered[Pointer] = MouseHit;
			}
			if (Input.Type == EEventType::PointerMove)
			{
				Event.Input.DeltaX *= WindowScaleX / Viewport.DisplayScale;
				Event.Input.DeltaY *= WindowScaleY / Viewport.DisplayScale;
			}
			if (const auto It = Captures.find(Pointer); It != Captures.end())
			{
				Event.Target = It->second.lock();
			}
			if (!Event.Target)
			{
				Event.Target =
				    Input.PointerKind == Platform::EPointerKind::Mouse && Input.Type != EEventType::PointerCancelled
				    ? MouseHit.lock()
				    : HitTest(Event.Input.X, Event.Input.Y);
			}
			if (Event.Target && !Eligible(Event.Target, true, false))
			{
				Event.Target.reset();
			}
			if (Input.Type == EEventType::PointerDown && Event.Target)
			{
				Pressed[{Pointer, Input.Button}] = Event.Target;
			}
			else if (Input.Type == EEventType::PointerUp)
			{
				Pressed.erase({Pointer, Input.Button});
			}
			else if (Input.Type == EEventType::PointerCancelled)
			{
				if (Input.PointerKind == Platform::EPointerKind::Mouse)
				{
					Hovered.erase(Pointer);
					MousePositions.erase(Pointer);
					if (LastMouse && *LastMouse == Pointer)
					{
						LastMouse.reset();
						MouseHit.reset();
						bMouseInside = false;
					}
				}
				for (auto It = Pressed.begin(); It != Pressed.end();)
				{
					if (It->first.first == Pointer)
					{
						It = Pressed.erase(It);
					}
					else
					{
						++It;
					}
				}
			}
		}
		else if (bKeyboard)
		{
			Event.Target = Focus.lock();
		}
		else if (bDrop)
		{
			const auto Modal = GetModalRoot();
			const auto IsWithinModal = [&](const std::shared_ptr<FWidget>& Candidate)
			{
				if (!Modal)
				{
					return true;
				}
				auto Within = Candidate;
				while (Within && Within != Modal)
				{
					Within = Within->Parent.lock();
				}
				return Within != nullptr;
			};
			if (Input.bHasPosition)
			{
				Event.Input.X *= WindowScaleX / Viewport.DisplayScale;
				Event.Input.Y *= WindowScaleY / Viewport.DisplayScale;
				Event.Target = HitTest(Event.Input.X, Event.Input.Y);
				if (Event.Target && !Eligible(Event.Target, true, false))
				{
					Event.Target.reset();
				}
				if (Modal && !IsWithinModal(Event.Target))
				{
					DropHovered.reset();
					Result.bHandled = Result.bDefaultPrevented = true;
					return RefreshInputServices(Error);
				}
				if (!Event.Target && !Modal && Root && Eligible(Root, false, false))
				{
					Event.Target = Root;
				}
				if (Input.Type == EEventType::DropPosition)
				{
					DropHovered = Event.Target;
				}
				else
				{
					DropHovered.reset();
				}
			}
			else
			{
				Event.Input.X = 0;
				Event.Input.Y = 0;
				const auto PreviousDropHovered = DropHovered.lock();
				DropHovered.reset();
				if (Input.Type == EEventType::DropCancelled && PreviousDropHovered &&
				    Eligible(PreviousDropHovered, false, false) && IsWithinModal(PreviousDropHovered))
				{
					// Notify the previously hovered drop target so it can clear drag feedback, bubbling to root/modal.
					Event.Target = PreviousDropHovered;
				}
				else
				{
					// No provider-confirmed coordinates: deliver to the explicit modal or window-level root only.
					Event.Target = Modal ? Modal : Root;
					if (Event.Target && !Eligible(Event.Target, false, false))
					{
						Event.Target.reset();
					}
				}
			}
		}
		else if (bGesture)
		{
			const auto Modal = GetModalRoot();
			const auto IsWithinModal = [&](const std::shared_ptr<FWidget>& Candidate)
			{
				if (!Modal) return true;
				auto Within = Candidate;
				while (Within && Within != Modal) Within = Within->Parent.lock();
				return Within != nullptr;
			};
			if (Input.bHasPosition)
			{
				Event.Input.X *= WindowScaleX / Viewport.DisplayScale;
				Event.Input.Y *= WindowScaleY / Viewport.DisplayScale;
				Event.Target = HitTest(Event.Input.X, Event.Input.Y);
				if (Event.Target && (!Eligible(Event.Target, true, false) || !IsWithinModal(Event.Target)))
				{
					Event.Target.reset();
				}
			}
			else
			{
				auto Candidate = Focus.lock();
				if (!Candidate || !Eligible(Candidate, false, false) || !IsWithinModal(Candidate))
				{
					Candidate = MouseHit.lock();
				}
				if (!Candidate || !Eligible(Candidate, false, false) || !IsWithinModal(Candidate))
				{
					Candidate = Modal ? Modal : Root;
				}
				if (Candidate && Eligible(Candidate, false, false) && IsWithinModal(Candidate))
				{
					Event.Target = std::move(Candidate);
				}
			}
		}
		else
		{
			Event.Target = Root;
		}
		if (const auto Modal = GetModalRoot(); Modal && bPointer)
		{
			auto Within = Event.Target;
			while (Within && Within != Modal)
			{
				Within = Within->Parent.lock();
			}
			if (!Within)
			{
				Result.bHandled = Result.bDefaultPrevented = true;
				if (Input.Type == EEventType::PointerDown && Modal->Control.bDismissOnOutside)
				{
					FControlChange Change;
					Change.Action = EControlAction::OpenChanged;
					Change.bChecked = false;
					Change.Text = "outside";
					if (!NotifyControl(Modal, std::move(Change), Error)) return false;
				}
				return RefreshInputServices(Error);
			}
		}
		if (!Event.Target && bKeyboard)
		{
			Event.Target = GetModalRoot();
		}
		if (!Event.Target && Input.Type != EEventType::PointerDown && Input.Type != EEventType::KeyDown)
		{
			return RefreshInputServices(Error);
		}
		bool bResult = !Event.Target || Dispatch(Event, Error);
		bool bControlHandled = false;
		bool bAttemptedControlAction = false;
		if (bResult && Event.bDefaultPrevented && Event.Target && IsTextControl(Event.Target->Control.Kind) &&
		    (Input.Type == EEventType::TextInput || Input.Type == EEventType::TextEditing) &&
		    Backend->IsTextComposing(Event.Target->Identity))
		{
			auto Cancel = Event.Input;
			Cancel.Type = EEventType::TextEditing;
			Cancel.Text.clear();
			FTextEditResult Ignored;
			bResult = Backend->EditText(Event.Target->Identity, Cancel, Ignored, Error);
		}

		if (bResult)
		{
			try
			{
				bResult = CommitNumber(LostFocus, false, Error);
				if (bResult && !Event.bDefaultPrevented && Backend)
				{
					bAttemptedControlAction = true;
					bResult = PerformControlAction(Event, bControlHandled, Error);
					if (bResult && !bControlHandled && Backend)
					{
						bResult = TryOpenContextMenuFromInput(Event, bControlHandled, Error);
					}
					if (bResult && !bControlHandled && Backend && Input.Type == EEventType::KeyDown)
					{
						bResult = TryExecuteModalKeyAction(Input, bControlHandled, Error);
					}
					if (bResult && !bControlHandled && Backend && Input.Type == EEventType::KeyDown)
					{
						bResult = TryExecuteShortcut(Input, bControlHandled, Error);
					}
				}
			}
			catch (const std::exception& Exception)
			{
				Error = std::string("gui.callback_exception: ") + Exception.what();
				bResult = false;
			}
			catch (...)
			{
				Error = "gui.callback_exception";
				bResult = false;
			}
		}
		if (Input.Type == EEventType::PointerCancelled ||
		    (Input.Type == EEventType::PointerUp &&
		        (Input.Button == 1 || Input.PointerKind == Platform::EPointerKind::Touch)))
		{
			if (const auto Press = ControlPresses.find(Pointer); Press != ControlPresses.end())
			{
				const auto Widget = bAttemptedControlAction ? nullptr : Press->second.Widget.lock();
				ControlPresses.erase(Press);
				Captures.erase(Pointer);
				if (Widget && Widget->Identity == TextFocus)
				{
					// A skipped default action still has to end the native selection drag.
					auto Cancel = Event.Input;
					Cancel.Type = EEventType::PointerCancelled;
					std::string Failure;
					if (!CancelTextPress(Widget->Identity, Cancel, Failure) && bResult)
					{
						Error = std::move(Failure);
						bResult = false;
					}
				}
			}
			if (ScrollGestures.erase(Pointer))
			{
				Captures.erase(Pointer);
			}
		}
		if (Input.Type == EEventType::KeyUp && ControlKey == Input.Key && ControlKeyboardDevice == Input.DeviceId)
		{
			ActiveControl.reset();
			ControlKey = Platform::EKey::Unknown;
		}
		Result.bDefaultPrevented = Event.bDefaultPrevented;
		Result.bPropagationStopped = Event.bPropagationStopped;
		Result.bHandled = bControlHandled || Event.bDefaultPrevented || Event.bPropagationStopped;
		if (!Event.bDefaultPrevented && (Input.Type == EEventType::CloseRequested || Input.Type == EEventType::Quit))
		{
			Focus.reset();
			CancelControlPress();
			Captures.clear();
			Hovered.clear();
			DropHovered.reset();
			MousePositions.clear();
			LastMouse.reset();
			MouseHit.reset();
			bMouseInside = false;
			Pressed.clear();
		}
		if (Input.Type == EEventType::PointerCancelled)
		{
			Captures.erase(Pointer);
		}
		CleanInputState();
		if (!bResult)
		{
			std::string Ignored;
			RefreshInputServices(Ignored);
			return false;
		}
		return RefreshInputServices(Error);
	}

	bool FContext::CapturePointer(std::uint64_t PointerId, std::shared_ptr<FWidget> Value, std::string& Error)
	{
		return CapturePointer({Platform::EInputDeviceKind::Mouse, 0, PointerId}, std::move(Value), Error);
	}

	bool FContext::ReleasePointer(std::uint64_t PointerId, std::string& Error)
	{
		return ReleasePointer({Platform::EInputDeviceKind::Mouse, 0, PointerId}, Error);
	}

	bool FContext::CapturePointer(const FPointerIdentity& Pointer, std::shared_ptr<FWidget> Value, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (!Eligible(Value, true, false))
		{
			Error = "gui.invalid_capture_target";
			return false;
		}
		if (Pointer.Kind != Platform::EInputDeviceKind::Mouse && Pointer.Kind != Platform::EInputDeviceKind::Touch)
		{
			Error = "gui.invalid_pointer_identity";
			return false;
		}
		const auto Previous = Captures.find(Pointer);
		const auto Saved = Previous == Captures.end() ? std::weak_ptr<FWidget>{} : Previous->second;
		Captures[Pointer] = Value;
		if (!RefreshPointerServices(Error))
		{
			if (Saved.expired())
			{
				Captures.erase(Pointer);
			}
			else
			{
				Captures[Pointer] = Saved;
			}
			std::string Ignored;
			RefreshPointerServices(Ignored);
			return false;
		}
		return true;
	}

	bool FContext::ReleasePointer(const FPointerIdentity& Pointer, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (Pointer.Kind != Platform::EInputDeviceKind::Mouse && Pointer.Kind != Platform::EInputDeviceKind::Touch)
		{
			Error = "gui.invalid_pointer_identity";
			return false;
		}
		Captures.erase(Pointer);
		return RefreshPointerServices(Error);
	}

	bool FContext::IsEffectivelyEnabled(const std::shared_ptr<FWidget>& Value) const
	{
		const auto KeepAlive = weak_from_this().lock();
		return Thread == std::this_thread::get_id() && Eligible(Value, false, false);
	}

	std::shared_ptr<FWidget> FContext::HitTest(double X, double Y) const
	{
		if (!FRect{0, 0, Viewport.PixelWidth / Viewport.DisplayScale, Viewport.PixelHeight / Viewport.DisplayScale}
		        .Contains(X, Y))
		{
			return {};
		}
		std::string Error;
		for (auto It = LayoutNodes.rbegin(); It != LayoutNodes.rend(); ++It)
		{
			const auto Node = It->lock();
			if (!Node || Node->Context.lock().get() != this || !Node->bHasLayout)
			{
				continue;
			}
			const auto Contains = Backend->Contains(Node->Identity, X, Y);
			if (!Contains.value_or(Node->Layout.Border.Contains(X, Y)))
			{
				continue;
			}
			bool bHittable = true;
			for (auto Ancestor = Node; Ancestor; Ancestor = Ancestor->Parent.lock())
			{
				if ((IsFloatingControl(Ancestor->Control.Kind) && !Ancestor->Control.bOpen) ||
				    Ancestor->Control.Kind == EControlKind::ToolTip)
				{
					bHittable = false;
					break;
				}
				FPropertyValue Hit, Visible;
				if (!Ancestor->Get(EProperty::HitTest, Hit, Error) ||
				    !Ancestor->Get(EProperty::Visibility, Visible, Error))
				{
					return {};
				}
				const auto Mode = std::get<EHitTestMode>(Hit);
				if (!Ancestor->bContentVisible || std::get<EVisibility>(Visible) != EVisibility::Visible || Mode == EHitTestMode::None ||
				    (Ancestor != Node && Mode == EHitTestMode::SelfOnly) ||
				    (Ancestor == Node && Mode == EHitTestMode::ChildrenOnly))
				{
					bHittable = false;
					break;
				}
			}
			// Disabled elements occlude elements behind them, but receive no input.
			if (bHittable)
			{
				return Node;
			}
		}
		return {};
	}

	void FContext::CleanInputState()
	{
		for (auto It = ScrollGestures.begin(); It != ScrollGestures.end();)
		{
			if (!Eligible(It->second.Widget.lock(), true, false))
			{
				It = ScrollGestures.erase(It);
			}
			else
			{
				++It;
			}
		}
		if (!Eligible(ActiveControl.lock(), false, true) || ActiveControl.lock() != Focus.lock())
		{
			ActiveControl.reset();
			ControlKey = Platform::EKey::Unknown;
		}
		for (auto It = ControlPresses.begin(); It != ControlPresses.end();)
		{
			if (!Eligible(It->second.Widget.lock(), true, false) || !Captures.count(It->first) ||
			    Captures.at(It->first).lock() != It->second.Widget.lock())
			{
				Captures.erase(It->first);
				It = ControlPresses.erase(It);
			}
			else
			{
				++It;
			}
		}
		if (!Eligible(Focus.lock(), false, true))
		{
			Focus.reset();
		}
		for (auto It = Hovered.begin(); It != Hovered.end();)
		{
			if (!Eligible(It->second.lock(), true, false))
			{
				It = Hovered.erase(It);
			}
			else
			{
				++It;
			}
		}
		for (auto It = Pressed.begin(); It != Pressed.end();)
		{
			if (!Eligible(It->second.lock(), true, false))
			{
				It = Pressed.erase(It);
			}
			else
			{
				++It;
			}
		}
		for (auto It = Captures.begin(); It != Captures.end();)
		{
			if (!Eligible(It->second.lock(), true, false))
			{
				It = Captures.erase(It);
			}
			else
			{
				++It;
			}
		}
	}

	void FContext::RefreshHover()
	{
		if (!bMouseInside)
		{
			MouseHit.reset();
			return;
		}
		for (const auto& Position : MousePositions)
		{
			auto Hit = HitTest(Position.second.first * WindowScaleX / Viewport.DisplayScale,
			    Position.second.second * WindowScaleY / Viewport.DisplayScale);
			if (LastMouse && Position.first == *LastMouse)
			{
				MouseHit = Hit;
			}
			if (!Eligible(Hit, true, false))
			{
				Hit.reset();
			}
			const auto Previous = Hovered.find(Position.first);
			if ((Previous == Hovered.end() ? nullptr : Previous->second.lock()) == Hit)
			{
				continue;
			}
			if (Hit)
			{
				Hovered[Position.first] = Hit;
			}
			else
			{
				Hovered.erase(Position.first);
			}
			// Preserve the completed frame; styles and tooltip state refresh on the next update.
			bNextFrameDirty = true;
		}
	}

	bool FContext::Dispatch(FEvent& Event, std::string& Error)
	{
		struct FRouteEntry
		{
			std::shared_ptr<FWidget> Widget;
			std::vector<std::shared_ptr<FEventConnection>> Listeners;
		};
		std::vector<FRouteEntry> Route;
		for (auto Node = Event.Target; Node; Node = Node->Parent.lock())
		{
			Route.push_back({Node, Node->Listeners});
		}
		const auto Invoke = [&](FRouteEntry& Entry, bool bCapture, EEventPhase Phase)
		{
			if (!Eligible(Entry.Widget, false, false))
			{
				return;
			}
			Event.CurrentTarget = Entry.Widget;
			Event.Phase = Phase;
			for (const auto& Connection : Entry.Listeners)
			{
				if (Event.bImmediateStopped || !Eligible(Entry.Widget, false, false))
				{
					break;
				}
				if (Connection->bActive && Connection->Type == Event.Input.Type && Connection->bCapture == bCapture)
				{
					auto Callback = Connection->Callback;
					Callback(Event);
				}
			}
		};
		try
		{
			for (std::size_t Index = Route.size(); Index > 1 && !Event.bPropagationStopped; --Index)
			{
				Invoke(Route[Index - 1], true, EEventPhase::Capture);
			}
			if (!Route.empty() && !Event.bPropagationStopped)
			{
				Invoke(Route[0], true, EEventPhase::Target);
				if (!Event.bImmediateStopped)
				{
					Invoke(Route[0], false, EEventPhase::Target);
				}
			}
			for (std::size_t Index = 1; Index < Route.size() && !Event.bPropagationStopped; ++Index)
			{
				Invoke(Route[Index], false, EEventPhase::Bubble);
			}
			return true;
		}
		catch (const std::exception& Exception)
		{
			Error = std::string("gui.event_exception: ") + Exception.what();
		}
		catch (...)
		{
			Error = "gui.event_exception";
		}
		return false;
	}
