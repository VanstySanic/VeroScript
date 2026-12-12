// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiApplication.h"
#include <deque>
#include <iostream>
#include <stdexcept>
#include <thread>
#if VEROSCRIPT_GUI_SCRIPTING_TESTS
#include "VeroScriptTestVm.h"
#include "VeroScriptGuiScript.h"
#include "VeroScriptGuiServices.h"
#include "VeroScriptGuiTools.h"
#include "VeroScriptResources.h"
#include "VeroScriptSession.h"
#endif

namespace
{
	using namespace VeroScript;
	using namespace Gui;

	void Require(bool Value, const std::string &Message)
	{
		if (!Value)
		{
			throw std::runtime_error(Message);
		}
	}

	struct FState
	{
		Platform::FWindowMetrics Metrics{100, 100, 100, 100, 1, 1, 1};
		std::deque<Platform::FEvent> Events;
		std::vector<std::int64_t> Waits;
		std::vector<std::string> Closed;
		std::size_t Frames = 0, Rendered = 0;
		bool bWindow = false, bBackend = false, bSurface = false, bDevice = false, bFailBackend = false;
		Platform::ECursor Cursor = Platform::ECursor::Default;
		bool bPointerSupport = false, bCursorVisible = true, bMouseCaptured = false;
		bool bFileDialogs = false, bDialogActive = false, bExtendedControls = false;
		std::uint64_t NextDialogId = 1;
		std::uint64_t DialogCancelCount = 0;
		std::deque<Platform::FFileDialogResult> DialogResults;
		std::string ThrowOnCleanup;
		bool bUnknownException = false;
		void CheckCleanup(const std::string &Stage) const
		{
			if (ThrowOnCleanup == Stage)
			{
				if (bUnknownException)
				{
					throw 1;
				}
				throw std::runtime_error("test cleanup failure: " + Stage);
			}
		}
	};

	class FWindow final : public Platform::IWindow
	{
	public:
		explicit FWindow(std::shared_ptr<FState> InState) : State(std::move(InState))
		{
			State->bWindow = true;
		}
		std::uint64_t GetId() const noexcept override
		{
			return 1;
		}
		bool IsOpen() const noexcept override
		{
			return State->bWindow;
		}
		bool GetMetrics(Platform::FWindowMetrics &Result, std::string &) const override
		{
			Result = State->Metrics;
			return true;
		}
		bool SetTitle(const std::string &, std::string &) override
		{
			return true;
		}
		bool SetSize(std::int64_t, std::int64_t, std::string &) override
		{
			return true;
		}
		bool SetVisible(bool, std::string &) override
		{
			return true;
		}
		bool SetTextInputEnabled(bool, std::string &) override
		{
			return true;
		}
		bool SetTextInputArea(double, double, double, double, std::int64_t, std::string &) override
		{
			return true;
		}
		bool SetCursor(Platform::ECursor Shape, bool bVisible, std::string &Error) override
		{
			if (!State->bWindow)
			{
				Error = "test.window_closed";
				return false;
			}
			State->Cursor = Shape;
			State->bCursorVisible = bVisible;
			return true;
		}
		bool SetMouseCapture(bool bEnabled, std::string &Error) override
		{
			if (!State->bWindow)
			{
				Error = "test.window_closed";
				return false;
			}
			State->bMouseCaptured = bEnabled;
			return true;
		}
		bool Close(std::string &) override
		{
			Require(!State->bSurface && !State->bBackend, "window was closed before its GUI or surface");
			State->CheckCleanup("window");
			if (State->bWindow)
			{
				State->bWindow = false;
				State->Closed.push_back("window");
			}
			return true;
		}
		std::shared_ptr<FState> State;
	};

	class FPlatform final : public Platform::IService
	{
	public:
		explicit FPlatform(std::shared_ptr<FState> InState) : State(std::move(InState))
		{
		}
		Platform::FCapabilities GetCapabilities() const noexcept override
		{
			Platform::FCapabilities Value;
			Value.bWindows = true;
			Value.bOwnsEventPump = true;
			Value.bSystemCursor = State->bPointerSupport;
			Value.bMouseCapture = State->bPointerSupport;
			Value.bFileDrop = true;
			Value.bFileDialogs = State->bFileDialogs;
			return Value;
		}
		std::shared_ptr<Platform::IWindow> CreateWindow(const Platform::FWindowOptions &, std::string &) override
		{
			return std::make_shared<FWindow>(State);
		}
		bool PollEvent(Platform::FEvent &Event, bool &bAvailable, std::string &) override
		{
			bAvailable = !State->Events.empty();
			if (bAvailable)
			{
				Event = std::move(State->Events.front());
				State->Events.pop_front();
			}
			return true;
		}
		bool WaitEvent(std::int64_t Milliseconds, Platform::FEvent &Event, bool &bAvailable, std::string &Error) override
		{
			State->Waits.push_back(Milliseconds);
			return PollEvent(Event, bAvailable, Error);
		}
		bool SubmitEvent(const Platform::FEvent &Event, std::string &) override
		{
			State->Events.push_back(Event);
			return true;
		}
		bool SetClipboardText(const std::string &, std::string &) override
		{
			return true;
		}
		bool GetClipboardText(std::string &, std::string &) override
		{
			return true;
		}
		bool CollectRetired(std::string &) override
		{
			State->CheckCleanup("platform");
			return true;
		}
		bool ShowFileDialog(std::uint64_t WindowId, const Platform::FFileDialogOptions &Options,
		    std::uint64_t &RequestId, std::string &Error) override
		{
			if (!State->bFileDialogs)
			{
				Error = "platform.unsupported_file_dialog";
				return false;
			}
			if (!Platform::ValidateFileDialogOptions(Options, Error))
			{
				return false;
			}
			if (!WindowId || !State->bWindow)
			{
				Error = "platform.invalid_window";
				return false;
			}
			if (State->bDialogActive)
			{
				Error = "platform.file_dialog_busy";
				return false;
			}
			State->bDialogActive = true;
			RequestId = State->NextDialogId++;
			Error.clear();
			return true;
		}
		bool PollFileDialogResult(Platform::FFileDialogResult &Result, bool &bAvailable,
		    std::string &Error) override
		{
			bAvailable = !State->DialogResults.empty();
			if (bAvailable)
			{
				Result = std::move(State->DialogResults.front());
				State->DialogResults.pop_front();
				State->bDialogActive = false;
			}
			Error.clear();
			return true;
		}
		bool CancelFileDialogRequests(std::uint64_t, std::string &Error) override
		{
			++State->DialogCancelCount;
			State->bDialogActive = false;
			State->DialogResults.clear();
			Error.clear();
			return true;
		}
		std::shared_ptr<FState> State;
	};

	class FSurface final : public Graphics::ISurface
	{
	public:
		explicit FSurface(std::shared_ptr<FState> InState) : State(std::move(InState))
		{
			State->bSurface = true;
		}
		bool IsOpen() const noexcept override
		{
			return State->bSurface;
		}
		std::uint64_t GetWindowId() const noexcept override
		{
			return 1;
		}
		bool Close(std::string &) override
		{
			Require(!State->bBackend, "surface was closed before its GUI renderer");
			State->CheckCleanup("surface");
			if (State->bSurface)
			{
				State->bSurface = false;
				State->Closed.push_back("surface");
			}
			return true;
		}
		std::shared_ptr<FState> State;
	};

