// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiDragDrop.h"
#include <algorithm>

namespace VeroScript::Gui
{
	bool MoveItemByKey(std::vector<std::string>& Keys, const std::string& ItemKey, std::int64_t TargetIndex)
	{
		if (Keys.empty() || ItemKey.empty())
		{
			return false;
		}
		const auto Found = std::find(Keys.begin(), Keys.end(), ItemKey);
		if (Found == Keys.end())
		{
			return false;
		}
		const auto FromIndex = static_cast<std::int64_t>(std::distance(Keys.begin(), Found));
		const auto MaxIndex = static_cast<std::int64_t>(Keys.size() - 1);
		const auto Clamped = std::clamp<std::int64_t>(TargetIndex, 0, MaxIndex);
		if (FromIndex == Clamped)
		{
			return false;
		}
		std::string Item = std::move(*Found);
		Keys.erase(Found);
		Keys.insert(Keys.begin() + static_cast<std::ptrdiff_t>(Clamped), std::move(Item));
		return true;
	}

	FInWindowDragDropSession::~FInWindowDragDropSession()
	{
		if (IsActive())
		{
			Cancel();
		}
	}

	bool FInWindowDragDropSession::IsActive() const noexcept
	{
		return State.Phase == EDragDropPhase::Active;
	}

	const FDragDropState& FInWindowDragDropSession::GetState() const noexcept
	{
		return State;
	}

	void FInWindowDragDropSession::ClearVisualFeedback()
	{
		std::string Ignored;
		if (const auto Source = State.Payload.SourceWidget.lock(); Source && !Source->IsDisposed())
		{
			Source->SetClass("gui-dragging", false, Ignored);
			Source->SetClass("gui-keyboard-reordering", false, Ignored);
		}
		if (const auto Target = State.HoveredTarget.lock(); Target && !Target->IsDisposed())
		{
			Target->SetClass("gui-drop-target", false, Ignored);
			Target->SetClass("gui-drop-accepted", false, Ignored);
			Target->SetClass("gui-drop-rejected", false, Ignored);
		}
	}

	void FInWindowDragDropSession::ApplyTargetVisualFeedback(const std::shared_ptr<FWidget>& Target, bool bAccepted)
	{
		std::string Ignored;
		if (const auto Prev = State.HoveredTarget.lock(); Prev && Prev != Target && !Prev->IsDisposed())
		{
			Prev->SetClass("gui-drop-target", false, Ignored);
			Prev->SetClass("gui-drop-accepted", false, Ignored);
			Prev->SetClass("gui-drop-rejected", false, Ignored);
		}
		State.HoveredTarget = Target;
		if (Target && !Target->IsDisposed())
		{
			Target->SetClass("gui-drop-target", true, Ignored);
			Target->SetClass("gui-drop-accepted", bAccepted, Ignored);
			Target->SetClass("gui-drop-rejected", !bAccepted, Ignored);
		}
	}

	void FInWindowDragDropSession::NotifyStateChanged()
	{
		if (Callbacks.OnStateChanged)
		{
			Callbacks.OnStateChanged(State);
		}
	}

