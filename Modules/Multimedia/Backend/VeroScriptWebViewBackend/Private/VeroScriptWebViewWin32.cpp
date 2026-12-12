// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptWebViewBackend.h"

#if defined(_WIN32)
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <windows.h>
#include <objbase.h>

#if defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
#include <WebView2.h>
#endif

namespace VeroScript::WebView::Backend
{
	namespace
	{
		std::wstring Utf8ToWide(const std::string& Input)
		{
			if (Input.empty()) return {};
			const int Len = MultiByteToWideChar(CP_UTF8, 0, Input.data(), static_cast<int>(Input.size()), nullptr, 0);
			if (Len <= 0) return {};
			std::wstring Out(static_cast<std::size_t>(Len), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, Input.data(), static_cast<int>(Input.size()), Out.data(), Len);
			return Out;
		}

		std::string WideToUtf8(const wchar_t* Input)
		{
			if (!Input || !*Input) return {};
			const int Len = WideCharToMultiByte(CP_UTF8, 0, Input, -1, nullptr, 0, nullptr, nullptr);
			if (Len <= 1) return {};
			std::string Out(static_cast<std::size_t>(Len - 1), '\0');
			WideCharToMultiByte(CP_UTF8, 0, Input, -1, Out.data(), Len - 1, nullptr, nullptr);
			return Out;
		}

#if defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
		template <typename InterfaceT, typename FnT>
		class FComCallback final : public InterfaceT
		{
		public:
			explicit FComCallback(FnT Fn) : Fn_(std::move(Fn)) {}

			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Riid, void** Out) override
			{
				if (!Out) return E_POINTER;
				if (Riid == IID_IUnknown || Riid == __uuidof(InterfaceT))
				{
					*Out = static_cast<InterfaceT*>(this);
					AddRef();
					return S_OK;
				}
				*Out = nullptr;
				return E_NOINTERFACE;
			}

			ULONG STDMETHODCALLTYPE AddRef() override
			{
				return static_cast<ULONG>(RefCount_.fetch_add(1, std::memory_order_relaxed) + 1);
			}

			ULONG STDMETHODCALLTYPE Release() override
			{
				const ULONG Remaining = static_cast<ULONG>(RefCount_.fetch_sub(1, std::memory_order_acq_rel) - 1);
				if (Remaining == 0)
				{
					delete this;
				}
				return Remaining;
			}

			template <typename... ArgsT>
			HRESULT InvokeImpl(ArgsT&&... Args)
			{
				return Fn_(std::forward<ArgsT>(Args)...);
			}

			// Interface-specific Invoke overloads handled via specialization below; we use dedicated tiny classes.
		private:
			std::atomic<long> RefCount_{1};
			FnT Fn_;
		};