	class FDevice final : public Graphics::IDevice
	{
	public:
		explicit FDevice(std::shared_ptr<FState> InState) : State(std::move(InState))
		{
			State->bDevice = true;
		}
		bool IsOpen() const noexcept override
		{
			return State->bDevice;
		}
		std::string GetDriver() const override
		{
			return "test";
		}
		Graphics::FCapabilities GetCapabilities() const noexcept override
		{
			return {};
		}
		std::shared_ptr<Graphics::ISurface> CreateSurface(std::shared_ptr<Platform::IWindow>, std::string &) override
		{
			return std::make_shared<FSurface>(State);
		}
		bool WaitIdle(std::string &) override
		{
			State->CheckCleanup("wait-idle");
			return true;
		}
		bool Close(std::string &) override
		{
			Require(!State->bSurface && !State->bBackend, "device closed before its resources");
			State->CheckCleanup("device");
			if (State->bDevice)
			{
				State->bDevice = false;
				State->Closed.push_back("device");
			}
			return true;
		}
		std::shared_ptr<Graphics::ITexture> CreateTexture(const Graphics::FTextureOptions &, std::string &) override
		{
			return {};
		}
		bool ClearTexture(const std::shared_ptr<Graphics::ITexture> &, const Graphics::FColor &, std::string &) override
		{
			return false;
		}
		bool Present(const std::shared_ptr<Graphics::ISurface> &, const Graphics::FColor &, bool &,
		    std::string &) override
		{
			return false;
		}
		bool ReadTexture(const std::shared_ptr<Graphics::ITexture> &, std::vector<std::uint8_t> &,
		    std::string &) override
		{
			return false;
		}
		std::shared_ptr<Graphics::ISampler> CreateSampler(const Graphics::FSamplerOptions &, std::string &) override
		{
			return {};
		}
		bool UpdateTexture(const std::shared_ptr<Graphics::ITexture> &, std::int64_t, std::int64_t, std::int64_t,
		    std::int64_t, const std::vector<std::uint8_t> &, std::string &) override
		{
			return false;
		}
		std::shared_ptr<Graphics::IRenderer2D> CreateRenderer2D(std::string &) override
		{
			return {};
		}
		std::shared_ptr<FState> State;
	};

	class FGraphics final : public Graphics::IService
	{
	public:
		explicit FGraphics(std::shared_ptr<FState> InState) : State(std::move(InState))
		{
		}
		std::shared_ptr<Graphics::IDevice> CreateDevice(const Graphics::FDeviceOptions &, std::string &) override
		{
			return std::make_shared<FDevice>(State);
		}
		std::shared_ptr<FState> State;
	};

	class FBackend final : public IBackendContext, public IFrameActivity
	{
	public:
		explicit FBackend(std::shared_ptr<FState> InState) : State(std::move(InState))
		{
			State->bBackend = true;
		}
		FCapabilities GetCapabilities() const noexcept override
		{
			FCapabilities Caps;
			Caps.bLayout = true;
			Caps.bRendering = true;
			Caps.bExtendedControls = State->bExtendedControls;
			return Caps;
		}
		bool Synchronize(const FViewport &, const std::vector<FBackendNode> &InNodes, std::string &) override
		{
			Nodes = InNodes;
			return true;
		}
		bool Update(double, std::vector<FLayoutBox> &Boxes, std::string &) override
		{
			++State->Frames;
			for (const auto &Node : Nodes)
			{
				Boxes.push_back({Node.Id, {0, 0, 100, 100}, {0, 0, 100, 100}});
			}
			return true;
		}
		bool Render(bool &bPresented, std::string &) override
		{
			++State->Rendered;
			bPresented = true;
			return true;
		}
		bool HasPendingFrameWork() const noexcept override { return false; }
		bool Close(std::string &) override
		{
			Require(State->bSurface && State->bDevice, "GUI backend lost its target before closing");
			if (State->bBackend)
			{
				State->bBackend = false;
				State->Closed.push_back("gui");
			}
			return true;
		}
		std::vector<FBackendNode> Nodes;
		std::shared_ptr<FState> State;
	};

	FApplicationFactories Factories(const std::shared_ptr<FState> &State, const std::shared_ptr<FPlatform> &Platform)
	{
		FApplicationFactories Value;
		Value.Platform = [Platform](const auto &Name, auto &)
		{
			Require(Name == "window-provider", "platform backend selection");
			return Platform;
		};
		Value.Graphics = [State](const auto &Name, auto &)
		{
			Require(Name == "drawing-provider", "graphics backend selection");
			return std::make_shared<FGraphics>(State);
		};
		Value.Gui = [State](const auto &Name, const FBackendOptions &Input,
		                auto &Error) -> std::unique_ptr<IBackendContext>
		{
			Require(Name == "layout-provider" && Input.Device && Input.Surface,
			    "GUI backend selection or target wiring");
			if (State->bFailBackend)
			{
				Error = "test backend failure";
				return {};
			}
			return std::make_unique<FBackend>(State);
		};
		return Value;
	}

	FApplicationOptions Options()
	{
		FApplicationOptions Value;
		Value.PlatformBackend = "window-provider";
		Value.GraphicsBackend = "drawing-provider";
		Value.GuiBackend = "layout-provider";
		return Value;
	}

	class FTestLayouts final : public Font::ITextLayoutService
	{
	public:
		const char *GetBackendId() const noexcept override
		{
			return "test-layout";
		}
		std::shared_ptr<const Font::ITextLayoutAnalysis> Analyze(std::string, Font::EDirection, std::string &Error) const override
		{
			Error = "test.unused_layout_analysis";
			return {};
		}
	};

	void CheckTextLayoutSelection()
	{
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		auto Layouts = std::make_shared<FTestLayouts>();
		auto Sources = Factories(State, Platform);
		Sources.TextLayout = [Layouts](const auto &Name, auto &)
		{
			Require(Name == "test-layout", "text-layout selection was coupled to the font backend");
			return Layouts;
		};
		const auto CreateGui = Sources.Gui;
		Sources.Gui = [CreateGui, Layouts](const auto &Name, const FBackendOptions &Input, auto &Error)
		{
			Require(Input.TextLayouts == Layouts && !Input.Fonts, "selected text-layout service was not independently injected");
			return CreateGui(Name, Input, Error);
		};
		auto Settings = Options();
		Settings.TextLayoutBackend = "test-layout";
		std::string Error;
		auto Application = FApplication::Create(Settings, Sources, Error);
		Require(Application && Application->Close(Error), Error);
		Sources.TextLayout = {};
		Require(!FApplication::Create(Settings, Sources, Error) && Error == "gui.provider_unavailable: text-layout/test-layout",
		    "explicit missing text-layout factory was silently ignored");
		Sources.TextLayout = [](const auto &, auto &) -> std::shared_ptr<Font::ITextLayoutService>
		{
			return {};
		};
		Require(!FApplication::Create(Settings, Sources, Error) && Error == "gui.provider_unavailable: text-layout/test-layout",
		    "configured text-layout factory silently returned an optional null service");
	}

