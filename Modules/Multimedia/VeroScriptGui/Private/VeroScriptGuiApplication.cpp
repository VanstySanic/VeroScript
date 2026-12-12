// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiApplication.h"
#include <algorithm>
#include <exception>
#include <mutex>
#include <set>
#include <vector>

namespace VeroScript::Gui
{
	namespace
	{
		struct FFlag
		{
			explicit FFlag(bool &InValue) : Value(InValue)
			{
				Value = true;
			}
			~FFlag()
			{
				Value = false;
			}
			bool &Value;
		};

		struct FRetiredApplications
		{
			std::mutex Mutex;
			std::vector<std::unique_ptr<FApplication>> Items;
			std::set<Platform::IService *> Pumps;
		};

		FRetiredApplications &Retired()
		{
			static auto *Queue = new FRetiredApplications;
			return *Queue;
		}
	} // namespace

	FApplication::~FApplication()
	{
		std::string Ignored;
		CloseOwned(Ignored);
	}

	std::shared_ptr<FApplication> FApplication::Create(const FApplicationOptions &Input,
	    const FApplicationFactories &Factories, std::string &Error)
	{
		Error.clear();
		auto Options = Input;
		const auto Inherit = [&](const char *Role, std::string &Backend, const char *HostDefault)
		{
			if (!Backend.empty()) return true;
			const auto Selected = Factories.DefaultBackend ? Factories.DefaultBackend(Role) : std::string{};
			Backend = Selected.empty() ? std::string(HostDefault) : Selected;
			return !Selected.empty();
		};
		Inherit("platform", Options.PlatformBackend, "sdl3");
		Inherit("graphics", Options.GraphicsBackend, "sdl3");
		Inherit("gui", Options.GuiBackend, "rmlui");
		const bool bImageConfigured = Inherit("image", Options.ImageBackend, "stb");
		const bool bFontConfigured = Inherit("font", Options.FontBackend, Font::DefaultBackendId);
		const bool bTextLayoutConfigured = Inherit("text-layout", Options.TextLayoutBackend, Font::DefaultBackendId);
		if (Options.PlatformBackend == "none" || Options.GuiBackend == "none" || (Options.bRendering && Options.GraphicsBackend == "none"))
		{
			const auto *Service = Options.PlatformBackend == "none" ? "platform"
			    : Options.GuiBackend == "none"                      ? "gui"
			                                                        : "graphics";
			Error = "gui.provider_unavailable: " + std::string(Service) + "/none";
			return {};
		}
		const auto MissingResource = [](const bool HasFactory, const bool Configured, const std::string &Selected)
		{
			return !HasFactory && Configured && Selected != "auto" && Selected != "none";
		};
		const char *MissingRole = nullptr;
		const std::string *MissingBackend = nullptr;
		if (MissingResource(bool(Factories.Image), bImageConfigured, Options.ImageBackend))
		{
			MissingRole = "image";
			MissingBackend = &Options.ImageBackend;
		}
		else if (MissingResource(bool(Factories.Font), bFontConfigured, Options.FontBackend))
		{
			MissingRole = "font";
			MissingBackend = &Options.FontBackend;
		}
		else if (MissingResource(bool(Factories.TextLayout), bTextLayoutConfigured, Options.TextLayoutBackend))
		{
			MissingRole = "text-layout";
			MissingBackend = &Options.TextLayoutBackend;
		}
		if (MissingBackend)
		{
			Error = "gui.provider_unavailable: " + std::string(MissingRole) + '/' + *MissingBackend;
			return {};
		}
		if (!Platform::ValidateWindowOptions(Options.Window, Error) ||
		    !Platform::ValidateWait(Options.WaitMilliseconds, Error))
		{
			return {};
		}
		if (!Factories.Platform || !Factories.Gui || (Options.bRendering && !Factories.Graphics) ||
		    Options.PlatformBackend.empty() || Options.GuiBackend.empty() ||
		    (Options.bRendering && Options.GraphicsBackend.empty()) || !Options.MaxEventsPerFrame ||
		    Options.MaxEventsPerFrame > 65536)
		{
			Error = "gui.invalid_application_options";
			return {};
		}
		auto Result = std::shared_ptr<FApplication>(new FApplication(Options, Factories),
		    [](FApplication *Value)
		{
			std::unique_ptr<FApplication> Owned(Value);
			std::string Ignored;
			if (Value->Thread == std::this_thread::get_id() &&
			    Value->CloseOwned(Ignored))
			{
				return;
			}
			auto &Queue = Retired();
			std::lock_guard<std::mutex> Guard(Queue.Mutex);
			Queue.Items.push_back(std::move(Owned));
		});
		const auto Fail = [&]() -> std::shared_ptr<FApplication>
		{
			if (Error.empty())
			{
				Error = "gui.application_creation_failed";
			}
			return {};
		};
		Result->PlatformService = Factories.Platform(Options.PlatformBackend, Error);
		if (!Result->PlatformService)
		{
			return Fail();
		}
		if (!Result->PlatformService->GetCapabilities().bOwnsEventPump)
		{
			Error = "gui.application_requires_own_event_pump";
			return Fail();
		}
		{
			auto &Queue = Retired();
			std::lock_guard<std::mutex> Guard(Queue.Mutex);
			if (!Queue.Pumps.insert(Result->PlatformService.get()).second)
			{
				Error = "gui.event_pump_already_owned";
				return Fail();
			}
			Result->bOwnsPumpLease = true;
		}
		if (Options.bRendering)
		{
			Result->GraphicsService = Factories.Graphics(Options.GraphicsBackend, Error);
			if (!Result->GraphicsService)
			{
				return Fail();
			}
			Result->Device = Result->GraphicsService->CreateDevice(Options.Device, Error);
			if (!Result->Device)
			{
				return Fail();
			}
		}
		if (Factories.Image && Options.ImageBackend != "none")
		{
			Result->ImageService = Factories.Image(Options.ImageBackend, Error);
			if (!Result->ImageService && (!Error.empty() || (bImageConfigured && Options.ImageBackend != "auto")))
			{
				if (Error.empty())
				{
					Error = "gui.provider_unavailable: image/" + Options.ImageBackend;
				}
				return Fail();
			}
		}
		if (Factories.Font && Options.FontBackend != "none")
		{
			Result->FontService = Factories.Font(Options.FontBackend, Error);
			if (!Result->FontService)
			{
				if (Error.empty())
				{
					Error = "gui.provider_unavailable: font/" + Options.FontBackend;
				}
				return Fail();
			}
		}
		else if (Options.FontBackend != Font::DefaultBackendId && Options.FontBackend != "auto" && Options.FontBackend != "none")
		{
			Error = "gui.provider_unavailable: font/" + Options.FontBackend;
			return Fail();
		}
		if (Factories.TextLayout && Options.TextLayoutBackend != "none")
		{
			Result->TextLayoutService = Factories.TextLayout(Options.TextLayoutBackend, Error);
			if (!Result->TextLayoutService)
			{
				if (Error.empty())
				{
					Error = "gui.provider_unavailable: text-layout/" + Options.TextLayoutBackend;
				}
				return Fail();
			}
		}
		else if (Options.TextLayoutBackend != Font::DefaultBackendId && Options.TextLayoutBackend != "auto" && Options.TextLayoutBackend != "none")
		{
			Error = "gui.provider_unavailable: text-layout/" + Options.TextLayoutBackend;
			return Fail();
		}

		if (!Result->AttachWindowEntry(Options.Window, Result->PrimaryWindowId, Error))
		{
			return Fail();
		}
		return Result;
	}

