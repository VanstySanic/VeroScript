// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiCef.h"
#include <algorithm>
#include <cmath>

namespace VeroScript::Gui::CefExt
{
	namespace
	{
		Cef::EMouseButton MapMouseButton(std::int32_t Button) noexcept
		{
			switch (Button)
			{
			case 2: return Cef::EMouseButton::Middle;
			case 3: return Cef::EMouseButton::Right;
			default: return Cef::EMouseButton::Left;
			}
		}

		std::int32_t MapPlatformKeyToWinVk(Platform::EKey Key) noexcept
		{
			const auto Raw = static_cast<std::uint32_t>(Key);
			// Printable ASCII / basic control keys
			if (Raw >= 0x20u && Raw <= 0x7Eu)
			{
				if (Raw >= 'a' && Raw <= 'z')
				{
					return static_cast<std::int32_t>(Raw - 'a' + 'A');
				}
				return static_cast<std::int32_t>(Raw);
			}
			switch (Key)
			{
			case Platform::EKey::Enter: return 0x0D;
			case Platform::EKey::Tab: return 0x09;
			case Platform::EKey::Backspace: return 0x08;
			case Platform::EKey::Escape: return 0x1B;
			case Platform::EKey::Space: return 0x20;
			case Platform::EKey::Left: return 0x25;
			case Platform::EKey::Up: return 0x26;
			case Platform::EKey::Right: return 0x27;
			case Platform::EKey::Down: return 0x28;
			case Platform::EKey::Delete: return 0x2E;
			case Platform::EKey::Home: return 0x24;
			case Platform::EKey::End: return 0x23;
			default: return static_cast<std::int32_t>(Raw);
			}
		}
	} // namespace

	std::shared_ptr<FCefViewWidget> FCefViewWidget::Create(const FGuiExtensionHostBridge& Host,
	                                                       Cef::FBrowserService* Service,
	                                                       const FCefViewOptions& Options,
	                                                       std::string& Error)
	{
		auto View = std::shared_ptr<FCefViewWidget>(new FCefViewWidget());
		if (!View->Initialize(Host, Service, Options, Error))
		{
			return nullptr;
		}
		return View;
	}

	std::shared_ptr<FCefViewWidget> FCefViewWidget::Create(Cef::FBrowserService* Service,
	                                                       const FCefViewOptions& Options,
	                                                       std::string& Error)
	{
		return Create(CreateGuiExtensionHostBridge(), Service, Options, Error);
	}

	FCefViewWidget::~FCefViewWidget()
	{
		Close();
	}

