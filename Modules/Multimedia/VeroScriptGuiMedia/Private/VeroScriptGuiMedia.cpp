// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiMedia.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace VeroScript::Gui::MediaExt
{
	namespace
	{
		std::string FormatTimestamp(std::int64_t Nanoseconds)
		{
			if (Nanoseconds < 0)
			{
				return "--:--";
			}
			const std::int64_t TotalSeconds = Nanoseconds / 1000000000ll;
			const std::int64_t Hours = TotalSeconds / 3600;
			const std::int64_t Minutes = (TotalSeconds % 3600) / 60;
			const std::int64_t Seconds = TotalSeconds % 60;
			char Buffer[64];
			if (Hours > 0)
			{
				std::snprintf(Buffer, sizeof(Buffer), "%lld:%02lld:%02lld",
				              static_cast<long long>(Hours),
				              static_cast<long long>(Minutes),
				              static_cast<long long>(Seconds));
			}
			else
			{
				std::snprintf(Buffer, sizeof(Buffer), "%02lld:%02lld",
				              static_cast<long long>(Minutes),
				              static_cast<long long>(Seconds));
			}
			return std::string(Buffer);
		}
	} // namespace

	std::shared_ptr<FMediaPlayerWidget> FMediaPlayerWidget::Create(const FGuiExtensionHostBridge& Host,
	                                                               const FMediaPlayerOptions& Options,
	                                                               std::string& Error)
	{
		auto Player = std::shared_ptr<FMediaPlayerWidget>(new FMediaPlayerWidget());
		if (!Player->Initialize(Host, Options, Error))
		{
			return nullptr;
		}
		return Player;
	}

	std::shared_ptr<FMediaPlayerWidget> FMediaPlayerWidget::Create(const FMediaPlayerOptions& Options,
	                                                               std::string& Error)
	{
		return Create(CreateGuiExtensionHostBridge(), Options, Error);
	}

	FMediaPlayerWidget::~FMediaPlayerWidget()
	{
		Close();
	}

	bool FMediaPlayerWidget::Initialize(const FGuiExtensionHostBridge& Host, const FMediaPlayerOptions& Options,
	                                    std::string& Error)
	{
		Error.clear();
		if (!Host.CreateWidget)
		{
			Error = "gui_media.invalid_host_bridge";
			return false;
		}
		Host_ = Host;
		bShowControls_ = Options.bShowControls;
		AspectRatioMode_ = Options.AspectRatioMode;
		UserOnEvent_ = Options.OnMediaEvent;

		RootWidget_ = Host_.CreateWidget();
		VideoSurfaceWidget_ = Host_.CreateWidget();
		if (!RootWidget_ || !VideoSurfaceWidget_)
		{
			Error = "gui_media.widget_alloc_failed";
			return false;
		}

		std::string WidgetErr;
		RootWidget_->SetClass("vs-gui-media-player", true, WidgetErr);
		RootWidget_->Set(EProperty::Layout, ELayout::Vertical, WidgetErr);
		RootWidget_->Set(EProperty::Focusable, true, WidgetErr);
		RootWidget_->Set(EProperty::ClipContent, true, WidgetErr);

		VideoSurfaceWidget_->SetClass("vs-gui-media-surface", true, WidgetErr);
		VideoSurfaceWidget_->Set(EProperty::ClipContent, true, WidgetErr);
		if (!RootWidget_->AddChild(VideoSurfaceWidget_, Error))
		{
			return false;
		}

		FExternalTextureOptions SurfaceOpts;
		SurfaceOpts.MaxQueuedFrames = std::max<std::size_t>(1, Options.MaxQueuedFrames);
		TextureSurface_ = FExternalTextureSurface::Create(SurfaceOpts);

		if (bShowControls_)
		{
			ControlsBarWidget_ = Host_.CreateWidget();
			PlayPauseButton_ = Host_.CreateWidget();
			ProgressWidget_ = Host_.CreateWidget();
			TimeLabel_ = Host_.CreateWidget();
			if (!ControlsBarWidget_ || !PlayPauseButton_ || !ProgressWidget_ || !TimeLabel_)
			{
				Error = "gui_media.controls_alloc_failed";
				return false;
			}
			ControlsBarWidget_->SetClass("vs-gui-media-controls", true, WidgetErr);
			ControlsBarWidget_->Set(EProperty::Layout, ELayout::Horizontal, WidgetErr);

			PlayPauseButton_->SetClass("vs-gui-media-play-pause", true, WidgetErr);
			PlayPauseButton_->Set(EProperty::Focusable, true, WidgetErr);
			PlayPauseButton_->Set(EProperty::Text, std::string("Play"), WidgetErr);

			ProgressWidget_->SetClass("vs-gui-media-progress", true, WidgetErr);
			ProgressWidget_->Set(EProperty::Focusable, true, WidgetErr);
			ProgressWidget_->Set(EProperty::Text, std::string("0%"), WidgetErr);

			TimeLabel_->SetClass("vs-gui-media-time", true, WidgetErr);
			TimeLabel_->Set(EProperty::Text, std::string("00:00 / --:--"), WidgetErr);

			ControlsBarWidget_->AddChild(PlayPauseButton_, WidgetErr);
			ControlsBarWidget_->AddChild(ProgressWidget_, WidgetErr);
			ControlsBarWidget_->AddChild(TimeLabel_, WidgetErr);
			RootWidget_->AddChild(ControlsBarWidget_, WidgetErr);

			std::weak_ptr<FMediaPlayerWidget> WeakSelf = shared_from_this();
			PlayPauseClickSub_ = PlayPauseButton_->Subscribe(
				Platform::EEventType::PointerDown, false,
				[WeakSelf](FEvent& Ev)
				{
					if (auto Self = WeakSelf.lock())
					{
						std::string Ignored;
						Self->TogglePlayPause(Ignored);
					}
					Ev.StopPropagation();
					Ev.PreventDefault();
				},
				WidgetErr);

			PlayPauseKeySub_ = RootWidget_->Subscribe(
				Platform::EEventType::KeyDown, false,
				[WeakSelf](FEvent& Ev)
				{
					if (Ev.Input.Key == Platform::EKey::Space)
					{
						if (auto Self = WeakSelf.lock())
						{
							std::string Ignored;
							Self->TogglePlayPause(Ignored);
						}
						Ev.StopPropagation();
						Ev.PreventDefault();
					}
				},
				WidgetErr);

			ProgressClickSub_ = ProgressWidget_->Subscribe(
				Platform::EEventType::PointerDown, false,
				[WeakSelf](FEvent& Ev)
				{
					if (auto Self = WeakSelf.lock())
					{
						FLayoutBox Box;
						std::string Ignored;
						if (Self->ProgressWidget_ && Self->ProgressWidget_->GetLayout(Box, Ignored) &&
						    Box.Content.Width > 0.0)
						{
							const double Fraction =
								std::clamp((Ev.Input.X - Box.Content.X) / Box.Content.Width, 0.0, 1.0);
							Self->SeekNormalized(Fraction, Ignored);
						}
					}
					Ev.StopPropagation();
					Ev.PreventDefault();
				},
				WidgetErr);
		}

		// Automatic unbind on unmount: releases display texture & frame subscription cleanly.
		std::weak_ptr<FMediaPlayerWidget> WeakSelf = shared_from_this();
		RootWidget_->SetLifecycleObserver(
			[WeakSelf](EWidgetLifecycle Stage, std::string&) -> bool
			{
				if (Stage == EWidgetLifecycle::Unmounted)
				{
					if (auto Self = WeakSelf.lock())
					{
						std::string Ignored;
						Self->UnbindDisplay(Ignored);
					}
				}
				return true;
			},
			WidgetErr);

		// Resolve media session/service: ExternalSession > InjectedService > GlobalProviderRegistry.
		if (Options.ExternalSession)
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			Session_ = Options.ExternalSession;
			bSessionOwned_ = false;
			bProviderAvailable_ = true;
			ProviderId_ = "external";
			CachedState_ = Session_->GetState();
			const auto Timing = Session_->GetTiming();
			CachedPositionNs_ = Timing.MediaPositionNanoseconds;
			CachedDurationNs_ = Timing.DurationNanoseconds;
			const auto SrcInfo = Session_->GetSourceInfo();
			VideoWidth_ = SrcInfo.VideoWidth;
			VideoHeight_ = SrcInfo.VideoHeight;
		}
		else
		{
			std::string ProviderErr;
			std::shared_ptr<Media::IService> ResolvedService = Options.InjectedService;
			if (!ResolvedService)
			{
				ResolvedService = Media::GetGlobalProviderRegistry().CreateService(
					Options.PreferredProviderId, ProviderErr);
			}

			if (ResolvedService)
			{
				Media::FSessionOptions SessionOpts;
				SessionOpts.MaxQueuedFrames = std::clamp<std::uint32_t>(Options.MaxQueuedFrames, 1u, 32u);
				SessionOpts.OnEvent = [WeakSelf](const Media::FEvent& Ev)
				{
					if (auto Self = WeakSelf.lock())
					{
						Self->HandleMediaEvent(Ev);
					}
				};
				SessionOpts.OnVideoFrame = [WeakSelf](const Media::FVideoFrame& Frame)
				{
					if (auto Self = WeakSelf.lock())
					{
						Self->HandleVideoFrame(Frame);
					}
				};

				std::string SessionErr;
				auto CreatedSession = ResolvedService->CreateSession(SessionOpts, SessionErr);
				std::lock_guard<std::mutex> Lock(Mutex_);
				Service_ = ResolvedService;
				ProviderId_ = ResolvedService->GetProviderId() ? ResolvedService->GetProviderId() : "";
				if (CreatedSession)
				{
					Session_ = std::move(CreatedSession);
					bSessionOwned_ = true;
					bProviderAvailable_ = true;
				}
				else
				{
					bProviderAvailable_ = false;
					DiagnosticMessage_ = SessionErr.empty() ? "media.session_create_failed" : SessionErr;
				}
			}
			else
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				bProviderAvailable_ = false;
				DiagnosticMessage_ = ProviderErr.empty()
					? "media.provider_unavailable: no media playback provider registered"
					: ProviderErr;
			}
		}

		RefreshControlsUi();
		return true;
	}

	std::shared_ptr<FWidget> FMediaPlayerWidget::GetRootWidget() const noexcept { return RootWidget_; }
	std::shared_ptr<FWidget> FMediaPlayerWidget::GetVideoSurfaceWidget() const noexcept { return VideoSurfaceWidget_; }
	std::shared_ptr<FWidget> FMediaPlayerWidget::GetPlayPauseButton() const noexcept { return PlayPauseButton_; }
	std::shared_ptr<FWidget> FMediaPlayerWidget::GetProgressWidget() const noexcept { return ProgressWidget_; }
	std::shared_ptr<FWidget> FMediaPlayerWidget::GetTimeLabel() const noexcept { return TimeLabel_; }
	std::shared_ptr<FExternalTextureSurface> FMediaPlayerWidget::GetExternalTextureSurface() const noexcept { return TextureSurface_; }

	std::shared_ptr<Media::ISession> FMediaPlayerWidget::GetSession() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return Session_;
	}

	bool FMediaPlayerWidget::BindGraphicsDevice(const std::shared_ptr<Graphics::IDevice>& Device, std::string& Error)
	{
		Error.clear();
		if (!VideoSurfaceWidget_ || !TextureSurface_)
		{
			Error = "gui_media.not_initialized";
			return false;
		}
		if (!TextureSurface_->BindWidget(VideoSurfaceWidget_, Device, Error))
		{
			return false;
		}
		bAcceptingFrames_.store(true, std::memory_order_release);

		std::weak_ptr<FMediaPlayerWidget> WeakSelf = shared_from_this();
		return VideoSurfaceWidget_->SetPaintCallback(
			[WeakSelf](FPaintContext& Canvas, std::string& PaintErr) -> bool
			{
				auto Self = WeakSelf.lock();
				if (!Self || !Self->TextureSurface_ || !Self->TextureSurface_->IsBound())
				{
					return true;
				}
				bool bUpdated = false;
				std::string ConsumeErr;
				if (!Self->TextureSurface_->ConsumePendingFrame(bUpdated, ConsumeErr))
				{
					// Non-fatal if widget was just unmounted; skip drawing stale texture.
					return true;
				}
				auto Texture = Self->TextureSurface_->GetTexture();
				if (!Texture || !Texture->IsOpen())
				{
					return true;
				}
				std::int32_t VideoW = 0;
				std::int32_t VideoH = 0;
				EAspectRatioMode Mode = EAspectRatioMode::Contain;
				{
					std::lock_guard<std::mutex> Lock(Self->Mutex_);
					VideoW = Self->VideoWidth_;
					VideoH = Self->VideoHeight_;
					Mode = Self->AspectRatioMode_;
				}
				const FRect Bounds = Canvas.GetBounds();
				const FRect FitRect = ComputeVideoRect(Bounds, VideoW, VideoH, Mode);
				if (!Canvas.PushClip(Bounds, PaintErr))
				{
					return false;
				}
				const bool bDrawn = Canvas.DrawTexture(FitRect, Texture, {1.0f, 1.0f, 1.0f, 1.0f}, PaintErr);
				std::string PopErr;
				Canvas.PopClip(PopErr);
				return bDrawn;
			},
			Error);
	}

	bool FMediaPlayerWidget::UnbindDisplay(std::string& Error)
	{
		Error.clear();
		bAcceptingFrames_.store(false, std::memory_order_release);
		if (VideoSurfaceWidget_ && !VideoSurfaceWidget_->IsDisposed())
		{
			std::string Ignored;
			VideoSurfaceWidget_->SetPaintCallback(nullptr, Ignored);
		}
		if (TextureSurface_)
		{
			return TextureSurface_->Unbind(Error);
		}
		return true;
	}

	bool FMediaPlayerWidget::Load(const std::string& Uri, std::string& Error)
	{
		std::shared_ptr<Media::ISession> ActiveSession;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			ActiveSession = Session_;
			if (!ActiveSession)
			{
				Error = DiagnosticMessage_.empty() ? "media.provider_unavailable" : DiagnosticMessage_;
				return false;
			}
		}
		std::uint64_t OpId = 0;
		const bool bOk = ActiveSession->Load(Uri, &OpId, Error);
		if (bOk)
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			CachedState_ = ActiveSession->GetState();
			const auto SrcInfo = ActiveSession->GetSourceInfo();
			if (SrcInfo.VideoWidth > 0 && SrcInfo.VideoHeight > 0)
			{
				VideoWidth_ = SrcInfo.VideoWidth;
				VideoHeight_ = SrcInfo.VideoHeight;
			}
			CachedDurationNs_ = SrcInfo.DurationNanoseconds;
		}
		RefreshControlsUi();
		return bOk;
	}

	bool FMediaPlayerWidget::Play(std::string& Error)
	{
		std::shared_ptr<Media::ISession> ActiveSession;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			ActiveSession = Session_;
			if (!ActiveSession)
			{
				Error = DiagnosticMessage_.empty() ? "media.provider_unavailable" : DiagnosticMessage_;
				return false;
			}
		}
		const bool bOk = ActiveSession->Play(Error);
		if (bOk)
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			CachedState_ = ActiveSession->GetState();
		}
		RefreshControlsUi();
		return bOk;
	}

	bool FMediaPlayerWidget::Pause(std::string& Error)
	{
		std::shared_ptr<Media::ISession> ActiveSession;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			ActiveSession = Session_;
			if (!ActiveSession)
			{
				Error = DiagnosticMessage_.empty() ? "media.provider_unavailable" : DiagnosticMessage_;
				return false;
			}
		}
		const bool bOk = ActiveSession->Pause(Error);
		if (bOk)
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			CachedState_ = ActiveSession->GetState();
		}
		RefreshControlsUi();
		return bOk;
	}

	bool FMediaPlayerWidget::TogglePlayPause(std::string& Error)
	{
		Media::EPlaybackState State = Media::EPlaybackState::Idle;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (Session_)
			{
				State = Session_->GetState();
			}
		}
		if (State == Media::EPlaybackState::Playing)
		{
			return Pause(Error);
		}
		return Play(Error);
	}

	bool FMediaPlayerWidget::Seek(std::int64_t PositionNanoseconds, std::string& Error)
	{
		std::shared_ptr<Media::ISession> ActiveSession;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			ActiveSession = Session_;
			if (!ActiveSession)
			{
				Error = DiagnosticMessage_.empty() ? "media.provider_unavailable" : DiagnosticMessage_;
				return false;
			}
		}
		std::uint64_t OpId = 0;
		const bool bOk = ActiveSession->Seek(PositionNanoseconds, &OpId, Error);
		if (bOk)
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			CachedPositionNs_ = PositionNanoseconds;
		}
		RefreshControlsUi();
		return bOk;
	}

	bool FMediaPlayerWidget::SeekNormalized(double Fraction, std::string& Error)
	{
		const double Clamped = std::clamp(Fraction, 0.0, 1.0);
		std::int64_t DurationNs = -1;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			DurationNs = CachedDurationNs_;
			if (DurationNs <= 0 && Session_)
			{
				DurationNs = Session_->GetTiming().DurationNanoseconds;
				if (DurationNs <= 0)
				{
					DurationNs = Session_->GetSourceInfo().DurationNanoseconds;
				}
			}
		}
		if (DurationNs <= 0)
		{
			Error = "gui_media.duration_unknown";
			return false;
		}
		const auto TargetNs = static_cast<std::int64_t>(std::llround(static_cast<double>(DurationNs) * Clamped));
		return Seek(TargetNs, Error);
	}

	bool FMediaPlayerWidget::SetAspectRatioMode(EAspectRatioMode Mode, std::string& Error)
	{
		Error.clear();
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			AspectRatioMode_ = Mode;
		}
		if (VideoSurfaceWidget_ && !VideoSurfaceWidget_->IsDisposed())
		{
			if (auto Ctx = VideoSurfaceWidget_->GetContext(); Ctx && Ctx->IsOpen())
			{
				Ctx->RequestFrame();
			}
		}
		return true;
	}

	bool FMediaPlayerWidget::AttachExternalSession(std::shared_ptr<Media::ISession> Session, std::string& Error)
	{
		Error.clear();
		if (!Session)
		{
			Error = "gui_media.invalid_session";
			return false;
		}
		std::shared_ptr<Media::ISession> OldOwned;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bSessionOwned_ && Session_)
			{
				OldOwned = std::move(Session_);
			}
			Session_ = std::move(Session);
			bSessionOwned_ = false;
			bProviderAvailable_ = true;
			ProviderId_ = "external";
			DiagnosticMessage_.clear();
			CachedState_ = Session_->GetState();
			const auto Timing = Session_->GetTiming();
			CachedPositionNs_ = Timing.MediaPositionNanoseconds;
			CachedDurationNs_ = Timing.DurationNanoseconds;
			const auto Info = Session_->GetSourceInfo();
			VideoWidth_ = Info.VideoWidth;
			VideoHeight_ = Info.VideoHeight;
		}
		if (OldOwned)
		{
			OldOwned->Close();
		}
		bAcceptingFrames_.store(true, std::memory_order_release);
		RefreshControlsUi();
		return true;
	}

	bool FMediaPlayerWidget::DetachSession(std::string& Error)
	{
		Error.clear();
		bAcceptingFrames_.store(false, std::memory_order_release);
		std::shared_ptr<Media::ISession> OldOwned;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bSessionOwned_ && Session_)
			{
				OldOwned = std::move(Session_);
			}
			else
			{
				Session_.reset();
			}
			bSessionOwned_ = false;
		}
		if (OldOwned)
		{
			OldOwned->Close();
		}
		return UnbindDisplay(Error);
	}

	bool FMediaPlayerWidget::DeliverVideoFrame(const Media::FVideoFrame& Frame, std::string& Error)
	{
		Error.clear();
		if (!bAcceptingFrames_.load(std::memory_order_acquire))
		{
			return true;
		}
		if (!Media::ValidateVideoFrame(Frame, Error))
		{
			return false;
		}
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			VideoWidth_ = Frame.Width;
			VideoHeight_ = Frame.Height;
			CachedPositionNs_ = Frame.MediaPositionNanoseconds;
		}
		ReceivedFrames_.fetch_add(1, std::memory_order_relaxed);

		if (TextureSurface_ && TextureSurface_->IsBound())
		{
			FExternalFrameData ExtFrame;
			ExtFrame.Width = Frame.Width;
			ExtFrame.Height = Frame.Height;
			ExtFrame.StrideBytes = Frame.StrideBytes;
			ExtFrame.Format = EExternalPixelFormat::Rgba8Straight;
			ExtFrame.MountGeneration = TextureSurface_->GetBoundMountGeneration();
			ExtFrame.SequenceNumber = Frame.FrameSequence;
			ExtFrame.Pixels = *Frame.Pixels;
			return TextureSurface_->SubmitFrame(std::move(ExtFrame), Error);
		}
		if (VideoSurfaceWidget_ && !VideoSurfaceWidget_->IsDisposed())
		{
			if (auto Ctx = VideoSurfaceWidget_->GetContext(); Ctx && Ctx->IsOpen())
			{
				Ctx->RequestFrame();
			}
		}
		return true;
	}

	bool FMediaPlayerWidget::Synchronize(std::string& Error)
	{
		Error.clear();
		std::shared_ptr<Media::ISession> ActiveSession;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			ActiveSession = Session_;
		}
		if (ActiveSession)
		{
			const auto Timing = ActiveSession->GetTiming();
			const auto Info = ActiveSession->GetSourceInfo();
			const auto State = ActiveSession->GetState();
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				CachedState_ = State;
				CachedPositionNs_ = Timing.MediaPositionNanoseconds;
				if (Timing.DurationNanoseconds > 0)
				{
					CachedDurationNs_ = Timing.DurationNanoseconds;
				}
				else if (Info.DurationNanoseconds > 0)
				{
					CachedDurationNs_ = Info.DurationNanoseconds;
				}
				if (Info.VideoWidth > 0 && Info.VideoHeight > 0)
				{
					VideoWidth_ = Info.VideoWidth;
					VideoHeight_ = Info.VideoHeight;
				}
			}
		}
		if (TextureSurface_ && TextureSurface_->IsBound())
		{
			bool bUpdated = false;
			if (!TextureSurface_->ConsumePendingFrame(bUpdated, Error))
			{
				return false;
			}
		}
		RefreshControlsUi();
		return true;
	}

	void FMediaPlayerWidget::Close()
	{
		bAcceptingFrames_.store(false, std::memory_order_release);
		std::string Ignored;
		PlayPauseKeySub_.Disconnect(Ignored);
		PlayPauseClickSub_.Disconnect(Ignored);
		ProgressClickSub_.Disconnect(Ignored);
		UnbindDisplay(Ignored);

		std::shared_ptr<Media::ISession> OwnedSession;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bSessionOwned_ && Session_)
			{
				OwnedSession = std::move(Session_);
			}
			else
			{
				Session_.reset();
			}
			bSessionOwned_ = false;
		}
		if (OwnedSession)
		{
			OwnedSession->Close();
		}
	}

	FMediaPlayerStatus FMediaPlayerWidget::GetStatus() const
	{
		FMediaPlayerStatus Status;
		std::lock_guard<std::mutex> Lock(Mutex_);
		Status.State = CachedState_;
		Status.PositionNanoseconds = CachedPositionNs_;
		Status.DurationNanoseconds = CachedDurationNs_;
		Status.VideoWidth = VideoWidth_;
		Status.VideoHeight = VideoHeight_;
		Status.bProviderAvailable = bProviderAvailable_;
		Status.bSessionOwned = bSessionOwned_;
		Status.bDisplayBound = TextureSurface_ && TextureSurface_->IsBound();
		Status.bHasVideoFrame = ReceivedFrames_.load(std::memory_order_relaxed) > 0;
		Status.ReceivedFrames = ReceivedFrames_.load(std::memory_order_relaxed);
		Status.ProviderId = ProviderId_;
		Status.DiagnosticMessage = DiagnosticMessage_;
		return Status;
	}

	FRect FMediaPlayerWidget::ComputeVideoRect(const FRect& Bounds, std::int32_t VideoWidth, std::int32_t VideoHeight,
	                                           EAspectRatioMode Mode) noexcept
	{
		if (Bounds.Width <= 0.0 || Bounds.Height <= 0.0 || VideoWidth <= 0 || VideoHeight <= 0 ||
		    Mode == EAspectRatioMode::Stretch)
		{
			return Bounds;
		}
		const double VideoAspect = static_cast<double>(VideoWidth) / static_cast<double>(VideoHeight);
		const double BoundsAspect = Bounds.Width / Bounds.Height;
		double DrawW = Bounds.Width;
		double DrawH = Bounds.Height;
		if (Mode == EAspectRatioMode::Contain)
		{
			if (VideoAspect > BoundsAspect)
			{
				DrawH = Bounds.Width / VideoAspect;
			}
			else
			{
				DrawW = Bounds.Height * VideoAspect;
			}
		}
		else // Cover
		{
			if (VideoAspect > BoundsAspect)
			{
				DrawW = Bounds.Height * VideoAspect;
			}
			else
			{
				DrawH = Bounds.Width / VideoAspect;
			}
		}
		return FRect{
			Bounds.X + (Bounds.Width - DrawW) * 0.5,
			Bounds.Y + (Bounds.Height - DrawH) * 0.5,
			DrawW,
			DrawH};
	}

	std::string FMediaPlayerWidget::FormatTimeRange(std::int64_t PositionNanoseconds, std::int64_t DurationNanoseconds)
	{
		return FormatTimestamp(PositionNanoseconds) + " / " + FormatTimestamp(DurationNanoseconds);
	}

	void FMediaPlayerWidget::HandleMediaEvent(const Media::FEvent& Event)
	{
		if (!bAcceptingFrames_.load(std::memory_order_acquire))
		{
			return;
		}
		std::function<void(const Media::FEvent&)> UserCb;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			CachedState_ = Event.State;
			CachedPositionNs_ = Event.Timing.MediaPositionNanoseconds;
			if (Event.Timing.DurationNanoseconds > 0)
			{
				CachedDurationNs_ = Event.Timing.DurationNanoseconds;
			}
			if (Event.Type == Media::EEventType::Error && !Event.Error.IsEmpty())
			{
				DiagnosticMessage_ = Event.Error.Code + ": " + Event.Error.Message;
			}
			UserCb = UserOnEvent_;
		}
		if (VideoSurfaceWidget_ && !VideoSurfaceWidget_->IsDisposed())
		{
			if (auto Ctx = VideoSurfaceWidget_->GetContext(); Ctx && Ctx->IsOpen())
			{
				Ctx->RequestFrame();
			}
		}
		if (UserCb)
		{
			UserCb(Event);
		}
	}

	void FMediaPlayerWidget::HandleVideoFrame(const Media::FVideoFrame& Frame)
	{
		std::string Ignored;
		DeliverVideoFrame(Frame, Ignored);
	}

	void FMediaPlayerWidget::RefreshControlsUi()
	{
		if (!RootWidget_ || RootWidget_->IsDisposed())
		{
			return;
		}
		Media::EPlaybackState State = Media::EPlaybackState::Idle;
		std::int64_t PosNs = 0;
		std::int64_t DurNs = -1;
		bool bAvailable = false;
		std::string Diag;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			State = CachedState_;
			PosNs = CachedPositionNs_;
			DurNs = CachedDurationNs_;
			bAvailable = bProviderAvailable_;
			Diag = DiagnosticMessage_;
		}

		std::string Ignored;
		if (!bAvailable)
		{
			RootWidget_->SetClass("vs-gui-media-unavailable", true, Ignored);
			if (VideoSurfaceWidget_ && !VideoSurfaceWidget_->IsDisposed())
			{
				VideoSurfaceWidget_->Set(
					EProperty::Text,
					Diag.empty() ? std::string("Media provider unavailable") : Diag,
					Ignored);
			}
		}
		else
		{
			RootWidget_->SetClass("vs-gui-media-unavailable", false, Ignored);
			if (VideoSurfaceWidget_ && !VideoSurfaceWidget_->IsDisposed())
			{
				VideoSurfaceWidget_->Set(EProperty::Text, std::string(), Ignored);
			}
		}

		if (PlayPauseButton_ && !PlayPauseButton_->IsDisposed())
		{
			PlayPauseButton_->Set(EProperty::Enabled, bAvailable, Ignored);
			PlayPauseButton_->Set(
				EProperty::Text,
				std::string(State == Media::EPlaybackState::Playing ? "Pause" : "Play"),
				Ignored);
		}
		if (ProgressWidget_ && !ProgressWidget_->IsDisposed())
		{
			ProgressWidget_->Set(EProperty::Enabled, bAvailable && DurNs > 0, Ignored);
			int Pct = 0;
			if (DurNs > 0 && PosNs > 0)
			{
				Pct = std::clamp(static_cast<int>(std::llround((static_cast<double>(PosNs) / static_cast<double>(DurNs)) * 100.0)), 0, 100);
			}
			ProgressWidget_->Set(EProperty::Text, std::to_string(Pct) + "%", Ignored);
		}
		if (TimeLabel_ && !TimeLabel_->IsDisposed())
		{
			TimeLabel_->Set(EProperty::Text, FormatTimeRange(PosNs, DurNs), Ignored);
		}
	}
} // namespace VeroScript::Gui::MediaExt
