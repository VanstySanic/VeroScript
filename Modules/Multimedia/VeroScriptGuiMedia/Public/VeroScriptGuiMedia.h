// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGraphics.h"
#include "VeroScriptGuiExtensionBridge.h"
#include "VeroScriptGuiExternalTexture.h"
#include "VeroScriptGuiPaint.h"
#include "VeroScriptMedia.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace VeroScript::Gui::MediaExt
{
	inline constexpr const char* PackageName = "vs-gui-media";
	inline constexpr const char* ModuleVersion = "0.8.1";
	inline constexpr const char* WidgetName = "MediaPlayer";

	enum class EAspectRatioMode : std::uint8_t
	{
		Contain = 0,
		Cover = 1,
		Stretch = 2
	};

	struct FMediaPlayerOptions
	{
		// Optional preferred provider id (empty = highest priority registered provider).
		std::string PreferredProviderId;
		// Optional host-injected media service (takes precedence over global provider registry).
		std::shared_ptr<Media::IService> InjectedService;
		// Optional app-owned media session. When unbound/unmounted, the widget removes its frame
		// subscription and releases display resources while leaving the app-owned session running.
		std::shared_ptr<Media::ISession> ExternalSession;
		bool bShowControls = true;
		EAspectRatioMode AspectRatioMode = EAspectRatioMode::Contain;
		std::uint32_t MaxQueuedFrames = 3;
		std::function<void(const Media::FEvent&)> OnMediaEvent;
	};

	struct FMediaPlayerStatus
	{
		Media::EPlaybackState State = Media::EPlaybackState::Idle;
		std::int64_t PositionNanoseconds = 0;
		std::int64_t DurationNanoseconds = -1;
		std::int32_t VideoWidth = 0;
		std::int32_t VideoHeight = 0;
		bool bProviderAvailable = false;
		bool bSessionOwned = false;
		bool bDisplayBound = false;
		bool bHasVideoFrame = false;
		std::uint64_t ReceivedFrames = 0;
		std::string ProviderId;
		std::string DiagnosticMessage;
	};

	/** Independent GUI media player widget (MEDIA-01 / vs-gui-media).
	 * Combines video surface (GUI-29 FExternalTextureSurface + DrawTexture), play/pause button,
	 * seek/progress bar, time display, and missing-provider diagnostic placeholder.
	 * Link-independent of any specific media provider (e.g. GStreamer). */
	class FMediaPlayerWidget final : public std::enable_shared_from_this<FMediaPlayerWidget>
	{
	public:
		static std::shared_ptr<FMediaPlayerWidget> Create(const FGuiExtensionHostBridge& Host,
		                                                  const FMediaPlayerOptions& Options,
		                                                  std::string& Error);
		static std::shared_ptr<FMediaPlayerWidget> Create(const FMediaPlayerOptions& Options,
		                                                  std::string& Error);
		~FMediaPlayerWidget();
		FMediaPlayerWidget(const FMediaPlayerWidget&) = delete;
		FMediaPlayerWidget& operator=(const FMediaPlayerWidget&) = delete;

		std::shared_ptr<FWidget> GetRootWidget() const noexcept;
		std::shared_ptr<FWidget> GetVideoSurfaceWidget() const noexcept;
		std::shared_ptr<FWidget> GetPlayPauseButton() const noexcept;
		std::shared_ptr<FWidget> GetProgressWidget() const noexcept;
		std::shared_ptr<FWidget> GetTimeLabel() const noexcept;
		std::shared_ptr<FExternalTextureSurface> GetExternalTextureSurface() const noexcept;
		std::shared_ptr<Media::ISession> GetSession() const noexcept;

		/** Owner-thread bind to a Graphics::IDevice for FExternalTextureSurface upload & DrawTexture paint. */
		bool BindGraphicsDevice(const std::shared_ptr<Graphics::IDevice>& Device, std::string& Error);
		/** Owner-thread unbind: removes frame subscription and releases display Graphics::ITexture.
		 * If the session is app-owned (ExternalSession), it is NOT closed and keeps playing independently. */
		bool UnbindDisplay(std::string& Error);

		bool Load(const std::string& Uri, std::string& Error);
		bool Play(std::string& Error);
		bool Pause(std::string& Error);
		bool TogglePlayPause(std::string& Error);
		bool Seek(std::int64_t PositionNanoseconds, std::string& Error);
		bool SeekNormalized(double Fraction, std::string& Error);
		bool SetAspectRatioMode(EAspectRatioMode Mode, std::string& Error);

		/** Attaches an app-owned session without taking ownership of its lifetime. */
		bool AttachExternalSession(std::shared_ptr<Media::ISession> Session, std::string& Error);
		/** Detaches the session from this view without closing an app-owned session. */
		bool DetachSession(std::string& Error);

		/** Thread-safe entry to push a decoded Media::FVideoFrame into this widget's FExternalTextureSurface
		 * and wake the host GUI context via RequestFrame(). */
		bool DeliverVideoFrame(const Media::FVideoFrame& Frame, std::string& Error);

		/** Owner-thread sync: consumes pending video frame into Graphics::ITexture and refreshes controls UI. */
		bool Synchronize(std::string& Error);

		/** Closes any widget-owned session and releases display resources. App-owned sessions are only detached. */
		void Close();

		FMediaPlayerStatus GetStatus() const;

		static FRect ComputeVideoRect(const FRect& Bounds, std::int32_t VideoWidth, std::int32_t VideoHeight,
		                              EAspectRatioMode Mode) noexcept;
		static std::string FormatTimeRange(std::int64_t PositionNanoseconds, std::int64_t DurationNanoseconds);

	private:
		FMediaPlayerWidget() = default;
		bool Initialize(const FGuiExtensionHostBridge& Host, const FMediaPlayerOptions& Options, std::string& Error);
		void HandleMediaEvent(const Media::FEvent& Event);
		void HandleVideoFrame(const Media::FVideoFrame& Frame);
		void RefreshControlsUi();

		FGuiExtensionHostBridge Host_;
		std::shared_ptr<FWidget> RootWidget_;
		std::shared_ptr<FWidget> VideoSurfaceWidget_;
		std::shared_ptr<FWidget> ControlsBarWidget_;
		std::shared_ptr<FWidget> PlayPauseButton_;
		std::shared_ptr<FWidget> ProgressWidget_;
		std::shared_ptr<FWidget> TimeLabel_;
		std::shared_ptr<FExternalTextureSurface> TextureSurface_;

		FSubscription PlayPauseKeySub_;
		FSubscription PlayPauseClickSub_;
		FSubscription ProgressClickSub_;

		mutable std::mutex Mutex_;
		std::shared_ptr<Media::IService> Service_;
		std::shared_ptr<Media::ISession> Session_;
		bool bSessionOwned_ = false;
		bool bProviderAvailable_ = false;
		bool bShowControls_ = true;
		EAspectRatioMode AspectRatioMode_ = EAspectRatioMode::Contain;
		std::string ProviderId_;
		std::string DiagnosticMessage_;
		Media::EPlaybackState CachedState_ = Media::EPlaybackState::Idle;
		std::int64_t CachedPositionNs_ = 0;
		std::int64_t CachedDurationNs_ = -1;
		std::int32_t VideoWidth_ = 0;
		std::int32_t VideoHeight_ = 0;
		std::atomic<bool> bAcceptingFrames_{true};
		std::atomic<std::uint64_t> ReceivedFrames_{0};
		std::function<void(const Media::FEvent&)> UserOnEvent_;
	};
} // namespace VeroScript::Gui::MediaExt
