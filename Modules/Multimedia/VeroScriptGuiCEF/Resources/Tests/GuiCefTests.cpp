// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiCef.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui;
	using namespace VeroScript::Gui::CefExt;

	void Require(bool Cond, const std::string& Msg)
	{
		if (!Cond)
		{
			throw std::runtime_error(Msg);
		}
	}

	class FTestTexture final : public Graphics::ITexture
	{
	public:
		explicit FTestTexture(Graphics::FTextureOptions Opts) : Options_(Opts) {}
		bool IsOpen() const noexcept override { return bOpen_; }
		Graphics::FTextureOptions GetOptions() const noexcept override { return Options_; }
		bool Close(std::string& Error) override
		{
			Error.clear();
			bOpen_ = false;
			++CloseCount;
			return true;
		}
		std::int64_t GetWidth() const noexcept { return Options_.Width; }
		std::int64_t GetHeight() const noexcept { return Options_.Height; }
		int UpdateCount = 0;
		int CloseCount = 0;
		std::vector<std::uint8_t> LastPixels;

	private:
		Graphics::FTextureOptions Options_;
		bool bOpen_ = true;
	};

	class FTestGraphicsDevice final : public Graphics::IDevice
	{
	public:
		bool IsOpen() const noexcept override { return bOpen_; }
		std::string GetDriver() const override { return "test"; }
		Graphics::FCapabilities GetCapabilities() const noexcept override { return {}; }
		std::uint64_t GetGeneration() const noexcept override { return 1; }
		std::shared_ptr<Graphics::ITexture> CreateTexture(const Graphics::FTextureOptions& Options,
		                                                  std::string& Error) override
		{
			Error.clear();
			return std::make_shared<FTestTexture>(Options);
		}
		std::shared_ptr<Graphics::ISurface> CreateSurface(std::shared_ptr<Platform::IWindow>,
		                                                  std::string& Error) override
		{
			Error = "unsupported";
			return nullptr;
		}
		bool ClearTexture(const std::shared_ptr<Graphics::ITexture>&, const Graphics::FColor&,
		                  std::string& Error) override
		{
			Error.clear();
			return true;
		}
		bool Present(const std::shared_ptr<Graphics::ISurface>&, const Graphics::FColor&, bool& bPresented,
		             std::string& Error) override
		{
			Error.clear();
			bPresented = true;
			return true;
		}
		bool ReadTexture(const std::shared_ptr<Graphics::ITexture>&, std::vector<std::uint8_t>&,
		                 std::string& Error) override
		{
			Error = "unsupported";
			return false;
		}
		bool WaitIdle(std::string& Error) override { Error.clear(); return true; }
		bool Close(std::string& Error) override { Error.clear(); bOpen_ = false; return true; }
		std::shared_ptr<Graphics::ISampler> CreateSampler(const Graphics::FSamplerOptions&,
		                                                  std::string& Error) override
		{
			Error = "unsupported";
			return nullptr;
		}
		bool UpdateTexture(const std::shared_ptr<Graphics::ITexture>& Texture, std::int64_t, std::int64_t,
		                   std::int64_t, std::int64_t, const std::vector<std::uint8_t>& Pixels,
		                   std::string& Error) override
		{
			Error.clear();
			auto Stub = std::dynamic_pointer_cast<FTestTexture>(Texture);
			if (!Stub || !Stub->IsOpen())
			{
				Error = "test.invalid_texture";
				return false;
			}
			Stub->LastPixels = Pixels;
			++Stub->UpdateCount;
			return true;
		}
		std::shared_ptr<Graphics::IRenderer2D> CreateRenderer2D(std::string& Error) override
		{
			Error = "unsupported";
			return nullptr;
		}

	private:
		bool bOpen_ = true;
	};

	class FTestGuiBackend final : public IBackendContext
	{
	public:
		FCapabilities GetCapabilities() const noexcept override
		{
			FCapabilities Caps;
			Caps.bLayout = true;
			Caps.bRendering = true;
			Caps.bText = true;
			return Caps;
		}
		bool Synchronize(const FViewport&, const std::vector<FBackendNode>& Nodes, std::string& Error) override
		{
			Error.clear();
			Nodes_ = Nodes;
			return true;
		}
		bool Update(double, std::vector<FLayoutBox>& Layout, std::string& Error) override
		{
			Error.clear();
			Layout.clear();
			double X = 0.0;
			for (const auto& N : Nodes_)
			{
				FLayoutBox Box;
				Box.Id = N.Id;
				if (N.Parent == 0)
				{
					Box.Border = {0, 0, 800, 400};
					Box.Content = {0, 0, 800, 400};
				}
				else
				{
					Box.Border = {X, 0, 320, 240};
					Box.Content = {X, 0, 320, 240};
					X += 340.0;
				}
				Layout.push_back(Box);
			}
			return true;
		}
		bool Render(bool& bPresented, std::string& Error) override { Error.clear(); bPresented = true; return true; }
		bool Close(std::string& Error) override { Error.clear(); return true; }

	private:
		std::vector<FBackendNode> Nodes_;
	};

	void TestDynamicExtensionAndMissingHelperDiagnostic()
	{
		std::string Error;
		// 1. Dynamic extension load & unload via FGuiExtensionRegistry (GUI-28)
		FGuiExtensionRegistry Registry;
		auto Host = CreateGuiExtensionHostBridge();
		std::string PkgName;
		Require(Registry.LoadDynamicExtension(VEROSCRIPT_GUI_CEF_MODULE_PATH, Host, PkgName, Error),
		        "LoadDynamicExtension failed: " + Error);
		Require(PkgName == "vs-gui-cef", "Unexpected package name: " + PkgName);

		std::shared_ptr<FWidget> DynWidget;
		Require(Registry.CreateExtensionWidget("vs-gui-cef", "CefView", DynWidget, Error) && DynWidget != nullptr,
		        "CreateExtensionWidget failed: " + Error);
		Require(Registry.UnloadExtension("vs-gui-cef", Error), "UnloadExtension failed: " + Error);

		// 2. Missing helper/component diagnostic
		Cef::FServiceConfig BadCfg;
		BadCfg.HelperExecutablePath = "Z:/nonexistent_cef_path/VeroScriptCefHelper.exe";
		BadCfg.ResourcesDirPath = "Z:/nonexistent_cef_path";
		const auto Diag = Cef::FBrowserService::ProbeRuntime(BadCfg);
		Require(!Diag.bHelperFound && !Diag.MissingComponents.empty(), "Expected missing CEF helper diagnostic");

		FCefViewOptions Opts;
		auto UnavailView = FCefViewWidget::Create(nullptr, Opts, Error);
		Require(UnavailView != nullptr, "Unavailable CefView should create diagnostic placeholder");
		const auto Status = UnavailView->GetStatus();
		Require(!Status.bSessionActive && !Status.DiagnosticMessage.empty(),
		        "Expected unavailable CEF diagnostic message");
		UnavailView->Close();
		std::cout << "[PASS] VeroScriptGuiCEF dynamic module & missing-helper diagnostic\n";
	}