	bool FApplication::AttachWindowEntry(const Platform::FWindowOptions &WindowOptions, std::uint64_t &OutWindowId,
	    std::string &Error)
	{
		OutWindowId = 0;
		auto Window = PlatformService->CreateWindow(WindowOptions, Error);
		if (!Window)
		{
			return false;
		}
		const std::uint64_t WindowId = Window->GetId();
		if (Windows.count(WindowId))
		{
			std::string Ignored;
			try
			{
				Window->Close(Ignored);
			}
			catch (...)
			{
			}
			Error = "gui.duplicate_window_id";
			return false;
		}
		FWindowEntry Entry;
		Entry.Id = WindowId;
		Entry.bSuspended = !WindowOptions.bVisible;
		Entry.Window = std::move(Window);
		auto [Iter, bInserted] = Windows.emplace(WindowId, std::move(Entry));
		WindowOrder.push_back(WindowId);
		auto &Stored = Iter->second;
		if (Options.bRendering)
		{
			Stored.Surface = Device->CreateSurface(Stored.Window, Error);
			if (!Stored.Surface)
			{
				return false;
			}
		}
		FBackendOptions BackendOptions;
		BackendOptions.Device = Device;
		BackendOptions.Surface = Stored.Surface;
		BackendOptions.Images = ImageService;
		BackendOptions.Fonts = FontService;
		BackendOptions.TextLayouts = TextLayoutService;
		auto Backend = Factories.Gui(Options.GuiBackend, BackendOptions, Error);
		if (!Backend || (Options.bRendering && !Backend->GetCapabilities().bRendering))
		{
			return false;
		}
		const FViewport Viewport{WindowOptions.Width, WindowOptions.Height, 1};
		Stored.Context = FContext::Create(std::move(Backend), Viewport, Error);
		if (!Stored.Context || !RefreshMetrics(Stored, Error))
		{
			return false;
		}

		const auto Caps = PlatformService->GetCapabilities();
		const auto WeakPlatform = std::weak_ptr<Platform::IService>(PlatformService);
		const auto WeakWindow = std::weak_ptr<Platform::IWindow>(Stored.Window);

		FTextInputServices TextServices;
		if (Caps.bClipboard)
		{
			TextServices.ReadClipboard = [WeakPlatform](std::string &Text, std::string &Failure)
			{
				const auto Service = WeakPlatform.lock();
				if (!Service)
				{
					Failure = "gui.platform_expired";
					return false;
				}
				return Service->GetClipboardText(Text, Failure);
			};
			TextServices.WriteClipboard = [WeakPlatform](const std::string &Text, std::string &Failure)
			{
				const auto Service = WeakPlatform.lock();
				if (!Service)
				{
					Failure = "gui.platform_expired";
					return false;
				}
				return Service->SetClipboardText(Text, Failure);
			};
		}
		if (Caps.bTextInput)
		{
			TextServices.SetInputArea =
			    [WeakWindow](bool Enabled, const FRect &Rect, std::int64_t Cursor, std::string &Failure)
			{
				const auto Window = WeakWindow.lock();
				if (!Window || !Window->IsOpen())
				{
					if (!Enabled)
					{
						Failure.clear();
						return true;
					}
					Failure = "gui.window_expired";
					return false;
				}
				Platform::FWindowMetrics Metrics;
				if (!Window->SetTextInputEnabled(Enabled, Failure))
				{
					if (Failure.empty())
					{
						Failure = "gui.text_input_activation_failed";
					}
					return false;
				}
				if (!Enabled)
				{
					return true;
				}
				if (!Window->GetMetrics(Metrics, Failure))
				{
					return false;
				}
				const auto X = Metrics.DisplayScale / Metrics.ScaleX, Y = Metrics.DisplayScale / Metrics.ScaleY;
				return Window->SetTextInputArea(Rect.X * X, Rect.Y * Y, Rect.Width * X, Rect.Height * Y,
				    static_cast<std::int64_t>(Cursor * X), Failure);
			};
		}
		if (!Stored.Context->SetTextInputServices(std::move(TextServices), Error))
		{
			return false;
		}
		FPointerServices PointerServices;
		if (Caps.bSystemCursor)
		{
			PointerServices.SetCursor = [WeakWindow](Platform::ECursor Shape, bool bVisible, std::string &Failure)
			{
				const auto Window = WeakWindow.lock();
				if (!Window || !Window->IsOpen())
				{
					if (Shape == Platform::ECursor::Default && bVisible)
					{
						Failure.clear();
						return true;
					}
					Failure = "gui.window_expired";
					return false;
				}
				return Window->SetCursor(Shape, bVisible, Failure);
			};
		}
		if (Caps.bMouseCapture)
		{
			PointerServices.SetMouseCapture = [WeakWindow](bool bEnabled, std::string &Failure)
			{
				const auto Window = WeakWindow.lock();
				if (!Window || !Window->IsOpen())
				{
					if (!bEnabled)
					{
						Failure.clear();
						return true;
					}
					Failure = "gui.window_expired";
					return false;
				}
				return Window->SetMouseCapture(bEnabled, Failure);
			};
		}
		if (!Stored.Context->SetPointerServices(std::move(PointerServices), Error))
		{
			return false;
		}
		if (Caps.bFileDialogs)
		{
			FFileDialogServices DialogServices;
			DialogServices.Show = [WeakPlatform, WeakWindow](const Platform::FFileDialogOptions &DialogOptions,
			    std::uint64_t &RequestId, std::string &Failure)
			{
				const auto Service = WeakPlatform.lock();
				const auto NativeWindow = WeakWindow.lock();
				if (!Service || !NativeWindow || !NativeWindow->IsOpen())
				{
					Failure = "gui.window_expired";
					return false;
				}
				return Service->ShowFileDialog(NativeWindow->GetId(), DialogOptions, RequestId, Failure);
			};
			DialogServices.CancelAll = [WeakPlatform, WeakWindow](std::string &Failure)
			{
				const auto Service = WeakPlatform.lock();
				const auto NativeWindow = WeakWindow.lock();
				if (!Service || !NativeWindow)
				{
					Failure.clear();
					return true;
				}
				return Service->CancelFileDialogRequests(NativeWindow->GetId(), Failure);
			};
			if (!Stored.Context->SetFileDialogServices(std::move(DialogServices), Error))
			{
				return false;
			}
		}
		FDesktopServices DesktopServices;
		DesktopServices.Platform = WeakPlatform;
		DesktopServices.Window = WeakWindow;
		if (!Stored.Context->SetDesktopServices(std::move(DesktopServices), Error))
		{
			return false;
		}
		OutWindowId = WindowId;
		return true;
	}

