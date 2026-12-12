// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptPlatformApi.h"
#include <SDL3/SDL.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace VeroScript::Sdl3
{
	// PLAT-01: Native Win32 CF_HDROP clipboard helpers.
	bool HasWin32ClipboardFiles(bool& bAvailable, std::string& Error);
	bool SetWin32ClipboardFiles(const std::vector<std::string>& Paths, std::string& Error);
	bool GetWin32ClipboardFiles(std::vector<std::string>& Paths, std::string& Error);

	// PLAT-04: Native Win32 accessibility preferences.
	bool GetWin32AccessibilityPreferences(Platform::FAccessibilityPreferences& Result, std::string& Error);

	// PLAT-06: Native Win32 Explorer file reveal (SHOpenFolderAndSelectItems).
	bool RevealWin32LocalFile(const std::string& Path, std::string& Error);

	// PLAT-09: Native Win32 window menu bar state.
	class FWin32MenuBar;
	std::shared_ptr<FWin32MenuBar> CreateWin32MenuBar(
		SDL_Window* NativeWindow, std::uint64_t WindowId, const std::vector<Platform::FMenuItem>& Items,
		std::function<void(std::uint64_t, const std::string&)> OnActivate, std::string& Error);
	void DestroyWin32MenuBar(std::shared_ptr<FWin32MenuBar>& MenuBar) noexcept;

	// PLAT-10: Native Win32 desktop notification manager.
	class FWin32NotificationManager;
	std::shared_ptr<FWin32NotificationManager> CreateWin32NotificationManager(
		std::function<void(const Platform::FNotificationActivation&)> OnActivate, std::string& Error);
	bool ShowWin32Notification(FWin32NotificationManager& Manager, const Platform::FNotificationOptions& Options,
							   std::uint64_t& NotificationId, std::string& Error);
	bool DismissWin32Notification(FWin32NotificationManager& Manager, std::uint64_t NotificationId, std::string& Error);
	void InvalidateWin32NotificationsForWindow(FWin32NotificationManager& Manager, std::uint64_t WindowId) noexcept;
	void DestroyWin32NotificationManager(std::shared_ptr<FWin32NotificationManager>& Manager) noexcept;

	// PLAT-11: Native Win32 OLE DoDragDrop file drag-out.
	bool StartWin32FileDragOut(SDL_Window* NativeWindow, const std::vector<std::string>& Paths,
							   std::uint32_t AllowedEffects, Platform::FFileDragOutResult& Result, std::string& Error);
} // namespace VeroScript::Sdl3
