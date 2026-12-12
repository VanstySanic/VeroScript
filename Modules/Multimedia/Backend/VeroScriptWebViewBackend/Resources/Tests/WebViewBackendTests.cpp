// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptWebViewBackend.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <objbase.h>
#include <windows.h>
#ifdef CreateService
#undef CreateService
#endif
#endif

#define VS_CHECK(cond) do { if (!(cond)) { std::cerr << "CHECK FAILED at " << __FILE__ << ":" << __LINE__ << ": " #cond << "\n"; return 1; } } while (0)

using namespace VeroScript::WebView;

#if defined(_WIN32) && defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
namespace
{
	HWND CreateTestHostWindow(const wchar_t* Title)
	{
		static bool bRegistered = false;
		const wchar_t* ClassName = L"VeroScriptWebView2TestHostWnd";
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
							   100, 100, 640, 480, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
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
} // namespace
#endif

int main()
{
	// 1. Missing-runtime diagnostic path (explicit invalid browser executable folder)
	{
		const auto BadRuntime = Backend::ProbeNativeRuntime("Z:/nonexistent_webview2_runtime_dir");
		std::cout << "[WebViewMissingRuntime] available=" << BadRuntime.bRuntimeAvailable
				  << " msg=" << BadRuntime.DiagnosticMessage << "\n";
#if defined(_WIN32)
		VS_CHECK(!BadRuntime.bRuntimeAvailable);
		VS_CHECK(BadRuntime.DiagnosticMessage.find("webview2.") != std::string::npos);
#endif
	}

	// 2. Native runtime probe & registry registration
	const auto Info = Backend::ProbeNativeRuntime();
	std::cout << "[WebViewProbe] provider=" << Info.ProviderId
			  << " available=" << Info.bRuntimeAvailable
			  << " version=" << Info.RuntimeVersion
			  << " msg=" << Info.DiagnosticMessage << "\n";

	FProviderRegistry Registry;
	VS_CHECK(Backend::RegisterNativeProvider(Registry, 100));

#if defined(_WIN32) && defined(VEROSCRIPT_WEBVIEW2_HAS_SDK) && VEROSCRIPT_WEBVIEW2_HAS_SDK
	// WebView2 requires STA COM initialization on the UI thread!
	const HRESULT CoHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	VS_CHECK(SUCCEEDED(CoHr));

	VS_CHECK(Info.bRuntimeAvailable);
	VS_CHECK(!Info.RuntimeVersion.empty());

	std::string Error;
	auto Service = Registry.CreateService("webview2", Error);
	VS_CHECK(Service != nullptr);
	const auto Caps = Service->GetCapabilities();
	VS_CHECK(Caps.RequiredHostKind == EHostHandleKind::Win32Hwnd);
	VS_CHECK(Caps.bRequiresMainUiThread);
	VS_CHECK(!Caps.bSupportsOverlayComposition);

	namespace fs = std::filesystem;
	const fs::path HtmlPath = fs::temp_directory_path() / "veroscript_wv2_test_page.html";
	const fs::path UserDataDir = fs::temp_directory_path() / "veroscript_wv2_test_userdata";
	std::error_code Ec;
	fs::remove_all(UserDataDir, Ec);

	{
		std::ofstream Html(HtmlPath);
		Html << R"HTML(<!DOCTYPE html>
<html>
<head><meta charset="utf-8"><title>VeroScript WebView2 Test</title></head>
<body>
  <h1 id="title">WebView2 Live</h1>
  <script>
    window.chrome.webview.addEventListener('message', function(ev) {
      window.chrome.webview.postMessage('echo:' + ev.data);
    });
    window.chrome.webview.postMessage('wv2_ready');
  </script>
</body>
</html>)HTML";
	}
	std::string Url = "file:///" + HtmlPath.string();
	std::replace(Url.begin(), Url.end(), '\\', '/');

	HWND Hwnd = CreateTestHostWindow(L"VeroScript WebView2 Live Test");
	VS_CHECK(Hwnd != nullptr);
	ShowWindow(Hwnd, SW_SHOWNOACTIVATE);

