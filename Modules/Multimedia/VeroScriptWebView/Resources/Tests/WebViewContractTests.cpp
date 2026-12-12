// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptWebView.h"

#include <atomic>
#include <cassert>
#include <iostream>
#include <string>

using namespace VeroScript::WebView;

int main()
{
	// 1. Unavailable provider & host compatibility validation
	{
		FProviderRegistry Reg;
		std::string Error;
		assert(!Reg.CreateService("", Error));
		assert(Error.find("webview.provider_unavailable") != std::string::npos);

		FSessionOptions Opts;
		Opts.InitialBounds = FBounds{0, 0, 800, 600, 1.0f};
		assert(!ValidateSessionOptions(Opts, EHostHandleKind::Win32Hwnd, Error));
		assert(Error.find("webview.invalid_host") != std::string::npos);

		Opts.ParentHost.Kind = EHostHandleKind::GtkWidget;
		Opts.ParentHost.Handle = 0x1234;
		assert(!ValidateSessionOptions(Opts, EHostHandleKind::Win32Hwnd, Error));
		assert(Error.find("webview.incompatible_host") != std::string::npos);

		Opts.ParentHost.Kind = EHostHandleKind::Win32Hwnd;
		assert(ValidateSessionOptions(Opts, EHostHandleKind::Win32Hwnd, Error));
	}

	// 2. Stale-session / late-result isolation & post-close suppression
	{
		std::atomic<int> EventCount{0};
		std::atomic<bool> bGotClosed{false};
		FSessionEventGuard Guard(AllocateSessionId(), [&](const FEvent& Ev)
		{
			++EventCount;
			if (Ev.Type == EEventType::Closed) bGotClosed = true;
		});

		const std::uint64_t Nav1 = Guard.BeginNavigation();
		const std::uint64_t Nav2 = Guard.BeginNavigation();
		assert(Nav2 > Nav1);

		// Late completion for Nav1 must be suppressed.
		FEvent StaleNav;
		StaleNav.Type = EEventType::NavigationCompleted;
		StaleNav.NavigationId = Nav1;
		assert(!Guard.EmitEvent(StaleNav, true));
		assert(EventCount.load() == 0);

		// Current Nav2 succeeds.
		FEvent CurrentNav;
		CurrentNav.Type = EEventType::NavigationCompleted;
		CurrentNav.NavigationId = Nav2;
		assert(Guard.EmitEvent(CurrentNav, true));
		assert(EventCount.load() == 1);

		// Close suppresses all further events (idempotent).
		Guard.Close();
		assert(bGotClosed.load());
		const int AfterClose = EventCount.load();
		(void)AfterClose;
		Guard.Close();
		assert(!Guard.EmitEvent(CurrentNav, false));
		assert(EventCount.load() == AfterClose);
	}

	std::cout << "VeroScriptWebViewContractTests passed.\n";
	return 0;
}
