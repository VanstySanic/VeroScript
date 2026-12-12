// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptMediaGStreamer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <thread>
#include <utility>

#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
#include <gst/app/gstappsink.h>
#include <gst/audio/audio.h>
#include <gst/gst.h>
#include <gst/pbutils/missing-plugins.h>
#include <gst/video/video.h>
#endif

namespace VeroScript::Media::GStreamer
{
	namespace
	{
		std::vector<std::string> DefaultCorePlugins()
		{
			return {"playbin3", "appsink", "videoconvert", "audioconvert", "audioresample"};
		}

		std::string NormalizeUri(const std::string& Input)
		{
			if (Input.find("://") != std::string::npos)
			{
				return Input;
			}
#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
			gchar* Uri = gst_filename_to_uri(Input.c_str(), nullptr);
			if (Uri)
			{
				std::string Result(Uri);
				g_free(Uri);
				return Result;
			}
#endif
			std::string Converted = Input;
			std::replace(Converted.begin(), Converted.end(), '\\', '/');
			if (!Converted.empty() && Converted[0] != '/')
			{
				return "file:///" + Converted;
			}
			return "file://" + Converted;
		}

#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
		bool EnsureGStreamerInitialized(std::string& Error)
		{
			static std::mutex InitMutex;
			static bool bAttempted = false;
			static bool bSucceeded = false;
			static std::string CachedError;

			std::lock_guard<std::mutex> Lock(InitMutex);
			if (bAttempted)
			{
				if (!bSucceeded)
				{
					Error = CachedError;
				}
				return bSucceeded;
			}

			bAttempted = true;
			GError* GstErr = nullptr;
			if (!gst_init_check(nullptr, nullptr, &GstErr))
			{
				CachedError = "gstreamer.init_failed: ";
				if (GstErr && GstErr->message)
				{
					CachedError += GstErr->message;
				}
				else
				{
					CachedError += "unknown GStreamer initialization failure";
				}
				if (GstErr)
				{
					g_error_free(GstErr);
				}
				Error = CachedError;
				bSucceeded = false;
				return false;
			}
			bSucceeded = true;
			return true;
		}

		class FGStreamerSession final : public ISession, public std::enable_shared_from_this<FGStreamerSession>
		{
		public:
			FGStreamerSession(std::uint64_t SessionId, const FSessionOptions& Options, const FProviderOptions& ProviderOpts)
				: Guard_(SessionId, Options), Options_(Options), ProviderOptions_(ProviderOpts)
			{
			}

			~FGStreamerSession() override
			{
				Close();
			}

			std::uint64_t GetSessionId() const noexcept override { return Guard_.GetSessionId(); }

			EPlaybackState GetState() const noexcept override
			{
				return State_.load(std::memory_order_acquire);
			}

			FSourceInfo GetSourceInfo() const override
			{
				std::lock_guard<std::mutex> Lock(StateMutex_);
				return SourceInfo_;
			}

			FPlaybackTiming GetTiming() const override
			{
				std::lock_guard<std::mutex> Lock(StateMutex_);
				FPlaybackTiming Result = Timing_;
				Result.SegmentGeneration = Guard_.GetCurrentSegmentGeneration();
				if (Pipeline_ && !Guard_.IsClosed())
				{
					gint64 Pos = GST_CLOCK_TIME_NONE;
					gint64 Dur = GST_CLOCK_TIME_NONE;
					if (gst_element_query_position(Pipeline_, GST_FORMAT_TIME, &Pos) && GST_CLOCK_TIME_IS_VALID(Pos))
					{
						Result.MediaPositionNanoseconds = static_cast<std::int64_t>(Pos);
					}
					if (gst_element_query_duration(Pipeline_, GST_FORMAT_TIME, &Dur) && GST_CLOCK_TIME_IS_VALID(Dur))
					{
						Result.DurationNanoseconds = static_cast<std::int64_t>(Dur);
					}
					if (Options_.bUseHostAudioSink && Options_.AudioSink)
					{
						FAudioClockReading Reading;
						if (Options_.AudioSink->GetClockReading(Reading) && Reading.bValid)
						{
							Result.PresentationTimestampNanoseconds = Reading.PlayedNanoseconds;
						}
					}
				}
				return Result;
			}

			FPlaybackError GetLastError() const override
			{
				std::lock_guard<std::mutex> Lock(StateMutex_);
				return LastError_;
			}

			FQueueMetrics GetQueueMetrics() const override
			{
				return Guard_.GetMetrics();
			}

