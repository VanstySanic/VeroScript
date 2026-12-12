// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptMediaGStreamer.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
#include <gst/gst.h>
#endif

#if defined(_WIN32)
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <windows.h>
#ifdef CreateService
#undef CreateService
#endif
#endif

#define VS_CHECK(cond) do { if (!(cond)) { std::cerr << "CHECK FAILED at " << __FILE__ << ":" << __LINE__ << ": " #cond << "\n"; return 1; } } while (0)
#define VS_CHECK_VOID(cond) do { if (!(cond)) { std::cerr << "CHECK FAILED at " << __FILE__ << ":" << __LINE__ << ": " #cond << "\n"; std::exit(1); } } while (0)

using namespace VeroScript::Media;

namespace
{
	// Host PCM Audio Sink that tracks queued/played frames and optionally probes Win64 IAudioClock.
	class FTestHostAudioSink final : public IAudioOutputSink
	{
	public:
		bool Configure(const FAudioPcmFormat& Format, std::string& Error) override
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			Format_ = Format;
			bConfigured_ = true;
			Error.clear();
			return true;
		}

		bool QueuePcm(const float*, std::size_t FrameCount, std::int64_t MediaPositionNs, std::string& Error) override
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			TotalFramesQueued_ += FrameCount;
			PendingFrames_ += static_cast<std::int64_t>(FrameCount);
			LastMediaPosNs_ = MediaPositionNs;
			if (Format_.SampleRate > 0)
			{
				PlayedNanoseconds_ = static_cast<std::int64_t>(
					(static_cast<double>(TotalFramesQueued_) * 1e9) / static_cast<double>(Format_.SampleRate));
			}
			Error.clear();
			return true;
		}

		bool SetPaused(bool bPaused, std::string& Error) override
		{
			bPaused_.store(bPaused, std::memory_order_release);
			Error.clear();
			return true;
		}

		bool ClearQueue(std::string& Error) override
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			PendingFrames_ = 0;
			++ClearCount_;
			Error.clear();
			return true;
		}

		bool GetClockReading(FAudioClockReading& OutReading) const override
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			OutReading.PlayedNanoseconds = PlayedNanoseconds_;
			OutReading.PendingFrames = PendingFrames_;
			OutReading.bValid = bConfigured_;
			return bConfigured_;
		}

		void Close() override
		{
			bClosed_.store(true, std::memory_order_release);
		}

		std::uint64_t GetTotalFramesQueued() const
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			return TotalFramesQueued_;
		}

		int GetClearCount() const
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			return ClearCount_;
		}

	private:
		mutable std::mutex Mutex_;
		FAudioPcmFormat Format_;
		bool bConfigured_ = false;
		std::uint64_t TotalFramesQueued_ = 0;
		std::int64_t PendingFrames_ = 0;
		std::int64_t PlayedNanoseconds_ = 0;
		std::int64_t LastMediaPosNs_ = 0;
		int ClearCount_ = 0;
		std::atomic<bool> bPaused_{false};
		std::atomic<bool> bClosed_{false};
	};

#if defined(_WIN32)
	// Probes Win64 WASAPI IAudioClock::GetPosition availability on the default render endpoint.
	void ProbeWin64AudioDeviceClock()
	{
		HRESULT Hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		const bool bUninit = SUCCEEDED(Hr);
		IMMDeviceEnumerator* Enumerator = nullptr;
		Hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
							  __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&Enumerator));
		if (SUCCEEDED(Hr) && Enumerator)
		{
			IMMDevice* Device = nullptr;
			if (SUCCEEDED(Enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &Device)) && Device)
			{
				IAudioClient* Client = nullptr;
				if (SUCCEEDED(Device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
											   reinterpret_cast<void**>(&Client))) && Client)
				{
					WAVEFORMATEX* MixFormat = nullptr;
					if (SUCCEEDED(Client->GetMixFormat(&MixFormat)) && MixFormat)
					{
						if (SUCCEEDED(Client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 1000000, 0, MixFormat, nullptr)))
						{
							IAudioClock* Clock = nullptr;
							if (SUCCEEDED(Client->GetService(__uuidof(IAudioClock), reinterpret_cast<void**>(&Clock))) && Clock)
							{
								UINT64 Freq = 0, Pos = 0;
								if (SUCCEEDED(Clock->GetFrequency(&Freq)) && SUCCEEDED(Clock->GetPosition(&Pos, nullptr)))
								{
									std::cout << "[Win64 IAudioClock] frequency=" << Freq << " position=" << Pos << "\n";
								}
								Clock->Release();
							}
						}
						CoTaskMemFree(MixFormat);
					}
					Client->Release();
				}
				Device->Release();
			}
			Enumerator->Release();
		}
		if (bUninit)
		{
			CoUninitialize();
		}
	}
