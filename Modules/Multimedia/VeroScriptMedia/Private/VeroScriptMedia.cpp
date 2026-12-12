// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptMedia.h"

#include <algorithm>
#include <utility>

namespace VeroScript::Media
{
	namespace
	{
		std::atomic<std::uint64_t> GNextSessionId{1};
	}

	std::uint64_t AllocateSessionId() noexcept
	{
		return GNextSessionId.fetch_add(1, std::memory_order_relaxed);
	}

	const char* PlaybackStateToString(EPlaybackState State) noexcept
	{
		switch (State)
		{
		case EPlaybackState::Idle: return "idle";
		case EPlaybackState::Loading: return "loading";
		case EPlaybackState::Ready: return "ready";
		case EPlaybackState::Playing: return "playing";
		case EPlaybackState::Paused: return "paused";
		case EPlaybackState::Ended: return "ended";
		case EPlaybackState::Error: return "error";
		case EPlaybackState::Closed: return "closed";
		}
		return "unknown";
	}

	bool ValidateVideoFrame(const FVideoFrame& Frame, std::string& Error)
	{
		if (Frame.Format != EPixelFormat::Rgba8)
		{
			Error = "media.invalid_frame: unsupported pixel format (expected RGBA8)";
			return false;
		}
		if (Frame.Width <= 0 || Frame.Height <= 0 || Frame.Width > MaxFrameWidth || Frame.Height > MaxFrameHeight)
		{
			Error = "media.invalid_frame: dimensions out of bounds";
			return false;
		}
		const std::uint64_t MinStride = static_cast<std::uint64_t>(Frame.Width) * 4ull;
		if (Frame.StrideBytes <= 0 || static_cast<std::uint64_t>(Frame.StrideBytes) < MinStride)
		{
			Error = "media.invalid_frame: stride smaller than width * 4";
			return false;
		}
		const std::uint64_t RequiredBytes =
			static_cast<std::uint64_t>(Frame.StrideBytes) * static_cast<std::uint64_t>(Frame.Height);
		if (RequiredBytes > MaxFrameBytes)
		{
			Error = "media.invalid_frame: frame byte size exceeds maximum budget";
			return false;
		}
		if (!Frame.Pixels || Frame.Pixels->size() < RequiredBytes)
		{
			Error = "media.invalid_frame: pixel buffer missing or smaller than stride * height";
			return false;
		}
		Error.clear();
		return true;
	}

	bool ValidateSessionOptions(const FSessionOptions& Options, std::string& Error)
	{
		if (Options.MaxQueuedFrames == 0 || Options.MaxQueuedFrames > 32)
		{
			Error = "media.invalid_options: MaxQueuedFrames must be in 1..32";
			return false;
		}
		if (Options.bUseHostAudioSink && !Options.AudioSink)
		{
			Error = "media.invalid_options: bUseHostAudioSink requires a non-null AudioSink";
			return false;
		}
		Error.clear();
		return true;
	}

	FSessionDeliveryGuard::FSessionDeliveryGuard(std::uint64_t SessionId, const FSessionOptions& Options)
		: SessionId_(SessionId),
		  MaxQueuedFrames_(std::clamp<std::uint32_t>(Options.MaxQueuedFrames, 1u, 32u)),
		  OnEvent_(Options.OnEvent),
		  OnVideoFrame_(Options.OnVideoFrame)
	{
	}