	bool FCefViewWidget::Initialize(const FGuiExtensionHostBridge& Host, Cef::FBrowserService* Service,
	                                const FCefViewOptions& Options, std::string& Error)
	{
		Error.clear();
		if (!Host.CreateWidget)
		{
			Error = "gui_cef.invalid_host_bridge";
			return false;
		}
		Host_ = Host;
		Service_ = Service;
		bPremultipliedAlpha_ = Options.bPremultipliedAlpha;
		Width_ = std::max<std::int32_t>(1, Options.InitialWidth);
		Height_ = std::max<std::int32_t>(1, Options.InitialHeight);
		DeviceScaleFactor_ = Options.DeviceScaleFactor > 0.0f ? Options.DeviceScaleFactor : 1.0f;
		CurrentUrl_ = Options.InitialUrl;
		UserOnLoadEnd_ = Options.OnLoadEnd;
		UserOnLoadError_ = Options.OnLoadError;
		UserOnHostMessage_ = Options.OnHostMessage;
		UserOnClosed_ = Options.OnClosed;

		Widget_ = Host_.CreateWidget();
		if (!Widget_)
		{
			Error = "gui_cef.widget_alloc_failed";
			return false;
		}

		std::string WidgetErr;
		Widget_->SetClass("vs-gui-cef-view", true, WidgetErr);
		Widget_->Set(EProperty::Focusable, true, WidgetErr);
		Widget_->Set(EProperty::ClipContent, true, WidgetErr);

		FExternalTextureOptions TexOpts;
		TexOpts.MaxQueuedFrames = std::max<std::size_t>(1, Options.MaxQueuedFrames);
		TextureSurface_ = FExternalTextureSurface::Create(TexOpts);

		std::weak_ptr<FCefViewWidget> WeakSelf = shared_from_this();

		// Wire pointer, wheel, keyboard, text, and focus forwarding.
		MoveSub_ = Widget_->Subscribe(
			Platform::EEventType::PointerMove, false,
			[WeakSelf](FEvent& Ev)
			{
				if (auto Self = WeakSelf.lock())
				{
					auto Sess = Self->GetSession();
					if (Sess && !Sess->IsClosed())
					{
						std::string Ignored;
						Sess->SendMouseMove(Self->ToCefMouseEvent(Ev.Input), false, Ignored);
					}
				}
			},
			WidgetErr);

		DownSub_ = Widget_->Subscribe(
			Platform::EEventType::PointerDown, false,
			[WeakSelf](FEvent& Ev)
			{
				if (auto Self = WeakSelf.lock())
				{
					auto Sess = Self->GetSession();
					if (Sess && !Sess->IsClosed())
					{
						std::string Ignored;
						Self->SetFocus(true, Ignored);
						Sess->SendMouseClick(Self->ToCefMouseEvent(Ev.Input),
						                     MapMouseButton(Ev.Input.Button), false, 1, Ignored);
					}
				}
				Ev.StopPropagation();
				Ev.PreventDefault();
			},
			WidgetErr);

		UpSub_ = Widget_->Subscribe(
			Platform::EEventType::PointerUp, false,
			[WeakSelf](FEvent& Ev)
			{
				if (auto Self = WeakSelf.lock())
				{
					auto Sess = Self->GetSession();
					if (Sess && !Sess->IsClosed())
					{
						std::string Ignored;
						Sess->SendMouseClick(Self->ToCefMouseEvent(Ev.Input),
						                     MapMouseButton(Ev.Input.Button), true, 1, Ignored);
					}
				}
				Ev.StopPropagation();
				Ev.PreventDefault();
			},
			WidgetErr);

		WheelSub_ = Widget_->Subscribe(
			Platform::EEventType::Wheel, false,
			[WeakSelf](FEvent& Ev)
			{
				if (auto Self = WeakSelf.lock())
				{
					auto Sess = Self->GetSession();
					if (Sess && !Sess->IsClosed())
					{
						std::string Ignored;
						Sess->SendMouseWheel(Self->ToCefMouseEvent(Ev.Input),
						                     static_cast<int>(std::lround(Ev.Input.DeltaX * 120.0)),
						                     static_cast<int>(std::lround(Ev.Input.DeltaY * 120.0)), Ignored);
					}
				}
				Ev.StopPropagation();
				Ev.PreventDefault();
			},
			WidgetErr);

		KeyDownSub_ = Widget_->Subscribe(
			Platform::EEventType::KeyDown, false,
			[WeakSelf](FEvent& Ev)
			{
				if (auto Self = WeakSelf.lock())
				{
					auto Sess = Self->GetSession();
					if (Sess && !Sess->IsClosed())
					{
						Cef::FKeyEvent KeyEv;
						KeyEv.WindowsKeyCode = MapPlatformKeyToWinVk(Ev.Input.Key);
						KeyEv.NativeKeyCode = Ev.Input.ScanCode;
						KeyEv.Modifiers = Ev.Input.Modifiers;
						KeyEv.bKeyDown = true;
						KeyEv.bIsChar = false;
						std::string Ignored;
						Sess->SendKeyEvent(KeyEv, Ignored);
					}
				}
				Ev.StopPropagation();
				Ev.PreventDefault();
			},
			WidgetErr);

		KeyUpSub_ = Widget_->Subscribe(
			Platform::EEventType::KeyUp, false,
			[WeakSelf](FEvent& Ev)
			{
				if (auto Self = WeakSelf.lock())
				{
					auto Sess = Self->GetSession();
					if (Sess && !Sess->IsClosed())
					{
						Cef::FKeyEvent KeyEv;
						KeyEv.WindowsKeyCode = MapPlatformKeyToWinVk(Ev.Input.Key);
						KeyEv.NativeKeyCode = Ev.Input.ScanCode;
						KeyEv.Modifiers = Ev.Input.Modifiers;
						KeyEv.bKeyDown = false;
						KeyEv.bIsChar = false;
						std::string Ignored;
						Sess->SendKeyEvent(KeyEv, Ignored);
					}
				}
				Ev.StopPropagation();
				Ev.PreventDefault();
			},
			WidgetErr);

		TextSub_ = Widget_->Subscribe(
			Platform::EEventType::TextInput, false,
			[WeakSelf](FEvent& Ev)
			{
				if (auto Self = WeakSelf.lock())
				{
					auto Sess = Self->GetSession();
					if (Sess && !Sess->IsClosed())
					{
						for (unsigned char Ch : Ev.Input.Text)
						{
							Cef::FKeyEvent CharEv;
							CharEv.WindowsKeyCode = static_cast<std::int32_t>(Ch);
							CharEv.Character = static_cast<char16_t>(Ch);
							CharEv.bKeyDown = true;
							CharEv.bIsChar = true;
							std::string Ignored;
							Sess->SendKeyEvent(CharEv, Ignored);
						}
					}
				}
				Ev.StopPropagation();
				Ev.PreventDefault();
			},
			WidgetErr);

		FocusSub_ = Widget_->Subscribe(
			Platform::EEventType::FocusGained, false,
			[WeakSelf](FEvent&)
			{
				if (auto Self = WeakSelf.lock())
				{
					std::string Ignored;
					Self->SetFocus(true, Ignored);
				}
			},
			WidgetErr);

		BlurSub_ = Widget_->Subscribe(
			Platform::EEventType::FocusLost, false,
			[WeakSelf](FEvent&)
			{
				if (auto Self = WeakSelf.lock())
				{
					std::string Ignored;
					Self->SetFocus(false, Ignored);
				}
			},
			WidgetErr);

		Widget_->SetLifecycleObserver(
			[WeakSelf](EWidgetLifecycle Stage, std::string&) -> bool
			{
				auto Self = WeakSelf.lock();
				if (!Self) return true;
				std::string Ignored;
				if (Stage == EWidgetLifecycle::LayoutChanged)
				{
					Self->SyncLayoutToSession(Ignored);
				}
				else if (Stage == EWidgetLifecycle::Unmounted)
				{
					Self->Close();
				}
				return true;
			},
			WidgetErr);

		if (Service_ && Service_->IsInitialized())
		{
			Cef::FSessionOptions SessOpts;
			SessOpts.InitialUrl = Options.InitialUrl;
			SessOpts.Width = Width_;
			SessOpts.Height = Height_;
			SessOpts.DeviceScaleFactor = DeviceScaleFactor_;
			SessOpts.WindowlessFrameRate = std::clamp(Options.WindowlessFrameRate, 1, 120);
			SessOpts.OnPaint = [WeakSelf](const Cef::FPaintFrame& Frame)
			{
				if (auto Self = WeakSelf.lock())
				{
					Self->HandlePaint(Frame);
				}
			};
			SessOpts.OnLoadEnd = [WeakSelf](const std::string& Url, int StatusCode)
			{
				if (auto Self = WeakSelf.lock())
				{
					Self->HandleLoadEnd(Url, StatusCode);
				}
			};
			SessOpts.OnLoadError = [WeakSelf](int Code, const std::string& Text, const std::string& FailedUrl)
			{
				if (auto Self = WeakSelf.lock())
				{
					Self->HandleLoadError(Code, Text, FailedUrl);
				}
			};
			SessOpts.OnHostMessage = [WeakSelf](const std::string& Msg)
			{
				if (auto Self = WeakSelf.lock())
				{
					Self->HandleHostMessage(Msg);
				}
			};
			SessOpts.OnClosed = [WeakSelf]()
			{
				if (auto Self = WeakSelf.lock())
				{
					Self->HandleSessionClosed();
				}
			};

			std::string SessErr;
			auto Created = Service_->CreateSession(SessOpts, SessErr);
			if (Created)
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				Session_ = std::move(Created);
			}
			else
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				DiagnosticMessage_ = SessErr.empty() ? "cef.session_create_failed" : SessErr;
				Widget_->SetClass("vs-gui-cef-unavailable", true, WidgetErr);
				Widget_->Set(EProperty::Text, DiagnosticMessage_, WidgetErr);
			}
		}
		else
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			DiagnosticMessage_ = "cef.service_unavailable: CEF browser service is not initialized";
			Widget_->SetClass("vs-gui-cef-unavailable", true, WidgetErr);
			Widget_->Set(EProperty::Text, DiagnosticMessage_, WidgetErr);
		}

		return true;
	}

	std::shared_ptr<FWidget> FCefViewWidget::GetWidget() const noexcept { return Widget_; }
	std::shared_ptr<FExternalTextureSurface> FCefViewWidget::GetExternalTextureSurface() const noexcept { return TextureSurface_; }

	std::shared_ptr<Cef::IBrowserSession> FCefViewWidget::GetSession() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return Session_;
	}

	bool FCefViewWidget::BindGraphicsDevice(const std::shared_ptr<Graphics::IDevice>& Device, std::string& Error)
	{
		Error.clear();
		if (!Widget_ || !TextureSurface_)
		{
			Error = "gui_cef.not_initialized";
			return false;
		}
		if (!TextureSurface_->BindWidget(Widget_, Device, Error))
		{
			return false;
		}
		std::weak_ptr<FCefViewWidget> WeakSelf = shared_from_this();
		return Widget_->SetPaintCallback(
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
					return true;
				}
				auto Texture = Self->TextureSurface_->GetTexture();
				if (!Texture || !Texture->IsOpen())
				{
					return true;
				}
				const FRect Bounds = Canvas.GetBounds();
				if (!Canvas.PushClip(Bounds, PaintErr))
				{
					return false;
				}
				const bool bDrawn = Canvas.DrawTexture(Bounds, Texture, {1.0f, 1.0f, 1.0f, 1.0f}, PaintErr);
				std::string PopErr;
				Canvas.PopClip(PopErr);
				return bDrawn;
			},
			Error);
	}

	bool FCefViewWidget::UnbindDisplay(std::string& Error)
	{
		Error.clear();
		if (Widget_ && !Widget_->IsDisposed())
		{
			std::string Ignored;
			Widget_->SetPaintCallback(nullptr, Ignored);
		}
		if (TextureSurface_)
		{
			return TextureSurface_->Unbind(Error);
		}
		return true;
	}

	bool FCefViewWidget::Navigate(const std::string& Url, std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			Error = "gui_cef.session_closed";
			return false;
		}
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			CurrentUrl_ = Url;
		}
		return Sess->Navigate(Url, Error);
	}

	bool FCefViewWidget::Reload(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "gui_cef.session_closed"; return false; }
		return Sess->Reload(Error);
	}

	bool FCefViewWidget::StopLoad(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "gui_cef.session_closed"; return false; }
		return Sess->StopLoad(Error);
	}

	bool FCefViewWidget::GoBack(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "gui_cef.session_closed"; return false; }
		return Sess->GoBack(Error);
	}

	bool FCefViewWidget::GoForward(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "gui_cef.session_closed"; return false; }
		return Sess->GoForward(Error);
	}

	bool FCefViewWidget::Resize(std::int32_t Width, std::int32_t Height, float DeviceScaleFactor, std::string& Error)
	{
		if (Width <= 0 || Height <= 0 || DeviceScaleFactor <= 0.0f)
		{
			Error = "gui_cef.invalid_dimensions";
			return false;
		}
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			Width_ = Width;
			Height_ = Height;
			DeviceScaleFactor_ = DeviceScaleFactor;
		}
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			Error = "gui_cef.session_closed";
			return false;
		}
		return Sess->Resize(Width, Height, DeviceScaleFactor, Error);
	}

	bool FCefViewWidget::SetHidden(bool bHidden, std::string& Error)
	{
		Error.clear();
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bHidden_ = bHidden;
		}
		if (Widget_ && !Widget_->IsDisposed())
		{
			std::string Ignored;
			Widget_->Set(EProperty::Visibility, bHidden ? EVisibility::Hidden : EVisibility::Visible, Ignored);
		}
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			return true;
		}
		return Sess->SetHidden(bHidden, Error);
	}

	bool FCefViewWidget::SetFocus(bool bFocused, std::string& Error)
	{
		Error.clear();
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bFocused_ = bFocused;
		}
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			return true;
		}
		return Sess->SetFocus(bFocused, Error);
	}

	bool FCefViewWidget::PostMessageToPage(const std::string& Message, std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "gui_cef.session_closed"; return false; }
		return Sess->PostMessageToPage(Message, Error);
	}

	bool FCefViewWidget::ExecuteJavaScript(const std::string& Code, std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "gui_cef.session_closed"; return false; }
		return Sess->ExecuteJavaScript(Code, Error);
	}

	bool FCefViewWidget::Synchronize(std::string& Error)
	{
		Error.clear();
		if (Service_ && Service_->IsInitialized())
		{
			Service_->DoMessageLoopWork();
		}
		if (TextureSurface_ && TextureSurface_->IsBound())
		{
			bool bUpdated = false;
			if (!TextureSurface_->ConsumePendingFrame(bUpdated, Error))
			{
				return false;
			}
		}
		return true;
	}

	bool FCefViewWidget::SyncLayoutToSession(std::string& Error)
	{
		Error.clear();
		if (!Widget_ || Widget_->IsDisposed() || !Widget_->HasLayout())
		{
			return true;
		}
		FLayoutBox Box;
		if (!Widget_->GetLayout(Box, Error))
		{
			return false;
		}
		const auto W = static_cast<std::int32_t>(std::lround(Box.Content.Width));
		const auto H = static_cast<std::int32_t>(std::lround(Box.Content.Height));
		float Scale = 1.0f;
		if (auto Ctx = Widget_->GetContext())
		{
			const double S = Ctx->GetViewport().DisplayScale;
			if (S > 0.0) Scale = static_cast<float>(S);
		}
		if (W <= 0 || H <= 0)
		{
			return true;
		}
		bool bChanged = false;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (Width_ != W || Height_ != H || std::abs(DeviceScaleFactor_ - Scale) > 0.001f)
			{
				bChanged = true;
			}
		}
		if (bChanged)
		{
			return Resize(W, H, Scale, Error);
		}
		return true;
	}

	void FCefViewWidget::Close()
	{
		bAcceptingCallbacks_.store(false, std::memory_order_release);
		std::string Ignored;
		MoveSub_.Disconnect(Ignored);
		DownSub_.Disconnect(Ignored);
		UpSub_.Disconnect(Ignored);
		WheelSub_.Disconnect(Ignored);
		KeyDownSub_.Disconnect(Ignored);
		KeyUpSub_.Disconnect(Ignored);
		TextSub_.Disconnect(Ignored);
		FocusSub_.Disconnect(Ignored);
		BlurSub_.Disconnect(Ignored);

		UnbindDisplay(Ignored);

		std::shared_ptr<Cef::IBrowserSession> Sess;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			Sess = std::move(Session_);
			bFocused_ = false;
		}
		if (Sess && !Sess->IsClosed())
		{
			Sess->Close();
		}
	}

	FCefViewStatus FCefViewWidget::GetStatus() const
	{
		FCefViewStatus Status;
		std::lock_guard<std::mutex> Lock(Mutex_);
		Status.bSessionActive = Session_ && !Session_->IsClosed();
		Status.bHidden = bHidden_;
		Status.bFocused = bFocused_;
		Status.bDisplayBound = TextureSurface_ && TextureSurface_->IsBound();
		Status.Width = Width_;
		Status.Height = Height_;
		Status.DeviceScaleFactor = DeviceScaleFactor_;
		Status.PaintedFrames = PaintedFrames_.load(std::memory_order_relaxed);
		Status.DiscardedLateFrames = DiscardedLateFrames_.load(std::memory_order_relaxed);
		Status.CurrentUrl = CurrentUrl_;
		Status.DiagnosticMessage = DiagnosticMessage_;
		return Status;
	}

	void FCefViewWidget::HandlePaint(const Cef::FPaintFrame& Frame)
	{
		if (!bAcceptingCallbacks_.load(std::memory_order_acquire))
		{
			DiscardedLateFrames_.fetch_add(1, std::memory_order_relaxed);
			return;
		}
		std::string Err;
		if (!Cef::ValidatePaintFrame(Frame, Err))
		{
			return;
		}
		PaintedFrames_.fetch_add(1, std::memory_order_relaxed);

		if (TextureSurface_ && TextureSurface_->IsBound())
		{
			FExternalFrameData ExtFrame;
			ExtFrame.Width = Frame.Width;
			ExtFrame.Height = Frame.Height;
			ExtFrame.StrideBytes = Frame.StrideBytes;
			ExtFrame.Format = bPremultipliedAlpha_
				? EExternalPixelFormat::Bgra8Premultiplied
				: EExternalPixelFormat::Bgra8Straight;
			ExtFrame.MountGeneration = TextureSurface_->GetBoundMountGeneration();
			ExtFrame.SequenceNumber = Frame.FrameSequence;
			ExtFrame.Pixels = *Frame.BgraPixels;
			std::string SubmitErr;
			TextureSurface_->SubmitFrame(std::move(ExtFrame), SubmitErr);
		}
		else if (Widget_ && !Widget_->IsDisposed())
		{
			if (auto Ctx = Widget_->GetContext(); Ctx && Ctx->IsOpen())
			{
				Ctx->RequestFrame();
			}
		}
	}

	void FCefViewWidget::HandleLoadEnd(const std::string& Url, int HttpStatusCode)
	{
		if (!bAcceptingCallbacks_.load(std::memory_order_acquire))
		{
			return;
		}
		std::function<void(const std::string&, int)> Cb;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			CurrentUrl_ = Url;
			Cb = UserOnLoadEnd_;
		}
		if (Cb) Cb(Url, HttpStatusCode);
	}

	void FCefViewWidget::HandleLoadError(int ErrorCode, const std::string& ErrorText, const std::string& FailedUrl)
	{
		if (!bAcceptingCallbacks_.load(std::memory_order_acquire))
		{
			return;
		}
		std::function<void(int, const std::string&, const std::string&)> Cb;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			DiagnosticMessage_ = ErrorText;
			Cb = UserOnLoadError_;
		}
		if (Cb) Cb(ErrorCode, ErrorText, FailedUrl);
	}

	void FCefViewWidget::HandleHostMessage(const std::string& Message)
	{
		if (!bAcceptingCallbacks_.load(std::memory_order_acquire))
		{
			return;
		}
		std::function<void(const std::string&)> Cb;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			Cb = UserOnHostMessage_;
		}
		if (Cb) Cb(Message);
	}

	void FCefViewWidget::HandleSessionClosed()
	{
		std::function<void()> Cb;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			Cb = UserOnClosed_;
		}
		if (Cb) Cb();
	}

	Cef::FMouseEvent FCefViewWidget::ToCefMouseEvent(const Platform::FEvent& Input) const
	{
		Cef::FMouseEvent Out;
		double LocalX = Input.X;
		double LocalY = Input.Y;
		if (Widget_ && Widget_->HasLayout())
		{
			FLayoutBox Box;
			std::string Ignored;
			if (Widget_->GetLayout(Box, Ignored))
			{
				LocalX -= Box.Content.X;
				LocalY -= Box.Content.Y;
			}
		}
		Out.X = static_cast<std::int32_t>(std::lround(LocalX));
		Out.Y = static_cast<std::int32_t>(std::lround(LocalY));
		Out.Modifiers = Input.Modifiers;
		return Out;
	}
} // namespace VeroScript::Gui::CefExt
