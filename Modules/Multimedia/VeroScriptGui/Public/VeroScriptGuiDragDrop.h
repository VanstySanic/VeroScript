// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiContext.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace VeroScript::Gui
{
	enum class EDragDropEffect : std::uint8_t
	{
		None,
		Move,
		Copy
	};

	enum class EDragDropPhase : std::uint8_t
	{
		Idle,
		Active,
		Dropped,
		Cancelled
	};

	enum class EDragDropInputKind : std::uint8_t
	{
		Pointer,
		Keyboard
	};

	struct FDragDropPayload
	{
		std::string ItemKey;
		std::string MimeType;
		std::string Data;
		std::uint64_t SourceWindowId = 0;
		std::weak_ptr<FWidget> SourceWidget;
		EDragDropEffect AllowedEffects = EDragDropEffect::Move;
	};

	struct FDragDropState
	{
		EDragDropPhase Phase = EDragDropPhase::Idle;
		EDragDropInputKind InputKind = EDragDropInputKind::Pointer;
		FDragDropPayload Payload;
		std::weak_ptr<FWidget> HoveredTarget;
		std::string TargetKey;
		std::int64_t TargetIndex = -1;
		std::int64_t InitialIndex = -1;
		std::int64_t ItemCount = 0;
		double PointerX = 0.0;
		double PointerY = 0.0;
		bool bAccepted = false;
		EDragDropEffect Effect = EDragDropEffect::None;
	};

	struct FDragDropCallbacks
	{
		std::function<bool(const FDragDropPayload& Payload, const std::shared_ptr<FWidget>& Target,
		                   std::int64_t TargetIndex, EDragDropEffect& OutEffect)>
			CanDrop;
		std::function<bool(const FDragDropPayload& Payload, const std::shared_ptr<FWidget>& Target,
		                   std::int64_t TargetIndex, EDragDropEffect Effect, std::string& Error)>
			OnDrop;
		std::function<void(const FDragDropState& State)> OnStateChanged;
		std::function<void(const FDragDropPayload& Payload)> OnCancelled;
	};

	/** Stable-key item reorder helper shared by pointer and keyboard drag-and-drop (GUI-22). */
	bool MoveItemByKey(std::vector<std::string>& Keys, const std::string& ItemKey, std::int64_t TargetIndex);

	/** Owner-thread in-window pointer and keyboard drag-and-drop / reorder controller (GUI-22). */
	class FInWindowDragDropSession final
	{
	public:
		FInWindowDragDropSession() = default;
		~FInWindowDragDropSession();
		FInWindowDragDropSession(const FInWindowDragDropSession&) = delete;
		FInWindowDragDropSession& operator=(const FInWindowDragDropSession&) = delete;

		bool IsActive() const noexcept;
		const FDragDropState& GetState() const noexcept;

		bool BeginPointerDrag(const std::shared_ptr<FContext>& Context, FDragDropPayload Payload,
		                      const FPointerIdentity& Pointer, double StartX, double StartY,
		                      FDragDropCallbacks Callbacks, std::string& Error);
		bool UpdatePointerDrag(double X, double Y, const std::shared_ptr<FWidget>& Target, std::string TargetKey,
		                       std::int64_t TargetIndex, std::string& Error);
		bool BeginKeyboardReorder(const std::shared_ptr<FContext>& Context, FDragDropPayload Payload,
		                          std::int64_t CurrentIndex, std::int64_t ItemCount, FDragDropCallbacks Callbacks,
		                          std::string& Error);
		bool HandleKey(Platform::EKey Key, bool& bHandled, std::string& Error);
		bool CompleteDrop(std::string& Error);
		void Cancel();

	private:
		void ClearVisualFeedback();
		void ApplyTargetVisualFeedback(const std::shared_ptr<FWidget>& Target, bool bAccepted);
		void NotifyStateChanged();

		std::weak_ptr<FContext> BoundContext;
		std::optional<FPointerIdentity> CapturedPointer;
		FDragDropState State;
		FDragDropCallbacks Callbacks;
	};
} // namespace VeroScript::Gui
