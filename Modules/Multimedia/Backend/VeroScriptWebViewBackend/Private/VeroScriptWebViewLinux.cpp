// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptWebViewBackend.h"

#if defined(__linux__)
#include <atomic>
#include <string>

#if defined(VEROSCRIPT_WEBKITGTK_HAS_SDK) && VEROSCRIPT_WEBKITGTK_HAS_SDK
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#endif

namespace VeroScript::WebView::Backend
{
#if defined(VEROSCRIPT_WEBKITGTK_HAS_SDK) && VEROSCRIPT_WEBKITGTK_HAS_SDK
	namespace
	{
		class FWebKitGtkSession final : public ISession
		{
		public:
			FWebKitGtkSession(std::uint64_t Id, const FSessionOptions& Options)
				: Guard_(Id, Options.OnEvent),
				  ParentContainer_(reinterpret_cast<GtkWidget*>(Options.ParentHost.Handle)),
				  ParentOwner_(Options.ParentHost.Owner),
				  Bounds_(Options.InitialBounds),
				  bVisible_(Options.bVisible)
			{
				WebKitUserContentManager* Manager = webkit_user_content_manager_new();
				g_signal_connect(Manager, "script-message-received::veroscript",
								 G_CALLBACK(&FWebKitGtkSession::OnScriptMessage), this);
				webkit_user_content_manager_register_script_message_handler(Manager, "veroscript");

				WebView_ = webkit_web_view_new_with_user_content_manager(Manager);
				g_object_unref(Manager);

				g_signal_connect(WebView_, "load-changed", G_CALLBACK(&FWebKitGtkSession::OnLoadChanged), this);
				g_signal_connect(WebView_, "load-failed", G_CALLBACK(&FWebKitGtkSession::OnLoadFailed), this);

				if (ParentContainer_ && GTK_IS_CONTAINER(ParentContainer_))
				{
					gtk_container_add(GTK_CONTAINER(ParentContainer_), WebView_);
				}
				gtk_widget_set_size_request(WebView_, Bounds_.Width, Bounds_.Height);
				if (bVisible_) gtk_widget_show(WebView_);
				else gtk_widget_hide(WebView_);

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

			~FWebKitGtkSession() override { Close(); }

			std::uint64_t GetSessionId() const noexcept override { return Guard_.GetSessionId(); }
			bool IsReady() const noexcept override { return bReady_.load(std::memory_order_acquire) && !Guard_.IsClosed(); }
			bool IsClosed() const noexcept override { return Guard_.IsClosed(); }

			bool Navigate(const std::string& Url, std::uint64_t* OutNavigationId, std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				const std::uint64_t NavId = Guard_.BeginNavigation();
				if (OutNavigationId) *OutNavigationId = NavId;
				webkit_web_view_load_uri(WEBKIT_WEB_VIEW(WebView_), Url.c_str());
				Error.clear();
				return true;
			}

			bool Reload(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				webkit_web_view_reload(WEBKIT_WEB_VIEW(WebView_));
				return true;
			}

			bool Stop(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				webkit_web_view_stop_loading(WEBKIT_WEB_VIEW(WebView_));
				return true;
			}

			bool GoBack(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				if (webkit_web_view_can_go_back(WEBKIT_WEB_VIEW(WebView_))) webkit_web_view_go_back(WEBKIT_WEB_VIEW(WebView_));
				return true;
			}

			bool GoForward(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				if (webkit_web_view_can_go_forward(WEBKIT_WEB_VIEW(WebView_))) webkit_web_view_go_forward(WEBKIT_WEB_VIEW(WebView_));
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
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				webkit_web_view_evaluate_javascript(WEBKIT_WEB_VIEW(WebView_), Script.c_str(),
													static_cast<gssize>(Script.size()), nullptr, nullptr, nullptr, nullptr, nullptr);
				Error.clear();
				return true;
			}

			bool SetBounds(const FBounds& Bounds, std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				if (!ValidateBounds(Bounds, Error)) return false;
				Bounds_ = Bounds;
				gtk_widget_set_size_request(WebView_, Bounds.Width, Bounds.Height);
				return true;
			}

			bool SetVisible(bool bVisible, std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				bVisible_ = bVisible;
				if (bVisible) gtk_widget_show(WebView_);
				else gtk_widget_hide(WebView_);
				return true;
			}

			bool Focus(std::string& Error) override
			{
				if (Guard_.IsClosed() || !WebView_) { Error = "webkitgtk.closed"; return false; }
				gtk_widget_grab_focus(WebView_);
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
					if (auto* Manager = webkit_web_view_get_user_content_manager(WEBKIT_WEB_VIEW(WebView_)))
					{
						g_signal_handlers_disconnect_by_data(Manager, this);
					}
					g_signal_handlers_disconnect_by_data(WebView_, this);
					gtk_widget_destroy(WebView_);
					WebView_ = nullptr;
				}
				ParentContainer_ = nullptr;
				ParentOwner_.reset();
			}

		private:
			static void OnLoadChanged(WebKitWebView* View, WebKitLoadEvent LoadEvent, gpointer UserData)
			{
				auto* Self = static_cast<FWebKitGtkSession*>(UserData);
				if (!Self || Self->Guard_.IsClosed()) return;
				if (LoadEvent == WEBKIT_LOAD_FINISHED)
				{
					FEvent Ev;
					Ev.Type = EEventType::NavigationCompleted;
					Ev.NavigationId = Self->Guard_.GetCurrentNavigationId();
					const char* Uri = webkit_web_view_get_uri(View);
					Ev.Url = Uri ? Uri : "";
					Self->Guard_.EmitEvent(std::move(Ev), false);
				}
			}

