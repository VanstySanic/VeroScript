// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiContext.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace VeroScript::Gui
{
	enum class EReplayStepKind : std::uint8_t
	{
		ViewportMetrics,
		Event,
		Update
	};

	struct FReplayStep
	{
		EReplayStepKind Kind = EReplayStepKind::Event;
		std::uint64_t RelativeNanoseconds = 0;
		double ElapsedSeconds = 0.0;
		std::uint64_t WindowId = 0;
		Platform::FWindowMetrics Metrics;
		Platform::FEvent Event;
	};

	struct FReplayRecording
	{
		std::uint32_t FormatVersion = 1;
		std::string Name;
		FViewport InitialViewport;
		std::vector<FReplayStep> Steps;
	};

	/** Deterministic GUI regression recorder (GUI-26). */
	class FGuiRecorder final
	{
	public:
		void Start(std::string Name, const FViewport& InitialViewport, std::uint64_t StartMonotonicNs = 0);
		void Stop() noexcept;
		bool IsRecording() const noexcept;
		void RecordWindowMetrics(std::uint64_t WindowId, const Platform::FWindowMetrics& Metrics,
		                         std::uint64_t MonotonicNs);
		void RecordEvent(const Platform::FEvent& Event, std::uint64_t MonotonicNs);
		void RecordUpdate(double ElapsedSeconds, std::uint64_t MonotonicNs);
		const FReplayRecording& GetRecording() const noexcept;

	private:
		std::uint64_t RelativeTime(std::uint64_t MonotonicNs);

		FReplayRecording Recording;
		std::uint64_t BaseNs = 0;
		bool bHasBase = false;
		bool bRecording = false;
	};

	struct FReplayResult
	{
		std::size_t StepsExecuted = 0;
		std::size_t EventsHandled = 0;
		std::uint64_t FinalFocusedWidgetId = 0;
		std::string FinalFocusedWidgetKey;
		FViewport FinalViewport;
		bool bCancelled = false;
	};

	/** Deterministic GUI regression replayer (GUI-26). */
	class FGuiReplayer final
	{
	public:
		static bool Replay(FContext& Context, const FReplayRecording& Recording, FReplayResult& OutResult,
		                   std::string& Error, const std::function<bool()>& ShouldCancel = {});
	};
} // namespace VeroScript::Gui