#endif

#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
	// Generates a small local WebM (VP8 video + Opus audio) file using GStreamer itself!
	bool GenerateTestWebMFile(const std::filesystem::path& OutPath, std::string& Error)
	{
		std::string PathStr = OutPath.string();
		std::replace(PathStr.begin(), PathStr.end(), '\\', '/');
		const std::string PipelineDesc =
			"webmmux name=mux ! filesink location=\"" + PathStr + "\" "
			"videotestsrc num-buffers=45 pattern=smpte ! video/x-raw,width=160,height=120,framerate=30/1 ! "
			"vp8enc deadline=1 ! mux. "
			"audiotestsrc num-buffers=75 wave=sine freq=440 ! audio/x-raw,rate=48000,channels=2 ! "
			"opusenc ! mux.";

		GError* GstErr = nullptr;
		GstElement* Pipeline = gst_parse_launch(PipelineDesc.c_str(), &GstErr);
		if (!Pipeline || GstErr)
		{
			Error = GstErr ? std::string(GstErr->message) : "failed to parse WebM generator pipeline";
			if (GstErr) g_error_free(GstErr);
			if (Pipeline) gst_object_unref(Pipeline);
			return false;
		}

		gst_element_set_state(Pipeline, GST_STATE_PLAYING);
		GstBus* Bus = gst_element_get_bus(Pipeline);
		GstMessage* Msg = gst_bus_timed_pop_filtered(
			Bus, 15 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_ERROR | GST_MESSAGE_EOS));
		bool bOk = false;
		if (Msg && GST_MESSAGE_TYPE(Msg) == GST_MESSAGE_EOS)
		{
			bOk = true;
		}
		else if (Msg && GST_MESSAGE_TYPE(Msg) == GST_MESSAGE_ERROR)
		{
			GError* Err = nullptr;
			gst_message_parse_error(Msg, &Err, nullptr);
			Error = Err ? std::string(Err->message) : "WebM generation error";
			if (Err) g_error_free(Err);
		}
		else
		{
			Error = "WebM generation timed out";
		}
		if (Msg) gst_message_unref(Msg);
		gst_object_unref(Bus);
		gst_element_set_state(Pipeline, GST_STATE_NULL);
		gst_object_unref(Pipeline);
		return bOk && std::filesystem::exists(OutPath) && std::filesystem::file_size(OutPath) > 0;
	}
#endif
} // namespace