	bool FApplication::CreateWindow(const Platform::FWindowOptions &WindowOptions,
	    std::shared_ptr<FContext> &OutContext, std::shared_ptr<Platform::IWindow> &OutWindow, std::string &Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		OutContext.reset();
		OutWindow.reset();
		if (!Check(Error) || !Platform::ValidateWindowOptions(WindowOptions, Error))
		{
			return false;
		}
		std::uint64_t WindowId = 0;
		if (!AttachWindowEntry(WindowOptions, WindowId, Error))
		{
			// Clean up any partial entry added to Windows during AttachWindowEntry.
			if (!WindowOrder.empty() && Windows.size() > 1)
			{
				const std::uint64_t CandidateId = WindowOrder.back();
				if (const auto Found = Windows.find(CandidateId); Found != Windows.end() && !Found->second.Context)
				{
					std::string Ignored;
					CloseWindowEntry(CandidateId, Ignored);
				}
			}
			return false;
		}
		const auto Found = Windows.find(WindowId);
		if (Found == Windows.end())
		{
			Error = "gui.window_creation_failed";
			return false;
		}
		OutContext = Found->second.Context;
		OutWindow = Found->second.Window;
		if (!PrimaryWindowId)
		{
			PrimaryWindowId = WindowId;
		}
		Error.clear();
		return true;
	}