			bool Load(const std::string& Uri, std::uint64_t* OutOperationId, std::string& Error) override
			{
				if (Guard_.IsClosed())
				{
					Error = "media.session_closed: cannot load on a closed session";
					return false;
				}
				if (Uri.empty())
				{
					Error = "media.invalid_uri: URI must not be empty";
					return false;
				}

				TearDownPipeline();

				std::uint64_t OpId = 0;
				const std::uint64_t SegGen = Guard_.BeginNewSegment(&OpId);
				if (OutOperationId)
				{
					*OutOperationId = OpId;
				}
				ActiveSegmentGen_.store(SegGen, std::memory_order_release);
				ActiveOpId_.store(OpId, std::memory_order_release);
				PendingAsyncKind_.store(1, std::memory_order_release); // 1 = Load

				if (Options_.bUseHostAudioSink && Options_.AudioSink)
				{
					std::string ClearErr;
					Options_.AudioSink->ClearQueue(ClearErr);
				}

				const std::string NormalizedUri = NormalizeUri(Uri);
				{
					std::lock_guard<std::mutex> Lock(StateMutex_);
					SourceInfo_ = FSourceInfo{};
					SourceInfo_.Uri = NormalizedUri;
					Timing_ = FPlaybackTiming{};
					Timing_.SegmentGeneration = SegGen;
					LastError_ = FPlaybackError{};
				}

				if (!BuildPipeline(NormalizedUri, Error))
				{
					SetErrorState("gstreamer.pipeline_build_failed", Error, false, SegGen, OpId);
					return false;
				}

				TransitionState(EPlaybackState::Loading, SegGen, OpId);
				bStopBusThread_.store(false, std::memory_order_release);
				BusThread_ = std::thread([this]() { BusThreadMain(); });

				const GstStateChangeReturn Ret = gst_element_set_state(Pipeline_, GST_STATE_PAUSED);
				if (Ret == GST_STATE_CHANGE_FAILURE)
				{
					Error = "gstreamer.state_change_failed: failed to transition playbin3 to PAUSED";
					SetErrorState("gstreamer.state_change_failed", Error, false, SegGen, OpId);
					TearDownPipeline();
					return false;
				}

				Error.clear();
				return true;
			}

			bool Play(std::string& Error) override
			{
				if (Guard_.IsClosed())
				{
					Error = "media.session_closed";
					return false;
				}
				std::lock_guard<std::mutex> Lock(PipelineMutex_);
				if (!Pipeline_)
				{
					Error = "media.not_loaded: call Load() before Play()";
					return false;
				}
				if (Options_.bUseHostAudioSink && Options_.AudioSink)
				{
					std::string SinkErr;
					Options_.AudioSink->SetPaused(false, SinkErr);
				}
				const GstStateChangeReturn Ret = gst_element_set_state(Pipeline_, GST_STATE_PLAYING);
				if (Ret == GST_STATE_CHANGE_FAILURE)
				{
					Error = "gstreamer.play_failed: failed to transition pipeline to PLAYING";
					return false;
				}
				TransitionState(EPlaybackState::Playing, Guard_.GetCurrentSegmentGeneration(), 0);
				Error.clear();
				return true;
			}

			bool Pause(std::string& Error) override
			{
				if (Guard_.IsClosed())
				{
					Error = "media.session_closed";
					return false;
				}
				std::lock_guard<std::mutex> Lock(PipelineMutex_);
				if (!Pipeline_)
				{
					Error = "media.not_loaded: call Load() before Pause()";
					return false;
				}
				if (Options_.bUseHostAudioSink && Options_.AudioSink)
				{
					std::string SinkErr;
					Options_.AudioSink->SetPaused(true, SinkErr);
				}
				const GstStateChangeReturn Ret = gst_element_set_state(Pipeline_, GST_STATE_PAUSED);
				if (Ret == GST_STATE_CHANGE_FAILURE)
				{
					Error = "gstreamer.pause_failed: failed to transition pipeline to PAUSED";
					return false;
				}
				TransitionState(EPlaybackState::Paused, Guard_.GetCurrentSegmentGeneration(), 0);
				Error.clear();
				return true;
			}