	void CheckBackendDefaults()
	{
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		auto Sources = Factories(State, Platform);
		Sources.DefaultBackend = [](const std::string_view Service) -> std::string
		{
			if (Service == "platform") return "window-provider";
			if (Service == "graphics") return "drawing-provider";
			if (Service == "gui") return "layout-provider";
			return "none";
		};
		Sources.Image = [](const auto &, auto &) -> std::shared_ptr<Image::IService>
		{
			throw std::runtime_error("disabled image factory was called");
		};
		Sources.Font = [](const auto &, auto &) -> std::shared_ptr<Font::IService>
		{
			throw std::runtime_error("disabled font factory was called");
		};
		Sources.TextLayout = [](const auto &, auto &) -> std::shared_ptr<Font::ITextLayoutService>
		{
			throw std::runtime_error("disabled text-layout factory was called");
		};
		std::string Error;
		auto Application = FApplication::Create({}, Sources, Error);
		Require(Application && Application->Close(Error), "omitted choices inherit the registered service policy: " + Error);
		State->Closed.clear();
		for (const char *Role : {"platform", "graphics", "gui"})
		{
			auto Settings = Options();
			if (std::string_view(Role) == "platform")
			{
				Settings.PlatformBackend = "none";
			}
			else if (std::string_view(Role) == "graphics")
			{
				Settings.GraphicsBackend = "none";
			}
			else
			{
				Settings.GuiBackend = "none";
			}
			Require(!FApplication::Create(Settings, Sources, Error) && !State->bWindow && State->Closed.empty() &&
			        Error == "gui.provider_unavailable: " + std::string(Role) + "/none",
			    std::string("disabled required backend was accepted: ") + Role);
		}
		Sources.Image = {};
		Sources.Font = {};
		Sources.TextLayout = {};
		auto Settings = Options();
		Settings.ImageBackend = "missing-image";
		Require(!FApplication::Create(Settings, Sources, Error) && Error == "gui.provider_unavailable: image/missing-image" && !State->bWindow, "explicit unavailable image provider must not be silently ignored");
		Settings = Options();
		Settings.FontBackend = Font::DefaultBackendId;
		Require(!FApplication::Create(Settings, Sources, Error) && !State->bWindow,
		    "explicit optional resource IDs require a factory even when matching the legacy host default");
		Sources.DefaultBackend = [](std::string_view Role)
		{
			return std::string(Role == "gui" ? "layout-provider" : "");
		};
		Settings = Options();
		Settings.GuiBackend.clear();
		Application = FApplication::Create(Settings, Sources, Error);
		Require(Application && Application->Close(Error), "partial backend defaults changed native host fallbacks: " + Error);
		Sources.Image = [](const auto &, auto &) -> std::shared_ptr<Image::IService>
		{
			return {};
		};
		Settings.ImageBackend = "missing-image";
		Require(!FApplication::Create(Settings, Sources, Error) &&
		        Error == "gui.provider_unavailable: image/missing-image" && !State->bWindow,
		    "explicit image factory silently returned no service");
	}

	void CheckApplication()
	{
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		std::string Error;
		auto Application = FApplication::Create(Options(), Factories(State, Platform), Error);
		Require(Application != nullptr, Error);
		Require(!FApplication::Create(Options(), Factories(State, Platform), Error),
		    "two applications claimed the same event pump");
		auto Root = FWidget::Create();
		Require(Root->Set(EProperty::Focusable, true, Error) && Application->SetRoot(Root, Error) &&
		        Application->Tick(Error),
		    Error);
		const auto Context = Application->GetContext();
		Require(State->Rendered == 1 && Context->SetFocus(Root, Error), Error);
		const auto Frames = State->Frames;
		Require(Context->SetIdleFrameReuseEnabled(true, Error) && Application->Tick(Error), Error);
		Require(State->Frames == Frames + 1 && State->Rendered == 2, "enabled application did not complete a frame");
		Require(Application->Tick(Error) && State->Frames == Frames + 1 && State->Rendered == 2,
		    "unchanged application metrics prevented frame reuse");
		Context->RequestFrame();
		Require(Application->Tick(Error) && State->Frames == Frames + 2 && State->Rendered == 3,
		    "frame request did not wake the application");
		auto Cancel = Root->Subscribe(
		    Platform::EEventType::CloseRequested, false, [](auto &Event)
		{
			Event.PreventDefault();
		}, Error);
		Platform::FEvent Event;
		Event.Type = Platform::EEventType::CloseRequested;
		Event.WindowId = 1;
		State->Events.push_back(Event);
		Require(Application->Tick(Error) && Application->IsOpen() && Application->GetContext()->GetFocus() == Root,
		    "cancelled close changed ownership or focus: " + Error);
		Require(Cancel.Disconnect(Error), Error);
		auto Stop = Root->Subscribe(
		    Platform::EEventType::CloseRequested, false, [](auto &Input)
		{
			Input.StopPropagation();
		}, Error);
		State->Events.push_back(Event);
		Require(Application->Tick(Error) && !Application->IsOpen() &&
		        State->Closed == std::vector<std::string>{"gui", "surface", "device", "window"},
		    "stopping propagation cancelled default close or resources closed out of order: " + Error);
		Require(Application->Close(Error), Error);
	}

	void CheckPointerAssembly()
	{
		auto State = std::make_shared<FState>();
		State->bPointerSupport = true;
		auto Platform = std::make_shared<FPlatform>(State);
		std::string Error;
		auto Application = FApplication::Create(Options(), Factories(State, Platform), Error);
		Require(Application != nullptr, Error);
		auto Button = FWidget::Create();
		FControlOptions Control;
		Control.Kind = EControlKind::Button;
		Require(Button->SetControlOptions(Control, Error) && Button->Set(EProperty::Focusable, true, Error) &&
		        Application->SetRoot(Button, Error) && Application->Tick(Error),
		    Error);
		Platform::FEvent Event;
		Event.WindowId = 1;
		Event.DeviceId = 4;
		Event.Button = 1;
		Event.X = 20;
		Event.Y = 20;
		Event.Type = Platform::EEventType::PointerMove;
		State->Events.push_back(Event);
		Require(Application->Tick(Error) && State->Cursor == Platform::ECursor::Pointer,
		    "window cursor bridge: " + Error);
		Event.Type = Platform::EEventType::PointerDown;
		State->Events.push_back(Event);
		Require(Application->Tick(Error) && State->bMouseCaptured, "window capture bridge: " + Error);
		Event = {};
		Event.WindowId = 1;
		Event.Type = Platform::EEventType::FocusLost;
		State->Events.push_back(Event);
		Require(Application->Tick(Error) && !State->bMouseCaptured && State->Cursor == Platform::ECursor::Default,
		    "window focus-loss cleanup: " + Error);
		Event.Type = Platform::EEventType::PointerMove;
		Event.DeviceId = 4;
		Event.Button = 1;
		Event.X = Event.Y = 20;
		State->Events.push_back(Event);
		Require(Application->Tick(Error), Error);
		Event.Type = Platform::EEventType::PointerDown;
		State->Events.push_back(Event);
		Require(Application->Tick(Error) && State->bMouseCaptured, "capture before native window destruction");
		// Native destruction releases platform-owned input state before GUI cleanup begins.
		State->bWindow = false;
		State->bMouseCaptured = false;
		State->Cursor = Platform::ECursor::Default;
		State->bCursorVisible = true;
		Require(Application->Close(Error) && !Application->GetContext(),
		    "GUI cleanup after native window destruction: " + Error);
	}

	void CheckFailuresAndRetirement()
	{
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		State->bFailBackend = true;
		std::string Error;
		Require(!FApplication::Create(Options(), Factories(State, Platform), Error) &&
		        Error == "test backend failure" &&
		        State->Closed == std::vector<std::string>{"surface", "device", "window"},
		    "failed creation did not release owned resources");
		State->bFailBackend = false;
		State->Closed.clear();
		auto Application = FApplication::Create(Options(), Factories(State, Platform), Error);
		Require(Application != nullptr, Error);
		Platform::FEvent Hidden;
		Hidden.Type = Platform::EEventType::Minimized;
		Hidden.WindowId = 1;
		State->Events.push_back(Hidden);
		Require(Application->Tick(Error) && State->Rendered == 0, "minimized application continued drawing");
		Hidden.Type = Platform::EEventType::Restored;
		State->Events.push_back(Hidden);
		Require(Application->Tick(Error) && State->Rendered == 1, Error);
		std::thread Worker([Owned = std::move(Application)]() mutable
		{
			Owned.reset();
		});
		Worker.join();
		Require(State->Closed.empty(), "application resources were released on a foreign thread");
		Require(FApplication::CollectRetired(Error) &&
		        State->Closed == std::vector<std::string>{"gui", "surface", "device", "window"},
		    Error);
	}