	bool FApplication::CloseWindowEntry(std::uint64_t WindowId, std::string &Error)
	try
	{
		Error.clear();
		const auto Found = Windows.find(WindowId);
		if (Found == Windows.end())
		{
			return true;
		}
		if (Windows.size() == 1)
		{
			return CloseOwned(Error);
		}
		auto &Entry = Found->second;
		if (PlatformService && PlatformService->GetCapabilities().bFileDialogs)
		{
			std::string Ignored;
			PlatformService->CancelFileDialogRequests(WindowId, Ignored);
		}
		if (Entry.Context)
		{
			if (!Entry.Context->Close(Error))
			{
				return false;
			}
			Entry.Context.reset();
		}
		if (Entry.Surface)
		{
			if (Device && !Device->WaitIdle(Error))
			{
				return false;
			}
			if (!Entry.Surface->Close(Error))
			{
				return false;
			}
			Entry.Surface.reset();
		}
		if (Entry.Window)
		{
			if (!Entry.Window->Close(Error))
			{
				return false;
			}
			Entry.Window.reset();
		}
		Windows.erase(Found);
		WindowOrder.erase(std::remove(WindowOrder.begin(), WindowOrder.end(), WindowId), WindowOrder.end());
		if (PrimaryWindowId == WindowId)
		{
			PrimaryWindowId = WindowOrder.empty() ? 0 : WindowOrder.front();
		}
		return true;
	}
	catch (const std::exception &Exception)
	{
		Error = std::string("gui.application_close_exception: ") + Exception.what();
		return false;
	}
	catch (...)
	{
		Error = "gui.application_close_exception";
		return false;
	}

	bool FApplication::CloseWindow(std::uint64_t WindowId, std::string &Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (Thread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread";
			return false;
		}
		if (bInFrame)
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		return CloseWindowEntry(WindowId, Error);
	}

	bool FApplication::CollectRetired(std::string &Error)
	{
		const bool bContextsCollected = FContext::CollectRetired(Error);
		std::vector<std::unique_ptr<FApplication>> Items;
		auto &Queue = Retired();
		{
			std::lock_guard<std::mutex> Guard(Queue.Mutex);
			for (auto Item = Queue.Items.begin(); Item != Queue.Items.end();)
			{
				if ((*Item)->Thread == std::this_thread::get_id())
				{
					Items.push_back(std::move(*Item));
					Item = Queue.Items.erase(Item);
				}
				else
				{
					++Item;
				}
			}
		}
		bool bSuccess = bContextsCollected;
		for (auto &Item : Items)
		{
			std::string Failure;
			if (!Item->CloseOwned(Failure))
			{
				if (Error.empty())
				{
					Error = std::move(Failure);
				}
				bSuccess = false;
				std::lock_guard<std::mutex> Guard(Queue.Mutex);
				Queue.Items.push_back(std::move(Item));
			}
		}
		return bSuccess;
	}

	bool FApplication::SetRoot(std::shared_ptr<FWidget> Root, std::string &Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		const auto Context = GetContext();
		return Context && Context->SetRoot(std::move(Root), Error);
	}

	std::shared_ptr<FContext> FApplication::GetContext() const
	{
		if (Thread != std::this_thread::get_id()) return nullptr;
		const auto Found = Windows.find(PrimaryWindowId);
		if (Found != Windows.end())
		{
			return Found->second.Context;
		}
		return Windows.empty() ? nullptr : Windows.begin()->second.Context;
	}

	std::shared_ptr<Platform::IWindow> FApplication::GetWindow() const
	{
		if (Thread != std::this_thread::get_id()) return nullptr;
		const auto Found = Windows.find(PrimaryWindowId);
		if (Found != Windows.end())
		{
			return Found->second.Window;
		}
		return Windows.empty() ? nullptr : Windows.begin()->second.Window;
	}

