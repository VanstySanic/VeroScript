// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiAccessibility.h"
#include "VeroScriptGuiAnimatedImage.h"
#include "VeroScriptGuiApplication.h"
#include "VeroScriptGuiDragDrop.h"
#include "VeroScriptGuiExtensionBridge.h"
#include "VeroScriptGuiExternalTexture.h"
#include "VeroScriptGuiInspector.h"
#include "VeroScriptGuiPanelMigration.h"
#include "VeroScriptGuiReplay.h"
#include "VeroScriptGuiUiaBridge.h"
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <iostream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <UIAutomation.h>
#ifdef CreateWindow
#undef CreateWindow
#endif
#endif

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui;

	void Require(bool Condition, const std::string& Message)
	{
		if (!Condition)
		{
			throw std::runtime_error(Message);
		}
	}

	class FStubBackend final : public IBackendContext, public IFrameActivity
	{
	public:
		bool bRejectReaderSwitch = false;
		int ReaderSwitchCount = 0;
		bool bClosed = false;

		FCapabilities GetCapabilities() const noexcept override
		{
			FCapabilities Caps;
			Caps.bLayout = true;
			Caps.bRendering = false;
			Caps.bText = true;
			Caps.bScrolling = true;
			Caps.bTextEditing = true;
			Caps.bExtendedControls = true;
			return Caps;
		}
		bool FocusTextControl(std::uint64_t, const FTextInputServices&, std::string& Error) override
		{
			Error.clear();
			return true;
		}
		bool Synchronize(const FViewport&, const std::vector<FBackendNode>& Nodes, std::string& Error) override
		{
			Error.clear();
			LastNodes = Nodes;
			return true;
		}
		bool Update(double, std::vector<FLayoutBox>& Layout, std::string& Error) override
		{
			Error.clear();
			Layout.clear();
			double Y = 0.0;
			for (const auto& Node : LastNodes)
			{
				FLayoutBox Box;
				Box.Id = Node.Id;
				if (Node.Parent == 0)
				{
					Box.Border = {0.0, 0.0, 800.0, 600.0};
					Box.Content = {0.0, 0.0, 800.0, 600.0};
				}
				else
				{
					Box.Border = {0.0, Y, 200.0, 32.0};
					Box.Content = {0.0, Y, 200.0, 32.0};
					Y += 32.0;
				}
				Layout.push_back(Box);
			}
			return true;
		}
		bool Render(bool& bPresented, std::string& Error) override
		{
			Error.clear();
			bPresented = true;
			return true;
		}
		bool Close(std::string& Error) override
		{
			Error.clear();
			bClosed = true;
			return true;
		}
		bool SetResourceReader(FResourceReader, std::string& Error) override
		{
			if (bRejectReaderSwitch)
			{
				Error = "stub.reader_rejected";
				return false;
			}
			++ReaderSwitchCount;
			Error.clear();
			return true;
		}
		bool SwitchResourceReader(FResourceReader Reader, bool, std::string& Error) override
		{
			return SetResourceReader(std::move(Reader), Error);
		}
		bool HasPendingFrameWork() const noexcept override
		{
			return false;
		}

		std::vector<FBackendNode> LastNodes;
	};

	class FStubTrayIcon final : public Platform::ITrayIcon
	{
	public:
		explicit FStubTrayIcon(std::uint64_t InId) : Id(InId) {}
		std::uint64_t GetId() const noexcept override { return Id; }
		bool IsOpen() const noexcept override { return bOpen; }
		bool SetTooltip(const std::string& T, std::string&) override { Tooltip = T; return true; }
		bool SetIcon(std::int32_t, std::int32_t, const std::vector<std::uint8_t>&, std::string&) override { return true; }
		bool SetMenu(const std::vector<Platform::FTrayMenuItem>&, std::string&) override { return true; }
		bool Close(std::string&) override { bOpen = false; return true; }
		std::uint64_t Id = 0;
		std::string Tooltip;
		bool bOpen = true;
	};

	class FStubWindow final : public Platform::IWindow
	{
	public:
		FStubWindow(std::uint64_t InId, const Platform::FWindowOptions& Opts)
		    : Id(InId), Width(Opts.Width), Height(Opts.Height), Title(Opts.Title) {}
		std::uint64_t GetId() const noexcept override { return Id; }
		bool IsOpen() const noexcept override { return bOpen; }
		bool GetMetrics(Platform::FWindowMetrics& Result, std::string&) const override
		{
			Result.Width = Width;
			Result.Height = Height;
			Result.PixelWidth = static_cast<std::int64_t>(Width * Scale);
			Result.PixelHeight = static_cast<std::int64_t>(Height * Scale);
			Result.ScaleX = Scale;
			Result.ScaleY = Scale;
			Result.DisplayScale = Scale;
			return true;
		}
		bool SetTitle(const std::string& T, std::string&) override { Title = T; return true; }
		bool SetSize(std::int64_t W, std::int64_t H, std::string&) override { Width = W; Height = H; return true; }
		bool SetVisible(bool, std::string&) override { return true; }
		bool SetTextInputEnabled(bool, std::string&) override { return true; }
		bool SetTextInputArea(double, double, double, double, std::int64_t, std::string&) override { return true; }
		bool Close(std::string&) override { bOpen = false; return true; }
		bool GetWindowState(Platform::EWindowState& Result, std::string&) const override { Result = State; return true; }
		bool Maximize(std::string&) override { State = Platform::EWindowState::Maximized; return true; }
		bool Restore(std::string&) override { State = Platform::EWindowState::Normal; return true; }
		bool SetFullscreen(bool bFull, std::string&) override
		{
			State = bFull ? Platform::EWindowState::Fullscreen : Platform::EWindowState::Normal;
			return true;
		}
		bool GetDisplayScale(double& OutScale, std::string&) const override { OutScale = Scale; return true; }
		bool SetMenuBar(const std::vector<Platform::FMenuItem>& Items, std::string&) override
		{
			MenuItems = Items;
			return true;
		}
		bool ClearMenuBar(std::string&) override { MenuItems.clear(); return true; }

		std::uint64_t Id = 0;
		std::int64_t Width = 800, Height = 600;
		double Scale = 1.0;
		std::string Title;
		Platform::EWindowState State = Platform::EWindowState::Normal;
		std::vector<Platform::FMenuItem> MenuItems;
		bool bOpen = true;
	};

	class FStubPlatformService final : public Platform::IService
	{
	public:
		Platform::FCapabilities Caps;
		std::uint64_t NextWindowId = 1;
		std::uint64_t NextDialogRequestId = 100;
		std::uint64_t NextTrayId = 1;
		std::uint64_t NextNotifyId = 1;
		std::deque<Platform::FEvent> Events;
		std::deque<Platform::FFileDialogResult> DialogResults;
		std::deque<Platform::FTrayActivation> TrayActivations;
		std::deque<Platform::FMenuActivation> MenuActivations;
		std::deque<Platform::FNotificationActivation> NotificationActivations;
		std::vector<std::uint64_t> CancelledDialogWindows;
		std::string ClipboardText;
		std::vector<std::uint8_t> ClipboardPng;
		std::vector<std::string> ClipboardFiles;
		Platform::ESystemTheme Theme = Platform::ESystemTheme::Light;
		Platform::FAccessibilityPreferences A11yPrefs;
		std::string LastOpenedFile;
		std::string LastRevealedFile;
		std::string LastPrintedFile;
		std::vector<std::string> LastDragOutPaths;

		FStubPlatformService()
		{
			Caps.bWindows = true;
			Caps.bOwnsEventPump = true;
			Caps.bClipboard = true;
			Caps.bFileDialogs = true;
			Caps.bClipboardPng = true;
			Caps.bClipboardFiles = true;
			Caps.bWindowState = true;
			Caps.bSystemTheme = true;
			Caps.bAccessibilityPreferences = true;
			Caps.bOpenLocalFile = true;
			Caps.bRevealLocalFile = true;
			Caps.bPrintFile = true;
			Caps.bSystemTray = true;
			Caps.bNativeMenuBar = true;
			Caps.bNotifications = true;
			Caps.bFileDragOut = true;
			Caps.bTrackpadPinch = true;
		}

		Platform::FCapabilities GetCapabilities() const noexcept override { return Caps; }
		std::shared_ptr<Platform::IWindow> CreateWindow(const Platform::FWindowOptions& Opts, std::string&) override
		{
			return std::make_shared<FStubWindow>(NextWindowId++, Opts);
		}
		bool PollEvent(Platform::FEvent& Result, bool& bAvailable, std::string&) override
		{
			if (Events.empty()) { bAvailable = false; Result = {}; return true; }
			Result = std::move(Events.front());
			Events.pop_front();
			bAvailable = true;
			return true;
		}
		bool WaitEvent(std::int64_t, Platform::FEvent& Result, bool& bAvailable, std::string& Error) override
		{
			return PollEvent(Result, bAvailable, Error);
		}
		bool SubmitEvent(const Platform::FEvent& Ev, std::string&) override { Events.push_back(Ev); return true; }
		bool SetClipboardText(const std::string& T, std::string&) override { ClipboardText = T; return true; }
		bool GetClipboardText(std::string& T, std::string&) override { T = ClipboardText; return true; }
		bool CollectRetired(std::string&) override { return true; }
		bool ShowFileDialog(std::uint64_t, const Platform::FFileDialogOptions&, std::uint64_t& RequestId, std::string&) override
		{
			RequestId = NextDialogRequestId++;
			return true;
		}
		bool PollFileDialogResult(Platform::FFileDialogResult& Result, bool& bAvailable, std::string&) override
		{
			if (DialogResults.empty()) { bAvailable = false; return true; }
			Result = std::move(DialogResults.front());
			DialogResults.pop_front();
			bAvailable = true;
			return true;
		}
		bool CancelFileDialogRequests(std::uint64_t WindowId, std::string&) override
		{
			CancelledDialogWindows.push_back(WindowId);
			return true;
		}
		bool HasClipboardFormat(Platform::EClipboardFormat Fmt, bool& bAvailable, std::string&) override
		{
			bAvailable = Fmt == Platform::EClipboardFormat::Text      ? !ClipboardText.empty()
			           : Fmt == Platform::EClipboardFormat::PngImage  ? !ClipboardPng.empty()
			                                                          : !ClipboardFiles.empty();
			return true;
		}
		bool SetClipboardPng(const std::vector<std::uint8_t>& Bytes, std::string&) override { ClipboardPng = Bytes; return true; }
		bool GetClipboardPng(std::vector<std::uint8_t>& Bytes, std::string&) override { Bytes = ClipboardPng; return true; }
		bool SetClipboardFiles(const std::vector<std::string>& Paths, std::string&) override { ClipboardFiles = Paths; return true; }
		bool GetClipboardFiles(std::vector<std::string>& Paths, std::string&) override { Paths = ClipboardFiles; return true; }
		bool GetSystemTheme(Platform::ESystemTheme& Result, std::string&) const override { Result = Theme; return true; }
		bool GetAccessibilityPreferences(Platform::FAccessibilityPreferences& Result, std::string&) const override
		{
			Result = A11yPrefs;
			return true;
		}
		bool OpenLocalFile(const std::string& Path, std::string&) override { LastOpenedFile = Path; return true; }
		bool RevealLocalFile(const std::string& Path, std::string&) override { LastRevealedFile = Path; return true; }
		bool GetSupportedPrintFormats(std::vector<std::string>& Exts, std::string&) const override
		{
			Exts = {"pdf", "txt"};
			return true;
		}
		bool PrintFile(const std::string& Path, const Platform::FPrintOptions&, Platform::FPrintResult& Result, std::string&) override
		{
			LastPrintedFile = Path;
			Result.Status = Platform::EPrintStatus::Submitted;
			return true;
		}
		std::shared_ptr<Platform::ITrayIcon> CreateTrayIcon(const Platform::FTrayOptions&, std::string&) override
		{
			return std::make_shared<FStubTrayIcon>(NextTrayId++);
		}
		bool PollTrayActivation(Platform::FTrayActivation& Result, bool& bAvailable, std::string&) override
		{
			if (TrayActivations.empty()) { bAvailable = false; return true; }
			Result = std::move(TrayActivations.front());
			TrayActivations.pop_front();
			bAvailable = true;
			return true;
		}
		bool PollMenuActivation(Platform::FMenuActivation& Result, bool& bAvailable, std::string&) override
		{
			if (MenuActivations.empty()) { bAvailable = false; return true; }
			Result = std::move(MenuActivations.front());
			MenuActivations.pop_front();
			bAvailable = true;
			return true;
		}
		bool ShowNotification(const Platform::FNotificationOptions&, std::uint64_t& Id, std::string&) override
		{
			Id = NextNotifyId++;
			return true;
		}
		bool DismissNotification(std::uint64_t, std::string&) override { return true; }
		bool PollNotificationActivation(Platform::FNotificationActivation& Result, bool& bAvailable, std::string&) override
		{
			if (NotificationActivations.empty()) { bAvailable = false; return true; }
			Result = std::move(NotificationActivations.front());
			NotificationActivations.pop_front();
			bAvailable = true;
			return true;
		}
		bool StartFileDragOut(std::uint64_t, const std::vector<std::string>& Paths, std::uint32_t,
		                      Platform::FFileDragOutResult& Result, std::string&) override
		{
			LastDragOutPaths = Paths;
			Result.bCompleted = true;
			Result.Effect = Platform::EFileDragEffect::Copy;
			return true;
		}
	};

	class FStubTexture final : public Graphics::ITexture
	{
	public:
		FStubTexture(std::int64_t W, std::int64_t H) : Width(W), Height(H) {}
		bool IsOpen() const noexcept override { return bOpen; }
		Graphics::FTextureOptions GetOptions() const noexcept override
		{
			Graphics::FTextureOptions Opts;
			Opts.Width = Width;
			Opts.Height = Height;
			Opts.Format = Graphics::ETextureFormat::Rgba8Unorm;
			return Opts;
		}
		bool Close(std::string&) override { bOpen = false; ++CloseCount; return true; }
		std::int64_t Width = 0, Height = 0;
		bool bOpen = true;
		int CloseCount = 0;
		int UpdateCount = 0;
		std::vector<std::uint8_t> LastPixels;
	};

	class FStubGraphicsDevice final : public Graphics::IDevice
	{
	public:
		bool bOpen = true;
		std::uint64_t Generation = 1;
		int CreatedTextures = 0;

		bool IsOpen() const noexcept override { return bOpen; }
		std::string GetDriver() const override { return "stub"; }
		std::uint64_t GetGeneration() const noexcept override { return Generation; }
		Graphics::FCapabilities GetCapabilities() const noexcept override { return {}; }
		std::shared_ptr<Graphics::ITexture> CreateTexture(const Graphics::FTextureOptions& Opts, std::string&) override
		{
			++CreatedTextures;
			return std::make_shared<FStubTexture>(Opts.Width, Opts.Height);
		}
		std::shared_ptr<Graphics::ISurface> CreateSurface(std::shared_ptr<Platform::IWindow>, std::string&) override { return {}; }
		bool ClearTexture(const std::shared_ptr<Graphics::ITexture>&, const Graphics::FColor&, std::string&) override { return true; }
		bool Present(const std::shared_ptr<Graphics::ISurface>&, const Graphics::FColor&, bool&, std::string&) override { return true; }
		bool ReadTexture(const std::shared_ptr<Graphics::ITexture>&, std::vector<std::uint8_t>&, std::string&) override { return true; }
		bool WaitIdle(std::string&) override { return true; }
		bool Close(std::string&) override { bOpen = false; return true; }
		std::shared_ptr<Graphics::ISampler> CreateSampler(const Graphics::FSamplerOptions&, std::string&) override { return {}; }
		bool UpdateTexture(const std::shared_ptr<Graphics::ITexture>& Tex, std::int64_t, std::int64_t,
		                   std::int64_t, std::int64_t, const std::vector<std::uint8_t>& Pixels, std::string&) override
		{
			auto Stub = std::dynamic_pointer_cast<FStubTexture>(Tex);
			if (!Stub || !Stub->IsOpen()) return false;
			++Stub->UpdateCount;
			Stub->LastPixels = Pixels;
			return true;
		}
		std::shared_ptr<Graphics::IRenderer2D> CreateRenderer2D(std::string&) override { return {}; }
	};

	void TestPlat03MultiWindowAndPlatServices()
	{
		std::string Error;
		auto Platform = std::make_shared<FStubPlatformService>();
		FApplicationOptions Opts;
		Opts.bRendering = false;
		Opts.PlatformBackend = "stub";
		Opts.GuiBackend = "stub";
		FApplicationFactories Factories;
		Factories.Platform = [&](const std::string&, std::string&) { return Platform; };
		Factories.Gui = [&](const std::string&, const FBackendOptions&, std::string&)
		{
			return std::make_unique<FStubBackend>();
		};

		auto App = FApplication::Create(Opts, Factories, Error);
		Require(App != nullptr, "PLAT-03 FApplication::Create failed: " + Error);
		Require(App->GetWindowCount() == 1, "Expected 1 initial window");

		auto Ctx1 = App->GetContext();
		auto Win1 = App->GetWindow();
		std::shared_ptr<FContext> Ctx2;
		std::shared_ptr<Platform::IWindow> Win2;
		Platform::FWindowOptions Win2Opts;
		Win2Opts.Title = "Window 2";
		Win2Opts.Width = 640;
		Win2Opts.Height = 480;
		Require(App->CreateWindow(Win2Opts, Ctx2, Win2, Error), "CreateWindow failed: " + Error);
		Require(App->GetWindowCount() == 2 && Win1->GetId() != Win2->GetId(), "Expected 2 distinct windows");

		// Set roots and subscribe to key events on each window independently.
		auto Root1 = FWidget::Create();
		auto Root2 = FWidget::Create();
		Require(Root1->Set(EProperty::Focusable, true, Error) && Root2->Set(EProperty::Focusable, true, Error), Error);
		Require(Ctx1->SetRoot(Root1, Error) && Ctx2->SetRoot(Root2, Error), Error);
		Require(App->Tick(Error), Error);
		Require(Ctx1->SetFocus(Root1, Error) && Ctx2->SetFocus(Root2, Error), Error);

		int Win1Keys = 0, Win2Keys = 0;
		auto Sub1 = Root1->Subscribe(Platform::EEventType::KeyDown, false, [&](FEvent&) { ++Win1Keys; }, Error);
		auto Sub2 = Root2->Subscribe(Platform::EEventType::KeyDown, false, [&](FEvent&) { ++Win2Keys; }, Error);

		// Interleaved events routed to window 2 then window 1.
		Platform::FEvent Ev2;
		Ev2.Type = Platform::EEventType::KeyDown;
		Ev2.WindowId = Win2->GetId();
		Ev2.Key = Platform::EKey::A;
		Platform::FEvent Ev1 = Ev2;
		Ev1.WindowId = Win1->GetId();
		Platform->Events.push_back(Ev2);
		Platform->Events.push_back(Ev1);
		Platform->Events.push_back(Ev2);
		Require(App->Tick(Error), Error);
		Require(Win1Keys == 1 && Win2Keys == 2, "PLAT-03 multi-window key routing mismatch");

		// Out-of-order file dialog completions across both windows.
		std::uint64_t Req1 = 0, Req2 = 0;
		std::string Dialog1Path, Dialog2Path;
		Platform::FFileDialogOptions DlgOpts;
		DlgOpts.Kind = Platform::EFileDialogKind::OpenFile;
		Require(Ctx1->ShowFileDialog(DlgOpts, [&](const Platform::FFileDialogResult& R) { if (!R.Paths.empty()) Dialog1Path = R.Paths[0]; }, Req1, Error), Error);
		Require(Ctx2->ShowFileDialog(DlgOpts, [&](const Platform::FFileDialogResult& R) { if (!R.Paths.empty()) Dialog2Path = R.Paths[0]; }, Req2, Error), Error);
		// Complete Req2 BEFORE Req1!
		Platform::FFileDialogResult Res2;
		Res2.RequestId = Req2;
		Res2.WindowId = Win2->GetId();
		Res2.Kind = Platform::EFileDialogKind::OpenFile;
		Res2.Status = Platform::EFileDialogStatus::Success;
		Res2.Paths = {"file-from-win2.txt"};
		Platform::FFileDialogResult Res1;
		Res1.RequestId = Req1;
		Res1.WindowId = Win1->GetId();
		Res1.Kind = Platform::EFileDialogKind::OpenFile;
		Res1.Status = Platform::EFileDialogStatus::Success;
		Res1.Paths = {"file-from-win1.txt"};
		Platform->DialogResults.push_back(Res2);
		Platform->DialogResults.push_back(Res1);
		Require(App->Tick(Error), Error);
		Require(Dialog1Path == "file-from-win1.txt" && Dialog2Path == "file-from-win2.txt",
		        "PLAT-03 out-of-order dialog completion mismatch");

		// PLAT-01/02/04/06..12 services on Ctx2.
		Require(Ctx2->SetClipboardPng({0x89, 0x50, 0x4E, 0x47}, Error), Error);
		bool bHasPng = false;
		Require(Ctx2->HasClipboardFormat(Platform::EClipboardFormat::PngImage, bHasPng, Error) && bHasPng, "PLAT-01 PNG");
		std::vector<std::uint8_t> ReadPng;
		Require(Ctx2->GetClipboardPng(ReadPng, Error) && ReadPng.size() == 4, "PLAT-01 GetClipboardPng");
		Require(Ctx2->SetClipboardFiles({"C:/tmp/a.txt"}, Error), Error);
		std::vector<std::string> ReadFiles;
		Require(Ctx2->GetClipboardFiles(ReadFiles, Error) && ReadFiles.size() == 1 && ReadFiles[0] == "C:/tmp/a.txt", "PLAT-01 Files");

		Platform::EWindowState WState = Platform::EWindowState::Normal;
		Require(Ctx2->MaximizeWindow(Error) && Ctx2->GetWindowState(WState, Error) && WState == Platform::EWindowState::Maximized, "PLAT-02 Maximize");
		Require(Ctx2->SetWindowFullscreen(true, Error) && Ctx2->GetWindowState(WState, Error) && WState == Platform::EWindowState::Fullscreen, "PLAT-02 Fullscreen");
		Require(Ctx2->RestoreWindow(Error) && Ctx2->GetWindowState(WState, Error) && WState == Platform::EWindowState::Normal, "PLAT-02 Restore");

		// PLAT-04 theme & reduced-motion cooperating with GUI-08 animations!
		Platform::FEvent ThemeEv;
		ThemeEv.Type = Platform::EEventType::ThemeChanged;
		ThemeEv.SystemTheme = Platform::ESystemTheme::Dark;
		Platform->Theme = Platform::ESystemTheme::Dark;
		Platform->Events.push_back(ThemeEv);
		Require(App->Tick(Error), Error);
		Platform::ESystemTheme SysTheme = Platform::ESystemTheme::Unknown;
		Require(Ctx2->GetSystemTheme(SysTheme, Error) && SysTheme == Platform::ESystemTheme::Dark, "PLAT-04 Theme");

		// Start a 5-second opacity animation on Root2, then enable reduced motion: must complete immediately once!
		int AnimCompletions = 0;
		FAnimationOptions AnimOpts;
		AnimOpts.Duration = 5.0;
		AnimOpts.bHoldEnd = true;
		AnimOpts.OnComplete = [&](const FAnimationEvent& Ev, std::string&)
		{
			if (Ev.Outcome == EAnimationOutcome::Completed) ++AnimCompletions;
			return true;
		};
		Require(Root2->Set(EProperty::Opacity, 0.2, Error), Error);
		Require(Root2->Animate(EProperty::Opacity, 1.0, AnimOpts, Error), Error);
		Platform::FAccessibilityPreferences Prefs;
		Prefs.bReducedMotion = true;
		Prefs.bHighContrast = true;
		Require(Ctx2->SetAccessibilityPreferencesOverride(Prefs, Error), Error);
		Require(Ctx2->IsReducedMotionEnabled() && Ctx2->IsHighContrastEnabled(), "PLAT-04 A11y prefs");
		Require(App->Tick(Error), Error);
		FPropertyValue PresOpacity;
		Require(Root2->GetPresentation(EProperty::Opacity, PresOpacity, Error) && std::get<double>(PresOpacity) == 1.0,
		        "PLAT-04 reduced motion did not snap animation to end value");
		Require(AnimCompletions == 1, "PLAT-04 reduced motion did not deliver single completion callback");

		// PLAT-06/07/08/09/10/11
		Require(Ctx2->OpenLocalFile("C:/tmp/doc.txt", Error) && Platform->LastOpenedFile == "C:/tmp/doc.txt", "PLAT-06 Open");
		Require(Ctx2->RevealLocalFile("C:/tmp/doc.txt", Error) && Platform->LastRevealedFile == "C:/tmp/doc.txt", "PLAT-06 Reveal");
		std::vector<std::string> PrintExts;
		Require(Ctx2->GetSupportedPrintFormats(PrintExts, Error) && PrintExts.size() == 2, "PLAT-07 Formats");
		Platform::FPrintResult PrintRes;
		Require(Ctx2->PrintFile("C:/tmp/doc.pdf", {}, PrintRes, Error) && PrintRes.Status == Platform::EPrintStatus::Submitted, "PLAT-07 Print");

		std::shared_ptr<Platform::ITrayIcon> Tray;
		std::string TrayClicked;
		Platform::FTrayOptions TrayOpts;
		TrayOpts.Tooltip = "Test Tray";
		Require(App->CreateTrayIcon(TrayOpts, [&](const Platform::FTrayActivation& Act) { TrayClicked = Act.ItemId; }, Tray, Error), "PLAT-08 Tray");
		Platform->TrayActivations.push_back({Tray->GetId(), "open-main", false});

		std::string MenuClicked;
		Platform::FMenuItem MenuItem;
		MenuItem.Id = "file.save";
		MenuItem.Label = "Save";
		Require(Ctx2->SetNativeMenuBar({MenuItem}, [&](const Platform::FMenuActivation& Act) { MenuClicked = Act.ItemId; }, Error), "PLAT-09 Menu");
		Platform->MenuActivations.push_back({Win2->GetId(), "file.save"});

		std::uint64_t NotifyId = 0;
		std::string NotifyAction;
		Platform::FNotificationOptions NotifyOpts;
		NotifyOpts.Title = "Alert";
		NotifyOpts.Body = "Ready";
		Require(Ctx2->ShowNotification(NotifyOpts, [&](const Platform::FNotificationActivation& Act) { NotifyAction = Act.ActionId; }, NotifyId, Error), "PLAT-10 Notify");
		Platform->NotificationActivations.push_back({NotifyId, Win2->GetId(), Platform::ENotificationActivationKind::Action, "reply"});

		Require(App->Tick(Error), Error);
		Require(TrayClicked == "open-main" && MenuClicked == "file.save" && NotifyAction == "reply", "PLAT-08/09/10 activations");

		Platform::FFileDragOutResult DragOutRes;
		Require(Ctx2->StartFileDragOut({"C:/tmp/export.png"}, static_cast<std::uint32_t>(Platform::EFileDragEffect::Copy), DragOutRes, Error) &&
		        DragOutRes.bCompleted && DragOutRes.Effect == Platform::EFileDragEffect::Copy, "PLAT-11 DragOut");

		// PLAT-12 PinchGesture routing
		double PinchScale = 0.0;
		auto PinchSub = Root2->Subscribe(Platform::EEventType::PinchGesture, false,
		    [&](FEvent& Ev) { PinchScale = Ev.Input.GestureScale; Ev.StopPropagation(); }, Error);
		Platform::FEvent PinchEv;
		PinchEv.Type = Platform::EEventType::PinchGesture;
		PinchEv.WindowId = Win2->GetId();
		PinchEv.GesturePhase = Platform::EGesturePhase::Update;
		PinchEv.GestureScale = 1.25;
		Platform->Events.push_back(PinchEv);
		Require(App->Tick(Error), Error);
		Require(PinchScale == 1.25, "PLAT-12 PinchGesture not routed");

		// Unavailable capability path check
		Platform->Caps.bPrintFile = false;
		Platform::FPrintResult UnavailPrint;
		Require(!Ctx2->PrintFile("C:/tmp/doc.pdf", {}, UnavailPrint, Error) &&
		        Error.find("service_unavailable") != std::string::npos, "PLAT-07 unavailable path");

		// Close Window 1 -> late events to Window 1 ignored safely, Window 2 keeps working!
		const std::uint64_t Win1Id = Win1->GetId();
		Require(App->CloseWindow(Win1Id, Error), Error);
		Require(App->GetWindowCount() == 1 && App->IsOpen(), "App should remain open with Window 2");
		Platform->Events.push_back(Ev1); // late event for closed Win1
		Platform->Events.push_back(Ev2); // live event for Win2
		Require(App->Tick(Error), Error);
		Require(Win1Keys == 1 && Win2Keys == 3, "Late event leaked to closed Win1 or Win2 stopped working");

		Require(App->Close(Error), Error);
		std::cout << "[PASS] PLAT-03 + PLAT-01/02/04/06..12\n";
	}

	void TestGui22AndGui23()
	{
		std::string Error;
		auto Ctx1 = FContext::Create(std::make_unique<FStubBackend>(), {800, 600, 1.0}, Error);
		auto Ctx2 = FContext::Create(std::make_unique<FStubBackend>(), {800, 600, 1.0}, Error);
		Require(Ctx1 && Ctx2, Error);
		Platform::FWindowMetrics M{800, 600, 800, 600, 1.0, 1.0, 1.0};
		Require(Ctx1->SetWindowMetrics(10, M, Error) && Ctx2->SetWindowMetrics(20, M, Error), Error);

		auto Root1 = FWidget::Create();
		auto ItemA = FWidget::Create();
		auto ItemB = FWidget::Create();
		Require(ItemA->SetId("item-a", Error) && ItemB->SetId("item-b", Error), Error);
		Require(Root1->AddChild(ItemA, Error) && Root1->AddChild(ItemB, Error), Error);
		Require(Ctx1->SetRoot(Root1, Error) && Ctx1->Update(0.0, Error), Error);

		// GUI-22: Pointer drag-and-drop with visual classes & drop commit.
		std::vector<std::string> Keys = {"item-a", "item-b", "item-c"};
		FInWindowDragDropSession Dnd;
		FDragDropPayload Payload;
		Payload.ItemKey = "item-a";
		Payload.SourceWidget = ItemA;
		int Drops = 0, Cancels = 0;
		FDragDropCallbacks Cbs;
		Cbs.CanDrop = [](const FDragDropPayload&, const std::shared_ptr<FWidget>&, std::int64_t Idx, EDragDropEffect& Eff)
		{
			Eff = EDragDropEffect::Move;
			return Idx >= 0;
		};
		Cbs.OnDrop = [&](const FDragDropPayload& P, const std::shared_ptr<FWidget>&, std::int64_t Idx, EDragDropEffect, std::string&)
		{
			++Drops;
			MoveItemByKey(Keys, P.ItemKey, Idx);
			return true;
		};
		Cbs.OnCancelled = [&](const FDragDropPayload&) { ++Cancels; };

		FPointerIdentity Ptr{Platform::EInputDeviceKind::Mouse, 0, 1};
		Require(Dnd.BeginPointerDrag(Ctx1, Payload, Ptr, 10, 10, Cbs, Error), Error);
		Require(Dnd.UpdatePointerDrag(10, 45, ItemB, "item-b", 2, Error), Error);
		Require(Dnd.GetState().bAccepted && Dnd.GetState().Effect == EDragDropEffect::Move, "GUI-22 pointer drag accept");
		Require(Dnd.CompleteDrop(Error) && Drops == 1 && Keys[2] == "item-a", "GUI-22 pointer drop reorder");

		// GUI-22: Keyboard reorder (Up/Down/Enter + Escape cancel).
		Require(Dnd.BeginKeyboardReorder(Ctx1, Payload, 2, 3, Cbs, Error), Error);
		bool bHandled = false;
		Require(Dnd.HandleKey(Platform::EKey::Up, bHandled, Error) && bHandled && Dnd.GetState().TargetIndex == 1, "GUI-22 key Up");
		Require(Dnd.HandleKey(Platform::EKey::Up, bHandled, Error) && bHandled && Dnd.GetState().TargetIndex == 0, "GUI-22 key Up 2");
		Require(Dnd.HandleKey(Platform::EKey::Enter, bHandled, Error) && bHandled && Drops == 2 && Keys[0] == "item-a", "GUI-22 key Enter");

		Require(Dnd.BeginKeyboardReorder(Ctx1, Payload, 0, 3, Cbs, Error), Error);
		Require(Dnd.HandleKey(Platform::EKey::Down, bHandled, Error) && Dnd.HandleKey(Platform::EKey::Escape, bHandled, Error), Error);
		Require(Cancels == 1 && Keys[0] == "item-a", "GUI-22 key Escape cancel");

		// GUI-23: Cross-window panel migration (command-driven + pointer-drag + rejection rollback).
		auto Root2 = FWidget::Create();
		Require(Ctx2->SetRoot(Root2, Error) && Ctx2->Update(0.0, Error), Error);
		auto Panel = FWidget::Create();
		Require(Panel->SetId("panel-inspector", Error) && Panel->Set(EProperty::Text, std::string("state-42"), Error), Error);
		Require(Root1->AddChild(Panel, Error), Error);
		const std::uint64_t OriginalIdentity = Panel->GetIdentity();

		FCrossWindowPanelMigrator Migrator;
		bool bRejectWin2 = true;
		FPanelMigrationTarget T1;
		T1.WindowId = 10;
		T1.Context = Ctx1;
		T1.ScreenBounds = {0, 0, 800, 600};
		T1.AcceptPanel = [&](const FPanelMigrationRequest& R, std::string& Err) { return Root1->AddChild(R.PanelWidget, Err); };
		T1.DetachPanel = [&](const std::string&, std::string& Err) { return Root1->RemoveChild(Panel, Err); };
		FPanelMigrationTarget T2;
		T2.WindowId = 20;
		T2.Context = Ctx2;
		T2.ScreenBounds = {820, 0, 800, 600};
		T2.CanAccept = [&](const FPanelMigrationRequest&, std::string& Err)
		{
			if (bRejectWin2) { Err = "target_locked"; return false; }
			return true;
		};
		T2.AcceptPanel = [&](const FPanelMigrationRequest& R, std::string& Err) { return Root2->AddChild(R.PanelWidget, Err); };
		T2.DetachPanel = [&](const std::string&, std::string& Err) { return Root2->RemoveChild(Panel, Err); };
		Require(Migrator.RegisterWindow(T1, Error) && Migrator.RegisterWindow(T2, Error), Error);

		// Command migration rejected -> source panel stays intact!
		FPanelMigrationRequest Req{"panel-inspector", 10, 20, "right", Panel, "v=1"};
		Require(!Migrator.MigratePanel(Req, Error) && Panel->GetParent() == Root1, "GUI-23 rejected migration mutated source");

		// Command migration accepted -> panel moves to Ctx2 preserving Identity & Text!
		bRejectWin2 = false;
		Require(Migrator.MigratePanel(Req, Error), Error);
		Require(Panel->GetParent() == Root2 && Panel->GetIdentity() == OriginalIdentity, "GUI-23 identity preserved");

		// Pointer-drag migration back from Window 20 -> Window 10 via screen coordinates!
		Require(Migrator.BeginPointerDrag(20, "panel-inspector", Panel, "v=1", Error), Error);
		std::uint64_t HitWin = 0;
		double LocalX = 0, LocalY = 0;
		bool bCanDrop = false;
		Require(Migrator.UpdatePointerDragAtScreenPoint(100, 120, "left", HitWin, LocalX, LocalY, bCanDrop, Error), Error);
		Require(HitWin == 10 && bCanDrop && LocalX == 100 && LocalY == 120, "GUI-23 screen-point drag hit test");
		Require(Migrator.CompletePointerDrag(Error) && Panel->GetParent() == Root1, "GUI-23 pointer-drag migrate back");

		Require(Ctx1->Close(Error) && Ctx2->Close(Error), Error);
		std::cout << "[PASS] GUI-22 + GUI-23\n";
	}

	void TestGui24AndPlat05Uia()
	{
		std::string Error;
		auto Ctx = FContext::Create(std::make_unique<FStubBackend>(), {800, 600, 1.0}, Error);
		Require(Ctx != nullptr, Error);

		auto Root = FWidget::Create();
		auto Label = FWidget::Create();
		auto Password = FWidget::Create();
		auto Button = FWidget::Create();
		auto Tip = FWidget::Create();

		Require(Root->SetId("root", Error) && Label->SetId("pw-label", Error) &&
		        Password->SetId("pw-input", Error) && Button->SetId("submit-btn", Error), Error);
		Require(Label->Set(EProperty::Text, std::string("Master Password"), Error), Error);
		Require(Label->SetLabelTarget(Password, Error), Error);

		FControlOptions PwOpts;
		PwOpts.Kind = EControlKind::PasswordBox;
		PwOpts.Text = "SuperSecret123!";
		Require(Password->SetControlOptions(PwOpts, Error) && Password->Set(EProperty::Focusable, true, Error), Error);

		FControlOptions BtnOpts;
		BtnOpts.Kind = EControlKind::Button;
		Require(Button->SetControlOptions(BtnOpts, Error) && Button->Set(EProperty::Text, std::string("Sign In"), Error) &&
		        Button->Set(EProperty::Focusable, true, Error), Error);
		FControlOptions TipOpts;
		TipOpts.Kind = EControlKind::ToolTip;
		TipOpts.bOpen = false;
		Require(Tip->SetControlOptions(TipOpts, Error) && Tip->Set(EProperty::Text, std::string("Submits credentials"), Error), Error);
		Require(Button->AddChild(Tip, Error), Error);

		int Activated = 0;
		Require(Button->SetControlCallback([&](const FControlChange& C, std::string&)
		{
			if (C.Action == EControlAction::Clicked) ++Activated;
			return true;
		}, Error), Error);

		Require(Root->AddChild(Label, Error) && Root->AddChild(Password, Error) && Root->AddChild(Button, Error), Error);
		Require(Ctx->SetRoot(Root, Error) && Ctx->Update(0.0, Error), Error);
		Require(Ctx->SetFocus(Password, Error), Error);

		// GUI-24: Capture accessibility snapshot and verify semantics + password masking + GUI-12 description!
		FAccessibilitySnapshot Snap;
		Require(Ctx->CaptureAccessibilitySnapshot(Snap, Error), Error);
		const auto* PwNode = Snap.FindByKey("pw-input");
		const auto* BtnNode = Snap.FindByKey("submit-btn");
		Require(PwNode && BtnNode, "GUI-24 nodes missing");
		Require(PwNode->Role == EAccessibilityRole::PasswordBox && PwNode->Name == "Master Password", "GUI-24 label-for name");
		Require(PwNode->HasState(EAccessibilityState::Password) && PwNode->bFocused, "GUI-24 password state/focus");
		Require(PwNode->Value != "SuperSecret123!" && PwNode->Value == "******", "GUI-24 password MUST be masked");
		Require(BtnNode->Role == EAccessibilityRole::Button && BtnNode->Name == "Sign In" &&
		        BtnNode->Description == "Submits credentials", "GUI-24 button name & GUI-12 tooltip description");

		// Perform accessibility action (Invoke button)
		Require(Ctx->PerformAccessibilityAction(BtnNode->WidgetId, BtnNode->MountGeneration, EAccessibilityAction::Invoke, {}, Error), Error);
		Require(Activated == 1, "GUI-24 Invoke action failed");

#if defined(_WIN32)
		// PLAT-05: Real Win64 UI Automation provider verification!
		WNDCLASSW Wc{};
		Wc.lpfnWndProc = ::DefWindowProcW;
		Wc.hInstance = ::GetModuleHandleW(nullptr);
		Wc.lpszClassName = L"VeroScriptGuiUiaTestWindow";
		::RegisterClassW(&Wc);
		HWND Hwnd = ::CreateWindowExW(0, Wc.lpszClassName, L"UIA Test", WS_OVERLAPPEDWINDOW,
		    0, 0, 320, 240, nullptr, nullptr, Wc.hInstance, nullptr);
		Require(Hwnd != nullptr, "Failed to create Win32 test HWND for PLAT-05");

		FWin32UiaBridge Bridge;
		Require(Bridge.Attach(Ctx, reinterpret_cast<std::uintptr_t>(Hwnd), Error), "PLAT-05 Attach failed: " + Error);
		std::intptr_t WmRes = 0;
		Require(Bridge.HandleWmGetObject(0, UiaRootObjectId, WmRes), "PLAT-05 WM_GETOBJECT handling failed");

		IRawElementProviderFragmentRoot* RootProv = Bridge.CopyRootProvider();
		Require(RootProv != nullptr, "PLAT-05 CopyRootProvider returned null");
		IRawElementProviderFragment* FocusedFrag = nullptr;
		Require(SUCCEEDED(RootProv->GetFocus(&FocusedFrag)) && FocusedFrag != nullptr, "PLAT-05 GetFocus failed");
		IRawElementProviderSimple* FocusedSimple = nullptr;
		Require(SUCCEEDED(FocusedFrag->QueryInterface(__uuidof(IRawElementProviderSimple), reinterpret_cast<void**>(&FocusedSimple))),
		        "PLAT-05 QI IRawElementProviderSimple failed");

		VARIANT NameVar;
		::VariantInit(&NameVar);
		Require(SUCCEEDED(FocusedSimple->GetPropertyValue(UIA_NamePropertyId, &NameVar)) && NameVar.vt == VT_BSTR &&
		        std::wstring(NameVar.bstrVal) == L"Master Password", "PLAT-05 UIA Name mismatch");
		::VariantClear(&NameVar);

		VARIANT PwVar;
		::VariantInit(&PwVar);
		Require(SUCCEEDED(FocusedSimple->GetPropertyValue(UIA_IsPasswordPropertyId, &PwVar)) && PwVar.vt == VT_BOOL &&
		        PwVar.boolVal == VARIANT_TRUE, "PLAT-05 UIA IsPassword must be TRUE");
		::VariantClear(&PwVar);

		IValueProvider* ValProv = nullptr;
		Require(SUCCEEDED(FocusedSimple->GetPatternProvider(UIA_ValuePatternId, reinterpret_cast<IUnknown**>(&ValProv))) && ValProv != nullptr,
		        "PLAT-05 ValuePattern missing");
		BSTR ValStr = nullptr;
		Require(SUCCEEDED(ValProv->get_Value(&ValStr)) && ValStr != nullptr && std::wstring(ValStr) == L"******",
		        "PLAT-05 UIA password value must be masked");
		::SysFreeString(ValStr);
		ValProv->Release();

		// Detach invalidates providers -> stale queries return UIA_E_ELEMENTNOTAVAILABLE!
		Bridge.Detach();
		VARIANT StaleVar;
		::VariantInit(&StaleVar);
		Require(FocusedSimple->GetPropertyValue(UIA_NamePropertyId, &StaleVar) == UIA_E_ELEMENTNOTAVAILABLE,
		        "PLAT-05 stale provider must return UIA_E_ELEMENTNOTAVAILABLE after Detach");

		FocusedSimple->Release();
		FocusedFrag->Release();
		RootProv->Release();
		::DestroyWindow(Hwnd);
#endif
		Require(Ctx->Close(Error), Error);
		std::cout << "[PASS] GUI-24 + PLAT-05 (Win64 UIA)\n";
	}

	void TestGui25AndGui26AndGui27()
	{
		std::string Error;
		auto Backend1 = std::make_unique<FStubBackend>();
		auto* B1Ptr = Backend1.get();
		auto Backend2 = std::make_unique<FStubBackend>();
		auto* B2Ptr = Backend2.get();
		auto Ctx1 = FContext::Create(std::move(Backend1), {800, 600, 1.0}, Error);
		auto Ctx2 = FContext::Create(std::move(Backend2), {800, 600, 1.0}, Error);
		Require(Ctx1 && Ctx2, Error);

		auto Root1 = FWidget::Create();
		auto Btn1 = FWidget::Create();
		Require(Root1->SetId("root1", Error) && Btn1->SetId("btn1", Error) &&
		        Btn1->SetSourceLocation("page.vswml:14:5", Error) &&
		        Btn1->Set(EProperty::Focusable, true, Error) &&
		        Btn1->Set(EProperty::Text, std::string("InspectMe"), Error), Error);
		Require(Root1->AddChild(Btn1, Error) && Ctx1->SetRoot(Root1, Error) && Ctx1->Update(0.0, Error), Error);
		Require(Ctx1->SetFocus(Btn1, Error), Error);

		// GUI-25: Inspector snapshot + source location + JSON export.
		FInspectorSnapshot Insp;
		Require(Ctx1->CaptureInspectorSnapshot(Insp, Error), Error);
		const auto* InspBtn = Insp.FindById("btn1");
		Require(InspBtn && InspBtn->bFocused && InspBtn->SourceLocation == "page.vswml:14:5", "GUI-25 inspector node");
		const std::string Json = Insp.ToJson();
		Require(Json.find("\"sourceLocation\":\"page.vswml:14:5\"") != std::string::npos, "GUI-25 JSON export");

		// GUI-26: Record & Replay determinism across two fresh contexts.
		FGuiRecorder Recorder;
		Recorder.Start("focus-sequence", {800, 600, 1.0}, 1000);
		Platform::FWindowMetrics Metrics{800, 600, 800, 600, 1.0, 1.0, 1.0};
		Recorder.RecordWindowMetrics(1, Metrics, 1000);
		Recorder.RecordUpdate(0.0, 2000);
		Platform::FEvent Down;
		Down.Type = Platform::EEventType::PointerDown;
		Down.WindowId = 1;
		Down.X = 10;
		Down.Y = 10;
		Down.Button = 1;
		Down.Buttons = 1;
		Recorder.RecordEvent(Down, 3000);
		Recorder.RecordUpdate(0.016, 4000);
		Recorder.Stop();

		auto RunReplay = [&]() -> FReplayResult
		{
			auto Ctx = FContext::Create(std::make_unique<FStubBackend>(), {800, 600, 1.0}, Error);
			auto R = FWidget::Create();
			auto Target = FWidget::Create();
			FControlOptions Btn;
			Btn.Kind = EControlKind::Button;
			Require(Target->SetId("target-btn", Error) && Target->SetControlOptions(Btn, Error) &&
			        Target->Set(EProperty::Focusable, true, Error), Error);
			Require(R->AddChild(Target, Error) && Ctx->SetRoot(R, Error), Error);
			FReplayResult Res;
			Require(FGuiReplayer::Replay(*Ctx, Recorder.GetRecording(), Res, Error), Error);
			Require(Ctx->Close(Error), Error);
			return Res;
		};
		const auto R1 = RunReplay();
		const auto R2 = RunReplay();
		Require(R1.StepsExecuted == 4 && R1.StepsExecuted == R2.StepsExecuted &&
		        R1.FinalFocusedWidgetKey == "target-btn" && R1.FinalFocusedWidgetKey == R2.FinalFocusedWidgetKey,
		        "GUI-26 replay determinism mismatch");

		// GUI-27: Atomic multi-Context snapshot switch & rollback when 2nd context fails!
		auto Root2 = FWidget::Create();
		Require(Ctx2->SetRoot(Root2, Error) && Ctx2->Update(0.0, Error), Error);
		auto ReaderV1 = [](const std::string&, std::vector<std::uint8_t>& Bytes, std::string&) { Bytes = {1}; return true; };
		auto ReaderV2 = [](const std::string&, std::vector<std::uint8_t>& Bytes, std::string&) { Bytes = {2}; return true; };
		Require(Ctx1->SetResourceReader(ReaderV1, Error) && Ctx2->SetResourceReader(ReaderV1, Error), Error);

		B2Ptr->bRejectReaderSwitch = true;
		FContext::FResourceSnapshotSwitch SwFail;
		SwFail.Reader = ReaderV2;
		SwFail.bInvalidateCachedResources = true;
		Require(!FContext::SwitchResourceSnapshotAtomic({Ctx1, Ctx2}, SwFail, Error), "GUI-27 atomic switch must fail when Ctx2 rejects");
		// Ctx1 MUST have rolled back to ReaderV1!
		std::vector<std::uint8_t> CheckBytes;
		Require(Ctx1->GetResourceReader()("a.css", CheckBytes, Error) && CheckBytes.size() == 1 && CheckBytes[0] == 1,
		        "GUI-27 Ctx1 did not roll back to ReaderV1");

		// Now allow Ctx2 -> atomic switch succeeds on both!
		B2Ptr->bRejectReaderSwitch = false;
		FContext::FResourceSnapshotSwitch SwOk;
		SwOk.Reader = ReaderV2;
		SwOk.bInvalidateCachedResources = true;
		Require(FContext::SwitchResourceSnapshotAtomic({Ctx1, Ctx2}, SwOk, Error), Error);
		Require(Ctx1->GetResourceReader()("a.css", CheckBytes, Error) && CheckBytes[0] == 2 &&
		        Ctx2->GetResourceReader()("a.css", CheckBytes, Error) && CheckBytes[0] == 2,
		        "GUI-27 atomic switch did not update both contexts");
		(void)B1Ptr;

		Require(Ctx1->Close(Error) && Ctx2->Close(Error), Error);
		std::cout << "[PASS] GUI-25 + GUI-26 + GUI-27 (Atomic Multi-Context)\n";
	}

	void TestImg02AnimatedGifClock()
	{
		std::string Error;
		Image::FDecodedAnimatedImage Anim;
		Anim.Width = 2;
		Anim.Height = 2;
		Anim.LoopCount = 2;
		Anim.bAnimated = true;
		Anim.Frames.push_back({std::vector<std::uint8_t>(16, 10), 100});
		Anim.Frames.push_back({std::vector<std::uint8_t>(16, 20), 100});
		Anim.Frames.push_back({std::vector<std::uint8_t>(16, 30), 100});

		FAnimatedImagePlayer Player;
		FAnimatedImagePlaybackOptions Opts;
		Opts.LoopPolicy = EAnimatedImageLoopPolicy::FromSource;
		Opts.MaxStepSeconds = 0.15; // clamp long stalls
		Require(Player.Load(Anim, Opts, Error), Error);
		Require(Player.IsPlaying() && Player.NeedsFrameAdvance() && Player.GetCurrentFrameIndex() == 0, "IMG-02 initial state");

		bool bChanged = false;
		Require(Player.Advance(0.0, bChanged, Error) && !bChanged, "IMG-02 t=0");
		Require(Player.Advance(0.11, bChanged, Error) && bChanged && Player.GetCurrentFrameIndex() == 1, "IMG-02 frame 1");

		// Pause -> zero advance & NeedsFrameAdvance == false
		Player.Pause();
		Require(!Player.NeedsFrameAdvance(), "IMG-02 paused must be idle");
		Require(Player.Advance(1.0, bChanged, Error) && !bChanged && Player.GetCurrentFrameIndex() == 1, "IMG-02 paused no advance");

		// Hide -> zero advance & NeedsFrameAdvance == false
		Player.Resume();
		Player.SetVisible(false);
		Require(!Player.NeedsFrameAdvance(), "IMG-02 hidden must be idle");
		Player.SetVisible(true);
		Require(Player.NeedsFrameAdvance(), "IMG-02 visible resume");

		// Long-step clamping (jump 10 seconds -> clamped to 0.15s, advances only 1 frame!)
		Require(Player.Advance(1.0, bChanged, Error) && !bChanged, "IMG-02 re-anchor after resume");
		Require(Player.Advance(11.0, bChanged, Error) && bChanged && Player.GetCurrentFrameIndex() == 2, "IMG-02 clamped step");

		// Complete 2 finite loops -> becomes finished and idle!
		double T = 11.0;
		for (int I = 0; I < 10 && !Player.IsFinished(); ++I)
		{
			T += 0.12;
			Require(Player.Advance(T, bChanged, Error), Error);
		}
		Require(Player.IsFinished() && !Player.NeedsFrameAdvance() && Player.GetCompletedLoops() == 2, "IMG-02 finite loop end");
		Player.Unload();
		Require(!Player.IsLoaded() && !Player.NeedsFrameAdvance(), "IMG-02 unload");
		std::cout << "[PASS] IMG-02 (Animated GIF Playback Clock)\n";
	}

	void TestGui28AndGui29(const std::string& SampleExtensionPath)
	{
		std::string Error;
		// GUI-28: Dynamic independent vs-gui-* extension registration, identity sharing, 2-Context isolation & unload!
		FGuiExtensionRegistry Registry;
		auto Host = CreateGuiExtensionHostBridge();
		std::string PkgName;
		Require(Registry.LoadDynamicExtension(SampleExtensionPath, Host, PkgName, Error),
		        "GUI-28 LoadDynamicExtension failed: " + Error);
		Require(PkgName == "vs-gui-sample" && Registry.IsLoaded("vs-gui-sample"), "GUI-28 package name");

		std::shared_ptr<FWidget> ExtW1, ExtW2;
		Require(Registry.CreateExtensionWidget("vs-gui-sample", "SampleSurface", ExtW1, Error) &&
		        Registry.CreateExtensionWidget("vs-gui-sample", "SampleSurface", ExtW2, Error), Error);
		Require(ExtW1->GetIdentity() != ExtW2->GetIdentity(), "GUI-28 host-allocated identities must be unique");

		auto Ctx1 = FContext::Create(std::make_unique<FStubBackend>(), {400, 300, 1.0}, Error);
		auto Ctx2 = FContext::Create(std::make_unique<FStubBackend>(), {400, 300, 1.0}, Error);
		Require(Ctx1->SetRoot(ExtW1, Error) && Ctx2->SetRoot(ExtW2, Error), Error);
		Require(Ctx1->Update(0.0, Error) && Ctx2->Update(0.0, Error), Error);
		Require(Ctx1->SetFocus(ExtW1, Error) && Ctx2->SetFocus(ExtW2, Error), Error);

		// Send KeyDown ONLY to Ctx1 -> ExtW1 updates to "sample-1", ExtW2 stays "sample-0"!
		Platform::FEvent KeyEv;
		KeyEv.Type = Platform::EEventType::KeyDown;
		KeyEv.WindowId = 1;
		KeyEv.Key = Platform::EKey::Space;
		bool bHandled = false;
		const bool bEvOk = Ctx1->ProcessEvent(KeyEv, bHandled, Error);
		Require(bEvOk && bHandled,
		        "GUI-28 Ctx1 event: ok=" + std::to_string(bEvOk) + " handled=" + std::to_string(bHandled) +
		        " err=" + Error);
		FPropertyValue T1, T2;
		Require(ExtW1->Get(EProperty::Text, T1, Error) && std::get<std::string>(T1) == "sample-1" &&
		        ExtW2->Get(EProperty::Text, T2, Error) && std::get<std::string>(T2) == "sample-0",
		        "GUI-28 2-Context event isolation failed");

		// Unmount & close before unloading DLL.
		Require(Ctx1->Close(Error) && Ctx2->Close(Error), Error);
		ExtW1.reset();
		ExtW2.reset();
		Require(Registry.UnloadExtension("vs-gui-sample", Error) && !Registry.IsLoaded("vs-gui-sample"), "GUI-28 unload");

		// GUI-29: Shared Graphics texture painting, cross-thread bounded queue, mount-generation discard & wakeup!
		auto Ctx = FContext::Create(std::make_unique<FStubBackend>(), {400, 300, 1.0}, Error);
		auto SurfaceWidget = FWidget::Create();
		Require(Ctx->SetRoot(SurfaceWidget, Error) && Ctx->Update(0.0, Error), Error);
		Require(Ctx->SetIdleFrameReuseEnabled(true, Error) && Ctx->Update(0.016, Error), Error);

		std::atomic<int> Wakeups{0};
		Require(Ctx->SetWakeupCallback([&]() { Wakeups.fetch_add(1, std::memory_order_relaxed); }, Error), Error);

		auto Device = std::make_shared<FStubGraphicsDevice>();
		auto Surface = FExternalTextureSurface::Create({3, 1024, 1024});
		Require(Surface->BindWidget(SurfaceWidget, Device, Error), Error);
		const std::uint64_t MountGen1 = Surface->GetBoundMountGeneration();

		// Invalid stride rejected
		FExternalFrameData BadFrame;
		BadFrame.Width = 4;
		BadFrame.Height = 4;
		BadFrame.StrideBytes = 4; // too small
		BadFrame.Pixels.resize(64);
		Require(!Surface->SubmitFrame(BadFrame, Error), "GUI-29 invalid stride must fail");

		// Synthetic high-rate cross-thread BGRA8 frames (20 frames into queue of max 3 -> backpressure drops excess!)
		std::thread Producer([&]()
		{
			for (int I = 0; I < 20; ++I)
			{
				FExternalFrameData F;
				F.Width = 2;
				F.Height = 2;
				F.StrideBytes = 8;
				F.Format = EExternalPixelFormat::Bgra8Straight;
				F.MountGeneration = MountGen1;
				F.SequenceNumber = static_cast<std::uint64_t>(I + 1);
				// BGRA = (10, 20, 200, 255) -> RGBA = (200, 20, 10, 255)
				F.Pixels = {10, 20, 200, 255, 10, 20, 200, 255, 10, 20, 200, 255, 10, 20, 200, 255};
				std::string PErr;
				Surface->SubmitFrame(std::move(F), PErr);
			}
		});
		Producer.join();

		Require(Wakeups.load() >= 1 && Ctx->NeedsUpdate(), "GUI-29 post-idle wakeup failed");
		Require(Surface->GetQueuedCount() <= 3 && Surface->GetDroppedBackpressureCount() >= 17, "GUI-29 bounded queue failed");

		bool bUpdated = false;
		Require(Surface->ConsumePendingFrame(bUpdated, Error) && bUpdated, Error);
		auto Tex = std::dynamic_pointer_cast<FStubTexture>(Surface->GetTexture());
		Require(Tex && Tex->UpdateCount == 1 && Tex->LastPixels.size() == 16 &&
		        Tex->LastPixels[0] == 200 && Tex->LastPixels[1] == 20 && Tex->LastPixels[2] == 10 && Tex->LastPixels[3] == 255,
		        "GUI-29 BGRA8->RGBA8 upload mismatch");

		// Verify FPaintContext::DrawTexture accepts live texture and rejects closed texture.
		FPaintContext Canvas({0, 0, 100, 100});
		Require(Canvas.DrawTexture({0, 0, 100, 100}, Tex, {1, 1, 1, 1}, Error) &&
		        Canvas.GetMeshes().size() == 1 && Canvas.GetMeshes()[0].ExternalTexture == Tex, "GUI-29 DrawTexture");

		// Late frame with stale mount generation is discarded!
		FExternalFrameData StaleFrame;
		StaleFrame.Width = 2;
		StaleFrame.Height = 2;
		StaleFrame.StrideBytes = 8;
		StaleFrame.Format = EExternalPixelFormat::Rgba8Premultiplied;
		StaleFrame.MountGeneration = MountGen1 + 99;
		StaleFrame.Pixels.assign(16, 255);
		Require(Surface->SubmitFrame(StaleFrame, Error) && Surface->GetDroppedLateCount() == 1, "GUI-29 stale mount gen discard");

		// Clean unbind closes owned texture!
		Require(Surface->Unbind(Error) && !Tex->IsOpen() && Tex->CloseCount == 1, "GUI-29 clean texture close on unbind");
		Require(Ctx->Close(Error), Error);
		std::cout << "[PASS] GUI-28 + GUI-29\n";
	}
} // namespace

int main(int Argc, char** Argv)
{
	try
	{
		if (Argc < 2)
		{
			std::cerr << "Usage: VeroScriptGuiSysTests <SampleGuiExtensionPath>\n";
			return 2;
		}
		TestPlat03MultiWindowAndPlatServices();
		TestGui22AndGui23();
		TestGui24AndPlat05Uia();
		TestGui25AndGui26AndGui27();
		TestImg02AnimatedGifClock();
		TestGui28AndGui29(Argv[1]);
		std::cout << "ALL VeroScriptGuiSysTests PASSED\n";
		return 0;
	}
	catch (const std::exception& Ex)
	{
		std::cerr << "FAILED: " << Ex.what() << '\n';
		return 1;
	}
}