	void CheckCleanupExceptions()
	{
		for (const auto *Stage : {"wait-idle", "surface", "device", "window", "platform"})
		{
			for (const bool FinalRelease : {false, true})
			{
				auto State = std::make_shared<FState>();
				auto Platform = std::make_shared<FPlatform>(State);
				std::string Error;
				auto Application = FApplication::Create(Options(), Factories(State, Platform), Error);
				Require(Application != nullptr, Error);
				State->ThrowOnCleanup = Stage;
				State->bUnknownException = FinalRelease;
				if (FinalRelease)
				{
					Application.reset();
					Require(!FApplication::CollectRetired(Error) && Error == "gui.application_close_exception",
					    "final release lost an unfinished resource or propagated an exception");
				}
				else
				{
					Require(!Application->Close(Error) &&
					        Error == "gui.application_close_exception: test cleanup failure: " + std::string(Stage),
					    "explicit close propagated a provider exception or lost its diagnostic");
				}
				Require(!FApplication::Create(Options(), Factories(State, Platform), Error),
				    "failed cleanup prematurely released the event pump lease");
				State->ThrowOnCleanup.clear();
				Require(FinalRelease ? FApplication::CollectRetired(Error) : Application->Close(Error), Error);
				Require(State->Closed == std::vector<std::string>{"gui", "surface", "device", "window"},
				    "cleanup retry lost resources, closed them twice or closed them out of order");
				auto Next = FApplication::Create(Options(), Factories(State, Platform), Error);
				Require(Next != nullptr && Next->Close(Error), "cleanup retry did not release the event pump lease");
			}
		}
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		State->bFailBackend = true;
		State->ThrowOnCleanup = "wait-idle";
		std::string Error;
		Require(!FApplication::Create(Options(), Factories(State, Platform), Error) &&
		        Error == "test backend failure" && State->Closed.empty(),
		    "failed initialization lost its error or cleanup resources");
		State->ThrowOnCleanup.clear();
		Require(FApplication::CollectRetired(Error) &&
		        State->Closed == std::vector<std::string>{"surface", "device", "window"},
		    "failed initialization cleanup could not be retried");
	}

