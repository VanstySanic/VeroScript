// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiEvent.h"
#include "VeroScriptGuiContext.h"

namespace VeroScript::Gui
{
	void FEvent::StopPropagation() noexcept
	{
		bPropagationStopped = true;
	}

	void FEvent::StopImmediatePropagation() noexcept
	{
		bPropagationStopped = true;
		bImmediateStopped = true;
	}

	void FEvent::PreventDefault() noexcept
	{
		bDefaultPrevented = true;
	}

	FSubscription::FSubscription(std::weak_ptr<FEventConnection> InConnection) : Connection(std::move(InConnection))
	{
	}

	bool FSubscription::Disconnect(std::string& Error)
	{
		Error.clear();
		auto Value = Connection.lock();
		if (!Value)
		{
			return true;
		}
		if (Value->Thread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread: disconnect on the GUI owner thread";
			return false;
		}
		if (const auto Widget = Value->Widget.lock())
		{
			if (const auto Context = Widget->Context.lock(); Context && Context->bValidatingCandidate)
			{
				Error = "gui.reentrant_operation: the mounted context is read-only during candidate validation";
				return false;
			}
		}
		Value->bActive = false;
		Value->Callback = {};
		return true;
	}

	bool FSubscription::IsConnected() const noexcept
	{
		const auto Value = Connection.lock();
		return Value && Value->Thread == std::this_thread::get_id() && Value->bActive;
	}
} // namespace VeroScript::Gui