			bool Seek(std::int64_t PositionNanoseconds, std::uint64_t* OutOperationId, std::string& Error) override
			{
				if (Guard_.IsClosed())
				{
					Error = "media.session_closed";
					return false;
				}
				if (PositionNanoseconds < 0)
				{
					Error = "media.invalid_seek: position must be >= 0";
					return false;
				}
				std::lock_guard<std::mutex> Lock(PipelineMutex_);
				if (!Pipeline_)
				{
					Error = "media.not_loaded: call Load() before Seek()";
					return false;
				}

				std::uint64_t OpId = 0;
				const std::uint64_t SegGen = Guard_.BeginNewSegment(&OpId);
				if (OutOperationId)
				{
					*OutOperationId = OpId;
				}
				ActiveSegmentGen_.store(SegGen, std::memory_order_release);
				ActiveOpId_.store(OpId, std::memory_order_release);
				PendingAsyncKind_.store(2, std::memory_order_release); // 2 = Seek

				if (Options_.bUseHostAudioSink && Options_.AudioSink)
				{
					std::string ClearErr;
					Options_.AudioSink->ClearQueue(ClearErr);
				}

				const gboolean Ok = gst_element_seek_simple(
					Pipeline_,
					GST_FORMAT_TIME,
					static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT),
					static_cast<gint64>(PositionNanoseconds));
				if (!Ok)
				{
					Error = "gstreamer.seek_failed: gst_element_seek_simple returned false";
					return false;
				}
				{
					std::lock_guard<std::mutex> SLock(StateMutex_);
					Timing_.MediaPositionNanoseconds = PositionNanoseconds;
					Timing_.SegmentGeneration = SegGen;
				}
				Error.clear();
				return true;
			}

			bool SetVolume(double Volume, std::string& Error) override
			{
				if (Guard_.IsClosed())
				{
					Error = "media.session_closed";
					return false;
				}
				if (!std::isfinite(Volume) || Volume < 0.0 || Volume > 4.0)
				{
					Error = "media.invalid_volume: expected finite value in 0..4";
					return false;
				}
				std::lock_guard<std::mutex> Lock(PipelineMutex_);
				Volume_ = Volume;
				if (Pipeline_)
				{
					g_object_set(G_OBJECT(Pipeline_), "volume", Volume_, nullptr);
				}
				Error.clear();
				return true;
			}

			bool SetMuted(bool bMuted, std::string& Error) override
			{
				if (Guard_.IsClosed())
				{
					Error = "media.session_closed";
					return false;
				}
				std::lock_guard<std::mutex> Lock(PipelineMutex_);
				bMuted_ = bMuted;
				if (Pipeline_)
				{
					g_object_set(G_OBJECT(Pipeline_), "mute", bMuted_ ? TRUE : FALSE, nullptr);
				}
				Error.clear();
				return true;
			}

			bool TryAcquireLatestFrame(FVideoFrame& OutFrame) const override
			{
				return Guard_.TryPeekLatestFrame(OutFrame);
			}

			bool TryPopVideoFrame(FVideoFrame& OutFrame) override
			{
				return Guard_.TryPopVideoFrame(OutFrame);
			}

			void Close() override
			{
				if (Guard_.IsClosed())
				{
					return;
				}
				Guard_.Close();
				State_.store(EPlaybackState::Closed, std::memory_order_release);
				TearDownPipeline();
				if (Options_.bUseHostAudioSink && Options_.AudioSink)
				{
					Options_.AudioSink->Close();
				}
			}

			bool IsClosed() const noexcept override
			{
				return Guard_.IsClosed();
			}

		private:
			static GstFlowReturn OnNewVideoSample(GstAppSink* Sink, gpointer UserData)
			{
				auto* Self = static_cast<FGStreamerSession*>(UserData);
				if (!Self || Self->Guard_.IsClosed())
				{
					return GST_FLOW_FLUSHING;
				}
				GstSample* Sample = gst_app_sink_pull_sample(Sink);
				if (!Sample)
				{
					return GST_FLOW_OK;
				}
				Self->HandleVideoSample(Sample);
				gst_sample_unref(Sample);
				return GST_FLOW_OK;
			}

			static GstFlowReturn OnNewAudioSample(GstAppSink* Sink, gpointer UserData)
			{
				auto* Self = static_cast<FGStreamerSession*>(UserData);
				if (!Self || Self->Guard_.IsClosed())
				{
					return GST_FLOW_FLUSHING;
				}
				GstSample* Sample = gst_app_sink_pull_sample(Sink);
				if (!Sample)
				{
					return GST_FLOW_OK;
				}
				Self->HandleAudioSample(Sample);
				gst_sample_unref(Sample);
				return GST_FLOW_OK;
			}

