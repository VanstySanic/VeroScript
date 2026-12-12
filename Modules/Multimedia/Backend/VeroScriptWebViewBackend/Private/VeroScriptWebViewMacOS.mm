// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptWebViewBackend.h"

#if defined(__APPLE__)
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>

#include <atomic>
#include <mutex>

@interface VeroScriptWKDelegate : NSObject <WKNavigationDelegate, WKScriptMessageHandler>
@property (nonatomic, assign) void* SessionPtr;
@end

namespace VeroScript::WebView::Backend
{
	namespace
	{
		class FWKWebViewSession final : public ISession
		{
		public:
			FWKWebViewSession(std::uint64_t Id, const FSessionOptions& Options)
				: Guard_(Id, Options.OnEvent),
				  ParentView_((__bridge NSView*)reinterpret_cast<void*>(Options.ParentHost.Handle)),
				  ParentOwner_(Options.ParentHost.Owner),
				  Bounds_(Options.InitialBounds),
				  bVisible_(Options.bVisible)
			{
				WKWebViewConfiguration* Config = [[WKWebViewConfiguration alloc] init];
				Delegate_ = [[VeroScriptWKDelegate alloc] init];
				Delegate_.SessionPtr = this;
				[Config.userContentController addScriptMessageHandler:Delegate_ name:@"veroscript"];

				NSRect Frame = NSMakeRect(Bounds_.X, Bounds_.Y, Bounds_.Width, Bounds_.Height);
				WebView_ = [[WKWebView alloc] initWithFrame:Frame configuration:Config];
				WebView_.navigationDelegate = Delegate_;
				[WebView_ setHidden:!bVisible_];
				if (ParentView_)
				{
					[ParentView_ addSubview:WebView_];
				}
				bReady_.store(true, std::memory_order_release);

				FEvent ReadyEv;
				ReadyEv.Type = EEventType::Ready;
				Guard_.EmitEvent(std::move(ReadyEv), false);

				if (!Options.InitialUrl.empty())
				{
					std::string Err;
					Navigate(Options.InitialUrl, nullptr, Err);
				}
			}

			~FWKWebViewSession() override { Close(); }

			std::uint64_t GetSessionId() const noexcept override { return Guard_.GetSessionId(); }
			bool IsReady() const noexcept override { return bReady_.load(std::memory_order_acquire) && !Guard_.IsClosed(); }
			bool IsClosed() const noexcept override { return Guard_.IsClosed(); }

			bool Navigate(const std::string& Url, std::uint64_t* OutNavigationId, std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				const std::uint64_t NavId = Guard_.BeginNavigation();
				if (OutNavigationId) *OutNavigationId = NavId;
				NSString* Str = [NSString stringWithUTF8String:Url.c_str()];
				NSURL* NsUrl = [NSURL URLWithString:Str];
				if (!NsUrl) { Error = "wkwebview.invalid_url"; return false; }
				[WebView_ loadRequest:[NSURLRequest requestWithURL:NsUrl]];
				Error.clear();
				return true;
			}

			bool Reload(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				[WebView_ reload];
				return true;
			}

			bool Stop(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				[WebView_ stopLoading];
				return true;
			}

			bool GoBack(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				if ([WebView_ canGoBack]) [WebView_ goBack];
				return true;
			}

			bool GoForward(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				if ([WebView_ canGoForward]) [WebView_ goForward];
				return true;
			}

			bool PostMessageToPage(const std::string& Message, std::string& Error) override
			{
				std::string Escaped;
				Escaped.reserve(Message.size() + 8);
				for (char C : Message)
				{
					switch (C)
					{
					case '\\': Escaped += "\\\\"; break;
					case '\'': Escaped += "\\'"; break;
					case '\n': Escaped += "\\n"; break;
					case '\r': Escaped += "\\r"; break;
					default: Escaped.push_back(C); break;
					}
				}
				return ExecuteScript("if(window.__veroscriptReceive){window.__veroscriptReceive('" + Escaped + "');}", Error);
			}

			bool ExecuteScript(const std::string& Script, std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				NSString* NsJs = [NSString stringWithUTF8String:Script.c_str()];
				[WebView_ evaluateJavaScript:NsJs completionHandler:nil];
				Error.clear();
				return true;
			}

			bool SetBounds(const FBounds& Bounds, std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				if (!ValidateBounds(Bounds, Error)) return false;
				Bounds_ = Bounds;
				[WebView_ setFrame:NSMakeRect(Bounds.X, Bounds.Y, Bounds.Width, Bounds.Height)];
				return true;
			}

			bool SetVisible(bool bVisible, std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				bVisible_ = bVisible;
				[WebView_ setHidden:!bVisible];
				return true;
			}

			bool Focus(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "wkwebview.closed"; return false; }
				if (WebView_.window) [WebView_.window makeFirstResponder:WebView_];
				FEvent Ev;
				Ev.Type = EEventType::FocusChanged;
				Ev.bFocused = true;
				Guard_.EmitEvent(std::move(Ev), false);
				return true;
			}

			void NotifyParentClosing() override { Close(); }