	std::uint64_t FSessionDeliveryGuard::BeginNewSegment(std::uint64_t* OutOperationId)
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		++SegmentGeneration_;
		ActiveOperationId_ = NextOperationId_++;
		FrameQueue_.clear();
		LatestFrame_ = FVideoFrame{};
		bHasLatestFrame_ = false;
		Metrics_.CurrentQueuedFrames = 0;
		if (OutOperationId)
		{
			*OutOperationId = ActiveOperationId_;
		}
		return SegmentGeneration_;
	}

	std::uint64_t FSessionDeliveryGuard::GetCurrentSegmentGeneration() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return SegmentGeneration_;
	}

	std::uint64_t FSessionDeliveryGuard::GetActiveOperationId() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return ActiveOperationId_;
	}

	bool FSessionDeliveryGuard::IsClosed() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return bClosed_;
	}

	void FSessionDeliveryGuard::Close()
	{
		std::function<void(const FEvent&)> CloseCallback;
		FEvent CloseEvent;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bClosed_)
			{
				return;
			}
			bClosed_ = true;
			++SegmentGeneration_;
			FrameQueue_.clear();
			LatestFrame_ = FVideoFrame{};
			bHasLatestFrame_ = false;
			Metrics_.CurrentQueuedFrames = 0;
			CloseCallback = std::move(OnEvent_);
			OnEvent_ = nullptr;
			OnVideoFrame_ = nullptr;
			CloseEvent.Type = EEventType::Closed;
			CloseEvent.SessionId = SessionId_;
			CloseEvent.SegmentGeneration = SegmentGeneration_;
			CloseEvent.State = EPlaybackState::Closed;
		}
		if (CloseCallback)
		{
			CloseCallback(CloseEvent);
		}
	}

	bool FSessionDeliveryGuard::PushVideoFrame(FVideoFrame Frame, std::string* OutError)
	{
		std::string ValidationError;
		if (!ValidateVideoFrame(Frame, ValidationError))
		{
			if (OutError)
			{
				*OutError = std::move(ValidationError);
			}
			return false;
		}

		std::function<void(const FVideoFrame&)> Callback;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bClosed_ || Frame.SegmentGeneration != SegmentGeneration_)
			{
				++Metrics_.StaleFramesRejected;
				if (OutError)
				{
					*OutError = bClosed_ ? "media.session_closed" : "media.stale_segment_frame";
				}
				return false;
			}

			Frame.FrameSequence = NextFrameSequence_++;
			while (FrameQueue_.size() >= MaxQueuedFrames_)
			{
				FrameQueue_.pop_front();
				++Metrics_.DroppedFrames;
			}
			FrameQueue_.push_back(Frame);
			LatestFrame_ = Frame;
			bHasLatestFrame_ = true;
			++Metrics_.DeliveredFrames;
			Metrics_.CurrentQueuedFrames = static_cast<std::uint32_t>(FrameQueue_.size());
			Callback = OnVideoFrame_;
		}

		if (Callback)
		{
			Callback(Frame);
		}
		return true;
	}

	bool FSessionDeliveryGuard::TryPopVideoFrame(FVideoFrame& OutFrame)
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		if (bClosed_ || FrameQueue_.empty())
		{
			return false;
		}
		OutFrame = std::move(FrameQueue_.front());
		FrameQueue_.pop_front();
		Metrics_.CurrentQueuedFrames = static_cast<std::uint32_t>(FrameQueue_.size());
		return true;
	}

	bool FSessionDeliveryGuard::TryPeekLatestFrame(FVideoFrame& OutFrame) const
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		if (bClosed_ || !bHasLatestFrame_)
		{
			return false;
		}
		OutFrame = LatestFrame_;
		return true;
	}

	bool FSessionDeliveryGuard::EmitEvent(const FEvent& Event, bool bRequireCurrentSegment)
	{
		std::function<void(const FEvent&)> Callback;
		FEvent Copy = Event;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (bClosed_)
			{
				return false;
			}
			if (bRequireCurrentSegment && Copy.SegmentGeneration != 0 && Copy.SegmentGeneration != SegmentGeneration_)
			{
				return false;
			}
			if (bRequireCurrentSegment && Copy.OperationId != 0 && Copy.OperationId != ActiveOperationId_)
			{
				return false;
			}
			Copy.SessionId = SessionId_;
			Callback = OnEvent_;
		}
		if (Callback)
		{
			Callback(Copy);
		}
		return true;
	}

	FQueueMetrics FSessionDeliveryGuard::GetMetrics() const
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return Metrics_;
	}

	bool FProviderRegistry::RegisterProvider(const std::string& ProviderId, FServiceFactory Factory, int Priority)
	{
		if (ProviderId.empty() || !Factory)
		{
			return false;
		}
		std::lock_guard<std::mutex> Lock(Mutex_);
		for (auto& Entry : Entries_)
		{
			if (Entry.ProviderId == ProviderId)
			{
				Entry.Factory = std::move(Factory);
				Entry.Priority = Priority;
				return true;
			}
		}
		Entries_.push_back(FEntry{ProviderId, std::move(Factory), Priority});
		return true;
	}

	bool FProviderRegistry::UnregisterProvider(const std::string& ProviderId)
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		const auto OldSize = Entries_.size();
		Entries_.erase(std::remove_if(Entries_.begin(), Entries_.end(),
									  [&ProviderId](const FEntry& E) { return E.ProviderId == ProviderId; }),
					   Entries_.end());
		return Entries_.size() != OldSize;
	}

	bool FProviderRegistry::HasProvider(const std::string& ProviderId) const
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		return std::any_of(Entries_.begin(), Entries_.end(),
						   [&ProviderId](const FEntry& E) { return E.ProviderId == ProviderId; });
	}

	std::vector<std::string> FProviderRegistry::ListProviders() const
	{
		std::lock_guard<std::mutex> Lock(Mutex_);
		std::vector<FEntry> Sorted = Entries_;
		std::stable_sort(Sorted.begin(), Sorted.end(),
						 [](const FEntry& A, const FEntry& B) { return A.Priority > B.Priority; });
		std::vector<std::string> Result;
		Result.reserve(Sorted.size());
		for (const auto& E : Sorted)
		{
			Result.push_back(E.ProviderId);
		}
		return Result;
	}

	std::shared_ptr<IService> FProviderRegistry::CreateService(const std::string& PreferredProviderId,
															   std::string& Error) const
	{
		std::vector<FEntry> Candidates;
		{
			std::lock_guard<std::mutex> Lock(Mutex_);
			if (!PreferredProviderId.empty())
			{
				for (const auto& E : Entries_)
				{
					if (E.ProviderId == PreferredProviderId)
					{
						Candidates.push_back(E);
						break;
					}
				}
				if (Candidates.empty())
				{
					Error = "media.provider_unavailable: media provider '" + PreferredProviderId +
							"' is not registered";
					return nullptr;
				}
			}
			else
			{
				Candidates = Entries_;
				std::stable_sort(Candidates.begin(), Candidates.end(),
								 [](const FEntry& A, const FEntry& B) { return A.Priority > B.Priority; });
				if (Candidates.empty())
				{
					Error = "media.provider_unavailable: no media providers are registered";
					return nullptr;
				}
			}
		}

		std::string LastError;
		for (const auto& Candidate : Candidates)
		{
			std::string LocalError;
			auto Service = Candidate.Factory(Candidate.ProviderId, LocalError);
			if (Service)
			{
				Error.clear();
				return Service;
			}
			if (!LocalError.empty())
			{
				LastError = LocalError;
			}
		}
		Error = LastError.empty() ? "media.provider_unavailable: failed to initialize media provider" : LastError;
		return nullptr;
	}

	FProviderRegistry& GetGlobalProviderRegistry()
	{
		static FProviderRegistry Instance;
		return Instance;
	}
} // namespace VeroScript::Media