			void HandleVideoSample(GstSample* Sample)
			{
				if (Guard_.IsClosed())
				{
					return;
				}
				GstCaps* Caps = gst_sample_get_caps(Sample);
				GstBuffer* Buffer = gst_sample_get_buffer(Sample);
				if (!Caps || !Buffer)
				{
					return;
				}

				GstVideoInfo Info;
				if (!gst_video_info_from_caps(&Info, Caps))
				{
					return;
				}
				const std::int32_t Width = static_cast<std::int32_t>(GST_VIDEO_INFO_WIDTH(&Info));
				const std::int32_t Height = static_cast<std::int32_t>(GST_VIDEO_INFO_HEIGHT(&Info));
				if (Width <= 0 || Height <= 0 || Width > 16384 || Height > 16384)
				{
					return;
				}

				GstVideoFrame GstFrame;
				if (!gst_video_frame_map(&GstFrame, &Info, Buffer, GST_MAP_READ))
				{
					return;
				}

				const std::int32_t TightStride = Width * 4;
				const auto* SrcBase = static_cast<const std::uint8_t*>(GST_VIDEO_FRAME_PLANE_DATA(&GstFrame, 0));
				const std::int32_t SrcStride = static_cast<std::int32_t>(GST_VIDEO_FRAME_PLANE_STRIDE(&GstFrame, 0));
				if (!SrcBase || SrcStride < TightStride)
				{
					gst_video_frame_unmap(&GstFrame);
					return;
				}
				auto Pixels = std::make_shared<std::vector<std::uint8_t>>(
					static_cast<std::size_t>(TightStride) * static_cast<std::size_t>(Height));
				for (std::int32_t Row = 0; Row < Height; ++Row)
				{
					std::memcpy(Pixels->data() + static_cast<std::size_t>(Row) * static_cast<std::size_t>(TightStride),
								SrcBase + static_cast<std::size_t>(Row) * static_cast<std::size_t>(SrcStride),
								static_cast<std::size_t>(TightStride));
				}
				gst_video_frame_unmap(&GstFrame);

				const GstSegment* Segment = gst_sample_get_segment(Sample);
				const GstClockTime RawPts = GST_BUFFER_PTS(Buffer);
				std::int64_t MediaPosNs = 0;
				std::int64_t PresentationNs = 0;
				if (GST_CLOCK_TIME_IS_VALID(RawPts))
				{
					MediaPosNs = static_cast<std::int64_t>(RawPts);
					PresentationNs = static_cast<std::int64_t>(RawPts);
					if (Segment && Segment->format == GST_FORMAT_TIME)
					{
						const guint64 StreamTime = gst_segment_to_stream_time(Segment, GST_FORMAT_TIME, RawPts);
						const guint64 RunningTime = gst_segment_to_running_time(Segment, GST_FORMAT_TIME, RawPts);
						if (GST_CLOCK_TIME_IS_VALID(StreamTime))
						{
							MediaPosNs = static_cast<std::int64_t>(StreamTime);
						}
						if (GST_CLOCK_TIME_IS_VALID(RunningTime))
						{
							PresentationNs = static_cast<std::int64_t>(RunningTime);
						}
					}
				}

				const std::uint64_t SegGen = ActiveSegmentGen_.load(std::memory_order_acquire);
				FVideoFrame Frame;
				Frame.Width = Width;
				Frame.Height = Height;
				Frame.StrideBytes = TightStride;
				Frame.Format = EPixelFormat::Rgba8;
				Frame.MediaPositionNanoseconds = MediaPosNs;
				Frame.PresentationTimestampNanoseconds = PresentationNs;
				Frame.SegmentGeneration = SegGen;
				Frame.Pixels = std::move(Pixels);

				{
					std::lock_guard<std::mutex> Lock(StateMutex_);
					SourceInfo_.bHasVideo = true;
					SourceInfo_.VideoWidth = Width;
					SourceInfo_.VideoHeight = Height;
					Timing_.MediaPositionNanoseconds = MediaPosNs;
					Timing_.PresentationTimestampNanoseconds = PresentationNs;
					Timing_.SegmentGeneration = SegGen;
				}

				if (Guard_.PushVideoFrame(std::move(Frame)))
				{
					FEvent Ev;
					Ev.Type = EEventType::FrameReady;
					Ev.SegmentGeneration = SegGen;
					Ev.State = State_.load(std::memory_order_acquire);
					Ev.Timing.MediaPositionNanoseconds = MediaPosNs;
					Ev.Timing.PresentationTimestampNanoseconds = PresentationNs;
					Ev.Timing.SegmentGeneration = SegGen;
					Guard_.EmitEvent(Ev, true);
				}
			}

