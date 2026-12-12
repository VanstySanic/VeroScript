// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptImage.h"
#include <cstdint>
#include <optional>
#include <string>

namespace VeroScript::Gui
{
	enum class EAnimatedImageLoopPolicy : std::uint8_t
	{
		FromSource,
		Infinite,
		Once,
		FiniteCount
	};

	struct FAnimatedImagePlaybackOptions
	{
		EAnimatedImageLoopPolicy LoopPolicy = EAnimatedImageLoopPolicy::FromSource;
		std::uint32_t FiniteLoopCount = 1;
		double MaxStepSeconds = 0.25;
		// Standard fallback delay when a GIF frame encodes 0 ms delay.
		std::uint32_t ZeroDelayFallbackMs = 100;
	};

	/** Owner-thread animated image playback clock (IMG-02).
	 * Manages frame delays, loop policy, long-step clamping, pause/hide idle gating, and resume. */
	class FAnimatedImagePlayer final
	{
	public:
		FAnimatedImagePlayer() = default;
		bool Load(Image::FDecodedAnimatedImage Image, const FAnimatedImagePlaybackOptions& Options, std::string& Error);
		void Unload() noexcept;

		bool IsLoaded() const noexcept;
		bool IsAnimated() const noexcept;
		bool IsPlaying() const noexcept;
		bool IsPaused() const noexcept;
		bool IsVisible() const noexcept;
		bool IsFinished() const noexcept;
		/** True only when advancing time can produce a future frame (false when paused, hidden, or finished). */
		bool NeedsFrameAdvance() const noexcept;

		void Pause() noexcept;
		void Resume() noexcept;
		void SetVisible(bool bVisible) noexcept;
		void Reset() noexcept;

		/** Advances the playback clock to ElapsedSeconds. Sets bFrameChanged=true when CurrentFrameIndex changes. */
		bool Advance(double ElapsedSeconds, bool& bFrameChanged, std::string& Error);

		std::size_t GetFrameCount() const noexcept;
		std::size_t GetCurrentFrameIndex() const noexcept;
		std::uint32_t GetCompletedLoops() const noexcept;
		std::int32_t GetWidth() const noexcept;
		std::int32_t GetHeight() const noexcept;
		const Image::FAnimatedFrame* GetCurrentFrame() const noexcept;

	private:
		std::uint32_t EffectiveFrameDelayMs(std::size_t Index) const noexcept;
		std::uint32_t EffectiveLoopLimit() const noexcept;

		Image::FDecodedAnimatedImage Image;
		FAnimatedImagePlaybackOptions Options;
		std::size_t CurrentFrame = 0;
		std::uint32_t CompletedLoops = 0;
		double AccumulatedMs = 0.0;
		std::optional<double> LastTimeSeconds;
		bool bPaused = false;
		bool bVisible = true;
		bool bFinished = false;
	};
} // namespace VeroScript::Gui
