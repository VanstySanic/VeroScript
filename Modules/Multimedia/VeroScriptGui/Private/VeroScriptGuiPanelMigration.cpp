// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiPanelMigration.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace VeroScript::Gui
{
	FCrossWindowPanelMigrator::FCrossWindowPanelMigrator() : OwnerThread(std::this_thread::get_id())
	{
	}

	bool FCrossWindowPanelMigrator::CheckThread(std::string& Error) const
	{
		if (OwnerThread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread";
			return false;
		}
		Error.clear();
		return true;
	}

	bool FCrossWindowPanelMigrator::RegisterWindow(FPanelMigrationTarget Target, std::string& Error)
	{
		if (!CheckThread(Error))
		{
			return false;
		}
		if (!Target.WindowId || !Target.AcceptPanel || !Target.DetachPanel)
		{
			Error = "gui.invalid_migration_target";
			return false;
		}
		const auto Context = Target.Context.lock();
		if (!Context || !Context->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		Targets[Target.WindowId] = std::move(Target);
		Error.clear();
		return true;
	}

	void FCrossWindowPanelMigrator::UnregisterWindow(std::uint64_t WindowId)
	{
		if (OwnerThread != std::this_thread::get_id())
		{
			return;
		}
		Targets.erase(WindowId);
		if (bDragActive && (ActiveDrag.SourceWindowId == WindowId || ActiveDrag.TargetWindowId == WindowId))
		{
			CancelPointerDrag();
		}
	}

	bool FCrossWindowPanelMigrator::MigratePanel(const FPanelMigrationRequest& Request, std::string& Error)
	{
		if (!CheckThread(Error))
		{
			return false;
		}
		if (Request.PanelKey.empty() || !Request.SourceWindowId || !Request.TargetWindowId ||
		    Request.SourceWindowId == Request.TargetWindowId || !Request.PanelWidget ||
		    Request.PanelWidget->IsDisposed())
		{
			Error = "gui.invalid_panel_migration";
			return false;
		}
		const auto SourceIt = Targets.find(Request.SourceWindowId);
		const auto TargetIt = Targets.find(Request.TargetWindowId);
		if (SourceIt == Targets.end() || TargetIt == Targets.end())
		{
			Error = "gui.migration_window_not_found";
			return false;
		}
		const auto SourceContext = SourceIt->second.Context.lock();
		const auto TargetContext = TargetIt->second.Context.lock();
		if (!SourceContext || !SourceContext->IsOpen() || !TargetContext || !TargetContext->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		// Step 1: Validate target can accept before mutating source.
		if (TargetIt->second.CanAccept && !TargetIt->second.CanAccept(Request, Error))
		{
			if (Error.empty())
			{
				Error = "gui.migration_target_rejected";
			}
			return false;
		}
		// Step 2: Detach from source.
		if (!SourceIt->second.DetachPanel(Request.PanelKey, Error))
		{
			if (Error.empty())
			{
				Error = "gui.migration_detach_failed";
			}
			return false;
		}
		// Step 3: Attach to target; on failure roll back to source so the panel is never lost.
		if (!TargetIt->second.AcceptPanel(Request, Error))
		{
			if (Error.empty())
			{
				Error = "gui.migration_accept_failed";
			}
			std::string RollbackError;
			if (SourceIt->second.RestorePanel)
			{
				SourceIt->second.RestorePanel(Request, RollbackError);
			}
			else
			{
				SourceIt->second.AcceptPanel(Request, RollbackError);
			}
			return false;
		}
		SourceContext->RequestFrame();
		TargetContext->RequestFrame();
		Error.clear();
		return true;
	}

	bool FCrossWindowPanelMigrator::BeginPointerDrag(std::uint64_t SourceWindowId, std::string PanelKey,
	    std::shared_ptr<FWidget> PanelWidget, std::string SerializedState, std::string& Error)
	{
		if (!CheckThread(Error))
		{
			return false;
		}
		if (bDragActive)
		{
			Error = "gui.migration_drag_already_active";
			return false;
		}
		if (PanelKey.empty() || !SourceWindowId || !PanelWidget || PanelWidget->IsDisposed())
		{
			Error = "gui.invalid_panel_migration";
			return false;
		}
		const auto SourceIt = Targets.find(SourceWindowId);
		if (SourceIt == Targets.end())
		{
			Error = "gui.migration_window_not_found";
			return false;
		}
		const auto SourceContext = SourceIt->second.Context.lock();
		if (!SourceContext || !SourceContext->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		ActiveDrag = {};
		ActiveDrag.SourceWindowId = SourceWindowId;
		ActiveDrag.PanelKey = std::move(PanelKey);
		ActiveDrag.PanelWidget = std::move(PanelWidget);
		ActiveDrag.SerializedState = std::move(SerializedState);
		bDragActive = true;
		bActiveDragCanDrop = false;
		LastTargetLocalX = 0.0;
		LastTargetLocalY = 0.0;
		Error.clear();
		return true;
	}

	bool FCrossWindowPanelMigrator::UpdatePointerDrag(std::uint64_t HoveredWindowId, double TargetLocalX,
	    double TargetLocalY, std::string TargetRegion, bool& bOutCanDrop, std::string& Error)
	{
		bOutCanDrop = false;
		if (!CheckThread(Error))
		{
			return false;
		}
		if (!bDragActive)
		{
			Error = "gui.migration_drag_not_active";
			return false;
		}
		ActiveDrag.TargetWindowId = HoveredWindowId;
		ActiveDrag.TargetRegion = TargetRegion.empty() ? "center" : std::move(TargetRegion);
		LastTargetLocalX = TargetLocalX;
		LastTargetLocalY = TargetLocalY;
		if (!HoveredWindowId || HoveredWindowId == ActiveDrag.SourceWindowId)
		{
			bActiveDragCanDrop = false;
			bOutCanDrop = false;
			Error.clear();
			return true;
		}
		const auto TargetIt = Targets.find(HoveredWindowId);
		if (TargetIt == Targets.end())
		{
			bActiveDragCanDrop = false;
			bOutCanDrop = false;
			Error.clear();
			return true;
		}
		const auto TargetContext = TargetIt->second.Context.lock();
		if (!TargetContext || !TargetContext->IsOpen())
		{
			bActiveDragCanDrop = false;
			bOutCanDrop = false;
			Error.clear();
			return true;
		}
		std::string RejectReason;
		bActiveDragCanDrop = !TargetIt->second.CanAccept || TargetIt->second.CanAccept(ActiveDrag, RejectReason);
		bOutCanDrop = bActiveDragCanDrop;
		Error.clear();
		return true;
	}

	bool FCrossWindowPanelMigrator::HitTestWindowAtScreenPoint(double ScreenX, double ScreenY,
	    std::uint64_t& OutWindowId, double& OutLocalX, double& OutLocalY) const
	{
		OutWindowId = 0;
		OutLocalX = 0.0;
		OutLocalY = 0.0;
#if defined(_WIN32)
		const POINT ScreenPt{static_cast<LONG>(ScreenX), static_cast<LONG>(ScreenY)};
		if (HWND HitHwnd = ::WindowFromPoint(ScreenPt))
		{
			HWND RootHwnd = ::GetAncestor(HitHwnd, GA_ROOT);
			for (const auto& [Id, Target] : Targets)
			{
				if (Target.NativeWindowHandle != 0 &&
				    reinterpret_cast<HWND>(Target.NativeWindowHandle) == RootHwnd)
				{
					POINT ClientPt = ScreenPt;
					if (::ScreenToClient(RootHwnd, &ClientPt))
					{
						OutWindowId = Id;
						OutLocalX = static_cast<double>(ClientPt.x);
						OutLocalY = static_cast<double>(ClientPt.y);
						return true;
					}
				}
			}
		}
#endif
		// Fallback to registered screen bounds (for offscreen/test windows without Win32 HWNDs).
		for (const auto& [Id, Target] : Targets)
		{
			if (Target.ScreenBounds.Width > 0.0 && Target.ScreenBounds.Height > 0.0 &&
			    Target.ScreenBounds.Contains(ScreenX, ScreenY))
			{
				OutWindowId = Id;
				OutLocalX = ScreenX - Target.ScreenBounds.X;
				OutLocalY = ScreenY - Target.ScreenBounds.Y;
				return true;
			}
		}
		return false;
	}

	bool FCrossWindowPanelMigrator::UpdatePointerDragAtScreenPoint(double ScreenX, double ScreenY,
	    std::string TargetRegion, std::uint64_t& OutTargetWindowId, double& OutLocalX, double& OutLocalY,
	    bool& bOutCanDrop, std::string& Error)
	{
		OutTargetWindowId = 0;
		OutLocalX = 0.0;
		OutLocalY = 0.0;
		bOutCanDrop = false;
		if (!CheckThread(Error))
		{
			return false;
		}
		HitTestWindowAtScreenPoint(ScreenX, ScreenY, OutTargetWindowId, OutLocalX, OutLocalY);
		return UpdatePointerDrag(OutTargetWindowId, OutLocalX, OutLocalY, std::move(TargetRegion), bOutCanDrop, Error);
	}

	bool FCrossWindowPanelMigrator::CompletePointerDrag(std::string& Error)
	{
		if (!CheckThread(Error))
		{
			return false;
		}
		if (!bDragActive)
		{
			Error = "gui.migration_drag_not_active";
			return false;
		}
		const auto Request = ActiveDrag;
		const bool bCanDrop = bActiveDragCanDrop;
		CancelPointerDrag();
		if (!bCanDrop || !Request.TargetWindowId || Request.TargetWindowId == Request.SourceWindowId)
		{
			Error.clear();
			return true;
		}
		return MigratePanel(Request, Error);
	}

	void FCrossWindowPanelMigrator::CancelPointerDrag()
	{
		bDragActive = false;
		bActiveDragCanDrop = false;
		ActiveDrag = {};
		LastTargetLocalX = 0.0;
		LastTargetLocalY = 0.0;
	}

	bool FCrossWindowPanelMigrator::IsPointerDragActive() const noexcept
	{
		return bDragActive;
	}

	std::uint64_t FCrossWindowPanelMigrator::GetHoveredTargetWindowId() const noexcept
	{
		return bDragActive ? ActiveDrag.TargetWindowId : 0;
	}
} // namespace VeroScript::Gui