			void HandleAudioSample(GstSample* Sample)
			{
				if (Guard_.IsClosed() || !Options_.bUseHostAudioSink || !Options_.AudioSink)
				{
					return;
				}
				GstCaps* Caps = gst_sample_get_caps(Sample);
				GstBuffer* Buffer = gst_sample_get_buffer(Sample);
				if (!Caps || !Buffer)
				{
					return;
				}

				GstAudioInfo AudioInfo;
				if (!gst_audio_info_from_caps(&AudioInfo, Caps))
				{
					return;
				}
				const std::int32_t SampleRate = GST_AUDIO_INFO_RATE(&AudioInfo);
				const std::int32_t Channels = GST_AUDIO_INFO_CHANNELS(&AudioInfo);
				if (SampleRate <= 0 || Channels <= 0)
				{
					return;
				}

				if (!bHostAudioConfigured_.exchange(true, std::memory_order_acq_rel))
				{
					FAudioPcmFormat Format;
					Format.SampleRate = SampleRate;
					Format.Channels = Channels;
					std::string ConfigErr;
					Options_.AudioSink->Configure(Format, ConfigErr);
					std::lock_guard<std::mutex> Lock(StateMutex_);
					SourceInfo_.bHasAudio = true;
				}

				GstMapInfo Map;
				if (!gst_buffer_map(Buffer, &Map, GST_MAP_READ))
				{
					return;
				}
				const std::size_t TotalFloats = Map.size / sizeof(float);
				const std::size_t FrameCount = TotalFloats / static_cast<std::size_t>(Channels);
				const std::int64_t PtsNs = GST_CLOCK_TIME_IS_VALID(GST_BUFFER_PTS(Buffer))
					? static_cast<std::int64_t>(GST_BUFFER_PTS(Buffer))
					: 0;
				if (FrameCount > 0)
				{
					std::string QueueErr;
					Options_.AudioSink->QueuePcm(reinterpret_cast<const float*>(Map.data), FrameCount, PtsNs, QueueErr);
				}
				gst_buffer_unmap(Buffer, &Map);
			}

			bool BuildPipeline(const std::string& NormalizedUri, std::string& Error)
			{
				std::lock_guard<std::mutex> Lock(PipelineMutex_);

				GstElement* Playbin = gst_element_factory_make("playbin3", "vs_playbin3");
				if (!Playbin)
				{
					Error = "gstreamer.missing_plugin: required element 'playbin3' is unavailable";
					return false;
				}

				// Video bin: videoconvert ! video/x-raw,format=RGBA ! appsink
				GstElement* VideoBin = gst_bin_new("vs_video_bin");
				GstElement* VideoConvert = gst_element_factory_make("videoconvert", "vs_videoconvert");
				GstElement* VideoSink = gst_element_factory_make("appsink", "vs_videosink");
				if (!VideoBin || !VideoConvert || !VideoSink)
				{
					if (VideoBin) gst_object_unref(VideoBin);
					if (VideoConvert) gst_object_unref(VideoConvert);
					if (VideoSink) gst_object_unref(VideoSink);
					gst_object_unref(Playbin);
					Error = "gstreamer.missing_plugin: required video elements (videoconvert/appsink) unavailable";
					return false;
				}

				GstCaps* RgbaCaps = gst_caps_from_string("video/x-raw,format=RGBA");
				gst_app_sink_set_caps(GST_APP_SINK(VideoSink), RgbaCaps);
				gst_caps_unref(RgbaCaps);

				const guint MaxBufs = static_cast<guint>(std::clamp<std::uint32_t>(ProviderOptions_.AppSinkMaxBuffers, 1u, 16u));
				g_object_set(G_OBJECT(VideoSink),
							 "emit-signals", FALSE,
							 "sync", ProviderOptions_.bSyncVideoToClock ? TRUE : FALSE,
							 "max-buffers", MaxBufs,
							 "drop", TRUE,
							 nullptr);

				GstAppSinkCallbacks VideoCallbacks{};
				VideoCallbacks.new_sample = &FGStreamerSession::OnNewVideoSample;
				gst_app_sink_set_callbacks(GST_APP_SINK(VideoSink), &VideoCallbacks, this, nullptr);

				gst_bin_add_many(GST_BIN(VideoBin), VideoConvert, VideoSink, nullptr);
				if (!gst_element_link(VideoConvert, VideoSink))
				{
					gst_object_unref(VideoBin);
					gst_object_unref(Playbin);
					Error = "gstreamer.link_failed: failed to link videoconvert -> appsink";
					return false;
				}
				GstPad* VideoPad = gst_element_get_static_pad(VideoConvert, "sink");
				gst_element_add_pad(VideoBin, gst_ghost_pad_new("sink", VideoPad));
				gst_object_unref(VideoPad);

				g_object_set(G_OBJECT(Playbin), "uri", NormalizedUri.c_str(), "video-sink", VideoBin, nullptr);

				// Audio sink configuration
				bHostAudioConfigured_.store(false, std::memory_order_release);
				if (Options_.bUseHostAudioSink && Options_.AudioSink)
				{
					GstElement* AudioBin = gst_bin_new("vs_audio_bin");
					GstElement* AudioConvert = gst_element_factory_make("audioconvert", "vs_audioconvert");
					GstElement* AudioResample = gst_element_factory_make("audioresample", "vs_audioresample");
					GstElement* AudioSink = gst_element_factory_make("appsink", "vs_audiosink");
					if (!AudioBin || !AudioConvert || !AudioResample || !AudioSink)
					{
						if (AudioBin) gst_object_unref(AudioBin);
						if (AudioConvert) gst_object_unref(AudioConvert);
						if (AudioResample) gst_object_unref(AudioResample);
						if (AudioSink) gst_object_unref(AudioSink);
						gst_object_unref(Playbin);
						Error = "gstreamer.missing_plugin: required audio elements (audioconvert/audioresample/appsink) unavailable";
						return false;
					}
					GstCaps* PcmCaps = gst_caps_from_string("audio/x-raw,format=F32LE,layout=interleaved,channels=2,rate=48000");
					gst_app_sink_set_caps(GST_APP_SINK(AudioSink), PcmCaps);
					gst_caps_unref(PcmCaps);
					g_object_set(G_OBJECT(AudioSink),
								 "emit-signals", FALSE,
								 "sync", TRUE,
								 "max-buffers", static_cast<guint>(8),
								 "drop", FALSE,
								 nullptr);
					GstAppSinkCallbacks AudioCallbacks{};
					AudioCallbacks.new_sample = &FGStreamerSession::OnNewAudioSample;
					gst_app_sink_set_callbacks(GST_APP_SINK(AudioSink), &AudioCallbacks, this, nullptr);
					gst_bin_add_many(GST_BIN(AudioBin), AudioConvert, AudioResample, AudioSink, nullptr);
					if (!gst_element_link_many(AudioConvert, AudioResample, AudioSink, nullptr))
					{
						gst_object_unref(AudioBin);
						gst_object_unref(Playbin);
						Error = "gstreamer.link_failed: failed to link audio PCM appsink bin";
						return false;
					}
					GstPad* AudioPad = gst_element_get_static_pad(AudioConvert, "sink");
					gst_element_add_pad(AudioBin, gst_ghost_pad_new("sink", AudioPad));
					gst_object_unref(AudioPad);
					g_object_set(G_OBJECT(Playbin), "audio-sink", AudioBin, nullptr);
				}
				else if (!ProviderOptions_.AudioSinkElementName.empty())
				{
					GstElement* CustomAudio = gst_element_factory_make(ProviderOptions_.AudioSinkElementName.c_str(), "vs_custom_audiosink");
					if (CustomAudio)
					{
						g_object_set(G_OBJECT(Playbin), "audio-sink", CustomAudio, nullptr);
					}
				}

				g_object_set(G_OBJECT(Playbin), "volume", Volume_, "mute", bMuted_ ? TRUE : FALSE, nullptr);

				Pipeline_ = Playbin;
				Bus_ = gst_element_get_bus(Pipeline_);
				return true;
			}

