// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptSdl3.h"
#if VS_TEST_GPU
#include "VeroScriptGraphics.h"
#endif
#include <SDL3/SDL.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <thread>

namespace
{
	using namespace VeroScript;
	int Failures = 0;
	void Check(bool bPassed, const char* Message, const std::string& Error = {})
	{
		if (!bPassed)
		{
			++Failures;
			std::cerr << Message << ": " << Error << '\n';
		}
	}

	int PlatformTests(bool bHiDpi = false)
	{
		std::string Error;
		auto Platform = Sdl3::CreatePlatform({}, Error);
		if (!Platform)
		{
			std::cerr << Error << '\n';
			return bHiDpi ? 77 : 1;
		}
		Check(!Sdl3::CreatePlatform({}, Error), "second owned pump rejected");
		const auto Capabilities = Platform->GetCapabilities();
		const auto *Driver = SDL_GetCurrentVideoDriver();
		if (Driver && !SDL_strcmp(Driver, "dummy"))
		{
			Check(!Capabilities.bMouseCapture && !Capabilities.bSystemCursor,
				  "headless windows do not advertise unsupported mouse services");
		}
		else if (Driver && !SDL_strcmp(Driver, "wayland"))
		{
			Check(!Capabilities.bMouseCapture, "Wayland keeps implicit pointer grabs without explicit SDL capture");
		}
		else if (Driver && !SDL_strcmp(Driver, "windows"))
		{
			Check(Capabilities.bMouseCapture && Capabilities.bSystemCursor, "Windows native mouse services");
		}
		Platform::FWindowOptions Options;
		Options.Title = "VeroScript platform test";
		Options.Width = 96;
		Options.Height = 64;
		Options.bVisible = false;
		auto Window = Platform->CreateWindow(Options, Error);
		if (!Window)
		{
			std::cerr << Error << '\n';
			return 1;
		}
		Platform::FWindowMetrics Metrics;
		Check(Window->GetMetrics(Metrics, Error) && Metrics.Width == 96 && Metrics.Height == 64, "window metrics",
			  Error);
		Check(std::isfinite(Metrics.DisplayScale) && Metrics.DisplayScale > 0, "positive UI display scale");
		if (bHiDpi)
		{
			Check(std::abs(Metrics.DisplayScale - 2) < 0.01 && std::abs(Metrics.ScaleX - 1) < 0.01 &&
					  std::abs(Metrics.ScaleY - 1) < 0.01,
				  "200% UI scaling remains distinct from pixel density");
		}
		Check(!Window->SetSize(std::numeric_limits<std::int64_t>::max(), 1, Error), "checked size narrowing");
		bool bWrongThreadAccepted = true;
		std::thread Worker(
			[&]
			{
				std::string Local;
				bWrongThreadAccepted = Window->Close(Local);
			});
		Worker.join();
		Check(!bWrongThreadAccepted && Window->IsOpen(), "wrong-thread close preserves window");
		Platform::FEvent Event;
		bool bAvailable = false;
		for (unsigned Index = 0; Index < 100; ++Index)
		{
			Check(Platform->PollEvent(Event, bAvailable, Error), "initial event drain", Error);
			if (!bAvailable)
			{
				break;
			}
		}
		int Count = 0;
		SDL_Window** NativeWindows = SDL_GetWindows(&Count);
		Check(Count == 1 && NativeWindows, "single native runtime window");
		const auto NativeId = NativeWindows && Count ? SDL_GetWindowID(NativeWindows[0]) : 0;
		SDL_free(NativeWindows);
		for (auto NativeType : {SDL_EVENT_WINDOW_MOUSE_ENTER, SDL_EVENT_WINDOW_MOUSE_LEAVE})
		{
			SDL_Event Boundary{};
			Boundary.type = NativeType;
			Boundary.window.windowID = NativeId;
			Check(SDL_PushEvent(&Boundary), "inject mouse boundary event");
			bool bSawBoundary = false;
			const auto Expected = NativeType == SDL_EVENT_WINDOW_MOUSE_ENTER ? Platform::EEventType::MouseEntered
																			 : Platform::EEventType::MouseLeft;
			for (unsigned Index = 0; Index < 100; ++Index)
			{
				Check(Platform->PollEvent(Event, bAvailable, Error), "read mouse boundary", Error);
				if (bAvailable && Event.Type == Expected)
				{
					bSawBoundary = Event.WindowId == Window->GetId() &&
								   Event.DeviceKind == Platform::EInputDeviceKind::Mouse && Event.DeviceId == 0;
					break;
				}
			}
			Check(bSawBoundary, "native mouse boundary translation");
		}
		SDL_Event Native{};
		Native.type = SDL_EVENT_TEXT_EDITING;
		Native.edit.windowID = NativeId;
		Native.edit.text = "UTF-8 \xe6\x96\x87\xe5\xad\x97";
		Native.edit.start = 1;
		Native.edit.length = 2;
		Check(SDL_PushEvent(&Native), "inject IME event");
		bool bSawEditing = false;
		for (unsigned Index = 0; Index < 100; ++Index)
		{
			Check(Platform->PollEvent(Event, bAvailable, Error), "read IME", Error);
			if (bAvailable && Event.Type == Platform::EEventType::TextEditing)
			{
				bSawEditing = Event.WindowId == Window->GetId() && Event.SelectionStart == 1 &&
							  Event.SelectionLength == 2 && Event.Text == Native.edit.text;
				break;
			}
		}
		Check(bSawEditing, "owned UTF-8 text and character selection");
		Native = {};
		Native.type = SDL_EVENT_KEY_DOWN;
		Native.key.windowID = NativeId;
		Native.key.key = SDLK_A;
		Native.key.scancode = SDL_SCANCODE_A;
		Native.key.mod = SDL_KMOD_LSHIFT | SDL_KMOD_RCTRL;
		Native.key.repeat = true;
		Check(SDL_PushEvent(&Native), "inject key event");
		bool bSawKey = false;
		for (unsigned Index = 0; Index < 100; ++Index)
		{
			Check(Platform->PollEvent(Event, bAvailable, Error), "read key", Error);
			if (bAvailable && Event.Type == Platform::EEventType::KeyDown)
			{
				bSawKey = Event.Key == Platform::EKey::A && Event.ScanCode == 4 && Event.bRepeat &&
						  Event.Modifiers == (static_cast<unsigned>(Platform::EModifier::Shift) |
											  static_cast<unsigned>(Platform::EModifier::Control));
				break;
			}
		}
		Check(bSawKey, "backend-independent key and modifier mapping");
		Native.key.key = 'A';
		Native.common.timestamp = 0;
		Check(SDL_PushEvent(&Native), "inject uppercase key event");
		bSawKey = false;
		for (unsigned Index = 0; Index < 100; ++Index)
		{
			Check(Platform->PollEvent(Event, bAvailable, Error), "read uppercase key", Error);
			if (bAvailable && Event.Type == Platform::EEventType::KeyDown)
			{
				bSawKey = Event.Key == Platform::EKey::A;
				break;
			}
		}
		Check(bSawKey, "uppercase native hint preserves logical key identity");

		// PLAT-01: Typed clipboard (UTF-8 text, PNG bytes, file paths)
		if (Capabilities.bClipboardPng)
		{
			const std::vector<std::uint8_t> FakePng{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 0};
			Check(Platform->SetClipboardPng(FakePng, Error), "PLAT-01 set PNG clipboard", Error);
			bool bHasPng = false;
			Check(Platform->HasClipboardFormat(Platform::EClipboardFormat::PngImage, bHasPng, Error) && bHasPng,
				  "PLAT-01 has PNG clipboard format", Error);
			std::vector<std::uint8_t> ReadPng;
			Check(Platform->GetClipboardPng(ReadPng, Error) && ReadPng == FakePng,
				  "PLAT-01 round-trip PNG clipboard bytes", Error);
			Check(!Platform->SetClipboardPng({1, 2, 3, 4}, Error), "PLAT-01 reject non-PNG signature");
		}
		if (Capabilities.bClipboardFiles)
		{
			const std::vector<std::string> TestPaths{"C:\\veroscript_test_a.txt", "C:\\veroscript_test_b.txt"};
			Check(Platform->SetClipboardFiles(TestPaths, Error), "PLAT-01 set file list clipboard", Error);
			bool bHasFiles = false;
			Check(Platform->HasClipboardFormat(Platform::EClipboardFormat::FilePaths, bHasFiles, Error) && bHasFiles,
				  "PLAT-01 has file list clipboard format", Error);
			std::vector<std::string> ReadPaths;
			Check(Platform->GetClipboardFiles(ReadPaths, Error) && ReadPaths == TestPaths,
				  "PLAT-01 round-trip file list clipboard", Error);
			Check(!Platform->SetClipboardFiles({}, Error), "PLAT-01 reject empty file list");
		}

		// PLAT-02: Window state & DPI scaling
		{
			Platform::EWindowState State = Platform::EWindowState::Fullscreen;
			Check(Window->GetWindowState(State, Error) && State == Platform::EWindowState::Normal,
				  "PLAT-02 initial normal window state", Error);
			double Scale = 0.0;
			Check(Window->GetDisplayScale(Scale, Error) && std::isfinite(Scale) && Scale > 0.0,
				  "PLAT-02 per-window display scale query", Error);
			for (auto NativeType : {SDL_EVENT_WINDOW_MAXIMIZED, SDL_EVENT_WINDOW_ENTER_FULLSCREEN,
									SDL_EVENT_WINDOW_LEAVE_FULLSCREEN})
			{
				SDL_Event StateNative{};
				StateNative.type = NativeType;
				StateNative.window.windowID = NativeId;
				Check(SDL_PushEvent(&StateNative), "PLAT-02 inject window state event");
				const auto ExpectedType = NativeType == SDL_EVENT_WINDOW_MAXIMIZED
					? Platform::EEventType::Maximized
					: NativeType == SDL_EVENT_WINDOW_ENTER_FULLSCREEN ? Platform::EEventType::EnterFullscreen
																	  : Platform::EEventType::LeaveFullscreen;
				bool bSawState = false;
				for (unsigned Index = 0; Index < 100; ++Index)
				{
					Check(Platform->PollEvent(Event, bAvailable, Error), "PLAT-02 poll window state", Error);
					if (bAvailable && Event.Type == ExpectedType && Event.WindowId == Window->GetId())
					{
						bSawState = true;
						break;
					}
				}
				Check(bSawState, "PLAT-02 window state event translation");
			}
		}

		// PLAT-04: System theme & accessibility preferences
		{
			Platform::ESystemTheme Theme = Platform::ESystemTheme::Unknown;
			Check(Platform->GetSystemTheme(Theme, Error), "PLAT-04 query system theme", Error);
			SDL_Event ThemeNative{};
			ThemeNative.type = SDL_EVENT_SYSTEM_THEME_CHANGED;
			Check(SDL_PushEvent(&ThemeNative), "PLAT-04 inject system theme changed event");
			bool bSawTheme = false;
			for (unsigned Index = 0; Index < 100; ++Index)
			{
				Check(Platform->PollEvent(Event, bAvailable, Error), "PLAT-04 poll theme changed", Error);
				if (bAvailable && Event.Type == Platform::EEventType::ThemeChanged && Event.WindowId == 0)
				{
					bSawTheme = true;
					break;
				}
			}
			Check(bSawTheme, "PLAT-04 system theme changed event translation");
			if (Capabilities.bAccessibilityPreferences)
			{
				Platform::FAccessibilityPreferences Prefs;
				Check(Platform->GetAccessibilityPreferences(Prefs, Error), "PLAT-04 query accessibility preferences",
					  Error);
			}
		}

		// PLAT-06: Local file open/reveal validation
		{
			Check(!Platform->OpenLocalFile("", Error), "PLAT-06 reject empty open path");
			Check(!Platform->OpenLocalFile("Z:/nonexistent_veroscript_061_file.txt", Error),
				  "PLAT-06 reject nonexistent open path");
			Check(!Platform->RevealLocalFile("", Error), "PLAT-06 reject empty reveal path");
			Check(!Platform->RevealLocalFile("Z:/nonexistent_veroscript_061_file.txt", Error),
				  "PLAT-06 reject nonexistent reveal path");
		}

		// PLAT-07: Print-existing-file capability & unsupported contract on non-Cocoa
		{
			std::vector<std::string> PrintFormats;
			Check(Platform->GetSupportedPrintFormats(PrintFormats, Error), "PLAT-07 query print formats", Error);
			if (!Capabilities.bPrintFile)
			{
				Platform::FPrintResult PrintResult;
				Platform::FPrintOptions PrintOpts;
				Check(!Platform->PrintFile("sample.pdf", PrintOpts, PrintResult, Error) &&
						  PrintResult.Status == Platform::EPrintStatus::Unavailable,
					  "PLAT-07 report unavailable when print provider absent");
			}
		}

		// PLAT-08: Win64 SDL_tray lifecycle
		if (Capabilities.bSystemTray)
		{
			Platform::FTrayOptions TrayOpts;
			TrayOpts.Tooltip = "VeroScript Tray Test";
			TrayOpts.IconWidth = 2;
			TrayOpts.IconHeight = 2;
			TrayOpts.IconRgba.assign(16, 255);
			TrayOpts.MenuItems = {
				{"open", "Open", true, false, false, false, {}},
				{"", "", true, false, false, true, {}},
				{"check", "Enabled", true, true, true, false, {}},
				{"sub", "More", true, false, false, false, {{"quit", "Quit", true, false, false, false, {}}}}};
			auto Tray = Platform->CreateTrayIcon(TrayOpts, Error);
			Check(static_cast<bool>(Tray) && Tray->IsOpen() && Tray->GetId() != 0, "PLAT-08 create SDL tray icon",
				  Error);
			if (Tray)
			{
				Check(Tray->SetTooltip("Updated Tooltip", Error), "PLAT-08 update tray tooltip", Error);
				Check(Tray->SetIcon(1, 1, {0, 255, 0, 255}, Error), "PLAT-08 update tray icon", Error);
				Check(Tray->SetMenu({{"only", "Only Item"}}, Error), "PLAT-08 update tray menu", Error);
				Platform::FTrayActivation TrayAct;
				bool bTrayAvail = true;
				Check(Platform->PollTrayActivation(TrayAct, bTrayAvail, Error) && !bTrayAvail,
					  "PLAT-08 poll empty tray activation", Error);
				Check(Tray->Close(Error) && Tray->Close(Error) && !Tray->IsOpen(), "PLAT-08 idempotent tray close",
					  Error);
				Check(!Tray->SetTooltip("After Close", Error), "PLAT-08 reject post-close tray mutation");
			}
		}

		// PLAT-09: Win64 native system menu bar lifecycle
		if (Capabilities.bNativeMenuBar)
		{
			std::vector<Platform::FMenuItem> MenuBar = {
				{"file", "File", "", true, false, false, false,
				 {{"new", "New", "Ctrl+N", true, false, false, false, {}},
				  {"", "", "", true, false, false, true, {}},
				  {"toggle", "Word Wrap", "", true, true, true, false, {}},
				  {"disabled", "Disabled", "", false, false, false, false, {}}}}};
			Check(Window->SetMenuBar(MenuBar, Error), "PLAT-09 attach Win32 native menu bar", Error);
			Platform::FMenuActivation MenuAct;
			bool bMenuAvail = true;
			Check(Platform->PollMenuActivation(MenuAct, bMenuAvail, Error) && !bMenuAvail,
				  "PLAT-09 poll empty menu activation", Error);
			Check(Window->ClearMenuBar(Error), "PLAT-09 clear Win32 native menu bar", Error);
		}

		// PLAT-10: Win64 desktop notifications lifecycle
		if (Capabilities.bNotifications)
		{
			Platform::FNotificationOptions BadNotify;
			std::uint64_t NotifyId = 99;
			Check(!Platform->ShowNotification(BadNotify, NotifyId, Error) && NotifyId == 0,
				  "PLAT-10 reject empty notification title");
			Platform::FNotificationOptions Notify;
			Notify.WindowId = Window->GetId();
			Notify.Title = "VeroScript Test";
			Notify.Body = "Notification body";
			Notify.Actions = {{"open", "Open"}};
			if (Platform->ShowNotification(Notify, NotifyId, Error))
			{
				Check(NotifyId != 0, "PLAT-10 valid notification ID returned", Error);
				Check(Platform->DismissNotification(NotifyId, Error), "PLAT-10 dismiss Win32 notification", Error);
			}
			else
			{
				Check(NotifyId == 0 && Error.find("platform.notification_unavailable:") == 0,
					  "PLAT-10 clean unavailable error when Windows Shell tray is absent", Error);
			}
			Platform::FNotificationActivation NotifyAct;
			bool bNotifyAvail = true;
			Check(Platform->PollNotificationActivation(NotifyAct, bNotifyAvail, Error) && !bNotifyAvail,
				  "PLAT-10 poll empty notification activation", Error);
		}

		// PLAT-11: Win64 OLE DoDragDrop validation
		if (Capabilities.bFileDragOut)
		{
			Platform::FFileDragOutResult DragResult;
			Check(!Platform->StartFileDragOut(Window->GetId(), {},
											  static_cast<std::uint32_t>(Platform::EFileDragEffect::Copy), DragResult,
											  Error),
				  "PLAT-11 reject empty drag-out paths");
			Check(!Platform->StartFileDragOut(Window->GetId(), {"Z:/nonexistent_veroscript_drag.txt"},
											  static_cast<std::uint32_t>(Platform::EFileDragEffect::Copy), DragResult,
											  Error),
				  "PLAT-11 reject nonexistent drag-out file");
			Check(!Platform->StartFileDragOut(Window->GetId(), {"Z:/nonexistent_veroscript_drag.txt"}, 0, DragResult,
											  Error),
				  "PLAT-11 reject zero allowed drag effects");
		}

		// PLAT-12: Native trackpad pinch gesture translation
		{
			SDL_Event PinchBegin{};
			PinchBegin.type = SDL_EVENT_PINCH_BEGIN;
			PinchBegin.pinch.windowID = NativeId;
			PinchBegin.pinch.scale = 1.0f;
			SDL_Event PinchUpdate{};
			PinchUpdate.type = SDL_EVENT_PINCH_UPDATE;
			PinchUpdate.pinch.windowID = NativeId;
			PinchUpdate.pinch.scale = 1.35f;
			SDL_Event PinchEnd{};
			PinchEnd.type = SDL_EVENT_PINCH_END;
			PinchEnd.pinch.windowID = NativeId;
			PinchEnd.pinch.scale = 1.0f;
			Check(SDL_PushEvent(&PinchBegin) && SDL_PushEvent(&PinchUpdate) && SDL_PushEvent(&PinchEnd),
				  "PLAT-12 inject pinch gesture sequence");
			int PinchSeen = 0;
			for (unsigned Index = 0; Index < 100 && PinchSeen < 3; ++Index)
			{
				Check(Platform->PollEvent(Event, bAvailable, Error), "PLAT-12 poll pinch gesture", Error);
				if (bAvailable && Event.Type == Platform::EEventType::PinchGesture &&
					Event.WindowId == Window->GetId())
				{
					if (PinchSeen == 0 && Event.GesturePhase == Platform::EGesturePhase::Begin)
					{
						++PinchSeen;
					}
					else if (PinchSeen == 1 && Event.GesturePhase == Platform::EGesturePhase::Update &&
							 std::abs(Event.GestureScale - 1.35) < 0.01)
					{
						++PinchSeen;
					}
					else if (PinchSeen == 2 && Event.GesturePhase == Platform::EGesturePhase::End)
					{
						++PinchSeen;
					}
				}
			}
			Check(PinchSeen == 3, "PLAT-12 pinch begin/update/end sequence translated");
		}
		#if !VS_TEST_GPU
		Check(!Sdl3::CreateGraphics({}, Error) && Error.find("graphics.unsupported:") == 0,
			  "disabled GPU reports unsupported");
		#endif
		Sdl3::FPlatformOptions ExternalOptions;
		ExternalOptions.PumpMode = Platform::EEventPumpMode::External;
		auto External = Sdl3::CreatePlatform(ExternalOptions, Error);
		Check(External && !External->GetCapabilities().bOwnsEventPump, "external pump shares runtime");
		Platform::FEvent Injected;
		Injected.Type = Platform::EEventType::PointerMove;
		Injected.WindowId = Window->GetId();
		Injected.X = 12.5;
		Check(External->SubmitEvent(Injected, Error) && External->PollEvent(Event, bAvailable, Error) && bAvailable &&
				  Event.X == 12.5,
			  "external normalized input", Error);
		Check(!External->WaitEvent(10, Event, bAvailable, Error), "external host owns waiting");
		auto Retired = Platform->CreateWindow(Options, Error);
		std::thread Destroyer(
			[Retired = std::move(Retired)]() mutable
			{
				Retired.reset();
			});
		Destroyer.join();
		Check(Platform->CollectRetired(Error), "owner-thread deferred destruction", Error);
		Check(External->SubmitEvent(Injected, Error), "queue input before close", Error);
		Check(Window->Close(Error) && Window->Close(Error) && !Window->IsOpen(), "idempotent close", Error);
		Check(External->PollEvent(Event, bAvailable, Error) && !bAvailable, "discard queued input for closed window",
			  Error);
		Check(!External->SubmitEvent(Injected, Error), "closed window input rejected");
		Check(!Window->GetMetrics(Metrics, Error), "closed handle rejected");
		External.reset();
		Window.reset();
		std::thread LastService(
			[Platform = std::move(Platform)]() mutable
			{
				Platform.reset();
			});
		LastService.join();
		Check(Sdl3::CollectRetired(Error), "final retirement drain", Error);
		Check(SDL_WasInit(SDL_INIT_VIDEO | SDL_INIT_EVENTS) == 0, "owned subsystem references released");
		return Failures ? 1 : 0;
	}

