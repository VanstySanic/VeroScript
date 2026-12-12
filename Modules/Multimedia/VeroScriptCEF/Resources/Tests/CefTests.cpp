// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCef.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#define VS_CHECK(cond) do { if (!(cond)) { std::cerr << "CHECK FAILED at " << __FILE__ << ":" << __LINE__ << ": " #cond << "\n"; std::exit(1); } } while (0)

using namespace VeroScript::Cef;

namespace
{
	void TestContractAndMissingComponents()
	{
		std::string Error;
		FPaintFrame Bad;
		VS_CHECK(!ValidatePaintFrame(Bad, Error));

		FPaintFrame Good;
		Good.Width = 4;
		Good.Height = 2;
		Good.StrideBytes = 16;
		Good.DeviceScaleFactor = 1.0f;
		Good.BgraPixels = std::make_shared<std::vector<std::uint8_t>>(32, 0xFF);
		VS_CHECK(ValidatePaintFrame(Good, Error));

		// Missing helper & resources diagnostic
		FServiceConfig BadCfg;
		BadCfg.HelperExecutablePath = "Z:/nonexistent_path/VeroScriptCefHelper.exe";
		BadCfg.ResourcesDirPath = "Z:/nonexistent_path";
		const auto Diag = FBrowserService::ProbeRuntime(BadCfg);
		VS_CHECK(!Diag.bHelperFound);
		VS_CHECK(!Diag.MissingComponents.empty());
		std::cout << "[CefMissingDiag] " << Diag.DiagnosticMessage << "\n";

		FBrowserService Svc;
		VS_CHECK(!Svc.Initialize(BadCfg, Error));
		VS_CHECK(!Error.empty());
	}
} // namespace