			void TearDownPipeline()
			{
				bStopBusThread_.store(true, std::memory_order_release);
				if (BusThread_.joinable())
				{
					BusThread_.join();
				}
				std::lock_guard<std::mutex> Lock(PipelineMutex_);
				if (Pipeline_)
				{
					gst_element_set_state(Pipeline_, GST_STATE_NULL);
				}
				if (Bus_)
				{
					gst_object_unref(Bus_);
					Bus_ = nullptr;
				}
				if (Pipeline_)
				{
					gst_object_unref(Pipeline_);
					Pipeline_ = nullptr;
				}
			}

			void BusThreadMain()
			{
				while (!bStopBusThread_.load(std::memory_order_acquire) && !Guard_.IsClosed())
				{
					GstBus* LocalBus = nullptr;
					{
						std::lock_guard<std::mutex> Lock(PipelineMutex_);
						if (Bus_)
						{
							LocalBus = static_cast<GstBus*>(gst_object_ref(Bus_));
						}
					}
					if (!LocalBus)
					{
						break;
					}

					GstMessage* Msg = gst_bus_timed_pop(LocalBus, 25 * GST_MSECOND);
					gst_object_unref(LocalBus);
					if (!Msg)
					{
						continue;
					}
					HandleBusMessage(Msg);
					gst_message_unref(Msg);
				}
			}

