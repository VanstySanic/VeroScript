// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCef.h"
#include "VeroScriptGraphics.h"
#include "VeroScriptGuiExtensionBridge.h"
#include "VeroScriptGuiExternalTexture.h"
#include "VeroScriptGuiPaint.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace VeroScript::Gui::CefExt
{
	inline constexpr const char* PackageName = "vs-gui-cef";
	inline constexpr const char* ModuleVersion = "0.7.1";
	inline constexpr const char* WidgetName = "CefView";

	struct FCefViewOptions
	{
		std::string InitialUrl = "about:blank";
		std::int32_t InitialWidth = 800;
		std::int32_t InitialHeight = 600;
		float DeviceScaleFactor = 1.0f;
		std::int32_t WindowlessFrameRate = 30;
		bool bPremultipliedAlpha = false;
		std::uint32_t MaxQueuedFrames = 3;
		std::function<void(const std::string& Url, int HttpStatusCode)> OnLoadEnd;
		std::function<void(int ErrorCode, const std::string& ErrorText, const std::string& FailedUrl)> OnLoadError;
		std::function<void(const std::string& Message)> OnHostMessage;
		std::function<void()> OnClosed;
	};

	struct FCefViewStatus
	{
		bool bSessionActive = false;
		bool bHidden = false;
		bool bFocused = false;
		bool bDisplayBound = false;
		std::int32_t Width = 0;
		std::int32_t Height = 0;
		float DeviceScaleFactor = 1.0f;
		std::uint64_t PaintedFrames = 0;
		std::uint64_t DiscardedLateFrames = 0;
		std::string CurrentUrl;
		std::string DiagnosticMessage;
	};

	/** Independent GUI CEF offscreen browser widget (BROWSER-01 / vs-gui-cef).
	 * Delivers BGRA8 offscreen paint frames into FExternalTextureSurface (GUI-29), forwards bounds,
	 * clipping, DPI scale, pointer/wheel/keyboard/text/focus events, pumps CEF in the host loop,
	 * triggers RequestFrame() wakeup, and isolates unmount/close so late repaints/callbacks are
	 * discarded while other CEF browser instances continue painting. */
	class FCefViewWidget final : public std::enable_shared_from_this<FCefViewWidget>
	{
	public:
		static std::shared_ptr<FCefViewWidget> Create(const FGuiExtensionHostBridge& Host,
		                                              Cef::FBrowserService* Service,
		                                              const FCefViewOptions& Options,
		                                              std::string& Error);
		static std::shared_ptr<FCefViewWidget> Create(Cef::FBrowserService* Service,
		                                              const FCefViewOptions& Options,
		                                              std::string& Error);
		~FCefViewWidget();
		FCefViewWidget(const FCefViewWidget&) = delete;
		FCefViewWidget& operator=(const FCefViewWidget&) = delete;

		std::shared_ptr<FWidget> GetWidget() const noexcept;
		std::shared_ptr<FExternalTextureSurface> GetExternalTextureSurface() const noexcept;
		std::shared_ptr<Cef::IBrowserSession> GetSession() const noexcept;

		/** Owner-thread bind to Graphics::IDevice for BGRA8->RGBA8 upload and clipped DrawTexture paint. */
		bool BindGraphicsDevice(const std::shared_ptr<Graphics::IDevice>& Device, std::string& Error);
		bool UnbindDisplay(std::string& Error);

		bool Navigate(const std::string& Url, std::string& Error);
		bool Reload(std::string& Error);
		bool StopLoad(std::string& Error);
		bool GoBack(std::string& Error);
		bool GoForward(std::string& Error);
		bool Resize(std::int32_t Width, std::int32_t Height, float DeviceScaleFactor, std::string& Error);
		bool SetHidden(bool bHidden, std::string& Error);
		bool SetFocus(bool bFocused, std::string& Error);
		bool PostMessageToPage(const std::string& Message, std::string& Error);
		bool ExecuteJavaScript(const std::string& Code, std::string& Error);

		/** Owner-thread pump & texture sync. */
		bool Synchronize(std::string& Error);

		/** Synchronizes widget layout box & viewport DPI to the CEF session. */
		bool SyncLayoutToSession(std::string& Error);

		/** Clean unmount/close: stops accepting repaints/callbacks, closes session, and releases texture. */
		void Close();

		FCefViewStatus GetStatus() const;

	private:
		FCefViewWidget() = default;
		bool Initialize(const FGuiExtensionHostBridge& Host, Cef::FBrowserService* Service,
		                const FCefViewOptions& Options, std::string& Error);
		void HandlePaint(const Cef::FPaintFrame& Frame);
		void HandleLoadEnd(const std::string& Url, int HttpStatusCode);
		void HandleLoadError(int ErrorCode, const std::string& ErrorText, const std::string& FailedUrl);
		void HandleHostMessage(const std::string& Message);
		void HandleSessionClosed();
		Cef::FMouseEvent ToCefMouseEvent(const Platform::FEvent& Input) const;

		FGuiExtensionHostBridge Host_;
		Cef::FBrowserService* Service_ = nullptr;
		std::shared_ptr<FWidget> Widget_;
		std::shared_ptr<FExternalTextureSurface> TextureSurface_;

		FSubscription MoveSub_;
		FSubscription DownSub_;
		FSubscription UpSub_;
		FSubscription WheelSub_;
		FSubscription KeyDownSub_;
		FSubscription KeyUpSub_;
		FSubscription TextSub_;
		FSubscription FocusSub_;
		FSubscription BlurSub_;

		mutable std::mutex Mutex_;
		std::shared_ptr<Cef::IBrowserSession> Session_;
		bool bPremultipliedAlpha_ = false;
		bool bHidden_ = false;
		bool bFocused_ = false;
		std::int32_t Width_ = 800;
		std::int32_t Height_ = 600;
		float DeviceScaleFactor_ = 1.0f;
		std::string CurrentUrl_;
		std::string DiagnosticMessage_;
		std::atomic<bool> bAcceptingCallbacks_{true};
		std::atomic<std::uint64_t> PaintedFrames_{0};
		std::atomic<std::uint64_t> DiscardedLateFrames_{0};
		std::function<void(const std::string&, int)> UserOnLoadEnd_;
		std::function<void(int, const std::string&, const std::string&)> UserOnLoadError_;
		std::function<void(const std::string&)> UserOnHostMessage_;
		std::function<void()> UserOnClosed_;
	};
} // namespace VeroScript::Gui::CefExt