	std::atomic<bool> bReady{false};
	std::atomic<bool> bNavCompleted{false};
	std::atomic<bool> bNavFailed{false};
	std::atomic<bool> bGotFocus{false};
	std::mutex MsgMutex;
	std::vector<std::string> Messages;

	auto HasMessage = [&](const std::string& Target)
	{
		std::lock_guard<std::mutex> Lock(MsgMutex);
		return std::find(Messages.begin(), Messages.end(), Target) != Messages.end();
	};

	FSessionOptions Opts;
	Opts.ParentHost.Kind = EHostHandleKind::Win32Hwnd;
	Opts.ParentHost.Handle = reinterpret_cast<std::uintptr_t>(Hwnd);
	Opts.InitialBounds = FBounds{0, 0, 400, 300, 1.0f};
	Opts.bVisible = true;
	Opts.InitialUrl = Url;
	Opts.UserDataFolder = UserDataDir.string();
	Opts.OnEvent = [&](const FEvent& Ev)
	{
		if (Ev.Type == EEventType::Ready) bReady = true;
		else if (Ev.Type == EEventType::NavigationCompleted) bNavCompleted = true;
		else if (Ev.Type == EEventType::NavigationFailed) bNavFailed = true;
		else if (Ev.Type == EEventType::FocusChanged && Ev.bFocused) bGotFocus = true;
		else if (Ev.Type == EEventType::MessageReceived)
		{
			std::lock_guard<std::mutex> Lock(MsgMutex);
			Messages.push_back(Ev.Message);
		}
	};

	auto Session1 = Service->CreateSession(Opts, Error);
	VS_CHECK(Session1 != nullptr);
	VS_CHECK(PumpWin32Until([&]() { return bReady.load() && bNavCompleted.load() && HasMessage("wv2_ready"); }, 15000));

	// Bidirectional JS <-> C++ message roundtrip
	VS_CHECK(Session1->PostMessageToPage("hello_wv2", Error));
	VS_CHECK(PumpWin32Until([&]() { return HasMessage("echo:hello_wv2"); }, 5000));

	// Bounds & DPI update + visibility + focus handoff
	VS_CHECK(Session1->SetBounds(FBounds{0, 0, 500, 350, 1.25f}, Error));
	VS_CHECK(Session1->SetVisible(true, Error));
	VS_CHECK(Session1->Focus(Error));
	PumpWin32Until([&]() { return bGotFocus.load(); }, 1000);

	// Load error verification (invalid domain / scheme)
	bNavFailed = false;
	std::uint64_t ErrNavId = 0;
	VS_CHECK(Session1->Navigate("https://nonexistent.invalid.veroscript.local/", &ErrNavId, Error));
	VS_CHECK(PumpWin32Until([&]() { return bNavFailed.load(); }, 10000));

	// Close Session 1 cleanly
	Session1->Close();
	VS_CHECK(Session1->IsClosed());
	PumpWin32Until([]() { return false; }, 100);

	// Repeated create/destroy + early parent window close
	std::atomic<bool> bReady2{false};
	std::atomic<bool> bClosed2{false};
	FSessionOptions Opts2 = Opts;
	Opts2.OnEvent = [&](const FEvent& Ev)
	{
		if (Ev.Type == EEventType::Ready) bReady2 = true;
		if (Ev.Type == EEventType::Closed) bClosed2 = true;
	};
	auto Session2 = Service->CreateSession(Opts2, Error);
	VS_CHECK(Session2 != nullptr);
	VS_CHECK(PumpWin32Until([&]() { return bReady2.load(); }, 10000));

	// Simulate parent window early close
	Session2->NotifyParentClosing();
	DestroyWindow(Hwnd);
	VS_CHECK(Session2->IsClosed());
	VS_CHECK(bClosed2.load());

	CoUninitialize();
	fs::remove(HtmlPath, Ec);
	fs::remove_all(UserDataDir, Ec);
	std::cout << "VeroScriptWebViewBackendTests (LIVE Win64 WebView2 " << Info.RuntimeVersion << ") passed!\n";
#else
	std::cout << "VeroScriptWebViewBackendTests (probe/registration) passed.\n";
#endif
	return 0;
}