			void HandleBusMessage(GstMessage* Msg)
			{
				if (Guard_.IsClosed())
				{
					return;
				}
				const std::uint64_t SegGen = ActiveSegmentGen_.load(std::memory_order_acquire);
				const std::uint64_t OpId = ActiveOpId_.load(std::memory_order_acquire);

				switch (GST_MESSAGE_TYPE(Msg))
				{
				case GST_MESSAGE_ELEMENT:
					if (gst_is_missing_plugin_message(Msg))
					{
						gchar* Desc = gst_missing_plugin_message_get_description(Msg);
						std::string Detail = Desc ? std::string(Desc) : "unknown missing plugin";
						if (Desc) g_free(Desc);
						SetErrorState("gstreamer.missing_plugin", "Missing GStreamer plugin: " + Detail, false, SegGen, OpId);
					}
					break;

				case GST_MESSAGE_ERROR:
				{
					GError* Err = nullptr;
					gchar* DebugInfo = nullptr;
					gst_message_parse_error(Msg, &Err, &DebugInfo);
					std::string MsgText = (Err && Err->message) ? std::string(Err->message) : "GStreamer pipeline error";
					if (DebugInfo)
					{
						MsgText += " (";
						MsgText += DebugInfo;
						MsgText += ")";
					}
					if (Err) g_error_free(Err);
					if (DebugInfo) g_free(DebugInfo);
					SetErrorState("gstreamer.pipeline_error", MsgText, false, SegGen, OpId);
					break;
				}

				case GST_MESSAGE_EOS:
				{
					State_.store(EPlaybackState::Ended, std::memory_order_release);
					FEvent Ev;
					Ev.Type = EEventType::EndOfStream;
					Ev.SegmentGeneration = SegGen;
					Ev.State = EPlaybackState::Ended;
					Ev.Timing = GetTiming();
					Guard_.EmitEvent(Ev, true);
					break;
				}

				case GST_MESSAGE_ASYNC_DONE:
				{
					const int Kind = PendingAsyncKind_.exchange(0, std::memory_order_acq_rel);
					gint64 Dur = GST_CLOCK_TIME_NONE;
					{
						std::lock_guard<std::mutex> Lock(PipelineMutex_);
						if (Pipeline_)
						{
							gst_element_query_duration(Pipeline_, GST_FORMAT_TIME, &Dur);
						}
					}
					{
						std::lock_guard<std::mutex> Lock(StateMutex_);
						if (GST_CLOCK_TIME_IS_VALID(Dur))
						{
							SourceInfo_.DurationNanoseconds = static_cast<std::int64_t>(Dur);
							Timing_.DurationNanoseconds = static_cast<std::int64_t>(Dur);
						}
					}

					if (Kind == 1) // Load completed
					{
						if (State_.load(std::memory_order_acquire) == EPlaybackState::Loading)
						{
							TransitionState(EPlaybackState::Ready, SegGen, OpId);
						}
						FEvent Ev;
						Ev.Type = EEventType::Loaded;
						Ev.OperationId = OpId;
						Ev.SegmentGeneration = SegGen;
						Ev.State = State_.load(std::memory_order_acquire);
						Ev.Timing = GetTiming();
						Guard_.EmitEvent(Ev, true);
					}
					else if (Kind == 2) // Seek completed
					{
						FEvent Ev;
						Ev.Type = EEventType::SeekCompleted;
						Ev.OperationId = OpId;
						Ev.SegmentGeneration = SegGen;
						Ev.State = State_.load(std::memory_order_acquire);
						Ev.Timing = GetTiming();
						Guard_.EmitEvent(Ev, true);
					}
					break;
				}

				default:
					break;
				}
			}

			void TransitionState(EPlaybackState NewState, std::uint64_t SegGen, std::uint64_t OpId)
			{
				const EPlaybackState Prev = State_.exchange(NewState, std::memory_order_acq_rel);
				if (Prev == NewState || Guard_.IsClosed())
				{
					return;
				}
				FEvent Ev;
				Ev.Type = EEventType::StateChanged;
				Ev.OperationId = OpId;
				Ev.SegmentGeneration = SegGen;
				Ev.State = NewState;
				Guard_.EmitEvent(Ev, false);
			}

			void SetErrorState(const std::string& Code, const std::string& Message, bool bRecoverable,
							   std::uint64_t SegGen, std::uint64_t OpId)
			{
				{
					std::lock_guard<std::mutex> Lock(StateMutex_);
					LastError_ = FPlaybackError{Code, Message, bRecoverable};
				}
				State_.store(EPlaybackState::Error, std::memory_order_release);
				FEvent Ev;
				Ev.Type = EEventType::Error;
				Ev.OperationId = OpId;
				Ev.SegmentGeneration = SegGen;
				Ev.State = EPlaybackState::Error;
				Ev.Error = FPlaybackError{Code, Message, bRecoverable};
				Guard_.EmitEvent(Ev, false);
			}

