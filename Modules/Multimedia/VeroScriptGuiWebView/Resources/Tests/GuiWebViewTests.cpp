// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiWebView.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND) && VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND
#include "VeroScriptWebViewBackend.h"
#endif

#if defined(_WIN32)
#include <objbase.h>
#include <windows.h>
#ifdef CreateService
#undef CreateService
#endif
#ifdef CreateWindow
#undef CreateWindow
#endif
#endif

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui;
	using namespace VeroScript::Gui::WebViewExt;

	void Require(bool Cond, const std::string& Msg)
	{
		if (!Cond)
		{
			throw std::runtime_error(Msg);
		}
	}

	class FAdjustableLayoutBackend final : public IBackendContext
	{
	public:
		FRect WebViewBox{20.0, 40.0, 400.0, 300.0};

		FCapabilities GetCapabilities() const noexcept override
		{
			FCapabilities Caps;
			Caps.bLayout = true;
			Caps.bRendering = false;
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
			for (std::size_t I = 0; I < Nodes_.size(); ++I)
			{
				FLayoutBox Box;
				Box.Id = Nodes_[I].Id;
				if (Nodes_[I].Parent == 0)
				{
					Box.Border = {0, 0, 800, 600};
					Box.Content = {0, 0, 800, 600};
				}
				else if (I == 1)
				{
					Box.Border = {0, 0, 120, 32};
					Box.Content = {0, 0, 120, 32};
				}
				else
				{
					Box.Border = WebViewBox;
					Box.Content = WebViewBox;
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

	void TestDynamicExtensionAndMissingProviderDiagnostic()
	{
		std::string Error;
		// 1. Dynamic extension load & unload via FGuiExtensionRegistry (GUI-28)
		FGuiExtensionRegistry Registry;
		auto Host = CreateGuiExtensionHostBridge();
		std::string PkgName;
		Require(Registry.LoadDynamicExtension(VEROSCRIPT_GUI_WEBVIEW_MODULE_PATH, Host, PkgName, Error),
		        "LoadDynamicExtension failed: " + Error);
		Require(PkgName == "vs-gui-webview", "Unexpected package name: " + PkgName);

		std::shared_ptr<FWidget> DynWidget;
		Require(Registry.CreateExtensionWidget("vs-gui-webview", "WebView", DynWidget, Error) && DynWidget != nullptr,
		        "CreateExtensionWidget failed: " + Error);
		Require(Registry.UnloadExtension("vs-gui-webview", Error), "UnloadExtension failed: " + Error);

		// 2. Missing-provider placeholder & diagnostic
		FWebViewWidgetOptions Opts;
		Opts.PreferredProviderId = "nonexistent_webview_provider_xyz";
		auto Missing = FWebViewWidget::Create(Opts, Error);
		Require(Missing != nullptr, "Missing-provider WebView should create diagnostic placeholder");
		const auto Status = Missing->GetStatus();
		Require(!Status.bProviderAvailable && !Status.DiagnosticMessage.empty(),
		        "Expected missing-provider diagnostic message");
		FPropertyValue PlaceholderText;
		Require(Missing->GetWidget()->Get(EProperty::Text, PlaceholderText, Error) &&
		        !std::get<std::string>(PlaceholderText).empty(),
		        "Expected placeholder text on missing WebView provider");
		Require(!Missing->Navigate("https://example.com", Error) && !Error.empty(),
		        "Navigate without provider must fail");
		Missing->Close();
		std::cout << "[PASS] VeroScriptGuiWebView dynamic module & missing-provider diagnostic\n";
	}

#if defined(_WIN32) && defined(VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND) && VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND && defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
	HWND CreateTestHostWindow(const wchar_t* Title)
	{
		static bool bRegistered = false;
		const wchar_t* ClassName = L"VeroScriptGuiWebViewTestHostWnd";
		if (!bRegistered)
		{
			WNDCLASSW Wc{};
			Wc.lpfnWndProc = DefWindowProcW;
			Wc.hInstance = GetModuleHandleW(nullptr);
			Wc.lpszClassName = ClassName;
			RegisterClassW(&Wc);
			bRegistered = true;
		}
		return CreateWindowExW(0, ClassName, Title, WS_OVERLAPPEDWINDOW,
		                       100, 100, 800, 600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	}

	template <typename PredT>
	bool PumpWin32Until(PredT Pred, int TimeoutMs)
	{
		const auto Deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(TimeoutMs);
		while (std::chrono::steady_clock::now() < Deadline)
		{
			MSG Msg{};
			while (PeekMessageW(&Msg, nullptr, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&Msg);
				DispatchMessageW(&Msg);
			}
			if (Pred()) return true;
			Sleep(10);
		}
		return Pred();
	}

	void TestLiveWin64WebView2InGuiLayout()
	{
		const HRESULT CoHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		Require(SUCCEEDED(CoHr) || CoHr == RPC_E_CHANGED_MODE, "CoInitializeEx failed");

		Require(WebView::Backend::RegisterNativeProvider(WebView::GetGlobalProviderRegistry(), 100),
		        "RegisterNativeProvider failed");

		namespace fs = std::filesystem;
		const fs::path HtmlPath = fs::temp_directory_path() / "veroscript_gui_wv2_live.html";
		const fs::path UserDataDir = fs::temp_directory_path() / "veroscript_gui_wv2_userdata";
		std::error_code Ec;
		fs::remove_all(UserDataDir, Ec);

		{
			std::ofstream Html(HtmlPath);
			Html << R"HTML(<!DOCTYPE html>
<html>
<head><meta charset="utf-8"><title>VeroScript GuiWebView Live</title></head>
<body>
  <h1>GuiWebView Live</h1>
  <script>
    window.chrome.webview.addEventListener('message', function(ev) {
      window.chrome.webview.postMessage('gui_wv2_echo:' + ev.data);
    });
    window.chrome.webview.postMessage('gui_wv2_ready');
  </script>
</body>
</html>)HTML";
		}
		std::string Url = "file:///" + HtmlPath.string();
		std::replace(Url.begin(), Url.end(), '\\', '/');

		HWND Hwnd = CreateTestHostWindow(L"VeroScript GuiWebView Live Test");
		Require(Hwnd != nullptr, "CreateTestHostWindow failed");
		ShowWindow(Hwnd, SW_SHOWNOACTIVATE);

		std::string Error;
		auto Backend = std::make_unique<FAdjustableLayoutBackend>();
		auto* BackendPtr = Backend.get();
		auto Ctx = FContext::Create(std::move(Backend), {800, 600, 1.25}, Error);
		Require(Ctx != nullptr, Error);

		auto Root = FWidget::Create();
		auto BaseButton = FWidget::Create();
		BaseButton->Set(EProperty::Focusable, true, Error);
		BaseButton->Set(EProperty::Text, std::string("BaseGuiButton"), Error);

		std::atomic<bool> bReady{false};
		std::atomic<bool> bNavDone{false};
		std::atomic<int> LateEventsAfterClose{0};
		std::atomic<bool> bClosedFlag{false};
		std::mutex MsgMutex;
		std::vector<std::string> Messages;

		auto HasMsg = [&](const std::string& Target)
		{
			std::lock_guard<std::mutex> Lock(MsgMutex);
			return std::find(Messages.begin(), Messages.end(), Target) != Messages.end();
		};

		FWebViewWidgetOptions Opts;
		Opts.PreferredProviderId = "webview2";
		Opts.ParentHost.Kind = WebView::EHostHandleKind::Win32Hwnd;
		Opts.ParentHost.Handle = reinterpret_cast<std::uintptr_t>(Hwnd);
		Opts.InitialUrl = Url;
		Opts.UserDataFolder = UserDataDir.string();
		Opts.bVisible = true;
		Opts.FocusFallbackTarget = BaseButton;
		Opts.OnEvent = [&](const WebView::FEvent& Ev)
		{
			if (bClosedFlag.load(std::memory_order_acquire))
			{
				LateEventsAfterClose.fetch_add(1, std::memory_order_relaxed);
				return;
			}
			if (Ev.Type == WebView::EEventType::Ready) bReady = true;
			else if (Ev.Type == WebView::EEventType::NavigationCompleted) bNavDone = true;
			else if (Ev.Type == WebView::EEventType::MessageReceived)
			{
				std::lock_guard<std::mutex> Lock(MsgMutex);
				Messages.push_back(Ev.Message);
			}
		};

		auto WebView = FWebViewWidget::Create(Opts, Error);
		Require(WebView != nullptr && WebView->GetStatus().bProviderAvailable,
		        "Failed to create live WebView2 FWebViewWidget: " + Error);

		Require(Root->AddChild(BaseButton, Error) && Root->AddChild(WebView->GetWidget(), Error), Error);
		Require(Ctx->SetRoot(Root, Error) && Ctx->Update(0.0, Error), Error);

		// Wait for live WebView2 ready + navigation + JS message!
		Require(PumpWin32Until([&]() { return bReady.load() && bNavDone.load() && HasMsg("gui_wv2_ready"); }, 15000),
		        "Timed out waiting for live WebView2 ready & initial message");

		// Roundtrip message to page
		Require(WebView->PostMessageToPage("ping_gui", Error), Error);
		Require(PumpWin32Until([&]() { return HasMsg("gui_wv2_echo:ping_gui"); }, 5000),
		        "Timed out waiting for WebView2 echo");

		// Verify layout bounds & DPI sync (including simulated scroll/resize!)
		Require(WebView->SyncBoundsFromLayout(Error), Error);
		auto Status1 = WebView->GetStatus();
		Require(Status1.AppliedBounds.X == 20 && Status1.AppliedBounds.Y == 40 &&
		        Status1.AppliedBounds.Width == 400 && Status1.AppliedBounds.Height == 300 &&
		        std::abs(Status1.AppliedBounds.DisplayScale - 1.25f) < 0.01f,
		        "Initial layout bounds/DPI sync mismatch");

		BackendPtr->WebViewBox = {35.0, 12.0, 520.0, 360.0};
		Require(Ctx->Update(0.016, Error), Error);
		Require(WebView->SyncBoundsFromLayout(Error), Error);
		auto Status2 = WebView->GetStatus();
		Require(Status2.AppliedBounds.X == 35 && Status2.AppliedBounds.Y == 12 &&
		        Status2.AppliedBounds.Width == 520 && Status2.AppliedBounds.Height == 360,
		        "Scroll/resize bounds sync mismatch");

		// Verify Tab focus handoff: focus WebView -> press Tab -> focus returns to BaseButton!
		Require(Ctx->SetFocus(WebView->GetWidget(), Error), Error);
		Require(Ctx->GetFocus() == WebView->GetWidget(), "Focus did not enter WebView widget");
		Platform::FEvent TabEv;
		TabEv.Type = Platform::EEventType::KeyDown;
		TabEv.WindowId = 1;
		TabEv.Key = Platform::EKey::Tab;
		bool bHandled = false;
		Require(Ctx->ProcessEvent(TabEv, bHandled, Error) && bHandled, "Tab handoff event not handled");
		Require(Ctx->GetFocus() == BaseButton, "Tab handoff did not return focus to base GUI button");

		// Verify modal occlusion hides native WebView (since WebView2 bSupportsOverlayComposition == false) and restores!
		Require(WebView->SetModalOccluded(true, Error), Error);
		auto OccludedStatus = WebView->GetStatus();
		Require(OccludedStatus.bOccludedByModal && !OccludedStatus.bEffectivelyVisible,
		        "Modal occlusion must hide native WebView");
		Require(WebView->SetModalOccluded(false, Error), Error);
		auto RestoredStatus = WebView->GetStatus();
		Require(!RestoredStatus.bOccludedByModal && RestoredStatus.bEffectivelyVisible,
		        "Clearing modal occlusion must restore native WebView visibility");

		// Unmount / Close: callback cleanup + no late events after close
		bClosedFlag.store(true, std::memory_order_release);
		WebView->Close();
		PumpWin32Until([]() { return false; }, 100);
		Require(LateEventsAfterClose.load() == 0, "Received late WebView events after Close()");

		Require(Ctx->Close(Error), Error);
		DestroyWindow(Hwnd);
		WebView::GetGlobalProviderRegistry().UnregisterProvider("webview2");
		if (SUCCEEDED(CoHr)) CoUninitialize();
		std::cout << "[PASS] VeroScriptGuiWebView LIVE Win64 WebView2 in GUI layout (bounds/DPI, Tab handoff, modal occlusion, clean close)\n";
	}
#endif
} // namespace

int main()
{
	try
	{
		TestDynamicExtensionAndMissingProviderDiagnostic();
#if defined(_WIN32) && defined(VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND) && VEROSCRIPT_GUI_WEBVIEW_HAS_BACKEND && defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
		TestLiveWin64WebView2InGuiLayout();
#endif
		std::cout << "ALL VeroScriptGuiWebViewTests PASSED\n";
		return 0;
	}
	catch (const std::exception& Ex)
	{
		std::cerr << "FAILED: " << Ex.what() << "\n";
		return 1;
	}
}