	std::shared_ptr<FContext> FApplication::GetContext(std::uint64_t WindowId) const
	{
		if (Thread != std::this_thread::get_id()) return nullptr;
		const auto Found = Windows.find(WindowId);
		return Found == Windows.end() ? nullptr : Found->second.Context;
	}

	std::shared_ptr<Platform::IWindow> FApplication::GetWindow(std::uint64_t WindowId) const
	{
		if (Thread != std::this_thread::get_id()) return nullptr;
		const auto Found = Windows.find(WindowId);
		return Found == Windows.end() ? nullptr : Found->second.Window;
	}

	std::vector<std::shared_ptr<FContext>> FApplication::GetContexts() const
	{
		std::vector<std::shared_ptr<FContext>> Result;
		if (Thread != std::this_thread::get_id()) return Result;
		Result.reserve(WindowOrder.size());
		for (const auto Id : WindowOrder)
		{
			if (const auto Found = Windows.find(Id); Found != Windows.end() && Found->second.Context)
			{
				Result.push_back(Found->second.Context);
			}
		}
		return Result;
	}

	std::vector<std::shared_ptr<Platform::IWindow>> FApplication::GetWindows() const
	{
		std::vector<std::shared_ptr<Platform::IWindow>> Result;
		if (Thread != std::this_thread::get_id()) return Result;
		Result.reserve(WindowOrder.size());
		for (const auto Id : WindowOrder)
		{
			if (const auto Found = Windows.find(Id); Found != Windows.end() && Found->second.Window)
			{
				Result.push_back(Found->second.Window);
			}
		}
		return Result;
	}

	std::size_t FApplication::GetWindowCount() const noexcept
	{
		return Thread == std::this_thread::get_id() ? Windows.size() : 0;
	}

	std::shared_ptr<Platform::IService> FApplication::GetPlatformService() const
	{
		return Thread == std::this_thread::get_id() ? PlatformService : nullptr;
	}

	bool FApplication::CreateTrayIcon(const Platform::FTrayOptions &TrayOptions, FContext::FTrayCallback Callback,
	    std::shared_ptr<Platform::ITrayIcon> &OutTray, std::string &Error)
	{
		OutTray.reset();
		if (!Check(Error) || !Platform::ValidateTrayOptions(TrayOptions, Error))
		{
			return false;
		}
		if (!PlatformService || !PlatformService->GetCapabilities().bSystemTray)
		{
			Error = "gui.service_unavailable: system_tray";
			return false;
		}
		auto Tray = PlatformService->CreateTrayIcon(TrayOptions, Error);
		if (!Tray)
		{
			if (Error.empty()) Error = "gui.tray_creation_failed";
			return false;
		}
		if (Callback)
		{
			TrayCallbacks[Tray->GetId()] = std::move(Callback);
		}
		OutTray = std::move(Tray);
		Error.clear();
		return true;
	}

	bool FApplication::Tick(std::string &Error, const FBeforeUpdate &BeforeUpdate)
	{
		if (!Check(Error))
		{
			return false;
		}
		if (bRunning)
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		return TickFrame(nullptr, Error, BeforeUpdate);
	}

	bool FApplication::AnyContextNeedsFrame() const noexcept
	{
		for (const auto &[Id, Entry] : Windows)
		{
			if (Entry.Context && Entry.Context->NeedsFrame())
			{
				return true;
			}
		}
		return false;
	}

