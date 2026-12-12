// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCef.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_client.h"
#include "include/cef_command_line.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_render_handler.h"
#include "include/cef_values.h"
#if defined(_WIN32)
#include <windows.h>
#endif
#endif

namespace VeroScript::Cef
{
	namespace
	{
		std::atomic<std::uint64_t> GNextCefSessionId{1};

		std::string EscapeJsString(const std::string& Input)
		{
			std::string Out;
			Out.reserve(Input.size() + 8);
			for (char C : Input)
			{
				switch (C)
				{
				case '\\': Out += "\\\\"; break;
				case '\'': Out += "\\'"; break;
				case '\"': Out += "\\\""; break;
				case '\n': Out += "\\n"; break;
				case '\r': Out += "\\r"; break;
				case '\t': Out += "\\t"; break;
				default: Out.push_back(C); break;
				}
			}
			return Out;
		}
	} // namespace

	bool ValidatePaintFrame(const FPaintFrame& Frame, std::string& Error)
	{
		if (Frame.Width <= 0 || Frame.Height <= 0 || Frame.Width > 16384 || Frame.Height > 16384)
		{
			Error = "cef.invalid_frame: dimensions out of bounds";
			return false;
		}
		const std::uint64_t MinStride = static_cast<std::uint64_t>(Frame.Width) * 4ull;
		if (Frame.StrideBytes <= 0 || static_cast<std::uint64_t>(Frame.StrideBytes) < MinStride)
		{
			Error = "cef.invalid_frame: stride smaller than width * 4";
			return false;
		}
		if (!std::isfinite(Frame.DeviceScaleFactor) || Frame.DeviceScaleFactor <= 0.0f)
		{
			Error = "cef.invalid_frame: invalid DeviceScaleFactor";
			return false;
		}
		const std::uint64_t Needed =
			static_cast<std::uint64_t>(Frame.StrideBytes) * static_cast<std::uint64_t>(Frame.Height);
		if (!Frame.BgraPixels || Frame.BgraPixels->size() < Needed)
		{
			Error = "cef.invalid_frame: missing or undersized BGRA pixel buffer";
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateSessionOptions(const FSessionOptions& Options, std::string& Error)
	{
		if (Options.Width <= 0 || Options.Height <= 0 || Options.Width > 16384 || Options.Height > 16384)
		{
			Error = "cef.invalid_options: width/height must be in 1..16384";
			return false;
		}
		if (!std::isfinite(Options.DeviceScaleFactor) || Options.DeviceScaleFactor <= 0.0f || Options.DeviceScaleFactor > 8.0f)
		{
			Error = "cef.invalid_options: DeviceScaleFactor must be in (0, 8]";
			return false;
		}
		if (Options.WindowlessFrameRate <= 0 || Options.WindowlessFrameRate > 240)
		{
			Error = "cef.invalid_options: WindowlessFrameRate must be in 1..240";
			return false;
		}
		Error.clear();
		return true;
	}

	FRuntimeDiagnostics FBrowserService::ProbeRuntime(const FServiceConfig& Config)
	{
		FRuntimeDiagnostics Diag;
#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
		Diag.bSdkCompiledIn = true;
		namespace fs = std::filesystem;

		if (Config.HelperExecutablePath.empty() || !fs::exists(Config.HelperExecutablePath))
		{
			Diag.bHelperFound = false;
			Diag.MissingComponents.push_back(
				Config.HelperExecutablePath.empty() ? "VeroScriptCefHelper (path empty)" : Config.HelperExecutablePath);
		}
		else
		{
			Diag.bHelperFound = true;
		}

		fs::path ResDir = Config.ResourcesDirPath.empty()
			? (Config.HelperExecutablePath.empty() ? fs::current_path() : fs::path(Config.HelperExecutablePath).parent_path())
			: fs::path(Config.ResourcesDirPath);

		const std::vector<std::string> RequiredFiles = {"icudtl.dat", "resources.pak"};
		Diag.bResourcesComplete = true;
		for (const auto& Name : RequiredFiles)
		{
			if (!fs::exists(ResDir / Name))
			{
				Diag.bResourcesComplete = false;
				Diag.MissingComponents.push_back((ResDir / Name).string());
			}
		}

		if (!Diag.bHelperFound || !Diag.bResourcesComplete)
		{
			Diag.DiagnosticMessage = "cef.missing_components:";
			for (const auto& Item : Diag.MissingComponents)
			{
				Diag.DiagnosticMessage += " " + Item;
			}
		}
		else
		{
			Diag.DiagnosticMessage = "ok";
		}
#else
		(void)Config;
		Diag.bSdkCompiledIn = false;
		Diag.bHelperFound = false;
		Diag.bResourcesComplete = false;
		Diag.MissingComponents.push_back("CEF SDK");
		Diag.DiagnosticMessage =
			"cef.sdk_unavailable: VeroScriptCEF was built without CEF binary distribution "
			"(configure with -DVEROSCRIPT_CEF_ROOT=<path>)";
#endif
		return Diag;
	}

#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
	namespace
	{
		class FVeroScriptBrowserApp final : public CefApp, public CefBrowserProcessHandler
		{
		public:
			explicit FVeroScriptBrowserApp(std::function<void(std::int64_t)> OnSchedule)
				: OnSchedule_(std::move(OnSchedule))
			{
			}

			CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }

			void OnBeforeCommandLineProcessing(const CefString&, CefRefPtr<CefCommandLine> CommandLine) override
			{
				CommandLine->AppendSwitch("disable-gpu");
				CommandLine->AppendSwitch("disable-gpu-compositing");
				CommandLine->AppendSwitch("enable-begin-frame-scheduling");
				CommandLine->AppendSwitch("disable-extensions");
			}

			void OnScheduleMessagePumpWork(int64_t DelayMs) override
			{
				if (OnSchedule_)
				{
					OnSchedule_(static_cast<std::int64_t>(DelayMs));
				}
			}

		private:
			std::function<void(std::int64_t)> OnSchedule_;
			IMPLEMENT_REFCOUNTING(FVeroScriptBrowserApp);
		};

		class FCefBrowserSession;

		class FCefSessionClient final : public CefClient,
										public CefLifeSpanHandler,
										public CefLoadHandler,
										public CefRenderHandler
		{
		public:
			FCefSessionClient(std::uint64_t SessionId, const FSessionOptions& Options,
							  std::function<void(std::uint64_t)> OnBeforeCloseNotify)
				: SessionId_(SessionId),
				  Width_(Options.Width),
				  Height_(Options.Height),
				  DeviceScaleFactor_(Options.DeviceScaleFactor),
				  OnPaint_(Options.OnPaint),
				  OnLoadEnd_(Options.OnLoadEnd),
				  OnLoadError_(Options.OnLoadError),
				  OnHostMessage_(Options.OnHostMessage),
				  OnClosed_(Options.OnClosed),
				  OnBeforeCloseNotify_(std::move(OnBeforeCloseNotify))
			{
			}

			CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
			CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
			CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }

			bool OnProcessMessageReceived(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
										  CefProcessId, CefRefPtr<CefProcessMessage> Message) override
			{
				if (Message && Message->GetName() == "veroscript.hostMessage")
				{
					std::function<void(const std::string&)> Cb;
					{
						std::lock_guard<std::mutex> Lock(Mutex_);
						if (bClosed_) return true;
						Cb = OnHostMessage_;
					}
					if (Cb && Message->GetArgumentList() && Message->GetArgumentList()->GetSize() > 0)
					{
						Cb(Message->GetArgumentList()->GetString(0).ToString());
					}
					return true;
				}
				return false;
			}

			void OnAfterCreated(CefRefPtr<CefBrowser> Browser) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				Browser_ = Browser;
				if (bCloseRequested_ && Browser_)
				{
					Browser_->GetHost()->CloseBrowser(true);
				}
			}

			void OnBeforeClose(CefRefPtr<CefBrowser>) override
			{
				std::function<void()> ClosedCb;
				std::function<void(std::uint64_t)> NotifyCb;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					Browser_ = nullptr;
					bClosed_ = true;
					bBeforeCloseSeen_ = true;
					LatestFrame_ = FPaintFrame{};
					bHasLatestFrame_ = false;
					ClosedCb = std::move(OnClosed_);
					OnPaint_ = nullptr;
					OnLoadEnd_ = nullptr;
					OnLoadError_ = nullptr;
					OnHostMessage_ = nullptr;
					NotifyCb = std::move(OnBeforeCloseNotify_);
				}
				if (ClosedCb) ClosedCb();
				if (NotifyCb) NotifyCb(SessionId_);
			}