int main()
{
	// 1. Missing-plugin diagnostic test (always runs, even with real SDK!)
	{
		const auto MissingDiag = GStreamer::ProbeRuntime({"definitely_nonexistent_gst_plugin_xyz"});
		VS_CHECK(!MissingDiag.MissingPlugins.empty());
		VS_CHECK(MissingDiag.DiagnosticMessage.find("definitely_nonexistent_gst_plugin_xyz") != std::string::npos ||
				 MissingDiag.DiagnosticMessage.find("runtime_unavailable") != std::string::npos);
		std::cout << "[MissingPluginDiag] " << MissingDiag.DiagnosticMessage << "\n";
	}

	// 2. Provider registration & probe
	const auto CoreDiag = GStreamer::ProbeRuntime();
	std::cout << "[GStreamerProbe] compiled=" << CoreDiag.bSdkCompiledIn
			  << " initialized=" << CoreDiag.bRuntimeInitialized
			  << " version=" << CoreDiag.GStreamerVersion
			  << " msg=" << CoreDiag.DiagnosticMessage << "\n";

	FProviderRegistry Registry;
	GStreamer::FProviderOptions ProvOpts;
	ProvOpts.AppSinkMaxBuffers = 2;
	ProvOpts.bSyncVideoToClock = true;
	VS_CHECK(GStreamer::RegisterProvider(Registry, ProvOpts, 100));
	VS_CHECK(Registry.HasProvider("gstreamer"));

#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
	VS_CHECK(CoreDiag.bSdkCompiledIn);
	VS_CHECK(CoreDiag.bRuntimeInitialized);
	VS_CHECK(CoreDiag.MissingPlugins.empty());

#if defined(_WIN32)
	ProbeWin64AudioDeviceClock();
#endif

	std::string Error;
	auto Service = Registry.CreateService("gstreamer", Error);
	VS_CHECK(Service != nullptr);
	VS_CHECK(std::string(Service->GetProviderId()) == "gstreamer");

	// Generate a controlled local WebM (VP8 + Opus) test file
	const auto TempWebM = std::filesystem::temp_directory_path() / "veroscript_media_test_vp8_opus.webm";
	std::string GenErr;
	const bool bGenerated = GenerateTestWebMFile(TempWebM, GenErr);
	if (!bGenerated)
	{
		std::cerr << "WebM generation skipped/failed: " << GenErr << "\n";
		return 1;
	}
	std::cout << "[WebM] Generated " << TempWebM.string() << " (" << std::filesystem::file_size(TempWebM) << " bytes)\n";

	// 3. Live playback + host PCM audio sink + frame extraction + seek + backpressure + EOS + close
	auto HostSink = std::make_shared<FTestHostAudioSink>();
	std::mutex EvMutex;
	std::condition_variable EvCv;
	bool bLoaded = false;
	bool bSeekDone = false;
	bool bEos = false;
	bool bClosed = false;
	std::atomic<int> FramesReceived{0};

	FSessionOptions SessionOpts;
	SessionOpts.MaxQueuedFrames = 2;
	SessionOpts.bUseHostAudioSink = true;
	SessionOpts.AudioSink = HostSink;
	SessionOpts.OnEvent = [&](const FEvent& Ev)
	{
		std::lock_guard<std::mutex> Lock(EvMutex);
		if (Ev.Type == EEventType::Loaded) bLoaded = true;
		if (Ev.Type == EEventType::SeekCompleted) bSeekDone = true;
		if (Ev.Type == EEventType::EndOfStream) bEos = true;
		if (Ev.Type == EEventType::Closed) bClosed = true;
		EvCv.notify_all();
	};
	SessionOpts.OnVideoFrame = [&](const FVideoFrame& Frame)
	{
		VS_CHECK_VOID(Frame.Width == 160 && Frame.Height == 120);
		VS_CHECK_VOID(Frame.Format == EPixelFormat::Rgba8);
		VS_CHECK_VOID(Frame.Pixels && Frame.Pixels->size() == static_cast<std::size_t>(Frame.StrideBytes * Frame.Height));
		++FramesReceived;
	};

	auto Session = Service->CreateSession(SessionOpts, Error);
	VS_CHECK(Session != nullptr);

	std::uint64_t LoadOp = 0;
	VS_CHECK(Session->Load(TempWebM.string(), &LoadOp, Error));
	{
		std::unique_lock<std::mutex> Lock(EvMutex);
		VS_CHECK(EvCv.wait_for(Lock, std::chrono::seconds(10), [&]() { return bLoaded; }));
	}
	VS_CHECK(Session->GetState() == EPlaybackState::Ready || Session->GetState() == EPlaybackState::Paused);

	VS_CHECK(Session->Play(Error));
	std::this_thread::sleep_for(std::chrono::milliseconds(400));
	VS_CHECK(FramesReceived.load() > 0);

	// Verify latest frame and bounded queue behavior under slow consumer (we haven't popped yet)
	FVideoFrame Latest;
	VS_CHECK(Session->TryAcquireLatestFrame(Latest));
	VS_CHECK(Latest.Width == 160 && Latest.Height == 120);
	const auto MetricsBeforeSeek = Session->GetQueueMetrics();
	VS_CHECK(MetricsBeforeSeek.CurrentQueuedFrames <= 2);
	std::cout << "[Playback] frames=" << FramesReceived.load()
			  << " dropped=" << MetricsBeforeSeek.DroppedFrames
			  << " audioPcmFrames=" << HostSink->GetTotalFramesQueued() << "\n";

	// Pause + Seek + Resume to EOS
	VS_CHECK(Session->Pause(Error));
	std::uint64_t SeekOp = 0;
	VS_CHECK(Session->Seek(700'000'000LL, &SeekOp, Error));
	{
		std::unique_lock<std::mutex> Lock(EvMutex);
		VS_CHECK(EvCv.wait_for(Lock, std::chrono::seconds(10), [&]() { return bSeekDone; }));
	}
	VS_CHECK(HostSink->GetClearCount() >= 2); // Load + Seek both cleared host audio queue

	VS_CHECK(Session->Play(Error));
	{
		std::unique_lock<std::mutex> Lock(EvMutex);
		VS_CHECK(EvCv.wait_for(Lock, std::chrono::seconds(15), [&]() { return bEos; }));
	}
	VS_CHECK(Session->GetState() == EPlaybackState::Ended);

	// Clean close
	Session->Close();
	VS_CHECK(Session->IsClosed());
	{
		std::unique_lock<std::mutex> Lock(EvMutex);
		VS_CHECK(bClosed);
	}

	std::error_code RmEc;
	std::filesystem::remove(TempWebM, RmEc);
	std::cout << "VeroScriptMediaGStreamerTests (LIVE GStreamer WebM VP8+Opus) passed.\n";
#else
	std::string Error;
	auto Service = Registry.CreateService("gstreamer", Error);
	VS_CHECK(Service == nullptr);
	VS_CHECK(Error.find("gstreamer.runtime_unavailable") != std::string::npos);
	std::cout << "VeroScriptMediaGStreamerTests (fallback diagnostics) passed.\n";
#endif
	return 0;
}
