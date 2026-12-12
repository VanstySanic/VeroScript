// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiAccessibility.h"
#include "VeroScriptGuiContext.h"
#include <cstdint>
#include <memory>
#include <string>

#if defined(_WIN32)
struct IRawElementProviderFragmentRoot;
#endif

namespace VeroScript::Gui
{
	/** Win64 UI Automation bridge wired to GUI-24's FAccessibilitySnapshot (PLAT-05).
	 * On non-Windows platforms, Attach() returns false with "gui.uia_unavailable". */
	class FWin32UiaBridge final
	{
	public:
		FWin32UiaBridge();
		~FWin32UiaBridge();
		FWin32UiaBridge(const FWin32UiaBridge&) = delete;
		FWin32UiaBridge& operator=(const FWin32UiaBridge&) = delete;

		bool Attach(std::shared_ptr<FContext> Context, std::uintptr_t NativeHwnd, std::string& Error);
		bool RefreshSnapshot(std::string& Error);
		bool HandleWmGetObject(std::uintptr_t WParam, std::intptr_t LParam, std::intptr_t& OutLResult);
		void Detach();
		bool IsAttached() const noexcept;

#if defined(_WIN32)
		/** Returns an AddRef'd IRawElementProviderFragmentRoot* for the attached context, or nullptr. */
		IRawElementProviderFragmentRoot* CopyRootProvider() const;
#endif

	private:
		struct FImpl;
		std::unique_ptr<FImpl> Impl;
	};
} // namespace VeroScript::Gui