		// Minimal self-contained COM handler classes (zero WIL/WRL dependency).
		struct FEnvCompletedHandler final : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler
		{
			std::function<HRESULT(HRESULT, ICoreWebView2Environment*)> Fn;
			std::atomic<long> Refs{1};
			explicit FEnvCompletedHandler(std::function<HRESULT(HRESULT, ICoreWebView2Environment*)> F) : Fn(std::move(F)) {}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID R, void** P) override
			{
				if (!P) return E_POINTER;
				if (R == IID_IUnknown || R == IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)
				{
					*P = this; AddRef(); return S_OK;
				}
				*P = nullptr; return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++Refs); }
			ULONG STDMETHODCALLTYPE Release() override { ULONG r = static_cast<ULONG>(--Refs); if (!r) delete this; return r; }
			HRESULT STDMETHODCALLTYPE Invoke(HRESULT Res, ICoreWebView2Environment* Env) override { return Fn(Res, Env); }
		};

		struct FControllerCompletedHandler final : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler
		{
			std::function<HRESULT(HRESULT, ICoreWebView2Controller*)> Fn;
			std::atomic<long> Refs{1};
			explicit FControllerCompletedHandler(std::function<HRESULT(HRESULT, ICoreWebView2Controller*)> F) : Fn(std::move(F)) {}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID R, void** P) override
			{
				if (!P) return E_POINTER;
				if (R == IID_IUnknown || R == IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)
				{
					*P = this; AddRef(); return S_OK;
				}
				*P = nullptr; return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++Refs); }
			ULONG STDMETHODCALLTYPE Release() override { ULONG r = static_cast<ULONG>(--Refs); if (!r) delete this; return r; }
			HRESULT STDMETHODCALLTYPE Invoke(HRESULT Res, ICoreWebView2Controller* Ctrl) override { return Fn(Res, Ctrl); }
		};

		struct FNavCompletedHandler final : public ICoreWebView2NavigationCompletedEventHandler
		{
			std::function<HRESULT(ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*)> Fn;
			std::atomic<long> Refs{1};
			explicit FNavCompletedHandler(std::function<HRESULT(ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*)> F) : Fn(std::move(F)) {}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID R, void** P) override
			{
				if (!P) return E_POINTER;
				if (R == IID_IUnknown || R == IID_ICoreWebView2NavigationCompletedEventHandler)
				{
					*P = this; AddRef(); return S_OK;
				}
				*P = nullptr; return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++Refs); }
			ULONG STDMETHODCALLTYPE Release() override { ULONG r = static_cast<ULONG>(--Refs); if (!r) delete this; return r; }
			HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* Sender, ICoreWebView2NavigationCompletedEventArgs* Args) override
			{
				return Fn(Sender, Args);
			}
		};

		struct FWebMessageHandler final : public ICoreWebView2WebMessageReceivedEventHandler
		{
			std::function<HRESULT(ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*)> Fn;
			std::atomic<long> Refs{1};
			explicit FWebMessageHandler(std::function<HRESULT(ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*)> F) : Fn(std::move(F)) {}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID R, void** P) override
			{
				if (!P) return E_POINTER;
				if (R == IID_IUnknown || R == IID_ICoreWebView2WebMessageReceivedEventHandler)
				{
					*P = this; AddRef(); return S_OK;
				}
				*P = nullptr; return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++Refs); }
			ULONG STDMETHODCALLTYPE Release() override { ULONG r = static_cast<ULONG>(--Refs); if (!r) delete this; return r; }
			HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* Sender, ICoreWebView2WebMessageReceivedEventArgs* Args) override
			{
				return Fn(Sender, Args);
			}
		};

		struct FFocusChangedHandler final : public ICoreWebView2FocusChangedEventHandler
		{
			std::function<HRESULT(ICoreWebView2Controller*, IUnknown*)> Fn;
			std::atomic<long> Refs{1};
			explicit FFocusChangedHandler(std::function<HRESULT(ICoreWebView2Controller*, IUnknown*)> F) : Fn(std::move(F)) {}
			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID R, void** P) override
			{
				if (!P) return E_POINTER;
				if (R == IID_IUnknown || R == IID_ICoreWebView2FocusChangedEventHandler)
				{
					*P = this; AddRef(); return S_OK;
				}
				*P = nullptr; return E_NOINTERFACE;
			}
			ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++Refs); }
			ULONG STDMETHODCALLTYPE Release() override { ULONG r = static_cast<ULONG>(--Refs); if (!r) delete this; return r; }
			HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2Controller* Sender, IUnknown* Args) override
			{
				return Fn(Sender, Args);
			}
		};

		RECT BoundsToWin32Rect(const FBounds& B)
		{
			const float Scale = (B.DisplayScale > 0.0f) ? B.DisplayScale : 1.0f;
			RECT R{};
			R.left = static_cast<LONG>(std::lround(static_cast<double>(B.X) * Scale));
			R.top = static_cast<LONG>(std::lround(static_cast<double>(B.Y) * Scale));
			R.right = R.left + static_cast<LONG>(std::lround(static_cast<double>(B.Width) * Scale));
			R.bottom = R.top + static_cast<LONG>(std::lround(static_cast<double>(B.Height) * Scale));
			return R;
		}

		class FWebView2Session final : public ISession, public std::enable_shared_from_this<FWebView2Session>
		{
		public:
			FWebView2Session(std::uint64_t SessionId, const FSessionOptions& Options)
				: Guard_(SessionId, Options.OnEvent),
				  ParentHwnd_(reinterpret_cast<HWND>(Options.ParentHost.Handle)),
				  ParentOwner_(Options.ParentHost.Owner),
				  Bounds_(Options.InitialBounds),
				  bVisible_(Options.bVisible),
				  PendingUrl_(Options.InitialUrl),
				  UserDataFolder_(Options.UserDataFolder),
				  BrowserExecutableFolder_(Options.BrowserExecutableFolder)
			{
			}

			~FWebView2Session() override
			{
				Close();
			}

			bool StartAsyncInit(std::string& Error)
			{
				if (!IsWindow(ParentHwnd_))
				{
					Error = "webview2.invalid_hwnd: parent HWND is not a valid window";
					return false;
				}

				const std::wstring BrowserDir = Utf8ToWide(BrowserExecutableFolder_);
				const std::wstring UserDir = Utf8ToWide(UserDataFolder_);
				const wchar_t* BrowserDirPtr = BrowserDir.empty() ? nullptr : BrowserDir.c_str();
				const wchar_t* UserDirPtr = UserDir.empty() ? nullptr : UserDir.c_str();

				std::weak_ptr<FWebView2Session> WeakSelf = shared_from_this();
				auto* EnvHandler = new FEnvCompletedHandler(
					[WeakSelf](HRESULT Hr, ICoreWebView2Environment* Env) -> HRESULT
					{
						if (auto Self = WeakSelf.lock())
						{
							Self->OnEnvironmentCreated(Hr, Env);
						}
						return S_OK;
					});

				const HRESULT Hr = CreateCoreWebView2EnvironmentWithOptions(BrowserDirPtr, UserDirPtr, nullptr, EnvHandler);
				EnvHandler->Release();
				if (FAILED(Hr))
				{
					Error = "webview2.env_create_failed: CreateCoreWebView2EnvironmentWithOptions failed (HRESULT=" +
							std::to_string(static_cast<long>(Hr)) + ")";
					return false;
				}
				Error.clear();
				return true;
			}

			std::uint64_t GetSessionId() const noexcept override { return Guard_.GetSessionId(); }
			bool IsReady() const noexcept override { return bReady_.load(std::memory_order_acquire) && !Guard_.IsClosed(); }
			bool IsClosed() const noexcept override { return Guard_.IsClosed(); }

			bool Navigate(const std::string& Url, std::uint64_t* OutNavigationId, std::string& Error) override
			{
				if (Guard_.IsClosed())
				{
					Error = "webview.session_closed";
					return false;
				}
				const std::uint64_t NavId = Guard_.BeginNavigation();
				if (OutNavigationId) *OutNavigationId = NavId;

				std::lock_guard<std::mutex> Lock(Mutex_);
				PendingUrl_ = Url;
				if (WebView_)
				{
					const std::wstring WideUrl = Utf8ToWide(Url);
					const HRESULT Hr = WebView_->Navigate(WideUrl.c_str());
					if (FAILED(Hr))
					{
						Error = "webview2.navigate_failed";
						return false;
					}
					FEvent StartEv;
					StartEv.Type = EEventType::NavigationStarted;
					StartEv.NavigationId = NavId;
					StartEv.Url = Url;
					Guard_.EmitEvent(std::move(StartEv), true);
				}
				Error.clear();
				return true;
			}

			bool Reload(std::string& Error) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (Guard_.IsClosed() || !WebView_) { Error = "webview2.not_ready"; return false; }
				return SUCCEEDED(WebView_->Reload());
			}

			bool Stop(std::string& Error) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (Guard_.IsClosed() || !WebView_) { Error = "webview2.not_ready"; return false; }
				return SUCCEEDED(WebView_->Stop());
			}

			bool GoBack(std::string& Error) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (Guard_.IsClosed() || !WebView_) { Error = "webview2.not_ready"; return false; }
				BOOL Can = FALSE;
				WebView_->get_CanGoBack(&Can);
				if (Can) WebView_->GoBack();
				return true;
			}

			bool GoForward(std::string& Error) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (Guard_.IsClosed() || !WebView_) { Error = "webview2.not_ready"; return false; }
				BOOL Can = FALSE;
				WebView_->get_CanGoForward(&Can);
				if (Can) WebView_->GoForward();
				return true;
			}

			bool PostMessageToPage(const std::string& Message, std::string& Error) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (Guard_.IsClosed() || !WebView_) { Error = "webview2.not_ready"; return false; }
				const std::wstring WideMsg = Utf8ToWide(Message);
				if (FAILED(WebView_->PostWebMessageAsString(WideMsg.c_str())))
				{
					Error = "webview2.post_message_failed";
					return false;
				}
				Error.clear();
				return true;
			}

			bool ExecuteScript(const std::string& Script, std::string& Error) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (Guard_.IsClosed() || !WebView_) { Error = "webview2.not_ready"; return false; }
				const std::wstring WideScript = Utf8ToWide(Script);
				if (FAILED(WebView_->ExecuteScript(WideScript.c_str(), nullptr)))
				{
					Error = "webview2.execute_script_failed";
					return false;
				}
				Error.clear();
				return true;
			}

			bool SetBounds(const FBounds& Bounds, std::string& Error) override
			{
				if (Guard_.IsClosed()) { Error = "webview.session_closed"; return false; }
				if (!ValidateBounds(Bounds, Error)) return false;
				std::lock_guard<std::mutex> Lock(Mutex_);
				Bounds_ = Bounds;
				if (Controller_)
				{
					Controller_->put_Bounds(BoundsToWin32Rect(Bounds_));
				}
				Error.clear();
				return true;
			}

			bool SetVisible(bool bVisible, std::string& Error) override
			{
				if (Guard_.IsClosed()) { Error = "webview.session_closed"; return false; }
				std::lock_guard<std::mutex> Lock(Mutex_);
				bVisible_ = bVisible;
				if (Controller_)
				{
					Controller_->put_IsVisible(bVisible_ ? TRUE : FALSE);
				}
				Error.clear();
				return true;
			}

			bool Focus(std::string& Error) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (Guard_.IsClosed() || !Controller_) { Error = "webview2.not_ready"; return false; }
				if (FAILED(Controller_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC)))
				{
					Error = "webview2.focus_failed";
					return false;
				}
				Error.clear();
				return true;
			}

			void NotifyParentClosing() override
			{
				Close();
			}

			void Close() override
			{
				if (Guard_.IsClosed())
				{
					return;
				}
				Guard_.Close();
				bReady_.store(false, std::memory_order_release);

				ICoreWebView2Controller* CtrlToRelease = nullptr;
				ICoreWebView2* ViewToRelease = nullptr;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					CtrlToRelease = Controller_;
					Controller_ = nullptr;
					ViewToRelease = WebView_;
					WebView_ = nullptr;
					ParentOwner_.reset();
				}
				if (CtrlToRelease)
				{
					CtrlToRelease->Close();
					CtrlToRelease->Release();
				}
				if (ViewToRelease)
				{
					ViewToRelease->Release();
				}
			}

		private:
			void OnEnvironmentCreated(HRESULT Hr, ICoreWebView2Environment* Env)
			{
				if (Guard_.IsClosed() || !IsWindow(ParentHwnd_))
				{
					return;
				}
				if (FAILED(Hr) || !Env)
				{
					FEvent ErrEv;
					ErrEv.Type = EEventType::NavigationFailed;
					ErrEv.ErrorCode = static_cast<std::int32_t>(Hr);
					ErrEv.ErrorMessage = "webview2.env_create_failed";
					Guard_.EmitEvent(std::move(ErrEv), false);
					return;
				}

				std::weak_ptr<FWebView2Session> WeakSelf = shared_from_this();
				auto* CtrlHandler = new FControllerCompletedHandler(
					[WeakSelf](HRESULT CtrlHr, ICoreWebView2Controller* Ctrl) -> HRESULT
					{
						if (auto Self = WeakSelf.lock())
						{
							Self->OnControllerCreated(CtrlHr, Ctrl);
						}
						return S_OK;
					});
				Env->CreateCoreWebView2Controller(ParentHwnd_, CtrlHandler);
				CtrlHandler->Release();
			}

			void OnControllerCreated(HRESULT Hr, ICoreWebView2Controller* Ctrl)
			{
				if (Guard_.IsClosed() || !IsWindow(ParentHwnd_))
				{
					if (Ctrl) Ctrl->Close();
					return;
				}
				if (FAILED(Hr) || !Ctrl)
				{
					FEvent ErrEv;
					ErrEv.Type = EEventType::NavigationFailed;
					ErrEv.ErrorCode = static_cast<std::int32_t>(Hr);
					ErrEv.ErrorMessage = "webview2.controller_create_failed";
					Guard_.EmitEvent(std::move(ErrEv), false);
					return;
				}

				ICoreWebView2* View = nullptr;
				if (FAILED(Ctrl->get_CoreWebView2(&View)) || !View)
				{
					Ctrl->Close();
					return;
				}

				Ctrl->AddRef();
				std::string InitialNavUrl;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					if (Guard_.IsClosed())
					{
						Ctrl->Close();
						Ctrl->Release();
						View->Release();
						return;
					}
					Controller_ = Ctrl;
					WebView_ = View;
					Controller_->put_Bounds(BoundsToWin32Rect(Bounds_));
					Controller_->put_IsVisible(bVisible_ ? TRUE : FALSE);
					InitialNavUrl = PendingUrl_;
				}

				std::weak_ptr<FWebView2Session> WeakSelf = shared_from_this();

				// NavigationCompleted
				EventRegistrationToken NavToken{};
				auto* NavHandler = new FNavCompletedHandler(
					[WeakSelf](ICoreWebView2* Sender, ICoreWebView2NavigationCompletedEventArgs* Args) -> HRESULT
					{
						auto Self = WeakSelf.lock();
						if (!Self || Self->Guard_.IsClosed()) return S_OK;
						BOOL bSuccess = FALSE;
						Args->get_IsSuccess(&bSuccess);
						COREWEBVIEW2_WEB_ERROR_STATUS Status = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
						Args->get_WebErrorStatus(&Status);
						LPWSTR UriBuf = nullptr;
						if (Sender) Sender->get_Source(&UriBuf);
						std::string CurrentUrl = WideToUtf8(UriBuf);
						if (UriBuf) CoTaskMemFree(UriBuf);

						FEvent Ev;
						Ev.NavigationId = Self->Guard_.GetCurrentNavigationId();
						Ev.Url = std::move(CurrentUrl);
						if (bSuccess)
						{
							Ev.Type = EEventType::NavigationCompleted;
						}
						else
						{
							Ev.Type = EEventType::NavigationFailed;
							Ev.ErrorCode = static_cast<std::int32_t>(Status);
							Ev.ErrorMessage = "webview2.navigation_failed (status=" + std::to_string(static_cast<int>(Status)) + ")";
						}
						Self->Guard_.EmitEvent(std::move(Ev), false);
						return S_OK;
					});
				View->add_NavigationCompleted(NavHandler, &NavToken);
				NavHandler->Release();

				// WebMessageReceived
				EventRegistrationToken MsgToken{};
				auto* MsgHandler = new FWebMessageHandler(
					[WeakSelf](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* Args) -> HRESULT
					{
						auto Self = WeakSelf.lock();
						if (!Self || Self->Guard_.IsClosed()) return S_OK;
						LPWSTR MsgBuf = nullptr;
						if (SUCCEEDED(Args->TryGetWebMessageAsString(&MsgBuf)) && MsgBuf)
						{
							FEvent Ev;
							Ev.Type = EEventType::MessageReceived;
							Ev.Message = WideToUtf8(MsgBuf);
							CoTaskMemFree(MsgBuf);
							Self->Guard_.EmitEvent(std::move(Ev), false);
						}
						return S_OK;
					});
				View->add_WebMessageReceived(MsgHandler, &MsgToken);
				MsgHandler->Release();

				// FocusChanged (GotFocus / LostFocus)
				EventRegistrationToken GotFocusToken{}, LostFocusToken{};
				auto* GotFocus = new FFocusChangedHandler(
					[WeakSelf](ICoreWebView2Controller*, IUnknown*) -> HRESULT
					{
						if (auto Self = WeakSelf.lock())
						{
							FEvent Ev;
							Ev.Type = EEventType::FocusChanged;
							Ev.bFocused = true;
							Self->Guard_.EmitEvent(std::move(Ev), false);
						}
						return S_OK;
					});
				Ctrl->add_GotFocus(GotFocus, &GotFocusToken);
				GotFocus->Release();

				auto* LostFocus = new FFocusChangedHandler(
					[WeakSelf](ICoreWebView2Controller*, IUnknown*) -> HRESULT
					{
						if (auto Self = WeakSelf.lock())
						{
							FEvent Ev;
							Ev.Type = EEventType::FocusChanged;
							Ev.bFocused = false;
							Self->Guard_.EmitEvent(std::move(Ev), false);
						}
						return S_OK;
					});
				Ctrl->add_LostFocus(LostFocus, &LostFocusToken);
				LostFocus->Release();

				bReady_.store(true, std::memory_order_release);
				{
					FEvent ReadyEv;
					ReadyEv.Type = EEventType::Ready;
					Guard_.EmitEvent(std::move(ReadyEv), false);
				}

				if (!InitialNavUrl.empty())
				{
					std::string NavErr;
					Navigate(InitialNavUrl, nullptr, NavErr);
				}
			}

			FSessionEventGuard Guard_;
			HWND ParentHwnd_ = nullptr;
			std::shared_ptr<const void> ParentOwner_;
			mutable std::mutex Mutex_;
			FBounds Bounds_;
			bool bVisible_ = true;
			std::string PendingUrl_;
			std::string UserDataFolder_;
			std::string BrowserExecutableFolder_;
			ICoreWebView2Controller* Controller_ = nullptr;
			ICoreWebView2* WebView_ = nullptr;
			std::atomic<bool> bReady_{false};
		};

		class FWebView2Service final : public IService
		{
		public:
			FWebView2Service(std::string RuntimeVersion, std::string DefaultBrowserFolder)
				: RuntimeVersion_(std::move(RuntimeVersion)), DefaultBrowserFolder_(std::move(DefaultBrowserFolder))
			{
			}

			const char* GetProviderId() const noexcept override { return "webview2"; }

			FCapabilities GetCapabilities() const noexcept override
			{
				FCapabilities Caps;
				Caps.ProviderId = "webview2";
				Caps.RequiredHostKind = EHostHandleKind::Win32Hwnd;
				Caps.bRequiresMainUiThread = true;
				Caps.bSupportsCustomUserDataFolder = true;
				Caps.bSupportsDevTools = true;
				Caps.bSupportsOverlayComposition = false;
				Caps.RuntimeVersion = RuntimeVersion_;
				return Caps;
			}

			std::shared_ptr<ISession> CreateSession(const FSessionOptions& Options, std::string& Error) override
			{
				if (!ValidateSessionOptions(Options, EHostHandleKind::Win32Hwnd, Error))
				{
					return nullptr;
				}
				FSessionOptions Effective = Options;
				if (Effective.BrowserExecutableFolder.empty())
				{
					Effective.BrowserExecutableFolder = DefaultBrowserFolder_;
				}
				auto Session = std::make_shared<FWebView2Session>(AllocateSessionId(), Effective);
				if (!Session->StartAsyncInit(Error))
				{
					Session->Close();
					return nullptr;
				}
				return Session;
			}

		private:
			std::string RuntimeVersion_;
			std::string DefaultBrowserFolder_;
		};
