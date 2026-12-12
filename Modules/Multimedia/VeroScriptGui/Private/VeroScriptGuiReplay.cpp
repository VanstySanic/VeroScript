// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiReplay.h"

namespace VeroScript::Gui
{
	void FGuiRecorder::Start(std::string Name, const FViewport& InitialViewport, std::uint64_t StartMonotonicNs)
	{
		Recording = {};
		Recording.FormatVersion = 1;
		Recording.Name = std::move(Name);
		Recording.InitialViewport = InitialViewport;
		BaseNs = StartMonotonicNs;
		bHasBase = StartMonotonicNs != 0;
		bRecording = true;
	}

	void FGuiRecorder::Stop() noexcept
	{
		bRecording = false;
	}

	bool FGuiRecorder::IsRecording() const noexcept
	{
		return bRecording;
	}

	std::uint64_t FGuiRecorder::RelativeTime(std::uint64_t MonotonicNs)
	{
		if (!bHasBase)
		{
			BaseNs = MonotonicNs;
			bHasBase = true;
		}
		return MonotonicNs >= BaseNs ? (MonotonicNs - BaseNs) : 0;
	}

	void FGuiRecorder::RecordWindowMetrics(std::uint64_t WindowId, const Platform::FWindowMetrics& Metrics,
	    std::uint64_t MonotonicNs)
	{
		if (!bRecording) return;
		FReplayStep Step;
		Step.Kind = EReplayStepKind::ViewportMetrics;
		Step.RelativeNanoseconds = RelativeTime(MonotonicNs);
		Step.WindowId = WindowId;
		Step.Metrics = Metrics;
		Recording.Steps.push_back(std::move(Step));
	}

	void FGuiRecorder::RecordEvent(const Platform::FEvent& Event, std::uint64_t MonotonicNs)
	{
		if (!bRecording) return;
		FReplayStep Step;
		Step.Kind = EReplayStepKind::Event;
		Step.RelativeNanoseconds = RelativeTime(MonotonicNs);
		Step.Event = Event;
		Step.Event.TimestampNanoseconds = Step.RelativeNanoseconds;
		Recording.Steps.push_back(std::move(Step));
	}

	void FGuiRecorder::RecordUpdate(double ElapsedSeconds, std::uint64_t MonotonicNs)
	{
		if (!bRecording) return;
		FReplayStep Step;
		Step.Kind = EReplayStepKind::Update;
		Step.RelativeNanoseconds = RelativeTime(MonotonicNs);
		Step.ElapsedSeconds = ElapsedSeconds;
		Recording.Steps.push_back(std::move(Step));
	}

	const FReplayRecording& FGuiRecorder::GetRecording() const noexcept
	{
		return Recording;
	}

	bool FGuiReplayer::Replay(FContext& Context, const FReplayRecording& Recording, FReplayResult& OutResult,
	    std::string& Error, const std::function<bool()>& ShouldCancel)
	{
		OutResult = {};
		Error.clear();
		if (Recording.FormatVersion != 1)
		{
			Error = "gui.unsupported_replay_version";
			return false;
		}
		if (!Context.IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		if (Recording.InitialViewport.PixelWidth > 0 && Recording.InitialViewport.PixelHeight > 0 &&
		    Recording.InitialViewport.DisplayScale > 0.0)
		{
			if (!Context.SetViewport(Recording.InitialViewport, Error))
			{
				return false;
			}
		}
		std::uint64_t LastNs = 0;
		for (const auto& Step : Recording.Steps)
		{
			if (ShouldCancel && ShouldCancel())
			{
				OutResult.bCancelled = true;
				break;
			}
			if (!Context.IsOpen())
			{
				break;
			}
			if (Step.RelativeNanoseconds < LastNs)
			{
				Error = "gui.non_monotonic_replay_timestamp";
				return false;
			}
			LastNs = Step.RelativeNanoseconds;
			switch (Step.Kind)
			{
			case EReplayStepKind::ViewportMetrics:
				if (!Context.SetWindowMetrics(Step.WindowId, Step.Metrics, Error))
				{
					return false;
				}
				break;
			case EReplayStepKind::Event:
			{
				bool bHandled = false;
				if (!Context.ProcessEvent(Step.Event, bHandled, Error))
				{
					return false;
				}
				if (bHandled)
				{
					++OutResult.EventsHandled;
				}
				break;
			}
			case EReplayStepKind::Update:
				if (!Context.Update(Step.ElapsedSeconds, Error))
				{
					return false;
				}
				break;
			}
			++OutResult.StepsExecuted;
		}
		if (Context.IsOpen())
		{
			if (const auto Focus = Context.GetFocus())
			{
				OutResult.FinalFocusedWidgetId = Focus->GetIdentity();
				OutResult.FinalFocusedWidgetKey = Focus->GetId();
			}
			OutResult.FinalViewport = Context.GetViewport();
		}
		Error.clear();
		return true;
	}
} // namespace VeroScript::Gui