			static gboolean OnLoadFailed(WebKitWebView*, WebKitLoadEvent, gchar* FailingUri, GError* Error, gpointer UserData)
			{
				auto* Self = static_cast<FWebKitGtkSession*>(UserData);
				if (!Self || Self->Guard_.IsClosed()) return FALSE;
				FEvent Ev;
				Ev.Type = EEventType::NavigationFailed;
				Ev.NavigationId = Self->Guard_.GetCurrentNavigationId();
				Ev.Url = FailingUri ? FailingUri : "";
				Ev.ErrorCode = Error ? Error->code : -1;
				Ev.ErrorMessage = (Error && Error->message) ? Error->message : "webkitgtk load failed";
				Self->Guard_.EmitEvent(std::move(Ev), false);
				return FALSE;
			}

			static void OnScriptMessage(WebKitUserContentManager*, WebKitJavascriptResult* Result, gpointer UserData)
			{
				auto* Self = static_cast<FWebKitGtkSession*>(UserData);
				if (!Self || Self->Guard_.IsClosed() || !Result) return;
				JSCValue* Value = webkit_javascript_result_get_js_value(Result);
				if (Value && jsc_value_is_string(Value))
				{
					gchar* Str = jsc_value_to_string(Value);
					if (Str)
					{
						FEvent Ev;
						Ev.Type = EEventType::MessageReceived;
						Ev.Message = Str;
						g_free(Str);
						Self->Guard_.EmitEvent(std::move(Ev), false);
					}
				}
			}

			FSessionEventGuard Guard_;
			GtkWidget* ParentContainer_ = nullptr;
			std::shared_ptr<const void> ParentOwner_;
			FBounds Bounds_;
			bool bVisible_ = true;
			GtkWidget* WebView_ = nullptr;
			std::atomic<bool> bReady_{false};
		};

		class FWebKitGtkService final : public IService
		{
		public:
			const char* GetProviderId() const noexcept override { return "webkitgtk"; }
			FCapabilities GetCapabilities() const noexcept override
			{
				FCapabilities Caps;
				Caps.ProviderId = "webkitgtk";
				Caps.RequiredHostKind = EHostHandleKind::GtkWidget;
				Caps.bRequiresMainUiThread = true;
				Caps.bSupportsCustomUserDataFolder = false;
				Caps.bSupportsDevTools = true;
				Caps.bSupportsOverlayComposition = false;
				Caps.RuntimeVersion = "WebKitGTK";
				return Caps;
			}
			std::shared_ptr<ISession> CreateSession(const FSessionOptions& Options, std::string& Error) override
			{
				if (!ValidateSessionOptions(Options, EHostHandleKind::GtkWidget, Error)) return nullptr;
				Error.clear();
				return std::make_shared<FWebKitGtkSession>(AllocateSessionId(), Options);
			}
		};
	} // namespace
#endif

	FNativeRuntimeInfo ProbeNativeRuntime(const std::string&)
	{
		FNativeRuntimeInfo Info;
		Info.bSupportedPlatform = true;
		Info.ProviderId = "webkitgtk";
		Info.RequiredHostKind = EHostHandleKind::GtkWidget;
#if defined(VEROSCRIPT_WEBKITGTK_HAS_SDK) && VEROSCRIPT_WEBKITGTK_HAS_SDK
		Info.bRuntimeAvailable = true;
		Info.RuntimeVersion = "WebKitGTK 4.1";
		Info.DiagnosticMessage = "ok";
#else
		Info.bRuntimeAvailable = false;
		Info.DiagnosticMessage = "webkitgtk.sdk_missing: libwebkit2gtk-4.1-dev was not found at configure time";
#endif
		return Info;
	}

	std::shared_ptr<IService> CreateNativeService(std::string& Error, const std::string&)
	{
		const auto Info = ProbeNativeRuntime();
		if (!Info.bRuntimeAvailable)
		{
			Error = Info.DiagnosticMessage;
			return nullptr;
		}
#if defined(VEROSCRIPT_WEBKITGTK_HAS_SDK) && VEROSCRIPT_WEBKITGTK_HAS_SDK
		Error.clear();
		return std::make_shared<FWebKitGtkService>();
#else
		Error = Info.DiagnosticMessage;
		return nullptr;
#endif
	}

	bool RegisterNativeProvider(FProviderRegistry& Registry, int Priority)
	{
		return Registry.RegisterProvider(
			"webkitgtk",
			[](const std::string&, std::string& Error) { return CreateNativeService(Error); },
			Priority);
	}
} // namespace VeroScript::WebView::Backend
#else
namespace VeroScript::WebView::Backend
{
	FNativeRuntimeInfo ProbeNativeRuntime(const std::string&)
	{
		FNativeRuntimeInfo Info;
		Info.bSupportedPlatform = false;
		Info.bRuntimeAvailable = false;
		Info.ProviderId = "unsupported";
		Info.RequiredHostKind = EHostHandleKind::Unknown;
		Info.DiagnosticMessage = "webview.unsupported_platform: native desktop WebView backend is unavailable on this target";
		return Info;
	}

	std::shared_ptr<IService> CreateNativeService(std::string& Error, const std::string&)
	{
		Error = "webview.unsupported_platform: native desktop WebView backend is unavailable on this target";
		return nullptr;
	}

	bool RegisterNativeProvider(FProviderRegistry& Registry, int Priority)
	{
		return Registry.RegisterProvider(
			"unsupported",
			[](const std::string&, std::string& Error) { return CreateNativeService(Error); },
			Priority);
	}
} // namespace VeroScript::WebView::Backend
#endif
