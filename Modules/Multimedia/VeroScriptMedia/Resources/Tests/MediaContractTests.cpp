// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptMedia.h"

#include <atomic>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace VeroScript::Media;

namespace
{
	FVideoFrame MakeValidFrame(std::int32_t Width, std::int32_t Height, std::uint64_t SegmentGen,
							   std::int64_t MediaPosNs, std::int64_t PtsNs, std::uint8_t FillByte)
	{
		FVideoFrame Frame;
		Frame.Width = Width;
		Frame.Height = Height;
		Frame.StrideBytes = Width * 4;
		Frame.Format = EPixelFormat::Rgba8;
		Frame.MediaPositionNanoseconds = MediaPosNs;
		Frame.PresentationTimestampNanoseconds = PtsNs;
		Frame.SegmentGeneration = SegmentGen;
		auto Pixels = std::make_shared<std::vector<std::uint8_t>>(
			static_cast<std::size_t>(Frame.StrideBytes) * static_cast<std::size_t>(Height), FillByte);
		Frame.Pixels = std::move(Pixels);
		return Frame;
	}

	void TestUnavailableProviderAndSelection()
	{
		FProviderRegistry Registry;
		std::string Error;
		assert(!Registry.CreateService("", Error));
		assert(Error.find("media.provider_unavailable") != std::string::npos);

		Error.clear();
		assert(!Registry.CreateService("gstreamer", Error));
		assert(Error.find("gstreamer") != std::string::npos);

		struct FMockService final : IService
		{
			explicit FMockService(const char* Id) : Id_(Id) {}
			const char* GetProviderId() const noexcept override { return Id_; }
			FCapabilities GetCapabilities() const noexcept override
			{
				FCapabilities Caps;
				Caps.ProviderId = Id_;
				Caps.bVideoDecode = true;
				return Caps;
			}
			std::shared_ptr<ISession> CreateSession(const FSessionOptions&, std::string& Err) override
			{
				Err = "not_implemented_in_mock";
				return nullptr;
			}
			const char* Id_;
		};

		assert(Registry.RegisterProvider(
			"low", [](const std::string&, std::string&) { return std::make_shared<FMockService>("low"); }, 1));
		assert(Registry.RegisterProvider(
			"high", [](const std::string&, std::string&) { return std::make_shared<FMockService>("high"); }, 10));

		auto AutoSelected = Registry.CreateService("", Error);
		assert(AutoSelected && std::string(AutoSelected->GetProviderId()) == "high");
		auto ExplicitSelected = Registry.CreateService("low", Error);
		assert(ExplicitSelected && std::string(ExplicitSelected->GetProviderId()) == "low");
		assert(Registry.UnregisterProvider("high"));
		assert(!Registry.HasProvider("high"));
	}

	void TestFrameValidationAndLifetime()
	{
		std::string Error;
		FVideoFrame Bad;
		assert(!ValidateVideoFrame(Bad, Error));

		auto Good = MakeValidFrame(4, 2, 1, 1000, 2000, 0xAB);
		assert(ValidateVideoFrame(Good, Error));
		assert(Good.MediaPositionNanoseconds == 1000);
		assert(Good.PresentationTimestampNanoseconds == 2000);

		// Verify owned buffer stays valid after original FVideoFrame is moved/destroyed.
		std::shared_ptr<const std::vector<std::uint8_t>> HeldPixels = Good.Pixels;
		Good = FVideoFrame{};
		assert(HeldPixels->size() == 32);
		assert((*HeldPixels)[0] == 0xAB);

		// Invalid stride
		auto BadStride = MakeValidFrame(4, 2, 1, 0, 0, 0);
		BadStride.StrideBytes = 8;
		assert(!ValidateVideoFrame(BadStride, Error));
	}