			FSessionDeliveryGuard Guard_;
			FSessionOptions Options_;
			FProviderOptions ProviderOptions_;
			mutable std::mutex PipelineMutex_;
			GstElement* Pipeline_ = nullptr;
			GstBus* Bus_ = nullptr;
			double Volume_ = 1.0;
			bool bMuted_ = false;
			std::atomic<bool> bStopBusThread_{false};
			std::atomic<bool> bHostAudioConfigured_{false};
			std::thread BusThread_;
			mutable std::mutex StateMutex_;
			std::atomic<EPlaybackState> State_{EPlaybackState::Idle};
			std::atomic<std::uint64_t> ActiveSegmentGen_{1};
			std::atomic<std::uint64_t> ActiveOpId_{0};
			std::atomic<int> PendingAsyncKind_{0};
			FSourceInfo SourceInfo_;
			FPlaybackTiming Timing_;
			FPlaybackError LastError_;
		};

		class FGStreamerService final : public IService
		{
		public:
			explicit FGStreamerService(FProviderOptions Options) : Options_(std::move(Options)) {}

			const char* GetProviderId() const noexcept override { return ProviderId; }

			FCapabilities GetCapabilities() const noexcept override
			{
				FCapabilities Caps;
				Caps.ProviderId = ProviderId;
				Caps.bVideoDecode = true;
				Caps.bAudioOutput = true;
				Caps.bHostAudioSink = true;
				Caps.bSeek = true;
				Caps.SupportedContainers = {"webm", "mkv", "ogg", "mp4"};
				return Caps;
			}

			std::shared_ptr<ISession> CreateSession(const FSessionOptions& Options, std::string& Error) override
			{
				if (!ValidateSessionOptions(Options, Error))
				{
					return nullptr;
				}
				Error.clear();
				return std::make_shared<FGStreamerSession>(AllocateSessionId(), Options, Options_);
			}

		private:
			FProviderOptions Options_;
		};
#endif
	} // namespace

	FRuntimeDiagnostics ProbeRuntime(const std::vector<std::string>& RequiredPlugins)
	{
		FRuntimeDiagnostics Diag;
		const std::vector<std::string> ToCheck = RequiredPlugins.empty() ? DefaultCorePlugins() : RequiredPlugins;

#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
		Diag.bSdkCompiledIn = true;
		std::string InitErr;
		if (!EnsureGStreamerInitialized(InitErr))
		{
			Diag.bRuntimeInitialized = false;
			Diag.DiagnosticMessage = InitErr;
			return Diag;
		}
		Diag.bRuntimeInitialized = true;
		gchar* VerStr = gst_version_string();
		if (VerStr)
		{
			Diag.GStreamerVersion = VerStr;
			g_free(VerStr);
		}
		for (const auto& PluginName : ToCheck)
		{
			GstElementFactory* Factory = gst_element_factory_find(PluginName.c_str());
			if (!Factory)
			{
				Diag.MissingPlugins.push_back(PluginName);
			}
			else
			{
				gst_object_unref(Factory);
			}
		}
		if (!Diag.MissingPlugins.empty())
		{
			Diag.DiagnosticMessage = "gstreamer.missing_plugin: missing required GStreamer elements:";
			for (const auto& Missing : Diag.MissingPlugins)
			{
				Diag.DiagnosticMessage += " " + Missing;
			}
		}
		else
		{
			Diag.DiagnosticMessage = "ok";
		}
#else
		Diag.bSdkCompiledIn = false;
		Diag.bRuntimeInitialized = false;
		Diag.MissingPlugins = ToCheck;
		Diag.DiagnosticMessage =
			"gstreamer.runtime_unavailable: VeroScriptMediaGStreamer was built without GStreamer SDK headers/libs "
			"(configure with -DVEROSCRIPT_GSTREAMER_ROOT=<path>)";
#endif
		return Diag;
	}

	std::shared_ptr<IService> CreateService(const FProviderOptions& Options, std::string& Error)
	{
		const FRuntimeDiagnostics Diag = ProbeRuntime();
		if (!Diag.bSdkCompiledIn || !Diag.bRuntimeInitialized)
		{
			Error = Diag.DiagnosticMessage;
			return nullptr;
		}
		if (!Diag.MissingPlugins.empty())
		{
			Error = Diag.DiagnosticMessage;
			return nullptr;
		}
#if defined(VEROSCRIPT_GSTREAMER_HAS_SDK) && VEROSCRIPT_GSTREAMER_HAS_SDK
		Error.clear();
		return std::make_shared<FGStreamerService>(Options);
#else
		Error = Diag.DiagnosticMessage;
		return nullptr;
#endif
	}

	std::shared_ptr<IService> CreateService(std::string& Error)
	{
		return CreateService(FProviderOptions{}, Error);
	}

	bool RegisterProvider(FProviderRegistry& Registry, FProviderOptions Options, int Priority)
	{
		return Registry.RegisterProvider(
			ProviderId,
			[Options = std::move(Options)](const std::string&, std::string& Error)
			{ return CreateService(Options, Error); },
			Priority);
	}
} // namespace VeroScript::Media::GStreamer
