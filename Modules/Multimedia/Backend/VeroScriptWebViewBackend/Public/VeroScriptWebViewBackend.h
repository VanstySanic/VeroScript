// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptWebView.h"

#include <memory>
#include <string>

#ifndef VEROSCRIPT_WEBVIEW_BACKEND_MODULE_VERSION
#define VEROSCRIPT_WEBVIEW_BACKEND_MODULE_VERSION "0.7.1"
#endif

namespace VeroScript::WebView::Backend
{
	inline constexpr const char* ModuleVersion = VEROSCRIPT_WEBVIEW_BACKEND_MODULE_VERSION;

	struct FNativeRuntimeInfo
	{
		bool bSupportedPlatform = false;
		bool bRuntimeAvailable = false;
		std::string ProviderId;
		EHostHandleKind RequiredHostKind = EHostHandleKind::Unknown;
		std::string RuntimeVersion;
		std::string DiagnosticMessage;
	};

	// Probes the native platform WebView runtime (WebView2 on Windows, WKWebView on macOS, WebKitGTK on Linux).
	// Optional BrowserExecutableFolder overrides the runtime search path on Windows (useful for testing missing runtime).
	FNativeRuntimeInfo ProbeNativeRuntime(const std::string& BrowserExecutableFolder = {});

	// Creates the native platform WebView service. Returns nullptr with Error if runtime/SDK is unavailable.
	std::shared_ptr<IService> CreateNativeService(std::string& Error,
												  const std::string& BrowserExecutableFolder = {});

	// Registers the native platform WebView provider ("webview2" / "wkwebview" / "webkitgtk") into Registry.
	bool RegisterNativeProvider(FProviderRegistry& Registry = GetGlobalProviderRegistry(), int Priority = 100);
} // namespace VeroScript::WebView::Backend
