// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiApplication.h"
#include "VeroScriptGuiDragDrop.h"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>

namespace VeroScript::Gui
{
	struct FPanelMigrationRequest
	{
		std::string PanelKey;
		std::uint64_t SourceWindowId = 0;
		std::uint64_t TargetWindowId = 0;
		std::string TargetRegion = "center";
		std::shared_ptr<FWidget> PanelWidget;
		std::string SerializedState;
	};

	struct FPanelMigrationTarget
	{
		std::uint64_t WindowId = 0;
		std::weak_ptr<FContext> Context;
		// Optional native window handle (e.g. Win32 HWND cast to uintptr_t) for screen-space pointer-drag hit testing.
		std::uintptr_t NativeWindowHandle = 0;
		// Optional screen-space rectangle fallback for headless/test multi-window pointer-drag hit testing.
		FRect ScreenBounds;
		std::function<bool(const FPanelMigrationRequest& Request, std::string& Error)> CanAccept;
		std::function<bool(const FPanelMigrationRequest& Request, std::string& Error)> AcceptPanel;
		std::function<bool(const std::string& PanelKey, std::string& Error)> DetachPanel;
		std::function<bool(const FPanelMigrationRequest& Request, std::string& Error)> RestorePanel;
	};

	/** Same-app, same-owner-thread cross-window panel migration coordinator (GUI-23).
	 * Supports both command-driven migration and Win64 pointer-drag migration across 2+ windows. */
	class FCrossWindowPanelMigrator final
	{
	public:
		FCrossWindowPanelMigrator();
		~FCrossWindowPanelMigrator() = default;
		FCrossWindowPanelMigrator(const FCrossWindowPanelMigrator&) = delete;
		FCrossWindowPanelMigrator& operator=(const FCrossWindowPanelMigrator&) = delete;

		bool RegisterWindow(FPanelMigrationTarget Target, std::string& Error);
		void UnregisterWindow(std::uint64_t WindowId);

		/** Command-driven panel migration between two open windows in the same application. */
		bool MigratePanel(const FPanelMigrationRequest& Request, std::string& Error);

		/** Pointer-drag cross-window migration session. */
		bool BeginPointerDrag(std::uint64_t SourceWindowId, std::string PanelKey, std::shared_ptr<FWidget> PanelWidget,
		                      std::string SerializedState, std::string& Error);
		bool UpdatePointerDrag(std::uint64_t HoveredWindowId, double TargetLocalX, double TargetLocalY,
		                       std::string TargetRegion, bool& bOutCanDrop, std::string& Error);
		bool UpdatePointerDragAtScreenPoint(double ScreenX, double ScreenY, std::string TargetRegion,
		                                    std::uint64_t& OutTargetWindowId, double& OutLocalX, double& OutLocalY,
		                                    bool& bOutCanDrop, std::string& Error);
		bool CompletePointerDrag(std::string& Error);
		void CancelPointerDrag();
		bool IsPointerDragActive() const noexcept;
		std::uint64_t GetHoveredTargetWindowId() const noexcept;

	private:
		bool CheckThread(std::string& Error) const;
		bool HitTestWindowAtScreenPoint(double ScreenX, double ScreenY, std::uint64_t& OutWindowId, double& OutLocalX,
		                                double& OutLocalY) const;

		std::thread::id OwnerThread;
		std::map<std::uint64_t, FPanelMigrationTarget> Targets;

		bool bDragActive = false;
		FPanelMigrationRequest ActiveDrag;
		bool bActiveDragCanDrop = false;
		double LastTargetLocalX = 0.0;
		double LastTargetLocalY = 0.0;
	};
} // namespace VeroScript::Gui
