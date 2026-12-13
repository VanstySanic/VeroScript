// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiExtensionBridge.h"
#include "VeroScriptWebView.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace VeroScript::Gui::WebViewExt
{
	inline constexpr const char* PackageName = "vs-gui-webview";
	inline constexpr const char* ModuleVersion = "0.7.1";
	inline constexpr const char* WidgetName = "WebView";

	struct FWebViewWidgetOptions
	{
		// Optional preferred provider id (empty = highest priority registered provider).
		std::string PreferredProviderId;
		// Optional host-injected WebView service (takes precedence over global provider registry).
		std::shared_ptr<WebView::IService> InjectedService;
		// Native parent host (e.g. Win32 HWND, Cocoa NSView, GTK widget) owned by host.
		WebView::FNativeParentHost ParentHost;
		std::string InitialUrl;
		std::string UserDataFolder;
		std::string BrowserExecutableFolder;
		bool bVisible = true;
		// Optional fallback widget to receive base GUI focus on Tab-out, blur, or close.
		std::weak_ptr<FWidget> FocusFallbackTarget;
		std::function<void(const WebView::FEvent&)> OnEvent;
	};

	struct FWebViewWidgetStatus
	{
		bool bProviderAvailable = false;
		bool bSessionActive = false;
		bool bReady = false;
		bool bRequestedVisible = true;
		bool bEffectivelyVisible = false;
		bool bOccludedByModal = false;
		bool bFocused = false;
		bool bSupportsOverlayComposition = false;
		WebView::FBounds AppliedBounds;
		std::string ProviderId;
		std::string DiagnosticMessage;
	};

	/** Independent GUI native WebView region widget (BROWSER-02 / vs-gui-webview).
	 * Link-independent of WebView2/WKWebView/WebKitGTK backends.
	 * Delivers axis-aligned layout bounds, DPI display scale, clip/visibility, focus/Tab handoff,
	 * modal/occlusion hiding when safe overlay stacking is unsupported, and clean callback cleanup. */
	class FWebViewWidget final : public std::enable_shared_from_this<FWebViewWidget>
	{
	public:
		static std::shared_ptr<FWebViewWidget> Create(const FGuiExtensionHostBridge& Host,
		                                              const FWebViewWidgetOptions& Options,
		                                              std::string& Error);
		static std::shared_ptr<FWebViewWidget> Create(const FWebViewWidgetOptions& Options,
		                                              std::string& Error);
		~FWebViewWidget();
		FWebViewWidget(const FWebViewWidget&) = delete;
		FWebViewWidget& operator=(const FWebViewWidget&) = delete;

		std::shared_ptr<FWidget> GetWidget() const noexcept;
		std::shared_ptr<WebView::ISession> GetSession() const noexcept;

		bool Navigate(const std::string& Url, std::string& Error);
		bool Reload(std::string& Error);
		bool Stop(std::string& Error);
		bool GoBack(std::string& Error);
		bool GoForward(std::string& Error);
		bool PostMessageToPage(const std::string& Message, std::string& Error);
		bool ExecuteScript(const std::string& Script, std::string& Error);

		bool SetVisible(bool bVisible, std::string& Error);
		/** Signals modal/overlay occlusion. When safe overlay composition is unsupported, hides the
		 * native child view (and marks unavailable/occluded state) until occlusion clears. */
		bool SetModalOccluded(bool bOccluded, std::string& Error);
		bool Focus(std::string& Error);
		/** Returns focus cleanly from the native WebView back to base GUI (e.g. on Tab-out or close). */
		bool ReturnFocusToBaseGui(const std::shared_ptr<FWidget>& Target, std::string& Error);
		void SetFocusFallbackTarget(std::weak_ptr<FWidget> Target);

		/** Computes axis-aligned bounds from widget layout box & viewport DisplayScale and applies to session. */
		bool SyncBoundsFromLayout(std::string& Error);
		/** Applies an explicit clip/scroll offset adjustment when hosted in a scrolled viewport. */
		bool ApplyBounds(const WebView::FBounds& Bounds, std::string& Error);

		void NotifyParentClosing();
		void Close();

		FWebViewWidgetStatus GetStatus() const;

	private:
		FWebViewWidget() = default;
		bool Initialize(const FGuiExtensionHostBridge& Host, const FWebViewWidgetOptions& Options, std::string& Error);
		void HandleWebViewEvent(const WebView::FEvent& Event);
		bool UpdateEffectiveVisibility(std::string& Error);

		FGuiExtensionHostBridge Host_;
		std::shared_ptr<FWidget> Widget_;
		FSubscription FocusSub_;
		FSubscription BlurSub_;
		FSubscription KeyDownSub_;

		mutable std::mutex Mutex_;
		std::shared_ptr<WebView::IService> Service_;
		std::shared_ptr<WebView::ISession> Session_;
		WebView::FCapabilities Caps_;
		bool bProviderAvailable_ = false;
		bool bReady_ = false;
		bool bRequestedVisible_ = true;
		bool bEffectivelyVisible_ = false;
		bool bOccludedByModal_ = false;
		bool bFocused_ = false;
		WebView::FBounds AppliedBounds_;
		std::string ProviderId_;
		std::string DiagnosticMessage_;
		std::weak_ptr<FWidget> FocusFallbackTarget_;
		std::atomic<bool> bAcceptingEvents_{true};
		std::function<void(const WebView::FEvent&)> UserOnEvent_;
	};
} // namespace VeroScript::Gui::WebViewExt