#endif
	} // namespace

	FNativeRuntimeInfo ProbeNativeRuntime(const std::string& BrowserExecutableFolder)
	{
		FNativeRuntimeInfo Info;
		Info.bSupportedPlatform = true;
		Info.ProviderId = "webview2";
		Info.RequiredHostKind = EHostHandleKind::Win32Hwnd;

#if defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
		const std::wstring WideDir = Utf8ToWide(BrowserExecutableFolder);
		const wchar_t* DirPtr = WideDir.empty() ? nullptr : WideDir.c_str();
		LPWSTR VersionBuf = nullptr;
		const HRESULT Hr = GetAvailableCoreWebView2BrowserVersionString(DirPtr, &VersionBuf);
		if (SUCCEEDED(Hr) && VersionBuf && *VersionBuf)
		{
			Info.bRuntimeAvailable = true;
			Info.RuntimeVersion = WideToUtf8(VersionBuf);
			Info.DiagnosticMessage = "ok";
			CoTaskMemFree(VersionBuf);
		}
		else
		{
			if (VersionBuf) CoTaskMemFree(VersionBuf);
			Info.bRuntimeAvailable = false;
			Info.DiagnosticMessage =
				"webview2.runtime_missing: Edge WebView2 Runtime not found (HRESULT=" +
				std::to_string(static_cast<long>(Hr)) + ")";
		}
#else
		(void)BrowserExecutableFolder;
		Info.bRuntimeAvailable = false;
		Info.DiagnosticMessage =
			"webview2.sdk_missing: VeroScriptWebViewBackend was built without Microsoft.Web.WebView2 SDK "
			"(configure with -DVEROSCRIPT_WEBVIEW2_ROOT=<path>)";
#endif
		return Info;
	}

	std::shared_ptr<IService> CreateNativeService(std::string& Error, const std::string& BrowserExecutableFolder)
	{
		const FNativeRuntimeInfo Info = ProbeNativeRuntime(BrowserExecutableFolder);
		if (!Info.bRuntimeAvailable)
		{
			Error = Info.DiagnosticMessage;
			return nullptr;
		}
#if defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
		Error.clear();
		return std::make_shared<FWebView2Service>(Info.RuntimeVersion, BrowserExecutableFolder);
#else
		Error = Info.DiagnosticMessage;
		return nullptr;
#endif
	}

	bool RegisterNativeProvider(FProviderRegistry& Registry, int Priority)
	{
		return Registry.RegisterProvider(
			"webview2",
			[](const std::string&, std::string& Error) { return CreateNativeService(Error); },
			Priority);
	}
} // namespace VeroScript::WebView::Backend
#endif