			void OnLoadEnd(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> Frame, int HttpStatusCode) override
			{
				if (!Frame || !Frame->IsMain()) return;
				std::function<void(const std::string&, int)> Cb;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					if (bClosed_) return;
					Cb = OnLoadEnd_;
				}
				if (Cb)
				{
					Cb(Frame->GetURL().ToString(), HttpStatusCode);
				}
			}

			void OnLoadError(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> Frame, ErrorCode Code,
							 const CefString& ErrorText, const CefString& FailedUrl) override
			{
				if (!Frame || !Frame->IsMain()) return;
				std::function<void(int, const std::string&, const std::string&)> Cb;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					if (bClosed_) return;
					Cb = OnLoadError_;
				}
				if (Cb)
				{
					Cb(static_cast<int>(Code), ErrorText.ToString(), FailedUrl.ToString());
				}
			}

			void GetViewRect(CefRefPtr<CefBrowser>, CefRect& Rect) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				Rect.Set(0, 0, std::max(1, Width_), std::max(1, Height_));
			}

			bool GetScreenInfo(CefRefPtr<CefBrowser>, CefScreenInfo& ScreenInfo) override
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				ScreenInfo.device_scale_factor = DeviceScaleFactor_;
				CefRect ViewRect(0, 0, std::max(1, Width_), std::max(1, Height_));
				ScreenInfo.rect = ViewRect;
				ScreenInfo.available_rect = ViewRect;
				return true;
			}

			void OnPaint(CefRefPtr<CefBrowser>, PaintElementType Type, const RectList& DirtyRects,
						 const void* Buffer, int Width, int Height) override
			{
				if (Type != PET_VIEW || !Buffer || Width <= 0 || Height <= 0)
				{
					return;
				}
				const std::int32_t Stride = Width * 4;
				const std::size_t TotalBytes = static_cast<std::size_t>(Stride) * static_cast<std::size_t>(Height);
				auto OwnedPixels = std::make_shared<std::vector<std::uint8_t>>(TotalBytes);
				std::memcpy(OwnedPixels->data(), Buffer, TotalBytes);

				FPaintFrame Frame;
				Frame.Width = Width;
				Frame.Height = Height;
				Frame.StrideBytes = Stride;
				Frame.BgraPixels = std::move(OwnedPixels);
				Frame.DirtyRects.reserve(DirtyRects.size());
				for (const auto& R : DirtyRects)
				{
					Frame.DirtyRects.push_back(FRect{R.x, R.y, R.width, R.height});
				}

				std::function<void(const FPaintFrame&)> PaintCb;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					if (bClosed_) return;
					Frame.DeviceScaleFactor = DeviceScaleFactor_;
					Frame.FrameSequence = NextFrameSequence_++;
					LatestFrame_ = Frame;
					bHasLatestFrame_ = true;
					PaintCb = OnPaint_;
				}
				if (PaintCb)
				{
					PaintCb(Frame);
				}
			}

			CefRefPtr<CefBrowser> GetBrowser() const
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				return Browser_;
			}

			void UpdateViewSize(std::int32_t Width, std::int32_t Height, float Scale)
			{
				CefRefPtr<CefBrowser> Browser;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					Width_ = Width;
					Height_ = Height;
					DeviceScaleFactor_ = Scale;
					Browser = Browser_;
				}
				if (Browser && Browser->GetHost())
				{
					Browser->GetHost()->NotifyScreenInfoChanged();
					Browser->GetHost()->WasResized();
					Browser->GetHost()->Invalidate(PET_VIEW);
				}
			}

			bool TryAcquireLatestFrame(FPaintFrame& OutFrame) const
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				if (bClosed_ || !bHasLatestFrame_) return false;
				OutFrame = LatestFrame_;
				return true;
			}

			void RequestClose()
			{
				CefRefPtr<CefBrowser> Browser;
				{
					std::lock_guard<std::mutex> Lock(Mutex_);
					bCloseRequested_ = true;
					bClosed_ = true;
					OnPaint_ = nullptr;
					OnLoadEnd_ = nullptr;
					OnLoadError_ = nullptr;
					OnHostMessage_ = nullptr;
					Browser = Browser_;
				}
				if (Browser && Browser->GetHost())
				{
					Browser->GetHost()->CloseBrowser(true);
				}
			}

			bool IsClosed() const noexcept
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				return bClosed_;
			}

			bool IsBeforeCloseSeen() const noexcept
			{
				std::lock_guard<std::mutex> Lock(Mutex_);
				return bBeforeCloseSeen_;
			}

		private:
			std::uint64_t SessionId_ = 0;
			mutable std::mutex Mutex_;
			CefRefPtr<CefBrowser> Browser_;
			std::int32_t Width_ = 800;
			std::int32_t Height_ = 600;
			float DeviceScaleFactor_ = 1.0f;
			bool bCloseRequested_ = false;
			bool bClosed_ = false;
			bool bBeforeCloseSeen_ = false;
			std::uint64_t NextFrameSequence_ = 1;
			FPaintFrame LatestFrame_;
			bool bHasLatestFrame_ = false;
			std::function<void(const FPaintFrame&)> OnPaint_;
			std::function<void(const std::string&, int)> OnLoadEnd_;
			std::function<void(int, const std::string&, const std::string&)> OnLoadError_;
			std::function<void(const std::string&)> OnHostMessage_;
			std::function<void()> OnClosed_;
			std::function<void(std::uint64_t)> OnBeforeCloseNotify_;

			IMPLEMENT_REFCOUNTING(FCefSessionClient);
		};

		class FCefBrowserSession final : public IBrowserSession
		{
		public:
			FCefBrowserSession(std::uint64_t Id, CefRefPtr<FCefSessionClient> Client)
				: SessionId_(Id), Client_(std::move(Client))
			{
			}

			~FCefBrowserSession() override { Close(); }

			std::uint64_t GetSessionId() const noexcept override { return SessionId_; }

			bool Navigate(const std::string& Url, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				Browser->GetMainFrame()->LoadURL(Url);
				return true;
			}

			bool Reload(std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				Browser->Reload();
				return true;
			}

			bool StopLoad(std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				Browser->StopLoad();
				return true;
			}

			bool GoBack(std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				if (Browser->CanGoBack()) Browser->GoBack();
				return true;
			}

			bool GoForward(std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				if (Browser->CanGoForward()) Browser->GoForward();
				return true;
			}

			bool Resize(std::int32_t Width, std::int32_t Height, float DeviceScaleFactor, std::string& Error) override
			{
				if (Client_->IsClosed())
				{
					Error = "cef.session_closed";
					return false;
				}
				if (Width <= 0 || Height <= 0 || !std::isfinite(DeviceScaleFactor) || DeviceScaleFactor <= 0.0f)
				{
					Error = "cef.invalid_resize";
					return false;
				}
				Client_->UpdateViewSize(Width, Height, DeviceScaleFactor);
				Error.clear();
				return true;
			}

			bool SetHidden(bool bHidden, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				Browser->GetHost()->WasHidden(bHidden);
				return true;
			}

			bool SetFocus(bool bFocused, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				Browser->GetHost()->SetFocus(bFocused);
				return true;
			}

			bool PostMessageToPage(const std::string& Message, std::string& Error) override
			{
				const std::string Escaped = EscapeJsString(Message);
				const std::string Js =
					"if (typeof window.__veroscriptReceive === 'function') { window.__veroscriptReceive('" +
					Escaped + "'); }";
				return ExecuteJavaScript(Js, Error);
			}

			bool ExecuteJavaScript(const std::string& Code, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				auto Frame = Browser->GetMainFrame();
				if (!Frame)
				{
					Error = "cef.no_main_frame";
					return false;
				}
				Frame->ExecuteJavaScript(Code, Frame->GetURL(), 0);
				return true;
			}

			bool SendMouseMove(const FMouseEvent& Event, bool bMouseLeave, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				CefMouseEvent CefEv;
				CefEv.x = Event.X;
				CefEv.y = Event.Y;
				CefEv.modifiers = Event.Modifiers;
				Browser->GetHost()->SendMouseMoveEvent(CefEv, bMouseLeave);
				return true;
			}

			bool SendMouseClick(const FMouseEvent& Event, EMouseButton Button, bool bMouseUp,
								int ClickCount, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				CefMouseEvent CefEv;
				CefEv.x = Event.X;
				CefEv.y = Event.Y;
				CefEv.modifiers = Event.Modifiers;
				CefBrowserHost::MouseButtonType CefBtn = MBT_LEFT;
				if (Button == EMouseButton::Middle) CefBtn = MBT_MIDDLE;
				else if (Button == EMouseButton::Right) CefBtn = MBT_RIGHT;
				Browser->GetHost()->SendMouseClickEvent(CefEv, CefBtn, bMouseUp, ClickCount);
				return true;
			}

			bool SendMouseWheel(const FMouseEvent& Event, int DeltaX, int DeltaY, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				CefMouseEvent CefEv;
				CefEv.x = Event.X;
				CefEv.y = Event.Y;
				CefEv.modifiers = Event.Modifiers;
				Browser->GetHost()->SendMouseWheelEvent(CefEv, DeltaX, DeltaY);
				return true;
			}

			bool SendKeyEvent(const FKeyEvent& Event, std::string& Error) override
			{
				auto Browser = RequireBrowser(Error);
				if (!Browser) return false;
				CefKeyEvent CefEv;
				CefEv.windows_key_code = Event.WindowsKeyCode;
				CefEv.native_key_code = Event.NativeKeyCode;
				CefEv.modifiers = Event.Modifiers;
				CefEv.character = Event.Character;
				CefEv.unmodified_character = Event.Character;
				CefEv.type = Event.bIsChar ? KEYEVENT_CHAR : (Event.bKeyDown ? KEYEVENT_RAWKEYDOWN : KEYEVENT_KEYUP);
				Browser->GetHost()->SendKeyEvent(CefEv);
				return true;
			}

			bool TryAcquireLatestFrame(FPaintFrame& OutFrame) const override
			{
				return Client_->TryAcquireLatestFrame(OutFrame);
			}

			void Close() override
			{
				Client_->RequestClose();
			}

			bool IsClosed() const noexcept override
			{
				return Client_->IsClosed();
			}

			CefRefPtr<FCefSessionClient> GetClient() const { return Client_; }

		private:
			CefRefPtr<CefBrowser> RequireBrowser(std::string& Error) const
			{
				if (Client_->IsClosed())
				{
					Error = "cef.session_closed";
					return nullptr;
				}
				auto Browser = Client_->GetBrowser();
				if (!Browser)
				{
					Error = "cef.browser_not_ready";
					return nullptr;
				}
				Error.clear();
				return Browser;
			}

			std::uint64_t SessionId_ = 0;
			CefRefPtr<FCefSessionClient> Client_;
		};
	} // namespace
