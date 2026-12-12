// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace VeroScript::Media
{
	inline constexpr const char* ServiceId = "media";
	inline constexpr const char* ContractId = "veroscript.media";
	inline constexpr const char* ContractVersion = "0.1.0";
	inline constexpr std::int32_t MaxFrameWidth = 16384;
	inline constexpr std::int32_t MaxFrameHeight = 16384;
	inline constexpr std::uint64_t MaxFrameBytes = 128ull * 1024ull * 1024ull;

	enum class EPixelFormat : std::uint8_t
	{
		Unknown = 0,
		Rgba8 = 1
	};

	enum class EPlaybackState : std::uint8_t
	{
		Idle = 0,
		Loading,
		Ready,
		Playing,
		Paused,
		Ended,
		Error,
		Closed
	};

	enum class EEventType : std::uint8_t
	{
		None = 0,
		StateChanged,
		Loaded,
		SeekCompleted,
		EndOfStream,
		Error,
		FrameReady,
		Closed
	};

	struct FPlaybackError
	{
		std::string Code;
		std::string Message;
		bool bRecoverable = false;

		bool IsEmpty() const noexcept { return Code.empty() && Message.empty(); }
	};

	struct FSourceInfo
	{
		std::string Uri;
		bool bHasVideo = false;
		bool bHasAudio = false;
		std::int32_t VideoWidth = 0;
		std::int32_t VideoHeight = 0;
		// Negative when unknown or live stream.
		std::int64_t DurationNanoseconds = -1;
	};

	// Separates media stream position from pipeline/device presentation timestamp.
	struct FPlaybackTiming
	{
		std::int64_t MediaPositionNanoseconds = 0;
		std::int64_t PresentationTimestampNanoseconds = 0;
		std::int64_t DurationNanoseconds = -1;
		std::uint64_t SegmentGeneration = 0;
	};

	// Owned, immutable video frame payload safe for cross-thread delivery.
	// Pixels remain valid as long as the shared_ptr is held by the consumer.
	struct FVideoFrame
	{
		std::int32_t Width = 0;
		std::int32_t Height = 0;
		std::int32_t StrideBytes = 0;
		EPixelFormat Format = EPixelFormat::Rgba8;
		// Position in the media timeline (stream time).
		std::int64_t MediaPositionNanoseconds = 0;
		// Presentation timestamp aligned with the active playback clock.
		std::int64_t PresentationTimestampNanoseconds = 0;
		// Matches the session's active segment; frames from older segments are stale.
		std::uint64_t SegmentGeneration = 0;
		std::uint64_t FrameSequence = 0;
		std::shared_ptr<const std::vector<std::uint8_t>> Pixels;
	};

	struct FEvent
	{
		EEventType Type = EEventType::None;
		std::uint64_t SessionId = 0;
		std::uint64_t OperationId = 0;
		std::uint64_t SegmentGeneration = 0;
		EPlaybackState State = EPlaybackState::Idle;
		FPlaybackTiming Timing;
		FPlaybackError Error;
	};

	struct FAudioPcmFormat
	{
		std::int32_t SampleRate = 48000;
		std::int32_t Channels = 2;
	};

	struct FAudioClockReading
	{
		std::int64_t PlayedNanoseconds = 0;
		std::int64_t PendingFrames = 0;
		bool bValid = false;
	};

	// Optional host-supplied PCM audio sink with device playback clock reporting
	// (e.g., backed by VeroScriptAudio + Win64 IAudioClock::GetPosition).
	class IAudioOutputSink
	{
	public:
		virtual ~IAudioOutputSink() = default;
		virtual bool Configure(const FAudioPcmFormat& Format, std::string& Error) = 0;
		virtual bool QueuePcm(const float* InterleavedSamples, std::size_t FrameCount,
							  std::int64_t MediaPositionNanoseconds, std::string& Error) = 0;
		virtual bool SetPaused(bool bPaused, std::string& Error) = 0;
		virtual bool ClearQueue(std::string& Error) = 0;
		virtual bool GetClockReading(FAudioClockReading& OutReading) const = 0;
		virtual void Close() = 0;
	};

	struct FSessionOptions
	{
		// Bounded cross-thread frame delivery queue depth (1..32).
		std::uint32_t MaxQueuedFrames = 3;
		// When true and AudioSink is non-null, provider routes decoded PCM to AudioSink.
		bool bUseHostAudioSink = false;
		std::shared_ptr<IAudioOutputSink> AudioSink;
		std::function<void(const FEvent&)> OnEvent;
		std::function<void(const FVideoFrame&)> OnVideoFrame;
	};

	struct FCapabilities
	{
		std::string ProviderId;
		bool bVideoDecode = false;
		bool bAudioOutput = false;
		bool bHostAudioSink = false;
		bool bSeek = false;
		std::vector<std::string> SupportedContainers;
	};

	struct FQueueMetrics
	{
		std::uint64_t DeliveredFrames = 0;
		std::uint64_t DroppedFrames = 0;
		std::uint64_t StaleFramesRejected = 0;
		std::uint32_t CurrentQueuedFrames = 0;
	};

	bool ValidateVideoFrame(const FVideoFrame& Frame, std::string& Error);
	bool ValidateSessionOptions(const FSessionOptions& Options, std::string& Error);
	const char* PlaybackStateToString(EPlaybackState State) noexcept;

	// Thread-safe session delivery guard enforcing segment generation isolation,
	// bounded frame queues, async operation ownership, and post-close callback suppression.
	class FSessionDeliveryGuard
	{
	public:
		explicit FSessionDeliveryGuard(std::uint64_t SessionId, const FSessionOptions& Options);

		std::uint64_t GetSessionId() const noexcept { return SessionId_; }
		std::uint64_t BeginNewSegment(std::uint64_t* OutOperationId = nullptr);
		std::uint64_t GetCurrentSegmentGeneration() const noexcept;
		std::uint64_t GetActiveOperationId() const noexcept;

		bool IsClosed() const noexcept;
		void Close();

		// Returns false if closed or frame belongs to a stale segment or fails validation.
		bool PushVideoFrame(FVideoFrame Frame, std::string* OutError = nullptr);
		bool TryPopVideoFrame(FVideoFrame& OutFrame);
		bool TryPeekLatestFrame(FVideoFrame& OutFrame) const;

		// Dispatches an event only if the session is open and (when RequireCurrentSegment is true)
		// the event's segment/operation matches the current generation.
		bool EmitEvent(const FEvent& Event, bool bRequireCurrentSegment = true);

		FQueueMetrics GetMetrics() const;

	private:
		std::uint64_t SessionId_ = 0;
		std::uint32_t MaxQueuedFrames_ = 3;
		mutable std::mutex Mutex_;
		bool bClosed_ = false;
		std::uint64_t SegmentGeneration_ = 1;
		std::uint64_t ActiveOperationId_ = 0;
		std::uint64_t NextOperationId_ = 1;
		std::uint64_t NextFrameSequence_ = 1;
		std::deque<FVideoFrame> FrameQueue_;
		FVideoFrame LatestFrame_;
		bool bHasLatestFrame_ = false;
		FQueueMetrics Metrics_;
		std::function<void(const FEvent&)> OnEvent_;
		std::function<void(const FVideoFrame&)> OnVideoFrame_;
	};

	class ISession
	{
	public:
		virtual ~ISession() = default;
		virtual std::uint64_t GetSessionId() const noexcept = 0;
		virtual EPlaybackState GetState() const noexcept = 0;
		virtual FSourceInfo GetSourceInfo() const = 0;
		virtual FPlaybackTiming GetTiming() const = 0;
		virtual FPlaybackError GetLastError() const = 0;
		virtual FQueueMetrics GetQueueMetrics() const = 0;
		virtual bool Load(const std::string& Uri, std::uint64_t* OutOperationId, std::string& Error) = 0;
		virtual bool Play(std::string& Error) = 0;
		virtual bool Pause(std::string& Error) = 0;
		virtual bool Seek(std::int64_t PositionNanoseconds, std::uint64_t* OutOperationId, std::string& Error) = 0;
		virtual bool SetVolume(double Volume, std::string& Error) = 0;
		virtual bool SetMuted(bool bMuted, std::string& Error) = 0;
		virtual bool TryAcquireLatestFrame(FVideoFrame& OutFrame) const = 0;
		virtual bool TryPopVideoFrame(FVideoFrame& OutFrame) = 0;
		virtual void Close() = 0;
		virtual bool IsClosed() const noexcept = 0;
	};

	class IService
	{
	public:
		virtual ~IService() = default;
		virtual const char* GetProviderId() const noexcept = 0;
		virtual FCapabilities GetCapabilities() const noexcept = 0;
		virtual std::shared_ptr<ISession> CreateSession(const FSessionOptions& Options, std::string& Error) = 0;
	};

	// Null with empty Error means an optional provider is not configured.
	// A configured provider must report failures through Error.
	using FServiceFactory = std::function<std::shared_ptr<IService>(const std::string& ProviderId, std::string& Error)>;

	class FProviderRegistry
	{
	public:
		bool RegisterProvider(const std::string& ProviderId, FServiceFactory Factory, int Priority = 0);
		bool UnregisterProvider(const std::string& ProviderId);
		bool HasProvider(const std::string& ProviderId) const;
		std::vector<std::string> ListProviders() const;
		// Empty PreferredProviderId selects the highest-priority registered provider.
		std::shared_ptr<IService> CreateService(const std::string& PreferredProviderId, std::string& Error) const;

	private:
		struct FEntry
		{
			std::string ProviderId;
			FServiceFactory Factory;
			int Priority = 0;
		};
		mutable std::mutex Mutex_;
		std::vector<FEntry> Entries_;
	};

	FProviderRegistry& GetGlobalProviderRegistry();
	std::uint64_t AllocateSessionId() noexcept;
} // namespace VeroScript::Media