	void CheckFramePacing()
	{
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		auto Settings = Options();
		Settings.WaitMilliseconds = 4;
		std::string Error;
		auto Application = FApplication::Create(Settings, Factories(State, Platform), Error);
		Require(Application != nullptr, Error);
		int Frames = 0;
		Require(Application->Run(Error,
		            [&](std::string &)
		{
			if (++Frames == 1)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(12));
			}
			else
			{
				Application->RequestStop();
			}
			return true;
		}),
		    Error);
		Require(State->Waits.size() == 2 && State->Waits.front() <= Settings.WaitMilliseconds &&
		        State->Waits.back() == 0,
		    "a slow frame must not incur an additional event-wait interval");
		Require(Application->Close(Error), Error);
	}

	void CheckRun()
	{
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		std::string Error;
		auto Application = FApplication::Create(Options(), Factories(State, Platform), Error);
		Require(Application != nullptr, Error);
		Platform::FEvent Event;
		Event.Type = Platform::EEventType::Quit;
		State->Events.push_back(Event);
		Require(Application->Run(Error) && !Application->IsOpen(), Error);
	}

	#if VEROSCRIPT_GUI_SCRIPTING_TESTS
	void CheckOptionalRegisteredResources()
	{
		auto Empty = MakeRegisteredServiceFactories({});
		Require(!Empty.Image && !Empty.Font && !Empty.TextLayout, "absent optional resource providers became required factories");
		FNativeServiceProviderDesc Provider;
		Provider.ServiceId = Image::ServiceId;
		Provider.BackendId = "test-image";
		Provider.ContractId = Image::ContractId;
		Provider.ContractVersion = Image::ContractVersion;
		auto Selected = MakeRegisteredServiceFactories({Provider});
		Require(Selected.Image && !Selected.Font, "resource factories did not follow registered services");
		std::string Error;
		Require(!Selected.Image("other-backend", Error) && !Error.empty(),
		    "invalid configured backend silently became optional");
		Provider.ContractVersion = "invalid";
		Selected = MakeRegisteredServiceFactories({Provider});
		Require(!Selected.Image("test-image", Error) && Error.find("contract_mismatch") != std::string::npos,
		    "mismatched image provider contract accepted");
		int Created = 0;
		Provider.ServiceId = Font::TextLayoutServiceId;
		Provider.BackendId = "test-layout";
		Provider.ContractId = Font::TextLayoutContractId;
		Provider.ContractVersion = Font::TextLayoutContractVersion;
		Provider.Owner = std::make_shared<int>(0);
		Provider.UserData = &Created;
		Provider.Create = [](const FNativeServiceCreateContext &, void *Data, std::string &) -> void *
		{
			++*static_cast<int *>(Data);
			return static_cast<Font::ITextLayoutService *>(new FTestLayouts);
		};
		Provider.Destroy = [](void *Value, void *)
		{
			delete static_cast<Font::ITextLayoutService *>(Value);
		};
		int FailedCreations = 0;
		auto Unavailable = Provider;
		Unavailable.BackendId = "a-unavailable";
		Unavailable.UserData = &FailedCreations;
		Unavailable.Create = [](const auto &, void *Data, std::string &Failure) -> void *
		{
			++*static_cast<int *>(Data);
			Failure = "test backend unavailable";
			return nullptr;
		};
		Selected = MakeRegisteredServiceFactories({Provider, Unavailable});
		auto First = Selected.TextLayout("test-layout", Error);
		auto Second = Selected.TextLayout("test-layout", Error);
		Require(First && Second == First && Created == 1, "registered layout factory did not share a live immutable service instance");
		auto Automatic = Selected.TextLayout("auto", Error);
		Require(Automatic == First && Created == 1 && FailedCreations == 1,
		    "automatic selection must skip unavailable candidates and share the named live service");
		Require(!Selected.TextLayout("a-unavailable", Error) && Created == 1 && FailedCreations == 2,
		    "explicit unavailable backend must not fall through to the live alternative");
		Require(!Selected.TextLayout("none", Error) && Created == 1, "disabled optional service must not invoke a factory");
		Require(!Selected.TextLayout("other-layout", Error) && Error.find("text-layout/other-layout") != std::string::npos,
		    "unknown layout backend did not identify the missing service");
		First.reset();
		Second.reset();
		Automatic.reset();
		Require(Selected.TextLayout("test-layout", Error) && Created == 2, "layout factory cache retained an unused service");
		Provider.ContractVersion = "invalid";
		Selected = MakeRegisteredServiceFactories({Provider});
		Require(!Selected.TextLayout("test-layout", Error) && Error.find("contract_mismatch") != std::string::npos && Created == 2,
		    "invalid layout contract reached the provider factory");
	}
	void CheckScriptApplication()
	{
		struct FHost final : IEngineHost
		{
			void OnPrintLine(std::string_view) override
			{
			}
			void OnDiagnosticLine(std::string_view Text) override
			{
				std::cerr << Text << '\n';
			}
		} Host;
		VeroScriptSession Session(Host);
		VeroScript::Test::Configure(Session);
		auto State = std::make_shared<FState>();
		auto Platform = std::make_shared<FPlatform>(State);
		class FFonts final : public Font::IService
		{
		public:
			const char *GetBackendId() const noexcept override
			{
				return "test-font";
			}
			std::shared_ptr<Font::IFace> Load(const std::vector<std::uint8_t> &, std::int32_t, std::string &Failure,
			    std::int32_t) const override
			{
				Failure = "test.unused_font_load";
				return {};
			}
			bool GetVariations(const std::vector<std::uint8_t> &, std::int32_t, std::vector<Font::FVariation> &,
			    std::string &Failure) const override
			{
				Failure = "test.unused_font_variations";
				return false;
			}
		};
		int FontCreations = 0;
		FScriptServices Services;
		Services.Application = Factories(State, Platform);
		Services.Application.Font = [&FontCreations](const auto &Name, auto &)
		{
			Require(Name == Font::DefaultBackendId || Name == "test-font", "unexpected font backend selection");
			++FontCreations;
			return std::make_shared<FFonts>();
		};
		Services.Application.TextLayout = [](const auto &Name, auto &)
		{
			Require(Name == "test-layout", "script text-layout selection did not override the CLI configuration");
			return std::make_shared<FTestLayouts>();
		};
		std::string Error;
		FEngineConfig Config;
		VeroScript::Test::Configure(Config);
		Config.StdlibSearchPaths.push_back(VEROSCRIPT_GUI_STDLIB);
		FToolOptions ToolOptions;
		auto Tools = CreateCommandLineService(ToolOptions);
		auto Registration = Tools->CreateRegistration();
		FCommandLineContext CommandContext;
		Require(Registration.Module.Configure(CommandContext,
		            {{"platform-backend", {"ignored-by-explicit-script"}},
		                {"graphics-backend", {"drawing-provider"}},
		                {"gui-backend", {"layout-provider"}},
		                {"text-layout-backend", {"ignored-by-explicit-script"}}},
		            Registration.Module.UserData, Error),
		    Error);
		Require(Registration.RegisterBindings(Session.GetBindingRegistry(), Error), Error);
		// The package host discovers providers after it has registered GUI bindings.
		Registration.SetRuntimeServices(std::move(Services));
		Require(Registration.ConfigureEngine(Config, nullptr, Error), Error);
		Session.ApplyConfig(Config);
		auto Loaded = Session.LoadSource(R"vs(
void main()
{
    VS::Gui::ApplicationOptions options = VS::Gui::ApplicationOptions();
    options.PlatformBackend = "window-provider";
    options.TextLayoutBackend = "test-layout";
    VS::Gui::Application application = VS::Gui::Application(options);
    int count = 2;
    std::attribute<double> amount = std::attribute<double>();
    amount.bind([&count]()->double { return count; });
    VS::Gui::Widget root = VS::Gui::Widget::Create().Gap(amount);
    root.Subscribe("pointer-down", [&count, application](VS::Gui::Widget sender, VS::Gui::Event event) mutable ->void
    {
        assert(sender == event.Target, "application routed the wrong target");
        count = 6;
        application.RequestStop();
    });
    application.SetRoot(root);
    application.Run();
    assert(application.IsOpen() && root.GetGap() == 6, "Run did not synchronize after the callback");
    application.Close();
    assert(!application.IsOpen(), "application remained open");
    VS::Font::Service fonts = VS::Font::Service::Create("test-font");
    VS::Gui::Application animated = VS::Gui::Application(options);
    try
    {
        int frames = 0;
        std::attribute<double> frameGap = std::attribute<double>();
        frameGap.bind([&frames]()->double { return frames; });
        VS::Gui::Widget animatedRoot = VS::Gui::Widget::Create().Gap(frameGap);
        animated.SetRoot(animatedRoot);
        animated.Tick([&frames]()->void { frames++; });
        assert(frames == 2 && animatedRoot.GetGap() == 2,
               "Initial Tick must invoke the hook for bootstrap and event-phase synchronization");
        animated.Tick([&frames]()->void { frames++; });
        assert(frames == 3 && animatedRoot.GetGap() == 3,
               "Tick with an existing layout invoked the hook more than once");
        animated.Run([&frames, animated]() mutable ->void
        {
            frames++;
            if (frames == 5) animated.RequestStop();
        });
        assert(frames == 5 && animated.IsOpen() && animatedRoot.GetGap() == 5,
               "Run frame hook lost pacing, stop or synchronization semantics");
    }
    finally { animated.Close(); }
}
)vs",
		    "script-application.vs");
		Require(Loaded.bSuccess, Loaded.Error.Message);
		Platform::FEvent Event;
		Event.Type = Platform::EEventType::PointerDown;
		Event.WindowId = 1;
		Event.Button = 1;
		State->Events.push_back(Event);
		const auto Result = Session.Run();
		Require(Result.bSuccess, Result.Error.Message);
		Require(FontCreations == 3, "late provider discovery did not reach applications and standalone Font bindings");
		Require(State->Closed == std::vector<std::string>{"gui", "surface", "device", "window", "gui", "surface", "device", "window"},
		    "script application did not release native resources");
		Require(State->Waits.size() >= 3, "script Run frame hook bypassed the event-wait loop");
	}
	#endif
	void CheckDesktopDropAndFileDialogs()
	{
		auto State = std::make_shared<FState>();
		State->bFileDialogs = false;
		State->bExtendedControls = true;
		auto Platform = std::make_shared<FPlatform>(State);
		auto Settings = Options();
		Settings.Window.Width = 100;
		Settings.Window.Height = 100;
		std::string Error;
		auto App = FApplication::Create(Settings, Factories(State, Platform), Error);
		Require(App != nullptr, Error);

		auto Root = FWidget::Create();
		auto DropZone = FWidget::Create();
		Require(Root && DropZone, "failed to create drop test widgets");
		Require(Root->SetId("root", Error) && DropZone->SetId("drop-zone", Error), Error);
		Require(Root->AddChild(DropZone, Error), Error);
		Require(App->SetRoot(Root, Error), Error);

		std::vector<std::string> Log;
		Root->Subscribe(Platform::EEventType::DropFiles, false, [&](FEvent &Event)
		{
			Log.push_back("root-files:" + std::to_string(Event.Input.Paths.size()) + ":" +
			    (Event.Input.bHasPosition ? "pos" : "nopos"));
		}, Error);
		DropZone->Subscribe(Platform::EEventType::DropFiles, false, [&](FEvent &Event)
		{
			Log.push_back("zone-files:" + Event.Input.Paths[0]);
			Event.StopPropagation();
		}, Error);
		Root->Subscribe(Platform::EEventType::DropText, false, [&](FEvent &Event)
		{
			Log.push_back("root-text:" + Event.Input.Text);
		}, Error);
		DropZone->Subscribe(Platform::EEventType::DropCancelled, false, [&](FEvent &)
		{
			Log.push_back("zone-cancelled");
		}, Error);
		Root->Subscribe(Platform::EEventType::DropCancelled, false, [&](FEvent &)
		{
			Log.push_back("root-cancelled");
		}, Error);

		Require(App->Tick(Error), Error);

		// Batch 1: with coords.
		Platform::FEvent Pos;
		Pos.Type = Platform::EEventType::DropPosition;
		Pos.WindowId = 1;
		Pos.bHasPosition = true;
		Pos.X = 10;
		Pos.Y = 10;
		State->Events.push_back(Pos);

		Platform::FEvent Files1;
		Files1.Type = Platform::EEventType::DropFiles;
		Files1.WindowId = 1;
		Files1.bHasPosition = true;
		Files1.X = 10;
		Files1.Y = 10;
		Files1.Paths = {"first.txt", "second.txt"};
		State->Events.push_back(Files1);

		// Batch 2: without coords -> must deliver to root window-level entry, never reusing batch 1 coords.
		Platform::FEvent Files2;
		Files2.Type = Platform::EEventType::DropFiles;
		Files2.WindowId = 1;
		Files2.bHasPosition = false;
		Files2.Paths = {"third.txt"};
		State->Events.push_back(Files2);

		// Foreign window drop must be ignored.
		Platform::FEvent Foreign = Files2;
		Foreign.WindowId = 99;
		State->Events.push_back(Foreign);

		// Text drop is distinct from file drop.
		Platform::FEvent TextDrop;
		TextDrop.Type = Platform::EEventType::DropText;
		TextDrop.WindowId = 1;
		TextDrop.Text = "dragged-text";
		State->Events.push_back(TextDrop);

		// Position hover followed by cancel notifies both hovered target (if hit) and bubbles to root.
		State->Events.push_back(Pos);
		Platform::FEvent CancelDrop;
		CancelDrop.Type = Platform::EEventType::DropCancelled;
		CancelDrop.WindowId = 1;
		State->Events.push_back(CancelDrop);

		Require(App->Tick(Error), Error);
		Require(Log.size() >= 4 && (Log[0] == "root-files:2:pos" || Log[0] == "zone-files:first.txt"),
		    "unexpected drop batch 1 routing");
		Require(Log[1] == "root-files:1:nopos", "no-position drop did not use window-level root entry");
		Require(Log[2] == "root-text:dragged-text", "text drop was not delivered as distinct DropText");
		Require(Log.back() == "root-cancelled", "drop cancellation did not notify cleanup");

		// Modal scope blocks positioned drop outside modal and routes no-position drop to modal root.
		auto Modal = FWidget::Create();
		Require(Modal && Modal->SetId("modal", Error), Error);
		FControlOptions ModalControl;
		ModalControl.Kind = EControlKind::Popup;
		ModalControl.bOpen = true;
		ModalControl.bModal = true;
		Require(Modal->SetControlOptions(ModalControl, Error) && Root->AddChild(Modal, Error), Error);
		int ModalDrops = 0;
		Modal->Subscribe(Platform::EEventType::DropFiles, false, [&](FEvent &Event)
		{
			++ModalDrops;
			Event.StopPropagation();
		}, Error);
		Require(App->Tick(Error), Error);
		const auto LogBeforeModal = Log.size();
		State->Events.push_back(Files2); // no-position -> routes to Modal
		Require(App->Tick(Error), Error);
		Require(ModalDrops == 1 && Log.size() == LogBeforeModal,
		    "no-position drop while modal is open did not respect modal scope");

		// File dialog unavailable when capability is false.
		Platform::EFileDialogStatus ObservedStatus = Platform::EFileDialogStatus::Error;
		std::uint64_t RequestId = 999;
		Platform::FFileDialogOptions DialogOptions;
		DialogOptions.Kind = Platform::EFileDialogKind::OpenFile;
		Require(App->GetContext()->ShowFileDialog(DialogOptions,
		            [&](const Platform::FFileDialogResult &Res) { ObservedStatus = Res.Status; }, RequestId, Error),
		    Error);
		Require(ObservedStatus == Platform::EFileDialogStatus::Unavailable && RequestId == 0,
		    "unavailable file dialog did not report Unavailable status");
		Require(App->Close(Error), Error);

		// Test with bFileDialogs = true: success, busy duplicate, cancel, error, reopen, and close invalidation.
		auto DialogState = std::make_shared<FState>();
		DialogState->bFileDialogs = true;
		auto DialogPlatform = std::make_shared<FPlatform>(DialogState);
		auto DialogApp = FApplication::Create(Settings, Factories(DialogState, DialogPlatform), Error);
		Require(DialogApp != nullptr, Error);
		auto DialogRoot = FWidget::Create();
		Require(DialogRoot && DialogRoot->SetId("dialog-root", Error) && DialogApp->SetRoot(DialogRoot, Error), Error);
		Require(DialogApp->Tick(Error), Error);

		std::vector<Platform::FFileDialogResult> Results;
		std::uint64_t Req1 = 0;
		DialogOptions.Kind = Platform::EFileDialogKind::OpenFile;
		DialogOptions.bAllowMultiple = true;
		Require(DialogApp->GetContext()->ShowFileDialog(DialogOptions,
		            [&](const Platform::FFileDialogResult &Res) { Results.push_back(Res); }, Req1, Error),
		    Error);
		Require(Req1 == 1, "expected first dialog request id 1");

		std::uint64_t DupReq = 0;
		Require(!DialogApp->GetContext()->ShowFileDialog(DialogOptions,
		            [&](const Platform::FFileDialogResult &) {}, DupReq, Error) &&
		        Error.find("busy") != std::string::npos,
		    "duplicate active file dialog was not rejected as busy");

		Platform::FFileDialogResult Res1;
		Res1.RequestId = Req1;
		Res1.WindowId = 1;
		Res1.Kind = Platform::EFileDialogKind::OpenFile;
		Res1.Status = Platform::EFileDialogStatus::Success;
		Res1.Paths = {"C:/alpha.txt", "C:/beta.txt"};
		DialogState->DialogResults.push_back(Res1);
		Require(DialogApp->Tick(Error), Error);
		Require(Results.size() == 1 && Results[0].Status == Platform::EFileDialogStatus::Success &&
		        Results[0].Paths.size() == 2 && Results[0].Paths[0] == "C:/alpha.txt",
		    "file dialog success result was not delivered once in order");

		std::uint64_t Req2 = 0;
		DialogOptions.Kind = Platform::EFileDialogKind::OpenFolder;
		DialogOptions.bAllowMultiple = false;
		Require(DialogApp->GetContext()->ShowFileDialog(DialogOptions,
		            [&](const Platform::FFileDialogResult &Res) { Results.push_back(Res); }, Req2, Error),
		    Error);
		Platform::FFileDialogResult Res2;
		Res2.RequestId = Req2;
		Res2.WindowId = 1;
		Res2.Kind = Platform::EFileDialogKind::OpenFolder;
		Res2.Status = Platform::EFileDialogStatus::Cancelled;
		DialogState->DialogResults.push_back(Res2);
		Require(DialogApp->Tick(Error), Error);
		Require(Results.size() == 2 && Results[1].Status == Platform::EFileDialogStatus::Cancelled,
		    "reopened file dialog cancel result failed");

		std::uint64_t ReqErr = 0;
		DialogOptions.Kind = Platform::EFileDialogKind::SaveFile;
		Require(DialogApp->GetContext()->ShowFileDialog(DialogOptions,
		            [&](const Platform::FFileDialogResult &Res) { Results.push_back(Res); }, ReqErr, Error),
		    Error);
		Platform::FFileDialogResult ResErr;
		ResErr.RequestId = ReqErr;
		ResErr.WindowId = 1;
		ResErr.Kind = Platform::EFileDialogKind::SaveFile;
		ResErr.Status = Platform::EFileDialogStatus::Error;
		ResErr.Error = "sdl3.file_dialog_failed: synthetic";
		DialogState->DialogResults.push_back(ResErr);
		Require(DialogApp->Tick(Error), Error);
		Require(Results.size() == 3 && Results[2].Status == Platform::EFileDialogStatus::Error &&
		        Results[2].Error == "sdl3.file_dialog_failed: synthetic",
		    "file dialog error status was not delivered");

		std::uint64_t Req3 = 0;
		bool bLateInvoked = false;
		Require(DialogApp->GetContext()->ShowFileDialog(DialogOptions,
		            [&](const Platform::FFileDialogResult &) { bLateInvoked = true; }, Req3, Error),
		    Error);
		Require(DialogApp->Close(Error), Error);
		Require(DialogState->DialogCancelCount >= 1 && !bLateInvoked,
		    "closing application did not cancel pending file dialog requests");

		// GUI-03: Provider generation, window, kind, duplicate ID, and re-entrant Show ownership isolation.
		{
			auto GuardState = std::make_shared<FState>();
			GuardState->bFileDialogs = false;
			auto GuardPlatform = std::make_shared<FPlatform>(GuardState);
			auto GuardApp = FApplication::Create(Settings, Factories(GuardState, GuardPlatform), Error);
			Require(GuardApp != nullptr, Error);
			auto Ctx = GuardApp->GetContext();

			// 1. Two providers with distinct generations issuing identical RequestId=1 on same window/kind.
			int CancelACount = 0, CallbackACount = 0, CallbackBCount = 0;
			FFileDialogServices ServiceA;
			ServiceA.ProviderGeneration = 10;
			ServiceA.Show = [](const Platform::FFileDialogOptions&, std::uint64_t& OutId, std::string&)
			{
				OutId = 1;
				return true;
			};
			ServiceA.CancelAll = [&](std::string&) { ++CancelACount; return true; };
			Require(Ctx->SetFileDialogServices(ServiceA, Error) && Ctx->GetFileDialogProviderGeneration() == 10, Error);

			std::uint64_t ReqA = 0;
			DialogOptions.Kind = Platform::EFileDialogKind::OpenFile;
			Require(Ctx->ShowFileDialog(DialogOptions,
			            [&](const Platform::FFileDialogResult&) { ++CallbackACount; }, ReqA, Error) && ReqA == 1, Error);

			// Duplicate RequestId in same generation must be rejected without overwriting original callback.
			std::uint64_t DupId = 0;
			Require(!Ctx->ShowFileDialog(DialogOptions, [&](const Platform::FFileDialogResult&) {}, DupId, Error) &&
			        Error == "gui.duplicate_file_dialog_request",
			    "duplicate file dialog RequestId in same generation was not rejected: " + Error);

			// Replacing with untagged provider while requests are pending must be rejected.
			FFileDialogServices Untagged;
			Untagged.Show = [](const Platform::FFileDialogOptions&, std::uint64_t& OutId, std::string&) { OutId = 1; return true; };
			Require(!Ctx->SetFileDialogServices(Untagged, Error) && Error.find("gui.file_dialog_busy") != std::string::npos,
			    "untagged provider replacement during pending dialog was not rejected: " + Error);

			// Replacing with distinct ProviderGeneration=20 cancels ServiceA and isolates stale results.
			FFileDialogServices ServiceB;
			ServiceB.ProviderGeneration = 20;
			ServiceB.Show = [](const Platform::FFileDialogOptions&, std::uint64_t& OutId, std::string&)
			{
				OutId = 1;
				return true;
			};
			Require(Ctx->SetFileDialogServices(ServiceB, Error) && CancelACount == 1 &&
			        Ctx->GetFileDialogProviderGeneration() == 20, Error);

			std::uint64_t ReqB = 0;
			Require(Ctx->ShowFileDialog(DialogOptions,
			            [&](const Platform::FFileDialogResult&) { ++CallbackBCount; }, ReqB, Error) && ReqB == 1, Error);

			// Stale result from ServiceA (gen 10), untagged (gen 0), wrong window (99), wrong kind (SaveFile) must ALL be ignored.
			Platform::FFileDialogResult StaleA;
			StaleA.RequestId = 1; StaleA.WindowId = 1; StaleA.ProviderGeneration = 10;
			StaleA.Kind = Platform::EFileDialogKind::OpenFile; StaleA.Status = Platform::EFileDialogStatus::Success;
			Require(Ctx->CompleteFileDialog(StaleA, Error) && CallbackACount == 0 && CallbackBCount == 0,
			    "stale provider generation result consumed active callback");

			Platform::FFileDialogResult UntaggedRes = StaleA;
			UntaggedRes.ProviderGeneration = 0;
			Require(Ctx->CompleteFileDialog(UntaggedRes, Error) && CallbackBCount == 0,
			    "untagged result matched generation-tagged provider");

			Platform::FFileDialogResult WrongWindow = StaleA;
			WrongWindow.ProviderGeneration = 20; WrongWindow.WindowId = 99;
			Require(Ctx->CompleteFileDialog(WrongWindow, Error) && CallbackBCount == 0,
			    "wrong-window result matched active callback");

			Platform::FFileDialogResult WrongKind = StaleA;
			WrongKind.ProviderGeneration = 20; WrongKind.Kind = Platform::EFileDialogKind::SaveFile;
			Require(Ctx->CompleteFileDialog(WrongKind, Error) && CallbackBCount == 0,
			    "wrong-kind result matched active callback");

			// Matching ServiceB result delivers exactly once.
			Platform::FFileDialogResult MatchB = StaleA;
			MatchB.ProviderGeneration = 20;
			Require(Ctx->CompleteFileDialog(MatchB, Error) && CallbackBCount == 1 && CallbackACount == 0,
			    "matching provider generation result did not deliver once");
			Require(Ctx->CompleteFileDialog(MatchB, Error) && CallbackBCount == 1,
			    "duplicate completion delivered twice");

			// 2. Re-entrant Show callback switching provider must reject stale registration.
			FFileDialogServices ReentrantSwitch;
			ReentrantSwitch.ProviderGeneration = 30;
			ReentrantSwitch.Show = [&](const Platform::FFileDialogOptions&, std::uint64_t& OutId, std::string&)
			{
				std::string SwapErr;
				FFileDialogServices Replacement;
				Replacement.ProviderGeneration = 31;
				(void)Ctx->SetFileDialogServices(std::move(Replacement), SwapErr);
				OutId = 7;
				return true;
			};
			Require(Ctx->SetFileDialogServices(ReentrantSwitch, Error), Error);
			std::uint64_t StaleReq = 0;
			Require(!Ctx->ShowFileDialog(DialogOptions, [&](const Platform::FFileDialogResult&) {}, StaleReq, Error) &&
			        Error == "gui.file_dialog_provider_changed" && StaleReq == 0,
			    "re-entrant provider change during Show did not reject stale request: " + Error);

			Require(GuardApp->Close(Error), Error);
		}
	}

	#if VEROSCRIPT_GUI_SCRIPTING_TESTS
	void CheckRegisteredProviderContextAndReaderPriority()
	{
		// GUI-04: MakeRegisteredServiceFactories forwards per-service ServiceConfiguration and ServiceResources,
		// preserves assembly-environment SelectedBackends, and preserves explicit FBackendOptions::ReadResource.
		std::string Error;
		struct FStaticResourceProvider final : IResourceProvider
		{
			std::string Payload;
			bool Read(const FResourceRequest& Req, const FResourceWork&, FResourceData& Out, std::string&) const override
			{
				if (Req.Path == "shared.txt")
				{
					Out.bExists = true;
					Out.Bytes.assign(Payload.begin(), Payload.end());
					Out.ContentIdentity = Payload;
				}
				return true;
			}
		};

		const FResourceRequest SharedReq{"res-prov", "res.mod", "data", "shared.txt"};
		const std::string SharedDepId = MakeResourceDependencyId(SharedReq, "entry");
		auto ResOwner = std::make_shared<int>(1);

		auto ResProvider = std::make_shared<FStaticResourceProvider>();
		ResProvider->Payload = "from-service-resources";
		FModuleEnvironmentDesc ResDesc;
		ResDesc.EntryOwnerId = "entry";
		ResDesc.Scopes = {{"entry", {"res-owner"}}, {"res-owner", {}}};
		ResDesc.SelectedBackends = {{Platform::ServiceId, "wrong-backend"}};
		ResDesc.Resources.push_back({ResOwner, ResProvider, "res-prov", "res-owner", "v1", {"res.mod"}});
		auto ServiceResourcesEnv = FModuleEnvironment::Create(std::move(ResDesc), Error);
		Require(ServiceResourcesEnv != nullptr, Error);

		auto AsmProvider = std::make_shared<FStaticResourceProvider>();
		AsmProvider->Payload = "from-assembly-env";
		FModuleEnvironmentDesc AssemblyDesc;
		AssemblyDesc.EntryOwnerId = "entry";
		AssemblyDesc.Scopes = {{"entry", {"res-owner"}}, {"res-owner", {}}};
		AssemblyDesc.SelectedBackends = {
		    {Platform::ServiceId, "cfg-plat"},
		    {Graphics::ServiceId, "cfg-gfx"},
		    {Gui::ServiceId, "cfg-gui"},
		};
		AssemblyDesc.ServiceConfiguration[Platform::ServiceId] = {{"pump-mode", "external"}, {"svc", "plat"}};
		AssemblyDesc.ServiceConfiguration[Graphics::ServiceId] = {{"svc", "gfx"}};
		AssemblyDesc.ServiceConfiguration[Gui::ServiceId] = {{"svc", "gui"}};
		AssemblyDesc.ServiceResources = ServiceResourcesEnv;
		AssemblyDesc.Resources.push_back({ResOwner, AsmProvider, "res-prov", "res-owner", "v1", {"res.mod"}});
		auto AssemblyEnv = FModuleEnvironment::Create(std::move(AssemblyDesc), Error);
		Require(AssemblyEnv != nullptr, Error);

		struct FCaptureState
		{
			std::shared_ptr<FState> State = std::make_shared<FState>();
			FResourceRequest SharedReq;
			std::string SharedDepId;
			std::map<std::string, std::string> ObservedPlatCfg, ObservedGfxCfg, ObservedGuiCfg;
			std::string ObservedPlatRes, ObservedGuiRes;
		};
		FCaptureState Capture;
		Capture.State->bSurface = true;
		Capture.State->bDevice = true;
		Capture.SharedReq = SharedReq;
		Capture.SharedDepId = SharedDepId;

		struct FGuiCaptureBackend final : IBackendService
		{
			FCaptureState* Capture = nullptr;
			std::unique_ptr<IBackendContext> Create(const FBackendOptions& Opts, std::string&) override
			{
				if (Opts.ReadResource && Capture)
				{
					std::vector<std::uint8_t> Bytes;
					std::string ReadErr;
					if (Opts.ReadResource(Capture->SharedDepId, Bytes, ReadErr))
					{
						Capture->ObservedGuiRes.assign(Bytes.begin(), Bytes.end());
					}
				}
				return std::make_unique<FBackend>(Capture->State);
			}
		};

		std::vector<FNativeServiceProviderDesc> Providers;
		{
			FNativeServiceProviderDesc P;
			P.ServiceId = Platform::ServiceId; P.BackendId = "cfg-plat";
			P.ContractId = Platform::ContractId; P.ContractVersion = Platform::ContractVersion;
			P.Owner = ResOwner;
			P.UserData = &Capture;
			P.Create = [](const FNativeServiceCreateContext& Ctx, void* User, std::string&) -> void*
			{
				auto* Cap = static_cast<FCaptureState*>(User);
				Cap->ObservedPlatCfg = Ctx.Configuration;
				if (Ctx.Environment)
				{
					FResourceData Data;
					std::string ReadErr;
					if (Ctx.Environment->ReadResource(Cap->SharedReq, "entry", {}, Data, ReadErr) && Data.bExists)
					{
						Cap->ObservedPlatRes.assign(Data.Bytes.begin(), Data.Bytes.end());
					}
				}
				return new FPlatform(Cap->State);
			};
			P.Destroy = [](void* Ptr, void*) { delete static_cast<FPlatform*>(Ptr); };
			Providers.push_back(P);
		}
		{
			FNativeServiceProviderDesc G;
			G.ServiceId = Graphics::ServiceId; G.BackendId = "cfg-gfx";
			G.ContractId = Graphics::ContractId; G.ContractVersion = Graphics::ContractVersion;
			G.Owner = ResOwner;
			G.UserData = &Capture;
			G.Create = [](const FNativeServiceCreateContext& Ctx, void* User, std::string&) -> void*
			{
				auto* Cap = static_cast<FCaptureState*>(User);
				Cap->ObservedGfxCfg = Ctx.Configuration;
				return new FGraphics(Cap->State);
			};
			G.Destroy = [](void* Ptr, void*) { delete static_cast<FGraphics*>(Ptr); };
			Providers.push_back(G);
		}
		{
			FNativeServiceProviderDesc B;
			B.ServiceId = Gui::ServiceId; B.BackendId = "cfg-gui";
			B.ContractId = Gui::ContractId; B.ContractVersion = Gui::ContractVersion;
			B.Owner = ResOwner;
			B.UserData = &Capture;
			B.Create = [](const FNativeServiceCreateContext& Ctx, void* User, std::string&) -> void*
			{
				auto* Cap = static_cast<FCaptureState*>(User);
				Cap->ObservedGuiCfg = Ctx.Configuration;
				auto* Svc = new FGuiCaptureBackend();
				Svc->Capture = Cap;
				return static_cast<IBackendService*>(Svc);
			};
			B.Destroy = [](void* Ptr, void*) { delete static_cast<IBackendService*>(Ptr); };
			Providers.push_back(B);
		}

		auto RegFactories = MakeRegisteredServiceFactories(Providers, AssemblyEnv);
		Require(RegFactories.DefaultBackend(Platform::ServiceId) == "cfg-plat",
		    "DefaultBackend did not use assembly environment SelectedBackends");
		auto Plat = RegFactories.Platform("auto", Error);
		Require(Plat != nullptr, Error);
		Require(Capture.ObservedPlatCfg.count("pump-mode") && Capture.ObservedPlatCfg["pump-mode"] == "external" &&
		        Capture.ObservedPlatCfg["svc"] == "plat",
		    "Platform provider did not receive per-service ServiceConfiguration");
		Require(Capture.ObservedPlatRes == "from-service-resources",
		    "Platform provider did not receive ServiceResources environment: " + Capture.ObservedPlatRes);

		auto Gfx = RegFactories.Graphics("auto", Error);
		Require(Gfx != nullptr && Capture.ObservedGfxCfg.size() == 1 && Capture.ObservedGfxCfg["svc"] == "gfx",
		    "Graphics provider did not receive isolated ServiceConfiguration");

		// Default Gui ReadResource falls back to ServiceResources.
		FBackendOptions DefaultOpts;
		auto GuiDefault = RegFactories.Gui("auto", DefaultOpts, Error);
		Require(GuiDefault != nullptr && Capture.ObservedGuiCfg["svc"] == "gui" &&
		        Capture.ObservedGuiRes == "from-service-resources",
		    "Gui factory did not use ServiceResources for default ReadResource: " + Capture.ObservedGuiRes);
		Require(GuiDefault->Close(Error), Error);

		// Explicit caller FBackendOptions::ReadResource MUST be preserved (never silently overwritten).
		Capture.ObservedGuiRes.clear();
		FBackendOptions ExplicitOpts;
		ExplicitOpts.ReadResource = [](const std::string&, std::vector<std::uint8_t>& Bytes, std::string&)
		{
			const std::string Payload = "from-explicit-caller";
			Bytes.assign(Payload.begin(), Payload.end());
			return true;
		};
		auto GuiExplicit = RegFactories.Gui("auto", ExplicitOpts, Error);
		Require(GuiExplicit != nullptr && Capture.ObservedGuiRes == "from-explicit-caller",
		    "Gui factory overwrote explicit caller FBackendOptions::ReadResource: " + Capture.ObservedGuiRes);
		Require(GuiExplicit->Close(Error), Error);
	}
	#endif
} // namespace

int main()
{
	try
	{
		CheckApplication();
		CheckBackendDefaults();
		CheckTextLayoutSelection();
		CheckPointerAssembly();
		CheckFailuresAndRetirement();
		CheckCleanupExceptions();
		CheckRun();
		CheckFramePacing();
		CheckDesktopDropAndFileDialogs();
		#if VEROSCRIPT_GUI_SCRIPTING_TESTS
		CheckRegisteredProviderContextAndReaderPriority();
		CheckOptionalRegisteredResources();
		CheckScriptApplication();
		#endif
		std::cout << "GUI application assembly, close routing and ownership passed\n";
		return 0;
	}
	catch (const std::exception &Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