#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK && defined(VEROSCRIPT_CEF_HELPER_PATH)
	void TestLiveCefOffscreenAndMultiInstanceIsolation()
	{
		namespace fs = std::filesystem;
		const fs::path HelperPath = VEROSCRIPT_CEF_HELPER_PATH;
		const fs::path RuntimeDir = HelperPath.parent_path();
		const fs::path CacheDir = fs::temp_directory_path() / "veroscript_gui_cef_test_cache";
		const fs::path HtmlPath = fs::temp_directory_path() / "veroscript_gui_cef_test_page.html";

		std::error_code Ec;
		fs::remove_all(CacheDir, Ec);
		fs::create_directories(CacheDir, Ec);

		{
			std::ofstream Html(HtmlPath);
			Html << R"HTML(<!DOCTYPE html>
<html>
<head><meta charset="utf-8"><title>VeroScript GuiCEF Live</title>
<style>
  html, body { margin: 0; padding: 0; width: 100%; height: 100%; background: #204080; }
  #btn { position: absolute; left: 0; top: 0; width: 320px; height: 240px; background: #e03030; }
</style>
</head>
<body>
  <div id="btn">CLICK</div>
  <script>
    document.getElementById('btn').addEventListener('click', function() {
      document.body.style.background = '#20a040';
      document.getElementById('btn').style.background = '#20a040';
      if (window.veroscript) { window.veroscript.postMessage('gui_cef_clicked'); }
    });
    window.__repaint = function(color) {
      document.getElementById('btn').style.background = color;
    };
    if (window.veroscript) { window.veroscript.postMessage('gui_cef_ready'); }
  </script>
</body>
</html>)HTML";
		}

		std::string Url = "file:///" + HtmlPath.string();
		std::replace(Url.begin(), Url.end(), '\\', '/');

		Cef::FServiceConfig Config;
		Config.HelperExecutablePath = HelperPath.string();
		Config.ResourcesDirPath = RuntimeDir.string();
		Config.LocalesDirPath = (RuntimeDir / "locales").string();
		Config.RootCachePath = CacheDir.string();
		Config.bExternalMessagePump = true;
		Config.bNoSandbox = true;

		Cef::FBrowserService Service;
		std::string Error;
		Require(Service.Initialize(Config, Error), "CEF Initialize failed: " + Error);

		auto Ctx = FContext::Create(std::make_unique<FTestGuiBackend>(), {800, 400, 1.0}, Error);
		auto Root = FWidget::Create();
		std::atomic<int> Wakeups{0};
		Require(Ctx->SetWakeupCallback([&]() { Wakeups.fetch_add(1, std::memory_order_relaxed); }, Error), Error);

		std::mutex MsgMutex;
		std::vector<std::string> Messages1, Messages2;
		auto HasMsg = [&](const std::vector<std::string>& Vec, const std::string& Target)
		{
			std::lock_guard<std::mutex> Lock(MsgMutex);
			return std::find(Vec.begin(), Vec.end(), Target) != Vec.end();
		};

		FCefViewOptions Opts1;
		Opts1.InitialUrl = Url;
		Opts1.InitialWidth = 320;
		Opts1.InitialHeight = 240;
		Opts1.OnHostMessage = [&](const std::string& M) { std::lock_guard<std::mutex> L(MsgMutex); Messages1.push_back(M); };

		FCefViewOptions Opts2;
		Opts2.InitialUrl = Url;
		Opts2.InitialWidth = 320;
		Opts2.InitialHeight = 240;
		Opts2.OnHostMessage = [&](const std::string& M) { std::lock_guard<std::mutex> L(MsgMutex); Messages2.push_back(M); };

		auto View1 = FCefViewWidget::Create(&Service, Opts1, Error);
		auto View2 = FCefViewWidget::Create(&Service, Opts2, Error);
		Require(View1 && View2, "Failed to create two FCefViewWidget instances: " + Error);

		Require(Root->AddChild(View1->GetWidget(), Error) && Root->AddChild(View2->GetWidget(), Error), Error);
		Require(Ctx->SetRoot(Root, Error) && Ctx->Update(0.0, Error), Error);
		Require(Ctx->SetIdleFrameReuseEnabled(true, Error) && Ctx->Update(0.016, Error), Error);

		auto Device = std::make_shared<FTestGraphicsDevice>();
		Require(View1->BindGraphicsDevice(Device, Error) && View2->BindGraphicsDevice(Device, Error), Error);

		auto PumpUntil = [&](auto Pred, int TimeoutMs) -> bool
		{
			const auto Deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(TimeoutMs);
			while (std::chrono::steady_clock::now() < Deadline)
			{
				std::string SyncErr;
				View1->Synchronize(SyncErr);
				View2->Synchronize(SyncErr);
				if (Pred()) return true;
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
			}
			return Pred();
		};

		// Wait for both CEF widgets to paint live BGRA8 frames into FExternalTextureSurface!
		Require(PumpUntil([&]()
		{
			auto T1 = std::dynamic_pointer_cast<FTestTexture>(View1->GetExternalTextureSurface()->GetTexture());
			auto T2 = std::dynamic_pointer_cast<FTestTexture>(View2->GetExternalTextureSurface()->GetTexture());
			return T1 && T1->UpdateCount >= 1 && T2 && T2->UpdateCount >= 1 &&
			       HasMsg(Messages1, "gui_cef_ready") && HasMsg(Messages2, "gui_cef_ready");
		}, 15000), "Timed out waiting for live CEF offscreen frames on both widgets");

		auto Tex1 = std::dynamic_pointer_cast<FTestTexture>(View1->GetExternalTextureSurface()->GetTexture());
		auto Tex2 = std::dynamic_pointer_cast<FTestTexture>(View2->GetExternalTextureSurface()->GetTexture());
		Require(Tex1 && Tex2 && Wakeups.load() >= 1, "Expected live CEF textures and RequestFrame() wakeups");

		// Verify clipped DrawTexture paint path
		FPaintContext Canvas({0, 0, 320, 240});
		Require(Canvas.PushClip({0, 0, 320, 240}, Error) &&
		        Canvas.DrawTexture({0, 0, 320, 240}, Tex1, {1, 1, 1, 1}, Error) &&
		        Canvas.PopClip(Error) &&
		        Canvas.GetMeshes().size() == 1 && Canvas.GetMeshes()[0].ExternalTexture == Tex1,
		        "Clipped DrawTexture with live CEF texture failed");

		// Forward pointer click via GUI FContext::ProcessEvent into View1!
		Platform::FEvent DownEv;
		DownEv.Type = Platform::EEventType::PointerDown;
		DownEv.WindowId = 1;
		DownEv.X = 50.0;
		DownEv.Y = 50.0;
		DownEv.Button = 1;
		bool bHandled = false;
		Require(Ctx->ProcessEvent(DownEv, bHandled, Error) && bHandled, "PointerDown forwarding failed");

		Platform::FEvent UpEv = DownEv;
		UpEv.Type = Platform::EEventType::PointerUp;
		Require(Ctx->ProcessEvent(UpEv, bHandled, Error) && bHandled, "PointerUp forwarding failed");

		Require(PumpUntil([&]() { return HasMsg(Messages1, "gui_cef_clicked"); }, 8000),
		        "Expected DOM click message from forwarded GUI pointer event");

		// Verify hide/show on View1
		Require(View1->SetHidden(true, Error) && View1->GetStatus().bHidden, "SetHidden(true) failed");
		Require(View1->SetHidden(false, Error) && !View1->GetStatus().bHidden, "SetHidden(false) failed");

		// Multi-instance close isolation: close View1 -> Tex1 closed, while View2 continues painting!
		const int View2FramesBefore = Tex2->UpdateCount;
		View1->Close();
		Require(!Tex1->IsOpen() && Tex1->CloseCount == 1, "Closing View1 must release Tex1");
		Require(View2->ExecuteJavaScript("window.__repaint('#ffff00');", Error), Error);

		Require(PumpUntil([&]()
		{
			auto CurT2 = std::dynamic_pointer_cast<FTestTexture>(View2->GetExternalTextureSurface()->GetTexture());
			return CurT2 && CurT2->UpdateCount > View2FramesBefore;
		}, 8000), "View2 failed to continue painting after View1 closed");

		View2->Close();
		PumpUntil([&]() { return Service.GetActiveSessionCount() == 0; }, 5000);
		Require(Ctx->Close(Error), Error);
		Service.Shutdown();

		std::cout << "[PASS] VeroScriptGuiCEF LIVE Win64 CEF 156.0.34 -> FExternalTextureSurface (wakeups="
		          << Wakeups.load() << ", multi-instance isolated)\n";
	}
#endif
} // namespace

int main()
{
	try
	{
		TestDynamicExtensionAndMissingHelperDiagnostic();
#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK && defined(VEROSCRIPT_CEF_HELPER_PATH)
		TestLiveCefOffscreenAndMultiInstanceIsolation();
#endif
		std::cout << "ALL VeroScriptGuiCefTests PASSED\n";
		return 0;
	}
	catch (const std::exception& Ex)
	{
		std::cerr << "FAILED: " << Ex.what() << "\n";
		return 1;
	}
}
