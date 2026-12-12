// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptPlatformApi.h"
#include <SDL3/SDL.h>
#include <string>
#include <vector>

namespace VeroScript::Sdl3
{
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_TVOS)
	inline bool GetCocoaAccessibilityPreferences(Platform::FAccessibilityPreferences& Result, std::string& Error)
	{
		Result = {};
		Error.clear();
		return true;
	}

	inline bool RevealCocoaLocalFile(const std::string&, std::string& Error)
	{
		Error = "platform.unsupported";
		return false;
	}

	inline bool IsCocoaPrintSupported() noexcept
	{
		return false;
	}

	inline void GetCocoaSupportedPrintFormats(std::vector<std::string>& Extensions)
	{
		Extensions.clear();
	}

	inline bool PrintCocoaPdfFile(SDL_Window*, const std::string&, const Platform::FPrintOptions&,
								  Platform::FPrintResult&, std::string& Error)
	{
		Error = "platform.unsupported";
		return false;
	}

	inline SDL_WindowID ResolveCocoaPinchWindowId() noexcept
	{
		return 0;
	}
#else
	// PLAT-04: Cocoa accessibility preferences (high contrast / reduced motion).
	bool GetCocoaAccessibilityPreferences(Platform::FAccessibilityPreferences& Result, std::string& Error);

	// PLAT-06: Cocoa Finder reveal (NSWorkspace activateFileViewerSelectingURLs).
	bool RevealCocoaLocalFile(const std::string& Path, std::string& Error);

	// PLAT-07: Cocoa PDF printing via NSPrintOperation.
	bool IsCocoaPrintSupported() noexcept;
	void GetCocoaSupportedPrintFormats(std::vector<std::string>& Extensions);
	bool PrintCocoaPdfFile(SDL_Window* ParentWindow, const std::string& Path, const Platform::FPrintOptions& Options,
						   Platform::FPrintResult& Result, std::string& Error);

	// PLAT-12: Resolve focused/key Cocoa NSWindow to SDL_WindowID when SDL pinch event has windowID == 0.
	SDL_WindowID ResolveCocoaPinchWindowId() noexcept;
#endif
} // namespace VeroScript::Sdl3
