// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiAnimatedImage.h"
#include <algorithm>
#include <cmath>

namespace VeroScript::Gui
{
	bool FAnimatedImagePlayer::Load(Image::FDecodedAnimatedImage InImage,
	    const FAnimatedImagePlaybackOptions& InOptions, std::string& Error)
	{
		Error.clear();
		if (InImage.Frames.empty() || InImage.Width < 1 || InImage.Height < 1)
		{
			Error = "gui.invalid_animated_image";
			return false;
		}
		if (!std::isfinite(InOptions.MaxStepSeconds) || InOptions.MaxStepSeconds <= 0.0)
		{
			Error = "gui.invalid_animation_step";
			return false;
		}
		Image = std::move(InImage);
		Options = InOptions;
		CurrentFrame = 0;
		CompletedLoops = 0;
		AccumulatedMs = 0.0;
		LastTimeSeconds.reset();
		bPaused = false;
		bVisible = true;
		bFinished = Image.Frames.size() <= 1 || !Image.bAnimated;
		return true;
	}

	void FAnimatedImagePlayer::Unload() noexcept
	{
		Image = {};
		CurrentFrame = 0;
		CompletedLoops = 0;
		AccumulatedMs = 0.0;
		LastTimeSeconds.reset();
		bPaused = false;
		bVisible = true;
		bFinished = true;
	}

	bool FAnimatedImagePlayer::IsLoaded() const noexcept
	{
		return !Image.Frames.empty();
	}

	bool FAnimatedImagePlayer::IsAnimated() const noexcept
	{
		return Image.bAnimated && Image.Frames.size() > 1;
	}

	bool FAnimatedImagePlayer::IsPlaying() const noexcept
	{
		return IsAnimated() && !bPaused && bVisible && !bFinished;
	}

	bool FAnimatedImagePlayer::IsPaused() const noexcept
	{
		return bPaused;
	}

	bool FAnimatedImagePlayer::IsVisible() const noexcept
	{
		return bVisible;
	}

	bool FAnimatedImagePlayer::IsFinished() const noexcept
	{
		return bFinished;
	}

	bool FAnimatedImagePlayer::NeedsFrameAdvance() const noexcept
	{
		return IsPlaying();
	}

	void FAnimatedImagePlayer::Pause() noexcept
	{
		bPaused = true;
		LastTimeSeconds.reset();
	}

	void FAnimatedImagePlayer::Resume() noexcept
	{
		if (bPaused)
		{
			bPaused = false;
			LastTimeSeconds.reset();
		}
	}

	void FAnimatedImagePlayer::SetVisible(bool bInVisible) noexcept
	{
		if (bVisible != bInVisible)
		{
			bVisible = bInVisible;
			LastTimeSeconds.reset();
		}
	}

	void FAnimatedImagePlayer::Reset() noexcept
	{
		CurrentFrame = 0;
		CompletedLoops = 0;
		AccumulatedMs = 0.0;
		LastTimeSeconds.reset();
		bFinished = !IsAnimated();
	}

	std::uint32_t FAnimatedImagePlayer::EffectiveFrameDelayMs(std::size_t Index) const noexcept
	{
		if (Index >= Image.Frames.size()) return Options.ZeroDelayFallbackMs ? Options.ZeroDelayFallbackMs : 100u;
		const std::uint32_t Delay = Image.Frames[Index].DelayMilliseconds;
		if (Delay == 0)
		{
			return Options.ZeroDelayFallbackMs ? Options.ZeroDelayFallbackMs : 100u;
		}
		return Delay;
	}

	std::uint32_t FAnimatedImagePlayer::EffectiveLoopLimit() const noexcept
	{
		switch (Options.LoopPolicy)
		{
		case EAnimatedImageLoopPolicy::Infinite: return 0;
		case EAnimatedImageLoopPolicy::Once: return 1;
		case EAnimatedImageLoopPolicy::FiniteCount: return Options.FiniteLoopCount == 0 ? 1u : Options.FiniteLoopCount;
		case EAnimatedImageLoopPolicy::FromSource:
		default: return Image.LoopCount;
		}
	}

	bool FAnimatedImagePlayer::Advance(double ElapsedSeconds, bool& bFrameChanged, std::string& Error)
	{
		Error.clear();
		bFrameChanged = false;
		if (!std::isfinite(ElapsedSeconds) || ElapsedSeconds < 0.0)
		{
			Error = "gui.invalid_elapsed_time";
			return false;
		}
		if (!IsPlaying())
		{
			return true;
		}
		if (!LastTimeSeconds)
		{
			LastTimeSeconds = ElapsedSeconds;
			return true;
		}
		double DeltaSeconds = ElapsedSeconds - *LastTimeSeconds;
		LastTimeSeconds = ElapsedSeconds;
		if (DeltaSeconds <= 0.0)
		{
			return true;
		}
		// Clamp long stalls so playback stays bounded and responsive.
		DeltaSeconds = std::min(DeltaSeconds, Options.MaxStepSeconds);
		AccumulatedMs += DeltaSeconds * 1000.0;

		const std::size_t PreviousFrame = CurrentFrame;
		const std::uint32_t LoopLimit = EffectiveLoopLimit();
		// Bounded step loop to prevent runaway even on tiny frame delays.
		for (std::size_t Step = 0; Step < 64; ++Step)
		{
			const double DelayMs = static_cast<double>(EffectiveFrameDelayMs(CurrentFrame));
			if (AccumulatedMs < DelayMs)
			{
				break;
			}
			AccumulatedMs -= DelayMs;
			if (CurrentFrame + 1 < Image.Frames.size())
			{
				++CurrentFrame;
			}
			else
			{
				++CompletedLoops;
				if (LoopLimit != 0 && CompletedLoops >= LoopLimit)
				{
					bFinished = true;
					AccumulatedMs = 0.0;
					break;
				}
				CurrentFrame = 0;
			}
		}
		bFrameChanged = CurrentFrame != PreviousFrame;
		return true;
	}

	std::size_t FAnimatedImagePlayer::GetFrameCount() const noexcept
	{
		return Image.Frames.size();
	}

	std::size_t FAnimatedImagePlayer::GetCurrentFrameIndex() const noexcept
	{
		return CurrentFrame;
	}

	std::uint32_t FAnimatedImagePlayer::GetCompletedLoops() const noexcept
	{
		return CompletedLoops;
	}

	std::int32_t FAnimatedImagePlayer::GetWidth() const noexcept
	{
		return Image.Width;
	}

	std::int32_t FAnimatedImagePlayer::GetHeight() const noexcept
	{
		return Image.Height;
	}

	const Image::FAnimatedFrame* FAnimatedImagePlayer::GetCurrentFrame() const noexcept
	{
		return CurrentFrame < Image.Frames.size() ? &Image.Frames[CurrentFrame] : nullptr;
	}
} // namespace VeroScript::Gui