	bool FApplication::Run(std::string &Error, const FBeforeUpdate &BeforeUpdate)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (bRunning || bInFrame)
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		if (!PlatformService->GetCapabilities().bOwnsEventPump)
		{
			Error = "gui.application_requires_own_event_pump";
			return false;
		}
		FFlag Guard(bRunning);
		using FClock = std::chrono::steady_clock;
		auto FrameStarted = FClock::now();
		while (IsOpen() && !bStopRequested.load(std::memory_order_acquire))
		{
			// Frame work already consumes the event-wait budget; do not add a full delay after rendering.
			const auto Spent =
			    std::chrono::duration_cast<std::chrono::milliseconds>(FClock::now() - FrameStarted).count();
			const auto Wait = (Spent >= Options.WaitMilliseconds || AnyContextNeedsFrame())
			    ? 0
			    : Options.WaitMilliseconds - Spent;
			Platform::FEvent Event;
			bool bAvailable = false;
			if (!PlatformService->WaitEvent(Wait, Event, bAvailable, Error))
			{
				return false;
			}
			FrameStarted = FClock::now();
			if (!TickFrame(bAvailable ? &Event : nullptr, Error, BeforeUpdate))
			{
				return false;
			}
		}
		return true;
	}

	void FApplication::RequestStop() noexcept
	{
		bStopRequested.store(true, std::memory_order_release);
	}

	bool FApplication::Close(std::string &Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (Thread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread";
			return false;
		}
		if (bInFrame)
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		return CloseOwned(Error);
	}

	bool FApplication::IsOpen() const noexcept
	{
		if (Thread != std::this_thread::get_id() || Windows.empty())
		{
			return false;
		}
		for (const auto &[Id, Entry] : Windows)
		{
			if (Entry.Window && Entry.Window->IsOpen() && Entry.Context && Entry.Context->IsOpen())
			{
				return true;
			}
		}
		return false;
	}

	FApplication::FApplication(FApplicationOptions InOptions, FApplicationFactories InFactories)
	    : Thread(std::this_thread::get_id()), Options(std::move(InOptions)), Factories(std::move(InFactories)),
	      Started(std::chrono::steady_clock::now())
	{
	}

	bool FApplication::Check(std::string &Error) const
	{
		Error.clear();
		if (Thread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread";
		}
		else if (!IsOpen())
		{
			Error = "gui.application_closed";
		}
		return Error.empty();
	}

	bool FApplication::RefreshMetrics(FWindowEntry &Entry, std::string &Error)
	{
		if (!Entry.Window || !Entry.Window->IsOpen() || !Entry.Context || !Entry.Context->IsOpen())
		{
			Entry.bDrawable = false;
			return true;
		}
		Platform::FWindowMetrics Metrics;
		if (!Entry.Window->GetMetrics(Metrics, Error))
		{
			return false;
		}
		Entry.bDrawable = !Entry.bSuspended && Metrics.Width > 0 && Metrics.Height > 0 && Metrics.PixelWidth > 0 &&
		    Metrics.PixelHeight > 0;
		return !Entry.bDrawable || Entry.Context->SetWindowMetrics(Entry.Window->GetId(), Metrics, Error);
	}

	bool FApplication::RefreshAllMetrics(std::string &Error)
	{
		const auto Order = WindowOrder;
		for (const auto Id : Order)
		{
			if (const auto Found = Windows.find(Id); Found != Windows.end())
			{
				if (!RefreshMetrics(Found->second, Error))
				{
					return false;
				}
			}
		}
		return true;
	}

	bool FApplication::RouteToEntry(FWindowEntry &Entry, const Platform::FEvent &Event, bool &bDefaultPrevented,
	    std::string &Error)
	{
		bDefaultPrevented = false;
		if (!Entry.Window || !Entry.Window->IsOpen() || !Entry.Context || !Entry.Context->IsOpen())
		{
			return true;
		}
		using Platform::EEventType;
		if (Event.Type == EEventType::Hidden || Event.Type == EEventType::Minimized ||
		    Event.Type == EEventType::Background)
		{
			Entry.bSuspended = true;
			Entry.bDrawable = false;
		}
		else if (Event.Type == EEventType::Shown || Event.Type == EEventType::Restored ||
		    Event.Type == EEventType::Foreground)
		{
			Entry.bSuspended = false;
		}
		const bool bInput = Event.Type == EEventType::PointerMove || Event.Type == EEventType::PointerDown ||
		    Event.Type == EEventType::PointerUp || Event.Type == EEventType::PointerCancelled ||
		    Event.Type == EEventType::Wheel || Event.Type == EEventType::KeyDown ||
		    Event.Type == EEventType::KeyUp || Event.Type == EEventType::TextInput ||
		    Event.Type == EEventType::TextEditing || Event.Type == EEventType::MouseEntered ||
		    Event.Type == EEventType::MouseLeft || Event.Type == EEventType::DropPosition ||
		    Event.Type == EEventType::DropFiles || Event.Type == EEventType::DropText ||
		    Event.Type == EEventType::DropCancelled || Event.Type == EEventType::PinchGesture;
		if (bInput && !Entry.bDrawable)
		{
			return true;
		}
		FEventResult Result;
		if (!Entry.Context->ProcessEvent(Event, Result, Error))
		{
			return false;
		}
		bDefaultPrevented = Result.bDefaultPrevented;
		return true;
	}

	bool FApplication::Route(const Platform::FEvent &Event, std::string &Error)
	{
		using Platform::EEventType;
		if (Event.Type == EEventType::Quit)
		{
			bool bAnyPrevented = false;
			const auto Order = WindowOrder;
			for (const auto Id : Order)
			{
				if (const auto Found = Windows.find(Id); Found != Windows.end())
				{
					bool bPrevented = false;
					if (!RouteToEntry(Found->second, Event, bPrevented, Error))
					{
						return false;
					}
					bAnyPrevented = bAnyPrevented || bPrevented;
				}
			}
			if (!bAnyPrevented)
			{
				return CloseOwned(Error);
			}
			return true;
		}
		if (Event.Type == EEventType::ThemeChanged ||
		    (Event.WindowId == 0 && (Event.Type == EEventType::Background || Event.Type == EEventType::Foreground)))
		{
			const auto Order = WindowOrder;
			for (const auto Id : Order)
			{
				if (const auto Found = Windows.find(Id); Found != Windows.end())
				{
					bool bIgnored = false;
					if (!RouteToEntry(Found->second, Event, bIgnored, Error))
					{
						return false;
					}
				}
			}
			return true;
		}
		if (Event.WindowId != 0)
		{
			const auto Found = Windows.find(Event.WindowId);
			if (Found == Windows.end())
			{
				// Late event for an already-closed or unknown window; ignore safely.
				return true;
			}
			bool bPrevented = false;
			if (!RouteToEntry(Found->second, Event, bPrevented, Error))
			{
				return false;
			}
			if (!bPrevented && Event.Type == EEventType::CloseRequested)
			{
				return CloseWindowEntry(Event.WindowId, Error);
			}
			return true;
		}
		// Global event (WindowId == 0): route to primary window.
		if (const auto Found = Windows.find(PrimaryWindowId); Found != Windows.end())
		{
			bool bPrevented = false;
			if (!RouteToEntry(Found->second, Event, bPrevented, Error))
			{
				return false;
			}
			if (!bPrevented && Event.Type == EEventType::CloseRequested)
			{
				return CloseWindowEntry(PrimaryWindowId, Error);
			}
		}
		return true;
	}

	bool FApplication::TickFrame(const Platform::FEvent *First, std::string &Error, const FBeforeUpdate &BeforeUpdate)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error) || bInFrame)
		{
			if (Error.empty())
			{
				Error = "gui.reentrant_operation";
			}
			return false;
		}
		FFlag Guard(bInFrame);
		if (!RefreshAllMetrics(Error))
		{
			return false;
		}
		// Ensure initial layout for any drawable window whose root has not yet been laid out.
		{
			bool bCalledBeforeUpdate = false;
			const auto Order = WindowOrder;
			for (const auto Id : Order)
			{
				const auto Found = Windows.find(Id);
				if (Found == Windows.end() || !Found->second.bDrawable || !Found->second.Context) continue;
				if (const auto Root = Found->second.Context->GetRoot())
				{
					FLayoutBox Layout;
					std::string Unused;
					if (!Root->GetLayout(Layout, Unused))
					{
						if (!bCalledBeforeUpdate && BeforeUpdate)
						{
							bCalledBeforeUpdate = true;
							if (!BeforeUpdate(Error))
							{
								return false;
							}
						}
						if (!Found->second.Context->Update(Elapsed(), Error))
						{
							return false;
						}
					}
				}
			}
		}
		if (First && !Route(*First, Error))
		{
			return false;
		}
		for (std::size_t Index = First ? 1 : 0; IsOpen() && Index < Options.MaxEventsPerFrame; ++Index)
		{
			Platform::FEvent Event;
			bool bAvailable = false;
			if (!PlatformService->PollEvent(Event, bAvailable, Error))
			{
				return false;
			}
			if (!bAvailable)
			{
				break;
			}
			if (!Route(Event, Error))
			{
				return false;
			}
		}
		// Centralized multi-window file-dialog result pump (PLAT-03).
		while (IsOpen())
		{
			Platform::FFileDialogResult DialogResult;
			bool bDialogAvailable = false;
			if (!PlatformService->PollFileDialogResult(DialogResult, bDialogAvailable, Error))
			{
				return false;
			}
			if (!bDialogAvailable)
			{
				break;
			}
			std::shared_ptr<FContext> TargetContext;
			if (DialogResult.WindowId != 0)
			{
				if (const auto Found = Windows.find(DialogResult.WindowId); Found != Windows.end())
				{
					TargetContext = Found->second.Context;
				}
			}
			else if (Windows.size() == 1)
			{
				TargetContext = Windows.begin()->second.Context;
			}
			if (TargetContext && TargetContext->IsOpen())
			{
				if (!DialogResult.ProviderGeneration)
				{
					DialogResult.ProviderGeneration = TargetContext->GetFileDialogProviderGeneration();
				}
				if (!TargetContext->CompleteFileDialog(DialogResult, Error))
				{
					return false;
				}
			}
		}
		if (!IsOpen() || !PlatformService)
		{
			return true;
		}
		// Centralized tray, native menu, and notification activation pumps (PLAT-08/09/10).
		const auto Caps = PlatformService->GetCapabilities();
		if (Caps.bSystemTray)
		{
			while (IsOpen())
			{
				Platform::FTrayActivation Activation;
				bool bAvailable = false;
				if (!PlatformService->PollTrayActivation(Activation, bAvailable, Error))
				{
					return false;
				}
				if (!bAvailable) break;
				if (const auto Found = TrayCallbacks.find(Activation.TrayId);
				    Found != TrayCallbacks.end() && Found->second)
				{
					const auto Callback = Found->second;
					try
					{
						Callback(Activation);
					}
					catch (const std::exception &Exception)
					{
						Error = std::string("gui.callback_exception: ") + Exception.what();
						return false;
					}
					catch (...)
					{
						Error = "gui.callback_exception";
						return false;
					}
				}
				else if (const auto Primary = GetContext(); Primary && Primary->IsOpen())
				{
					if (!Primary->DispatchTrayActivation(Activation, Error))
					{
						return false;
					}
				}
			}
		}
		if (Caps.bNativeMenuBar)
		{
			while (IsOpen())
			{
				Platform::FMenuActivation Activation;
				bool bAvailable = false;
				if (!PlatformService->PollMenuActivation(Activation, bAvailable, Error))
				{
					return false;
				}
				if (!bAvailable) break;
				auto Target = Activation.WindowId ? GetContext(Activation.WindowId) : GetContext();
				if (Target && Target->IsOpen() && !Target->DispatchMenuActivation(Activation, Error))
				{
					return false;
				}
			}
		}
		if (Caps.bNotifications)
		{
			while (IsOpen())
			{
				Platform::FNotificationActivation Activation;
				bool bAvailable = false;
				if (!PlatformService->PollNotificationActivation(Activation, bAvailable, Error))
				{
					return false;
				}
				if (!bAvailable) break;
				auto Target = Activation.WindowId ? GetContext(Activation.WindowId) : GetContext();
				if (Target && Target->IsOpen() && !Target->DispatchNotificationActivation(Activation, Error))
				{
					return false;
				}
			}
		}
		if (!IsOpen())
		{
			return true;
		}
		if (!RefreshAllMetrics(Error) || !PlatformService->CollectRetired(Error))
		{
			return false;
		}
		bool bAnyDrawable = false;
		for (const auto &[Id, Entry] : Windows)
		{
			if (Entry.bDrawable)
			{
				bAnyDrawable = true;
				break;
			}
		}
		if (!bAnyDrawable)
		{
			return true;
		}
		if (BeforeUpdate && !BeforeUpdate(Error))
		{
			return false;
		}
		const auto Order = WindowOrder;
		const double Now = Elapsed();
		for (const auto Id : Order)
		{
			const auto Found = Windows.find(Id);
			if (Found == Windows.end() || !Found->second.bDrawable || !Found->second.Context)
			{
				continue;
			}
			auto Context = Found->second.Context;
			if ((!Context->IsOpen() || Context->NeedsUpdate()) && !Context->Update(Now, Error))
			{
				return false;
			}
			bool bPresented = false;
			if (Options.bRendering && Context->NeedsFrame() && !Context->Render(bPresented, Error))
			{
				return false;
			}
		}
		return true;
	}

	bool FApplication::CloseOwned(std::string &Error)
	try
	{
		Error.clear();
		if (Thread != std::this_thread::get_id())
		{
			Error = "gui.wrong_thread";
			return false;
		}
		TrayCallbacks.clear();
		for (auto &[Id, Entry] : Windows)
		{
			if (Entry.Context)
			{
				if (!Entry.Context->Close(Error))
				{
					return false;
				}
				Entry.Context.reset();
			}
		}
		if (Device && !Device->WaitIdle(Error))
		{
			return false;
		}
		for (auto &[Id, Entry] : Windows)
		{
			if (Entry.Surface)
			{
				if (!Entry.Surface->Close(Error))
				{
					return false;
				}
				Entry.Surface.reset();
			}
		}
		if (Device)
		{
			if (!Device->Close(Error))
			{
				return false;
			}
			Device.reset();
		}
		for (auto &[Id, Entry] : Windows)
		{
			if (Entry.Window)
			{
				if (!Entry.Window->Close(Error))
				{
					return false;
				}
				Entry.Window.reset();
			}
		}
		Windows.clear();
		WindowOrder.clear();
		PrimaryWindowId = 0;
		ImageService.reset();
		FontService.reset();
		TextLayoutService.reset();
		GraphicsService.reset();
		if (PlatformService && !PlatformService->CollectRetired(Error))
		{
			return false;
		}
		if (bOwnsPumpLease)
		{
			auto &Queue = Retired();
			std::lock_guard<std::mutex> Guard(Queue.Mutex);
			Queue.Pumps.erase(PlatformService.get());
			bOwnsPumpLease = false;
		}
		PlatformService.reset();
		return true;
	}
	catch (const std::exception &Exception)
	{
		Error = std::string("gui.application_close_exception: ") + Exception.what();
		return false;
	}
	catch (...)
	{
		Error = "gui.application_close_exception";
		return false;
	}

	double FApplication::Elapsed() const
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - Started).count();
	}
} // namespace VeroScript::Gui
