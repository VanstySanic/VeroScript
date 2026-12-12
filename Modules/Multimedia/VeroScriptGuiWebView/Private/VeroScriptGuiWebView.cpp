// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiWebView.h"
#include <algorithm>
#include <cmath>

namespace VeroScript::Gui::WebViewExt
{
	std::shared_ptr<FWebViewWidget> FWebViewWidget::Create(const FGuiExtensionHostBridge& Host,
	                                                       const FWebViewWidgetOptions& Options,
	                                                       std::string& Error)
	{
		auto View = std::shared_ptr<FWebViewWidget>(new FWebViewWidget());
		if (!View->Initialize(Host, Options, Error))
		{
			return nullptr;
		}
		return View;
	}

	std::shared_ptr<FWebViewWidget> FWebViewWidget::Create(const FWebViewWidgetOptions& Options,
	                                                       std::string& Error)
	{
		return Create(CreateGuiExtensionHostBridge(), Options, Error);
	}

	FWebViewWidget::~FWebViewWidget()
	{
		Close();
	}

	bool FWebViewWidget::Initialize(const FGuiExtensionHostBridge& Host, const FWebViewWidgetOptions& Options,
	                                std::string& Error)
	{
		Error.clear();
		if (!Host.CreateWidget)
		{
			Error = "gui_webview.invalid_host_bridge";
			return false;
		}
		Host_ = Host;
		bRequestedVisible_ = Options.bVisible;
		FocusFallbackTarget_ = Options.FocusFallbackTarget;
		UserOnEvent_ = Options.OnEvent;

		Widget_ = Host_.CreateWidget();
		if (!Widget_)
		{
			Error = "gui_webview.widget_alloc_failed";
			return false;
		}

		std::string WidgetErr;
		Widget_->SetClass("vs-gui-webview", true, WidgetErr);
		Widget_->Set(EProperty::Focusable, true, WidgetErr);
		Widget_->Set(EProperty::ClipContent, true, WidgetErr);

		std::weak_ptr<FWebViewWidget> WeakSelf = shared_from_this();

		FocusSub_ = Widget_->Subscribe(
			Platform::EEventType::FocusGained, false,
			[WeakSelf](FEvent&)
			{
				if (auto Self = WeakSelf.lock())
				{
					std::string Ignored;
					Self->Focus(Ignored);
				}
			},
			WidgetErr);

		BlurSub_ = Widget_->Subscribe(
			Platform::EEventType::FocusLost, false,
			[WeakSelf](FEvent&)
			{
				if (auto Self = WeakSelf.lock())
				{
					std::lock_guard<std::mutex> Lock(Self->Mutex_);
					Self->bFocused_ = false;
				}
			},
			WidgetErr);

		// Tab key hands focus cleanly back to base GUI fallback target.
		KeyDownSub_ = Widget_->Subscribe(
			Platform::EEventType::KeyDown, false,
			[WeakSelf](FEvent& Ev)
			{
				if (Ev.Input.Key == Platform::EKey::Tab)
				{
					if (auto Self = WeakSelf.lock())
					{
						std::shared_ptr<FWidget> Target;
						{
							std::lock_guard<std::mutex> Lock(Self->Mutex_);
							Target = Self->FocusFallbackTarget_.lock();
						}
						std::string Ignored;
						if (Target && Self->ReturnFocusToBaseGui(Target, Ignored))
						{
							Ev.StopPropagation();
							Ev.PreventDefault();
						}
					}
				}
			},
			WidgetErr);

		Widget_->SetLifecycleObserver(
			[WeakSelf](EWidgetLifecycle Stage, std::string&) -> bool
			{
				auto Self = WeakSelf.lock();
				if (!Self) return true;
				std::string Ignored;
				if (Stage == EWidgetLifecycle::LayoutChanged || Stage == EWidgetLifecycle::Mounted)
				{
					Self->SyncBoundsFromLayout(Ignored);
				}
				else if (Stage == EWidgetLifecycle::Unmounted)
				{
					Self->Close();
				}
				return true;
			},
			WidgetErr);

		// Resolve WebView provider: InjectedService > GlobalProviderRegistry.
		std::string ProviderErr;
		std::shared_ptr<WebView::IService> ResolvedService = Options.InjectedService;
		if (!ResolvedService)
		{
			ResolvedService = WebView::GetGlobalProviderRegistry().CreateService(
				Options.PreferredProviderId, ProviderErr);
		}

		if (ResolvedService)
		{
			Caps_ = ResolvedService->GetCapabilities();
			ProviderId_ = ResolvedService->GetProviderId() ? ResolvedService->GetProviderId() : "";
			Service_ = ResolvedService;

			if (Options.ParentHost.Handle != 0 && Options.ParentHost.Kind != WebView::EHostHandleKind::Unknown)
			{
				WebView::FSessionOptions SessOpts;
				SessOpts.ParentHost = Options.ParentHost;
				SessOpts.InitialBounds = WebView::FBounds{0, 0, 1, 1, 1.0f};
				SessOpts.bVisible = Options.bVisible;
				SessOpts.InitialUrl = Options.InitialUrl;
				SessOpts.UserDataFolder = Options.UserDataFolder;
				SessOpts.BrowserExecutableFolder = Options.BrowserExecutableFolder;
				SessOpts.OnEvent = [WeakSelf](const WebView::FEvent& Ev)
				{
					if (auto Self = WeakSelf.lock())
					{
						Self->HandleWebViewEvent(Ev);
					}
				};

				std::string SessErr;
				auto Created = ResolvedService->CreateSession(SessOpts, SessErr);
				if (Created)
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					Session_ = std::move(Created);
					bProviderAvailable_ = true;
					bEffectivelyVisible_ = Options.bVisible;
					AppliedBounds_ = SessOpts.InitialBounds;
				}
				else
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					bProviderAvailable_ = false;
					DiagnosticMessage_ = SessErr.empty() ? "webview.session_create_failed" : SessErr;
					Widget_->SetClass("vs-gui-webview-unavailable", true, WidgetErr);
					Widget_->Set(EProperty::Text, DiagnosticMessage_, WidgetErr);
				}
			}
			else
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				bProviderAvailable_ = false;
				DiagnosticMessage_ = "webview.missing_parent_host: native parent window handle not supplied";
				Widget_->SetClass("vs-gui-webview-unavailable", true, WidgetErr);
				Widget_->Set(EProperty::Text, DiagnosticMessage_, WidgetErr);
			}
		}
		else
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bProviderAvailable_ = false;
			DiagnosticMessage_ = ProviderErr.empty()
				? "webview.provider_unavailable: no native WebView provider registered"
				: ProviderErr;
			Widget_->SetClass("vs-gui-webview-unavailable", true, WidgetErr);
			Widget_->Set(EProperty::Text, DiagnosticMessage_, WidgetErr);
		}

		return true;
	}

	std::shared_ptr<FWidget> FWebViewWidget::GetWidget() const noexcept { return Widget_; }

	std::shared_ptr<WebView::ISession> FWebViewWidget::GetSession() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return Session_;
	}

	bool FWebViewWidget::Navigate(const std::string& Url, std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			Error = DiagnosticMessage_.empty() ? "webview.session_closed" : DiagnosticMessage_;
			return false;
		}
		std::uint64_t NavId = 0;
		return Sess->Navigate(Url, &NavId, Error);
	}

	bool FWebViewWidget::Reload(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "webview.session_closed"; return false; }
		return Sess->Reload(Error);
	}

	bool FWebViewWidget::Stop(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "webview.session_closed"; return false; }
		return Sess->Stop(Error);
	}

	bool FWebViewWidget::GoBack(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "webview.session_closed"; return false; }
		return Sess->GoBack(Error);
	}

	bool FWebViewWidget::GoForward(std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "webview.session_closed"; return false; }
		return Sess->GoForward(Error);
	}

	bool FWebViewWidget::PostMessageToPage(const std::string& Message, std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "webview.session_closed"; return false; }
		return Sess->PostMessageToPage(Message, Error);
	}

	bool FWebViewWidget::ExecuteScript(const std::string& Script, std::string& Error)
	{
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed()) { Error = "webview.session_closed"; return false; }
		return Sess->ExecuteScript(Script, Error);
	}

	bool FWebViewWidget::SetVisible(bool bVisible, std::string& Error)
	{
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bRequestedVisible_ = bVisible;
		}
		return UpdateEffectiveVisibility(Error);
	}

	bool FWebViewWidget::SetModalOccluded(bool bOccluded, std::string& Error)
	{
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bOccludedByModal_ = bOccluded;
		}
		if (Widget_ && !Widget_->IsDisposed())
		{
			std::string Ignored;
			Widget_->SetClass("vs-gui-webview-occluded", bOccluded, Ignored);
		}
		if (bOccluded)
		{
			std::shared_ptr<FWidget> Fallback;
			bool bWasFocused = false;
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				bWasFocused = bFocused_;
				Fallback = FocusFallbackTarget_.lock();
			}
			if (bWasFocused && Fallback)
			{
				std::string Ignored;
				ReturnFocusToBaseGui(Fallback, Ignored);
			}
		}
		return UpdateEffectiveVisibility(Error);
	}

	bool FWebViewWidget::Focus(std::string& Error)
	{
		Error.clear();
		bool bOccluded = false;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bOccluded = bOccludedByModal_ && !Caps_.bSupportsOverlayComposition;
		}
		if (bOccluded)
		{
			Error = "webview.occluded_by_modal";
			return false;
		}
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			Error = "webview.session_closed";
			return false;
		}
		if (!Sess->Focus(Error))
		{
			return false;
		}
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bFocused_ = true;
		}
		return true;
	}

	bool FWebViewWidget::ReturnFocusToBaseGui(const std::shared_ptr<FWidget>& Target, std::string& Error)
	{
		Error.clear();
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bFocused_ = false;
		}
		if (!Widget_ || Widget_->IsDisposed())
		{
			return true;
		}
		auto Ctx = Widget_->GetContext();
		if (!Ctx || !Ctx->IsOpen())
		{
			return true;
		}
		return Ctx->SetFocus(Target, Error);
	}

	void FWebViewWidget::SetFocusFallbackTarget(std::weak_ptr<FWidget> Target)
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		FocusFallbackTarget_ = std::move(Target);
	}

	bool FWebViewWidget::SyncBoundsFromLayout(std::string& Error)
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
		float Scale = 1.0f;
		if (auto Ctx = Widget_->GetContext())
		{
			const double S = Ctx->GetViewport().DisplayScale;
			if (S > 0.0) Scale = static_cast<float>(S);
		}
		WebView::FBounds Bounds;
		Bounds.X = static_cast<std::int32_t>(std::lround(Box.Content.X));
		Bounds.Y = static_cast<std::int32_t>(std::lround(Box.Content.Y));
		Bounds.Width = std::max<std::int32_t>(0, static_cast<std::int32_t>(std::lround(Box.Content.Width)));
		Bounds.Height = std::max<std::int32_t>(0, static_cast<std::int32_t>(std::lround(Box.Content.Height)));
		Bounds.DisplayScale = Scale;
		return ApplyBounds(Bounds, Error);
	}

	bool FWebViewWidget::ApplyBounds(const WebView::FBounds& Bounds, std::string& Error)
	{
		Error.clear();
		if (!WebView::ValidateBounds(Bounds, Error))
		{
			return false;
		}
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (AppliedBounds_.X == Bounds.X && AppliedBounds_.Y == Bounds.Y &&
			    AppliedBounds_.Width == Bounds.Width && AppliedBounds_.Height == Bounds.Height &&
			    std::abs(AppliedBounds_.DisplayScale - Bounds.DisplayScale) < 0.001f)
			{
				return true;
			}
			AppliedBounds_ = Bounds;
		}
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			return true;
		}
		return Sess->SetBounds(Bounds, Error);
	}

	void FWebViewWidget::NotifyParentClosing()
	{
		bAcceptingEvents_.store(false, std::memory_order_release);
		auto Sess = GetSession();
		if (Sess && !Sess->IsClosed())
		{
			Sess->NotifyParentClosing();
		}
	}

	void FWebViewWidget::Close()
	{
		bAcceptingEvents_.store(false, std::memory_order_release);
		std::string Ignored;
		FocusSub_.Disconnect(Ignored);
		BlurSub_.Disconnect(Ignored);
		KeyDownSub_.Disconnect(Ignored);

		std::shared_ptr<FWidget> Fallback;
		bool bWasFocused = false;
		std::shared_ptr<WebView::ISession> Sess;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			bWasFocused = bFocused_;
			bFocused_ = false;
			bEffectivelyVisible_ = false;
			Fallback = FocusFallbackTarget_.lock();
			Sess = std::move(Session_);
		}
		if (bWasFocused && Fallback && Widget_ && !Widget_->IsDisposed())
		{
			if (auto Ctx = Widget_->GetContext(); Ctx && Ctx->IsOpen())
			{
				Ctx->SetFocus(Fallback, Ignored);
			}
		}
		if (Sess && !Sess->IsClosed())
		{
			Sess->Close();
		}
	}

	FWebViewWidgetStatus FWebViewWidget::GetStatus() const
	{
		FWebViewWidgetStatus Status;
		std::lock_guard<std::mutex> Lock(Mutex_);
		Status.bProviderAvailable = bProviderAvailable_;
		Status.bSessionActive = Session_ && !Session_->IsClosed();
		Status.bReady = bReady_;
		Status.bRequestedVisible = bRequestedVisible_;
		Status.bEffectivelyVisible = bEffectivelyVisible_;
		Status.bOccludedByModal = bOccludedByModal_;
		Status.bFocused = bFocused_;
		Status.bSupportsOverlayComposition = Caps_.bSupportsOverlayComposition;
		Status.AppliedBounds = AppliedBounds_;
		Status.ProviderId = ProviderId_;
		Status.DiagnosticMessage = DiagnosticMessage_;
		return Status;
	}

	void FWebViewWidget::HandleWebViewEvent(const WebView::FEvent& Event)
	{
		if (!bAcceptingEvents_.load(std::memory_order_acquire))
		{
			return;
		}
		std::function<void(const WebView::FEvent&)> Cb;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (Event.Type == WebView::EEventType::Ready)
			{
				bReady_ = true;
			}
			else if (Event.Type == WebView::EEventType::FocusChanged)
			{
				bFocused_ = Event.bFocused;
			}
			else if (Event.Type == WebView::EEventType::NavigationFailed)
			{
				DiagnosticMessage_ = Event.ErrorMessage;
			}
			Cb = UserOnEvent_;
		}
		if (Cb)
		{
			Cb(Event);
		}
	}

	bool FWebViewWidget::UpdateEffectiveVisibility(std::string& Error)
	{
		Error.clear();
		bool bShouldShow = false;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			const bool bHideForOcclusion = bOccludedByModal_ && !Caps_.bSupportsOverlayComposition;
			bShouldShow = bRequestedVisible_ && !bHideForOcclusion;
			bEffectivelyVisible_ = bShouldShow;
		}
		auto Sess = GetSession();
		if (!Sess || Sess->IsClosed())
		{
			return true;
		}
		return Sess->SetVisible(bShouldShow, Error);
	}
} // namespace VeroScript::Gui::WebViewExt