	#if VS_TEST_GPU
	int GpuTests()
	{
		std::string Error;
		auto Service = Sdl3::CreateGraphics({}, Error);
		if (!Service)
		{
			std::cerr << Error << '\n';
			return 1;
		}
		auto Device = Service->CreateDevice({}, Error);
		if (!Device)
		{
			std::cout << "GPU unavailable: " << Error << '\n';
			return 77;
		}
		std::cout << "GPU driver: " << Device->GetDriver() << '\n';
		Check(Device->GetCapabilities().bGuiBasic && Device->GetCapabilities().bGuiTransform &&
				  Device->GetCapabilities().bClipMasks && Device->GetCapabilities().bFilters,
			  "honest capabilities");
		Graphics::FTextureOptions Options;
		Options.Width = 17;
		Options.Height = 9;
		auto Texture = Device->CreateTexture(Options, Error);
		if (!Texture)
		{
			std::cerr << Error << '\n';
			return 1;
		}
		Check(Device->ClearTexture(Texture, {1, 0.25f, 0, 1}, Error), "offscreen clear", Error);
		std::vector<std::uint8_t> Pixels;
		Check(Device->ReadTexture(Texture, Pixels, Error) && Pixels.size() == 17 * 9 * 4, "odd-width GPU readback",
			  Error);
		for (std::size_t Index = 0; Index + 3 < Pixels.size(); Index += 4)
		{
			if (Pixels[Index] != 255 || std::abs(static_cast<int>(Pixels[Index + 1]) - 64) > 1 ||
				Pixels[Index + 2] != 0 || Pixels[Index + 3] != 255)
			{
				Check(false, "actual GPU pixel values");
				break;
			}
		}
		Graphics::FTextureOptions SrgbOptions;
		SrgbOptions.Format = Graphics::ETextureFormat::Rgba8Srgb;
		auto Srgb = Device->CreateTexture(SrgbOptions, Error);
		std::vector<std::uint8_t> Encoded;
		Check(Srgb && Device->ClearTexture(Srgb, {0.25f, 0.5f, 0.75f, 0.5f}, Error) &&
				  Device->ReadTexture(Srgb, Encoded, Error) && Encoded.size() == 4 &&
				  std::abs(static_cast<int>(Encoded[0]) - 137) <= 1 &&
				  std::abs(static_cast<int>(Encoded[1]) - 188) <= 1 &&
				  std::abs(static_cast<int>(Encoded[2]) - 225) <= 1 &&
				  std::abs(static_cast<int>(Encoded[3]) - 128) <= 1,
			  "sRGB clear storage and unpremultiplied alpha", Error);
		if (Srgb)
		{
			Check(Srgb->Close(Error), "sRGB close", Error);
		}
		Check(!Device->Close(Error), "device protects live textures");
		auto Other = Service->CreateDevice({}, Error);
		Check(Other && !Other->ClearTexture(Texture, {}, Error), "cross-device resource rejected");
		if (Other)
		{
			Check(Other->Close(Error), "close secondary device", Error);
		}
		Sdl3::FPlatformOptions PlatformOptions;
		auto Platform = Sdl3::CreatePlatform(PlatformOptions, Error);
		Check(static_cast<bool>(Platform), "platform after offscreen GPU initialization", Error);
		if (Platform)
		{
			Platform::FWindowOptions WindowOptions;
			WindowOptions.Width = 96;
			WindowOptions.Height = 64;
			WindowOptions.GraphicsApi = Device->GetDriver();
			auto Window = Platform->CreateWindow(WindowOptions, Error);
			Check(static_cast<bool>(Window), "present window", Error);
			if (Window)
			{
				auto Surface = Device->CreateSurface(Window, Error);
				Check(static_cast<bool>(Surface), "compatible surface", Error);
				if (Surface)
				{
					Check(!Window->Close(Error), "surface retains window claim");
					bool bPresented = false, bSawFrame = false;
					for (int Frame = 0; Frame < 10; ++Frame)
					{
						Check(Device->Present(Surface, {0.1f, 0.2f, 0.4f, 1}, bPresented, Error),
							  "window GPU submission", Error);
						bSawFrame = bSawFrame || bPresented;
						SDL_Delay(2);
					}
					Check(bSawFrame, "at least one swapchain frame submitted");
					Check(Surface->Close(Error), "release swapchain", Error);
				}
				Check(Window->Close(Error), "close unclaimed window", Error);
			}
			for (const bool bForeignRetirement : {false, true})
			{
				const auto Driver = Device->GetDriver();
				const SDL_WindowFlags Flags = Driver == "opengl" || Driver == "opengles" ? SDL_WINDOW_OPENGL : 0;
				auto* Native = SDL_CreateWindow("host GPU lifetime", 96, 64, Flags);
				Check(Native != nullptr, "create borrowed GPU window", SDL_GetError());
				if (!Native)
				{
					continue;
				}
				Platform::FBorrowedWindowOptions Borrowed{"sdl3.window", reinterpret_cast<std::uintptr_t>(Native),
														  std::make_shared<int>(1)};
				auto Hosted = Platform->AttachWindow(Borrowed, Error);
				auto Surface = Hosted ? Device->CreateSurface(Hosted, Error) : nullptr;
				Check(static_cast<bool>(Surface), "claim borrowed GPU window", Error);
				if (Surface)
				{
					bool bPresented = false;
					Check(Device->Present(Surface, {}, bPresented, Error), "present borrowed GPU window", Error);
					if (bForeignRetirement)
					{
						std::thread Worker(
							[Surface = std::move(Surface)]() mutable
							{
								Surface.reset();
							});
						Worker.join();
					}
				}
				SDL_DestroyWindow(Native);
				Check(Hosted && !Hosted->IsOpen(), "native destruction invalidates borrowed GPU window");
				if (Surface)
				{
					bool bPresented = true;
					Check(!Surface->IsOpen() && !Device->Present(Surface, {}, bPresented, Error) && !bPresented &&
							  Surface->Close(Error) && Surface->Close(Error),
						  "invalidated surface cleanup", Error);
				}
				Check(Hosted && Hosted->Close(Error) && Platform->CollectRetired(Error),
					  "destroyed borrowed window claim retirement", Error);
			}
		}
		Check(Texture->Close(Error) && Texture->Close(Error), "texture close", Error);
		const auto Saved = Pixels;
		Check(!Device->ReadTexture(Texture, Pixels, Error) && Pixels == Saved, "readback failure preserves output");
		Check(Device->WaitIdle(Error) && Device->Close(Error), "GPU completion and close", Error);
		return Failures ? 1 : 0;
	}
	#endif
}

int main(int Count, char** Args)
{
	#if VS_TEST_GPU
	if (Count > 1 && std::string(Args[1]) == "gpu")
	{
		return GpuTests();
	}
	#endif
	return PlatformTests(Count > 1 && std::string(Args[1]) == "hidpi");
}