int main()
{
	TestContractAndMissingComponents();

#if defined(VEROSCRIPT_CEF_HAS_SDK) && VEROSCRIPT_CEF_HAS_SDK
	namespace fs = std::filesystem;
	const fs::path HelperPath = VEROSCRIPT_CEF_HELPER_PATH;
	const fs::path RuntimeDir = HelperPath.parent_path();
	const fs::path CacheDir = fs::temp_directory_path() / "veroscript_cef_test_cache";
	const fs::path HtmlPath = fs::temp_directory_path() / "veroscript_cef_test_page.html";

	std::error_code Ec;
	fs::remove_all(CacheDir, Ec);
	fs::create_directories(CacheDir, Ec);

	{
		std::ofstream Html(HtmlPath);
		Html << R"HTML(<!DOCTYPE html>
<html>
<head><meta charset="utf-8"><title>VeroScript CEF Test</title>
<style>
  html, body { margin: 0; padding: 0; width: 100%; height: 100%; background: #204080; }
  #btn { position: absolute; left: 10px; top: 10px; width: 200px; height: 100px; background: #e03030; }
</style>
</head>
<body>
  <div id="btn">CLICK</div>
  <script>
    window.__veroscriptReceive = function(msg) {
      if (window.veroscript) {
        window.veroscript.postMessage('echo:' + msg);
      }
    };
    document.getElementById('btn').addEventListener('click', function() {
      document.body.style.background = '#20a040';
      if (window.veroscript) {
        window.veroscript.postMessage('clicked');
      }
    });
    setTimeout(function() {
      if (window.veroscript) {
        window.veroscript.postMessage('idle_timer_fired');
      }
    }, 150);
    if (window.veroscript) {
      window.veroscript.postMessage('page_ready');
    }
  </script>
</body>
</html>)HTML";
	}

	std::string Url = "file:///" + HtmlPath.string();
	std::replace(Url.begin(), Url.end(), '\\', '/');

	std::atomic<int> ScheduleCalls{0};
	FServiceConfig Config;
	Config.HelperExecutablePath = HelperPath.string();
	Config.ResourcesDirPath = RuntimeDir.string();
	Config.LocalesDirPath = (RuntimeDir / "locales").string();
	Config.RootCachePath = CacheDir.string();
	Config.bExternalMessagePump = true;
	Config.bNoSandbox = true;
	Config.OnScheduleMessagePumpWork = [&](std::int64_t) { ++ScheduleCalls; };

	const auto Probe = FBrowserService::ProbeRuntime(Config);
	std::cout << "[CefProbe] sdk=" << Probe.bSdkCompiledIn
			  << " helper=" << Probe.bHelperFound
			  << " resources=" << Probe.bResourcesComplete
			  << " msg=" << Probe.DiagnosticMessage << "\n";
	VS_CHECK(Probe.bSdkCompiledIn && Probe.bHelperFound && Probe.bResourcesComplete);

	FBrowserService Service;
	std::string Error;
	VS_CHECK(Service.Initialize(Config, Error));
	VS_CHECK(Service.IsInitialized());

	auto PumpUntil = [&](auto Pred, int TimeoutMs) -> bool
	{
		const auto Deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(TimeoutMs);
		while (std::chrono::steady_clock::now() < Deadline)
		{
			Service.DoMessageLoopWork();
			if (Pred()) return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		return Pred();
	};

	// Session 1: navigation, offscreen paint, JS<->C++ messaging, input redraw, resize, idle timer
	std::atomic<bool> bLoaded{false};
	std::atomic<int> PaintCount{0};
	std::atomic<int> LastWidth{0};
	std::atomic<int> LastHeight{0};
	std::mutex MsgMutex;
	std::vector<std::string> Messages;

	auto HasMessage = [&](const std::string& Target)
	{
		std::lock_guard<std::mutex> Lock(MsgMutex);
		return std::find(Messages.begin(), Messages.end(), Target) != Messages.end();
	};

	FSessionOptions Opts;
	Opts.InitialUrl = Url;
	Opts.Width = 320;
	Opts.Height = 240;
	Opts.DeviceScaleFactor = 1.0f;
	Opts.OnLoadEnd = [&](const std::string&, int) { bLoaded = true; };
	Opts.OnPaint = [&](const FPaintFrame& Frame)
	{
		std::string ValErr;
		VS_CHECK(ValidatePaintFrame(Frame, ValErr));
		LastWidth = Frame.Width;
		LastHeight = Frame.Height;
		++PaintCount;
	};
	Opts.OnHostMessage = [&](const std::string& Msg)
	{
		std::lock_guard<std::mutex> Lock(MsgMutex);
		Messages.push_back(Msg);
	};

	auto Session1 = Service.CreateSession(Opts, Error);
	VS_CHECK(Session1 != nullptr);
	VS_CHECK(PumpUntil([&]() { return bLoaded.load() && PaintCount.load() > 0 && HasMessage("page_ready"); }, 15000));
	VS_CHECK(LastWidth.load() == 320 && LastHeight.load() == 240);

	// Verify idle timer progress while GUI is not drawing
	VS_CHECK(PumpUntil([&]() { return HasMessage("idle_timer_fired"); }, 5000));

	// Verify host -> page -> host message roundtrip
	VS_CHECK(Session1->PostMessageToPage("ping123", Error));
	VS_CHECK(PumpUntil([&]() { return HasMessage("echo:ping123"); }, 5000));

	// Verify input forwarding (click on #btn at 50,50) triggers DOM change + redraw + host message
	const int PaintsBeforeClick = PaintCount.load();
	FMouseEvent ClickEv{50, 50, 0};
	VS_CHECK(Session1->SendMouseMove(ClickEv, false, Error));
	VS_CHECK(Session1->SendMouseClick(ClickEv, EMouseButton::Left, false, 1, Error));
	VS_CHECK(Session1->SendMouseClick(ClickEv, EMouseButton::Left, true, 1, Error));
	VS_CHECK(PumpUntil([&]() { return HasMessage("clicked") && PaintCount.load() > PaintsBeforeClick; }, 5000));

	// Verify Resize
	VS_CHECK(Session1->Resize(480, 360, 1.0f, Error));
	VS_CHECK(PumpUntil([&]() { return LastWidth.load() == 480 && LastHeight.load() == 360; }, 5000));

	// Verify latest frame ownership
	FPaintFrame Acquired;
	VS_CHECK(Session1->TryAcquireLatestFrame(Acquired));
	VS_CHECK(Acquired.Width == 480 && Acquired.Height == 360);

	// Close Session 1 and verify repeated open/close with Session 2
	Session1->Close();
	VS_CHECK(Session1->IsClosed());
	VS_CHECK(PumpUntil([&]() { return Service.GetActiveSessionCount() == 0; }, 5000));

	std::atomic<bool> bLoaded2{false};
	std::atomic<int> PaintCount2{0};
	FSessionOptions Opts2;
	Opts2.InitialUrl = Url;
	Opts2.Width = 200;
	Opts2.Height = 150;
	Opts2.OnLoadEnd = [&](const std::string&, int) { bLoaded2 = true; };
	Opts2.OnPaint = [&](const FPaintFrame&) { ++PaintCount2; };

	auto Session2 = Service.CreateSession(Opts2, Error);
	VS_CHECK(Session2 != nullptr);
	VS_CHECK(PumpUntil([&]() { return bLoaded2.load() && PaintCount2.load() > 0; }, 10000));
	Session2->Close();
	VS_CHECK(PumpUntil([&]() { return Service.GetActiveSessionCount() == 0; }, 5000));

	Service.Shutdown();
	VS_CHECK(!Service.IsInitialized());

	fs::remove(HtmlPath, Ec);
	fs::remove_all(CacheDir, Ec);
	std::cout << "VeroScriptCefTests (LIVE CEF offscreen) passed! scheduleCalls=" << ScheduleCalls.load()
			  << " paints1=" << PaintCount.load() << " paints2=" << PaintCount2.load() << "\n";
#else
	std::cout << "VeroScriptCefTests (fallback diagnostics) passed.\n";
#endif
	return 0;
}