	bool FInWindowDragDropSession::BeginPointerDrag(const std::shared_ptr<FContext>& Context, FDragDropPayload Payload,
	    const FPointerIdentity& Pointer, double StartX, double StartY, FDragDropCallbacks InCallbacks,
	    std::string& Error)
	{
		Error.clear();
		if (!Context || !Context->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		if (IsActive())
		{
			Error = "gui.drag_already_active";
			return false;
		}
		if (Payload.ItemKey.empty())
		{
			Error = "gui.invalid_drag_payload";
			return false;
		}
		if (!Payload.SourceWindowId)
		{
			Payload.SourceWindowId = Context->GetWindowId();
		}
		if (const auto Source = Payload.SourceWidget.lock(); Source && !Source->IsDisposed())
		{
			std::string Ignored;
			Context->CapturePointer(Pointer, Source, Ignored);
			Source->SetClass("gui-dragging", true, Ignored);
			CapturedPointer = Pointer;
		}
		BoundContext = Context;
		Callbacks = std::move(InCallbacks);
		State = {};
		State.Phase = EDragDropPhase::Active;
		State.InputKind = EDragDropInputKind::Pointer;
		State.Payload = std::move(Payload);
		State.PointerX = StartX;
		State.PointerY = StartY;
		State.Effect = EDragDropEffect::None;
		NotifyStateChanged();
		return true;
	}

	bool FInWindowDragDropSession::UpdatePointerDrag(double X, double Y, const std::shared_ptr<FWidget>& Target,
	    std::string TargetKey, std::int64_t TargetIndex, std::string& Error)
	{
		Error.clear();
		if (!IsActive() || State.InputKind != EDragDropInputKind::Pointer)
		{
			Error = "gui.drag_not_active";
			return false;
		}
		const auto Context = BoundContext.lock();
		if (!Context || !Context->IsOpen())
		{
			Cancel();
			Error = "gui.context_closed";
			return false;
		}
		State.PointerX = X;
		State.PointerY = Y;
		State.TargetKey = std::move(TargetKey);
		State.TargetIndex = TargetIndex;
		EDragDropEffect Effect = State.Payload.AllowedEffects;
		bool bAccepted = Target != nullptr || TargetIndex >= 0;
		if (Callbacks.CanDrop)
		{
			bAccepted = Callbacks.CanDrop(State.Payload, Target, TargetIndex, Effect);
		}
		if (!bAccepted)
		{
			Effect = EDragDropEffect::None;
		}
		State.bAccepted = bAccepted;
		State.Effect = Effect;
		ApplyTargetVisualFeedback(Target, bAccepted);
		NotifyStateChanged();
		return true;
	}

	bool FInWindowDragDropSession::BeginKeyboardReorder(const std::shared_ptr<FContext>& Context,
	    FDragDropPayload Payload, std::int64_t CurrentIndex, std::int64_t ItemCount, FDragDropCallbacks InCallbacks,
	    std::string& Error)
	{
		Error.clear();
		if (!Context || !Context->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		if (IsActive())
		{
			Error = "gui.drag_already_active";
			return false;
		}
		if (Payload.ItemKey.empty() || ItemCount <= 0 || CurrentIndex < 0 || CurrentIndex >= ItemCount)
		{
			Error = "gui.invalid_reorder_state";
			return false;
		}
		if (!Payload.SourceWindowId)
		{
			Payload.SourceWindowId = Context->GetWindowId();
		}
		if (const auto Source = Payload.SourceWidget.lock(); Source && !Source->IsDisposed())
		{
			std::string Ignored;
			Source->SetClass("gui-keyboard-reordering", true, Ignored);
		}
		BoundContext = Context;
		Callbacks = std::move(InCallbacks);
		State = {};
		State.Phase = EDragDropPhase::Active;
		State.InputKind = EDragDropInputKind::Keyboard;
		State.Payload = std::move(Payload);
		State.InitialIndex = CurrentIndex;
		State.TargetIndex = CurrentIndex;
		State.ItemCount = ItemCount;
		State.bAccepted = true;
		State.Effect = EDragDropEffect::Move;
		NotifyStateChanged();
		return true;
	}

	bool FInWindowDragDropSession::HandleKey(Platform::EKey Key, bool& bHandled, std::string& Error)
	{
		Error.clear();
		bHandled = false;
		if (!IsActive())
		{
			return true;
		}
		if (Key == Platform::EKey::Escape)
		{
			Cancel();
			bHandled = true;
			return true;
		}
		if (State.InputKind != EDragDropInputKind::Keyboard)
		{
			return true;
		}
		if (Key == Platform::EKey::Up || Key == Platform::EKey::Left)
		{
			if (State.TargetIndex > 0)
			{
				--State.TargetIndex;
				EDragDropEffect Effect = EDragDropEffect::Move;
				State.bAccepted = !Callbacks.CanDrop ||
				    Callbacks.CanDrop(State.Payload, State.HoveredTarget.lock(), State.TargetIndex, Effect);
				State.Effect = State.bAccepted ? Effect : EDragDropEffect::None;
				NotifyStateChanged();
			}
			bHandled = true;
			return true;
		}
		if (Key == Platform::EKey::Down || Key == Platform::EKey::Right)
		{
			if (State.TargetIndex + 1 < State.ItemCount)
			{
				++State.TargetIndex;
				EDragDropEffect Effect = EDragDropEffect::Move;
				State.bAccepted = !Callbacks.CanDrop ||
				    Callbacks.CanDrop(State.Payload, State.HoveredTarget.lock(), State.TargetIndex, Effect);
				State.Effect = State.bAccepted ? Effect : EDragDropEffect::None;
				NotifyStateChanged();
			}
			bHandled = true;
			return true;
		}
		if (Key == Platform::EKey::Home)
		{
			State.TargetIndex = 0;
			NotifyStateChanged();
			bHandled = true;
			return true;
		}
		if (Key == Platform::EKey::End && State.ItemCount > 0)
		{
			State.TargetIndex = State.ItemCount - 1;
			NotifyStateChanged();
			bHandled = true;
			return true;
		}
		if (Key == Platform::EKey::Enter || Key == Platform::EKey::Space)
		{
			bHandled = true;
			return CompleteDrop(Error);
		}
		return true;
	}

	bool FInWindowDragDropSession::CompleteDrop(std::string& Error)
	{
		Error.clear();
		if (!IsActive())
		{
			Error = "gui.drag_not_active";
			return false;
		}
		const auto Context = BoundContext.lock();
		if (!Context || !Context->IsOpen())
		{
			Cancel();
			Error = "gui.context_closed";
			return false;
		}
		if (!State.bAccepted || State.Effect == EDragDropEffect::None)
		{
			Cancel();
			return true;
		}
		const auto Target = State.HoveredTarget.lock();
		const auto Payload = State.Payload;
		const auto TargetIndex = State.TargetIndex;
		const auto Effect = State.Effect;
		auto OnDrop = Callbacks.OnDrop;
		ClearVisualFeedback();
		if (CapturedPointer)
		{
			std::string Ignored;
			Context->ReleasePointer(*CapturedPointer, Ignored);
			CapturedPointer.reset();
		}
		State.Phase = EDragDropPhase::Dropped;
		NotifyStateChanged();
		if (OnDrop && !OnDrop(Payload, Target, TargetIndex, Effect, Error))
		{
			if (Error.empty())
			{
				Error = "gui.drop_failed";
			}
			return false;
		}
		return true;
	}

	void FInWindowDragDropSession::Cancel()
	{
		if (!IsActive())
		{
			return;
		}
		const auto Payload = State.Payload;
		auto OnCancelled = Callbacks.OnCancelled;
		ClearVisualFeedback();
		if (CapturedPointer)
		{
			if (const auto Context = BoundContext.lock(); Context && Context->IsOpen())
			{
				std::string Ignored;
				Context->ReleasePointer(*CapturedPointer, Ignored);
			}
			CapturedPointer.reset();
		}
		State.Phase = EDragDropPhase::Cancelled;
		State.bAccepted = false;
		State.Effect = EDragDropEffect::None;
		NotifyStateChanged();
		if (OnCancelled)
		{
			OnCancelled(Payload);
		}
	}
} // namespace VeroScript::Gui
