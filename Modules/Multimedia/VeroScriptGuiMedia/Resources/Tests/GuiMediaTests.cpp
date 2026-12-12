// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiMedia.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#if defined(VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER) && VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER
#include "VeroScriptMediaGStreamer.h"
#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
#include <gst/gst.h>
#endif
#endif

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Gui;
	using namespace VeroScript::Gui::MediaExt;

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
			double Y = 0.0;
			for (const auto& N : Nodes_)
			{
				FLayoutBox Box;
				Box.Id = N.Id;
				if (N.Parent == 0)
				{
					Box.Border = {0, 0, 640, 480};
					Box.Content = {0, 0, 640, 480};
				}
				else
				{
					Box.Border = {0, Y, 640, 360};
					Box.Content = {0, Y, 640, 360};
					Y += 360.0;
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
			return true;
		}

	private:
		std::vector<FBackendNode> Nodes_;
	};

	// App-owned synthetic session to verify unbind/unload leaves app-owned session playing independently.
	class FAppOwnedMockSession final : public Media::ISession
	{
	public:
		FAppOwnedMockSession() : Id_(Media::AllocateSessionId()) {}
		std::uint64_t GetSessionId() const noexcept override { return Id_; }
		Media::EPlaybackState GetState() const noexcept override { return State_.load(); }
		Media::FSourceInfo GetSourceInfo() const override
		{
			Media::FSourceInfo Info;
			Info.Uri = Uri_;
			Info.bHasVideo = true;
			Info.VideoWidth = 160;
			Info.VideoHeight = 90;
			Info.DurationNanoseconds = 10000000000ll; // 10s
			return Info;
		}
		Media::FPlaybackTiming GetTiming() const override
		{
			Media::FPlaybackTiming T;
			T.MediaPositionNanoseconds = PositionNs_.load();
			T.PresentationTimestampNanoseconds = PositionNs_.load();
			T.DurationNanoseconds = 10000000000ll;
			T.SegmentGeneration = 1;
			return T;
		}
		Media::FPlaybackError GetLastError() const override { return {}; }
		Media::FQueueMetrics GetQueueMetrics() const override { return {}; }
		bool Load(const std::string& Uri, std::uint64_t* OutOp, std::string& Error) override
		{
			Error.clear();
			Uri_ = Uri;
			State_.store(Media::EPlaybackState::Ready);
			if (OutOp) *OutOp = 1;
			return true;
		}
		bool Play(std::string& Error) override
		{
			Error.clear();
			State_.store(Media::EPlaybackState::Playing);
			return true;
		}
		bool Pause(std::string& Error) override
		{
			Error.clear();
			State_.store(Media::EPlaybackState::Paused);
			return true;
		}
		bool Seek(std::int64_t PosNs, std::uint64_t* OutOp, std::string& Error) override
		{
			Error.clear();
			PositionNs_.store(PosNs);
			if (OutOp) *OutOp = 2;
			return true;
		}
		bool SetVolume(double, std::string& Error) override
		{
			Error.clear();
			return true;
		}
		bool SetMuted(bool, std::string& Error) override
		{
			Error.clear();
			return true;
		}
		bool TryAcquireLatestFrame(Media::FVideoFrame&) const override { return false; }
		bool TryPopVideoFrame(Media::FVideoFrame&) override { return false; }
		void Close() override { State_.store(Media::EPlaybackState::Closed); }
		bool IsClosed() const noexcept override { return State_.load() == Media::EPlaybackState::Closed; }

	private:
		std::uint64_t Id_ = 0;
		std::string Uri_;
		std::atomic<Media::EPlaybackState> State_{Media::EPlaybackState::Idle};
		std::atomic<std::int64_t> PositionNs_{0};
	};

	void TestMissingProviderAndGeometryAndUnbind()
	{
		std::string Error;
		// 1. Dynamic extension query & load via FGuiExtensionRegistry (GUI-28)
		FGuiExtensionRegistry Registry;
		auto Host = CreateGuiExtensionHostBridge();
		std::string LoadedPkg;
		Require(Registry.LoadDynamicExtension(VEROSCRIPT_GUI_MEDIA_MODULE_PATH, Host, LoadedPkg, Error),
		        "LoadDynamicExtension failed: " + Error);
		Require(LoadedPkg == "vs-gui-media", "Unexpected package name: " + LoadedPkg);

		std::shared_ptr<FWidget> DynWidget;
		Require(Registry.CreateExtensionWidget("vs-gui-media", "MediaPlayer", DynWidget, Error) && DynWidget != nullptr,
		        "CreateExtensionWidget failed: " + Error);
		Require(Registry.UnloadExtension("vs-gui-media", Error), "UnloadExtension failed: " + Error);

		// 2. Missing-provider diagnostic placeholder
		FMediaPlayerOptions MissingOpts;
		MissingOpts.PreferredProviderId = "nonexistent_provider_xyz";
		auto MissingPlayer = FMediaPlayerWidget::Create(MissingOpts, Error);
		Require(MissingPlayer != nullptr, "Missing-provider player should still create diagnostic placeholder");
		const auto MissingStatus = MissingPlayer->GetStatus();
		Require(!MissingStatus.bProviderAvailable && !MissingStatus.DiagnosticMessage.empty(),
		        "Expected missing-provider diagnostic message");
		FPropertyValue SurfaceText;
		Require(MissingPlayer->GetVideoSurfaceWidget()->Get(EProperty::Text, SurfaceText, Error) &&
		        !std::get<std::string>(SurfaceText).empty(),
		        "Expected visible placeholder diagnostic text");
		Require(!MissingPlayer->Play(Error) && !Error.empty(), "Play without provider must return error");
		MissingPlayer->Close();

		// 3. Aspect ratio calculation & time formatting
		const FRect Bounds{0, 0, 800, 600};
		const FRect Contain = FMediaPlayerWidget::ComputeVideoRect(Bounds, 1600, 900, EAspectRatioMode::Contain);
		Require(std::abs(Contain.Width - 800.0) < 0.01 && std::abs(Contain.Height - 450.0) < 0.01 &&
		        std::abs(Contain.Y - 75.0) < 0.01, "Contain aspect-ratio mismatch");
		const FRect Cover = FMediaPlayerWidget::ComputeVideoRect(Bounds, 1600, 900, EAspectRatioMode::Cover);
		Require(std::abs(Cover.Height - 600.0) < 0.01 && Cover.Width > 1066.0, "Cover aspect-ratio mismatch");
		const FRect Stretch = FMediaPlayerWidget::ComputeVideoRect(Bounds, 1600, 900, EAspectRatioMode::Stretch);
		Require(Stretch.Width == 800.0 && Stretch.Height == 600.0, "Stretch mismatch");
		Require(FMediaPlayerWidget::FormatTimeRange(5000000000ll, 65000000000ll) == "00:05 / 01:05",
		        "FormatTimeRange mismatch");

		// 4. App-owned session: controls + unbind releases texture while app-owned session keeps playing!
		auto AppSession = std::make_shared<FAppOwnedMockSession>();
		std::uint64_t OpId = 0;
		Require(AppSession->Load("file:///demo.webm", &OpId, Error) && AppSession->Play(Error), Error);

		auto Ctx = FContext::Create(std::make_unique<FTestGuiBackend>(), {640, 480, 1.0}, Error);
		auto Device = std::make_shared<FTestGraphicsDevice>();
		FMediaPlayerOptions ExtOpts;
		ExtOpts.ExternalSession = AppSession;
		auto Player = FMediaPlayerWidget::Create(ExtOpts, Error);
		Require(Player != nullptr, Error);
		Require(Ctx->SetRoot(Player->GetRootWidget(), Error) && Ctx->Update(0.0, Error), Error);
		Require(Player->BindGraphicsDevice(Device, Error), Error);

		// Deliver a synthetic RGBA8 frame and upload it
		Media::FVideoFrame Frame;
		Frame.Width = 4;
		Frame.Height = 4;
		Frame.StrideBytes = 16;
		Frame.Format = Media::EPixelFormat::Rgba8;
		Frame.MediaPositionNanoseconds = 5000000000ll;
		Frame.FrameSequence = 1;
		Frame.Pixels = std::make_shared<const std::vector<std::uint8_t>>(64u, static_cast<std::uint8_t>(0xCC));
		Require(Player->DeliverVideoFrame(Frame, Error), Error);
		Require(Player->Synchronize(Error), Error);
		auto Tex = std::dynamic_pointer_cast<FTestTexture>(Player->GetExternalTextureSurface()->GetTexture());
		Require(Tex && Tex->IsOpen() && Tex->UpdateCount == 1, "Texture upload failed");

		// Seek via normalized progress (50% of 10s = 5s)
		Require(Player->SeekNormalized(0.5, Error) && Player->Synchronize(Error), Error);
		FPropertyValue TimeText;
		Require(Player->GetTimeLabel()->Get(EProperty::Text, TimeText, Error) &&
		        std::get<std::string>(TimeText) == "00:05 / 00:10", "Time label sync mismatch");

		// Unbind display: closes texture, stops frame delivery, app-owned session STILL PLAYING!
		Require(Player->UnbindDisplay(Error), Error);
		Require(!Tex->IsOpen() && Tex->CloseCount == 1, "Unbind must close owned Graphics::ITexture");
		Require(!AppSession->IsClosed() && AppSession->GetState() == Media::EPlaybackState::Playing,
		        "Unbind must leave app-owned Media::ISession playing independently");

		// Clean close also leaves app-owned session running
		Player->Close();
		Require(!AppSession->IsClosed() && AppSession->GetState() == Media::EPlaybackState::Playing,
		        "Widget close must not close app-owned Media::ISession");
		AppSession->Close();
		Require(Ctx->Close(Error), Error);
		std::cout << "[PASS] VeroScriptGuiMedia missing-provider, geometry, controls & app-owned unbind\n";
	}