			void Close() override
			{
				if (Guard_.IsClosed()) return;
				Guard_.Close();
				bReady_.store(false, std::memory_order_release);
				if (WebView_)
				{
					[WebView_.configuration.userContentController removeScriptMessageHandlerForName:@"veroscript"];
					WebView_.navigationDelegate = nil;
					[WebView_ removeFromSuperview];
					WebView_ = nil;
				}
				if (Delegate_)
				{
					Delegate_.SessionPtr = nullptr;
					Delegate_ = nil;
				}
				ParentView_ = nil;
				ParentOwner_.reset();
			}

			void OnDidFinishNavigation(const std::string& Url)
			{
				FEvent Ev;
				Ev.Type = EEventType::NavigationCompleted;
				Ev.NavigationId = Guard_.GetCurrentNavigationId();
				Ev.Url = Url;
				Guard_.EmitEvent(std::move(Ev), false);
			}

			void OnDidFailNavigation(std::int32_t Code, const std::string& Msg)
			{
				FEvent Ev;
				Ev.Type = EEventType::NavigationFailed;
				Ev.NavigationId = Guard_.GetCurrentNavigationId();
				Ev.ErrorCode = Code;
				Ev.ErrorMessage = Msg;
				Guard_.EmitEvent(std::move(Ev), false);
			}

			void OnScriptMessage(const std::string& Body)
			{
				FEvent Ev;
				Ev.Type = EEventType::MessageReceived;
				Ev.Message = Body;
				Guard_.EmitEvent(std::move(Ev), false);
			}

		private:
			FSessionEventGuard Guard_;
			NSView* ParentView_ = nil;
			std::shared_ptr<const void> ParentOwner_;
			FBounds Bounds_;
			bool bVisible_ = true;
			WKWebView* WebView_ = nil;
			VeroScriptWKDelegate* Delegate_ = nil;
			std::atomic<bool> bReady_{false};
		};

		class FWKWebViewService final : public IService
		{
		public:
			const char* GetProviderId() const noexcept override { return "wkwebview"; }
			FCapabilities GetCapabilities() const noexcept override
			{
				FCapabilities Caps;
				Caps.ProviderId = "wkwebview";
				Caps.RequiredHostKind = EHostHandleKind::CocoaNSView;
				Caps.bRequiresMainUiThread = true;
				Caps.bSupportsCustomUserDataFolder = false;
				Caps.bSupportsDevTools = true;
				Caps.bSupportsOverlayComposition = false;
				Caps.RuntimeVersion = "WKWebView";
				return Caps;
			}
			std::shared_ptr<ISession> CreateSession(const FSessionOptions& Options, std::string& Error) override
			{
				if (!ValidateSessionOptions(Options, EHostHandleKind::CocoaNSView, Error)) return nullptr;
				Error.clear();
				return std::make_shared<FWKWebViewSession>(AllocateSessionId(), Options);
			}
		};
	} // namespace

	FNativeRuntimeInfo ProbeNativeRuntime(const std::string&)
	{
		FNativeRuntimeInfo Info;
		Info.bSupportedPlatform = true;
		Info.bRuntimeAvailable = true;
		Info.ProviderId = "wkwebview";
		Info.RequiredHostKind = EHostHandleKind::CocoaNSView;
		Info.RuntimeVersion = "WKWebView";
		Info.DiagnosticMessage = "ok";
		return Info;
	}

	std::shared_ptr<IService> CreateNativeService(std::string& Error, const std::string&)
	{
		Error.clear();
		return std::make_shared<FWKWebViewService>();
	}

	bool RegisterNativeProvider(FProviderRegistry& Registry, int Priority)
	{
		return Registry.RegisterProvider(
			"wkwebview",
			[](const std::string&, std::string& Error) { return CreateNativeService(Error); },
			Priority);
	}
} // namespace VeroScript::WebView::Backend

@implementation VeroScriptWKDelegate
- (void)webView:(WKWebView*)webView didFinishNavigation:(WKNavigation*)navigation
{
	(void)navigation;
	auto* Session = static_cast<VeroScript::WebView::Backend::FWKWebViewSession*>(self.SessionPtr);
	if (Session)
	{
		NSString* Url = webView.URL ? webView.URL.absoluteString : @"";
		Session->OnDidFinishNavigation(Url.UTF8String ? Url.UTF8String : "");
	}
}

- (void)webView:(WKWebView*)webView didFailProvisionalNavigation:(WKNavigation*)navigation withError:(NSError*)error
{
	(void)webView;
	(void)navigation;
	auto* Session = static_cast<VeroScript::WebView::Backend::FWKWebViewSession*>(self.SessionPtr);
	if (Session)
	{
		Session->OnDidFailNavigation(static_cast<std::int32_t>(error.code),
									 error.localizedDescription.UTF8String ? error.localizedDescription.UTF8String : "navigation failed");
	}
}

- (void)userContentController:(WKUserContentController*)userContentController didReceiveScriptMessage:(WKScriptMessage*)message
{
	(void)userContentController;
	auto* Session = static_cast<VeroScript::WebView::Backend::FWKWebViewSession*>(self.SessionPtr);
	if (Session && [message.body isKindOfClass:[NSString class]])
	{
		NSString* Body = (NSString*)message.body;
		Session->OnScriptMessage(Body.UTF8String ? Body.UTF8String : "");
	}
}
@end
#endif