#endif

	struct FBrowserService::FImpl
	{
		std::atomic<bool> bInitialized{false};
		mutable std::mutex SessionsMutex;
#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
		CefRefPtr<FVeroScriptBrowserApp> App;
		std::vector<std::pair<std::uint64_t, CefRefPtr<FCefSessionClient>>> ActiveClients;
#endif
	};

	FBrowserService::FBrowserService() : Impl_(std::make_unique<FImpl>()) {}

	FBrowserService::~FBrowserService()
	{
		Shutdown();
	}

	bool FBrowserService::Initialize(const FServiceConfig& Config, std::string& Error)
	{
		if (Impl_->bInitialized.load(std::memory_order_acquire))
		{
			Error = "cef.already_initialized";
			return false;
		}
		const FRuntimeDiagnostics Diag = ProbeRuntime(Config);
		if (!Diag.bSdkCompiledIn || !Diag.bHelperFound || !Diag.bResourcesComplete)
		{
			Error = Diag.DiagnosticMessage;
			return false;
		}

#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
		CefSettings Settings;
		Settings.no_sandbox = Config.bNoSandbox ? 1 : 0;
		Settings.windowless_rendering_enabled = 1;
		Settings.external_message_pump = Config.bExternalMessagePump ? 1 : 0;
		Settings.multi_threaded_message_loop = 0;
		Settings.log_severity = LOGSEVERITY_WARNING;

		CefString(&Settings.browser_subprocess_path).FromString(Config.HelperExecutablePath);
		if (!Config.ResourcesDirPath.empty())
		{
			CefString(&Settings.resources_dir_path).FromString(Config.ResourcesDirPath);
		}
		if (!Config.LocalesDirPath.empty())
		{
			CefString(&Settings.locales_dir_path).FromString(Config.LocalesDirPath);
		}
		if (!Config.RootCachePath.empty())
		{
			CefString(&Settings.root_cache_path).FromString(Config.RootCachePath);
		}

		Impl_->App = new FVeroScriptBrowserApp(Config.OnScheduleMessagePumpWork);
#if defined(_WIN32)
		CefMainArgs MainArgs(GetModuleHandleW(nullptr));
#else
		static char DefaultArg0[] = "veroscript-cef";
		static char* DefaultArgv[] = {DefaultArg0, nullptr};
		CefMainArgs MainArgs(1, DefaultArgv);
#endif
		if (!CefInitialize(MainArgs, Settings, Impl_->App.get(), nullptr))
		{
			Impl_->App = nullptr;
			Error = "cef.initialize_failed: CefInitialize returned false";
			return false;
		}

		Impl_->bInitialized.store(true, std::memory_order_release);
		Error.clear();
		return true;
#else
		Error = Diag.DiagnosticMessage;
		return false;
#endif
	}

	bool FBrowserService::IsInitialized() const noexcept
	{
		return Impl_->bInitialized.load(std::memory_order_acquire);
	}

	void FBrowserService::DoMessageLoopWork()
	{
		if (!Impl_->bInitialized.load(std::memory_order_acquire))
		{
			return;
		}
#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
		CefDoMessageLoopWork();
#endif
	}

	std::shared_ptr<IBrowserSession> FBrowserService::CreateSession(const FSessionOptions& Options, std::string& Error)
	{
		if (!Impl_->bInitialized.load(std::memory_order_acquire))
		{
			Error = "cef.not_initialized: call FBrowserService::Initialize() first";
			return nullptr;
		}
		if (!ValidateSessionOptions(Options, Error))
		{
			return nullptr;
		}

#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
		const std::uint64_t SessionId = GNextCefSessionId.fetch_add(1, std::memory_order_relaxed);
		auto* ImplPtr = Impl_.get();
		CefRefPtr<FCefSessionClient> Client = new FCefSessionClient(
			SessionId, Options,
			[ImplPtr](std::uint64_t ClosedId)
			{
				std::lock_guard<std::mutex> Lock(ImplPtr->SessionsMutex);
				ImplPtr->ActiveClients.erase(
					std::remove_if(ImplPtr->ActiveClients.begin(), ImplPtr->ActiveClients.end(),
								   [ClosedId](const auto& Pair) { return Pair.first == ClosedId; }),
					ImplPtr->ActiveClients.end());
			});

		{
			std::lock_guard<std::mutex> Lock(Impl_->SessionsMutex);
			Impl_->ActiveClients.emplace_back(SessionId, Client);
		}

		CefWindowInfo WindowInfo;
		WindowInfo.SetAsWindowless(kNullWindowHandle);

		CefBrowserSettings BrowserSettings;
		BrowserSettings.windowless_frame_rate = Options.WindowlessFrameRate;

		if (!CefBrowserHost::CreateBrowser(WindowInfo, Client.get(), Options.InitialUrl, BrowserSettings, nullptr, nullptr))
		{
			std::lock_guard<std::mutex> Lock(Impl_->SessionsMutex);
			Impl_->ActiveClients.erase(
				std::remove_if(Impl_->ActiveClients.begin(), Impl_->ActiveClients.end(),
							   [SessionId](const auto& Pair) { return Pair.first == SessionId; }),
				Impl_->ActiveClients.end());
			Error = "cef.create_browser_failed: CefBrowserHost::CreateBrowser returned false";
			return nullptr;
		}

		Error.clear();
		return std::make_shared<FCefBrowserSession>(SessionId, std::move(Client));
#else
		Error = "cef.sdk_unavailable";
		return nullptr;
#endif
	}

	std::size_t FBrowserService::GetActiveSessionCount() const noexcept
	{
#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
		std::lock_guard<std::mutex> Lock(Impl_->SessionsMutex);
		return Impl_->ActiveClients.size();
#else
		return 0;
#endif
	}

	void FBrowserService::Shutdown()
	{
		if (!Impl_->bInitialized.exchange(false, std::memory_order_acq_rel))
		{
			return;
		}
#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
		// Close all active sessions first and pump until OnBeforeClose completes for every browser.
		{
			std::vector<CefRefPtr<FCefSessionClient>> Snapshot;
			{
				std::lock_guard<std::mutex> Lock(Impl_->SessionsMutex);
				for (auto& Pair : Impl_->ActiveClients)
				{
					Snapshot.push_back(Pair.second);
				}
			}
			for (auto& Client : Snapshot)
			{
				Client->RequestClose();
			}
		}

		const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
		while (std::chrono::steady_clock::now() < Deadline)
		{
			CefDoMessageLoopWork();
			{
				std::lock_guard<std::mutex> Lock(Impl_->SessionsMutex);
				if (Impl_->ActiveClients.empty())
				{
					break;
				}
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}

		// Pump a few extra iterations so CEF finishes internal cleanup before CefShutdown.
		for (int I = 0; I < 10; ++I)
		{
			CefDoMessageLoopWork();
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}

		CefShutdown();
		Impl_->App = nullptr;
#endif
	}
} // namespace VeroScript::Cef