#if defined(VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER) && VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER && defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
	bool GenerateTestWebMFile(const std::filesystem::path& OutPath, std::string& Error)
	{
		std::string PathStr = OutPath.string();
		std::replace(PathStr.begin(), PathStr.end(), '\\', '/');
		const std::string PipelineDesc =
			"webmmux name=mux ! filesink location=\"" + PathStr + "\" "
			"videotestsrc num-buffers=30 pattern=smpte ! video/x-raw,width=160,height=120,framerate=30/1 ! "
			"vp8enc deadline=1 ! mux. "
			"audiotestsrc num-buffers=50 wave=sine freq=440 ! audio/x-raw,rate=48000,channels=2 ! "
			"opusenc ! mux.";
		GError* GstErr = nullptr;
		GstElement* Pipeline = gst_parse_launch(PipelineDesc.c_str(), &GstErr);
		if (!Pipeline || GstErr)
		{
			Error = GstErr ? std::string(GstErr->message) : "gst_parse_launch failed";
			if (GstErr) g_error_free(GstErr);
			if (Pipeline) gst_object_unref(Pipeline);
			return false;
		}
		gst_element_set_state(Pipeline, GST_STATE_PLAYING);
		GstBus* Bus = gst_element_get_bus(Pipeline);
		GstMessage* Msg = gst_bus_timed_pop_filtered(
			Bus, 15 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_ERROR | GST_MESSAGE_EOS));
		const bool bOk = (Msg && GST_MESSAGE_TYPE(Msg) == GST_MESSAGE_EOS);
		if (Msg) gst_message_unref(Msg);
		gst_object_unref(Bus);
		gst_element_set_state(Pipeline, GST_STATE_NULL);
		gst_object_unref(Pipeline);
		return bOk && std::filesystem::exists(OutPath) && std::filesystem::file_size(OutPath) > 0;
	}

	void TestLiveGStreamerWebMIntoExternalTexture()
	{
		std::string Error;
		const auto Probe = Media::GStreamer::ProbeRuntime();
		Require(Probe.bSdkCompiledIn && Probe.bRuntimeInitialized && Probe.MissingPlugins.empty(),
		        "GStreamer runtime unavailable: " + Probe.DiagnosticMessage);

		const auto WebMPath = std::filesystem::temp_directory_path() / "veroscript_gui_media_live.webm";
		Require(GenerateTestWebMFile(WebMPath, Error), "WebM generation failed: " + Error);

		Media::GStreamer::FProviderOptions ProvOpts;
		ProvOpts.AudioSinkElementName = "fakesink";
		ProvOpts.AppSinkMaxBuffers = 3;
		ProvOpts.bSyncVideoToClock = true;
		Require(Media::GStreamer::RegisterProvider(Media::GetGlobalProviderRegistry(), ProvOpts, 100),
		        "RegisterProvider(gstreamer) failed");

		auto Ctx = FContext::Create(std::make_unique<FTestGuiBackend>(), {640, 480, 1.0}, Error);
		std::atomic<int> Wakeups{0};
		Require(Ctx->SetWakeupCallback([&]() { Wakeups.fetch_add(1, std::memory_order_relaxed); }, Error), Error);

		FMediaPlayerOptions Opts;
		Opts.PreferredProviderId = "gstreamer";
		auto Player = FMediaPlayerWidget::Create(Opts, Error);
		Require(Player != nullptr && Player->GetStatus().bProviderAvailable, "GStreamer player init failed: " + Error);

		Require(Ctx->SetRoot(Player->GetRootWidget(), Error) && Ctx->Update(0.0, Error), Error);
		Require(Ctx->SetIdleFrameReuseEnabled(true, Error) && Ctx->Update(0.016, Error), Error);

		auto Device = std::make_shared<FTestGraphicsDevice>();
		Require(Player->BindGraphicsDevice(Device, Error), Error);

		std::string Uri = "file:///" + WebMPath.string();
		std::replace(Uri.begin(), Uri.end(), '\\', '/');
		Require(Player->Load(Uri, Error), "Load WebM failed: " + Error);
		Require(Player->Play(Error), "Play WebM failed: " + Error);

		const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		std::shared_ptr<FTestTexture> UploadedTex;
		while (std::chrono::steady_clock::now() < Deadline)
		{
			Require(Player->Synchronize(Error), Error);
			UploadedTex = std::dynamic_pointer_cast<FTestTexture>(Player->GetExternalTextureSurface()->GetTexture());
			if (UploadedTex && UploadedTex->UpdateCount >= 3 && Player->GetStatus().ReceivedFrames >= 3)
			{
				break;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(15));
		}

		const auto LiveStatus = Player->GetStatus();
		Require(UploadedTex != nullptr && UploadedTex->UpdateCount >= 3 && LiveStatus.ReceivedFrames >= 3,
		        "Expected >= 3 live GStreamer WebM video frames uploaded (received=" +
		        std::to_string(LiveStatus.ReceivedFrames) + ", uploaded=" +
		        std::to_string(UploadedTex ? UploadedTex->UpdateCount : 0) + ")");
		Require(UploadedTex->GetWidth() == 160 && UploadedTex->GetHeight() == 120,
		        "Unexpected live WebM texture dimensions");
		Require(Wakeups.load() >= 1, "Expected RequestFrame() wakeup on live video frames");

		// Verify DrawTexture paint path with aspect ratio
		FPaintContext Canvas({0, 0, 640, 360});
		const FRect Fit = FMediaPlayerWidget::ComputeVideoRect(Canvas.GetBounds(), 160, 120, EAspectRatioMode::Contain);
		Require(Canvas.DrawTexture(Fit, UploadedTex, {1, 1, 1, 1}, Error) &&
		        Canvas.GetMeshes().size() == 1 && Canvas.GetMeshes()[0].ExternalTexture == UploadedTex,
		        "DrawTexture with live GStreamer texture failed");

		Player->Close();
		Require(!UploadedTex->IsOpen(), "Close must release live GStreamer Graphics::ITexture");
		Require(Ctx->Close(Error), Error);
		Media::GetGlobalProviderRegistry().UnregisterProvider("gstreamer");
		std::error_code Ec;
		std::filesystem::remove(WebMPath, Ec);
		std::cout << "[PASS] VeroScriptGuiMedia LIVE Win64 GStreamer 1.26.11 WebM -> FExternalTextureSurface (frames="
		          << UploadedTex->UpdateCount << ", wakeups=" << Wakeups.load() << ")\n";
	}
#endif
} // namespace

int main()
{
	try
	{
		TestMissingProviderAndGeometryAndUnbind();
#if defined(VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER) && VEROSCRIPT_GUI_MEDIA_HAS_GSTREAMER && defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
		TestLiveGStreamerWebMIntoExternalTexture();
#endif
		std::cout << "ALL VeroScriptGuiMediaTests PASSED\n";
		return 0;
	}
	catch (const std::exception& Ex)
	{
		std::cerr << "FAILED: " << Ex.what() << "\n";
		return 1;
	}
}