	void TestSegmentIsolationBoundedQueueAndClose()
	{
		std::atomic<int> EventCount{0};
		std::atomic<int> FrameCallbackCount{0};
		std::atomic<bool> bGotClosedEvent{false};

		FSessionOptions Options;
		Options.MaxQueuedFrames = 2;
		Options.OnEvent = [&](const FEvent& Ev)
		{
			++EventCount;
			if (Ev.Type == EEventType::Closed)
			{
				bGotClosedEvent = true;
			}
		};
		Options.OnVideoFrame = [&](const FVideoFrame&) { ++FrameCallbackCount; };

		FSessionDeliveryGuard Guard(AllocateSessionId(), Options);
		std::uint64_t Op1 = 0;
		const std::uint64_t Seg1 = Guard.BeginNewSegment(&Op1);

		// Push 3 frames into a capacity-2 queue: oldest dropped, 2 remain.
		assert(Guard.PushVideoFrame(MakeValidFrame(2, 2, Seg1, 10, 100, 1)));
		assert(Guard.PushVideoFrame(MakeValidFrame(2, 2, Seg1, 20, 200, 2)));
		assert(Guard.PushVideoFrame(MakeValidFrame(2, 2, Seg1, 30, 300, 3)));
		auto Metrics = Guard.GetMetrics();
		assert(Metrics.DeliveredFrames == 3);
		assert(Metrics.DroppedFrames == 1);
		assert(Metrics.CurrentQueuedFrames == 2);

		// Seek / source-switch starts a new segment and flushes queued old-segment frames.
		std::uint64_t Op2 = 0;
		const std::uint64_t Seg2 = Guard.BeginNewSegment(&Op2);
		assert(Seg2 > Seg1);
		assert(Op2 > Op1);

		// Late frame from Seg1 must be rejected.
		std::string PushErr;
		assert(!Guard.PushVideoFrame(MakeValidFrame(2, 2, Seg1, 40, 400, 4), &PushErr));
		assert(PushErr == "media.stale_segment_frame");

		// Late event from Op1 / Seg1 must be suppressed.
		FEvent StaleEvent;
		StaleEvent.Type = EEventType::SeekCompleted;
		StaleEvent.SegmentGeneration = Seg1;
		StaleEvent.OperationId = Op1;
		assert(!Guard.EmitEvent(StaleEvent, true));

		// Current event from Op2 / Seg2 succeeds.
		FEvent CurrentEvent;
		CurrentEvent.Type = EEventType::SeekCompleted;
		CurrentEvent.SegmentGeneration = Seg2;
		CurrentEvent.OperationId = Op2;
		assert(Guard.EmitEvent(CurrentEvent, true));
		assert(EventCount.load() == 1);

		// Push valid frame for Seg2 and verify peek/pop.
		assert(Guard.PushVideoFrame(MakeValidFrame(2, 2, Seg2, 50, 500, 5)));
		FVideoFrame Popped;
		assert(Guard.TryPopVideoFrame(Popped));
		assert((*Popped.Pixels)[0] == 5);

		// Close suppresses all subsequent frames and callbacks (and is idempotent).
		Guard.Close();
		assert(bGotClosedEvent.load());
		const int EventsAfterClose = EventCount.load();
		const int FramesAfterClose = FrameCallbackCount.load();

		Guard.Close(); // idempotent
		assert(!Guard.PushVideoFrame(MakeValidFrame(2, 2, Seg2, 60, 600, 6)));
		assert(!Guard.EmitEvent(CurrentEvent, false));
	(void)EventsAfterClose;
		(void)FramesAfterClose;
		assert(EventCount.load() == EventsAfterClose);
		assert(FrameCallbackCount.load() == FramesAfterClose);
		assert(!Guard.TryPeekLatestFrame(Popped));
	}
} // namespace

int main()
{
	TestUnavailableProviderAndSelection();
	TestFrameValidationAndLifetime();
	TestSegmentIsolationBoundedQueueAndClose();
	std::cout << "VeroScriptMediaContractTests passed.\n";
	return 0;
}
