// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptImage.h"

namespace VeroScript::Image
{
	namespace
	{
		bool Dimensions(std::int32_t Width, std::int32_t Height, const FDecodeOptions &Options)
		{
			return Width > 0 && Height > 0 && Width <= Options.MaxWidth && Height <= Options.MaxHeight &&
				   static_cast<std::uint64_t>(Width) * Height <= Options.MaxPixels &&
				   static_cast<std::uint64_t>(Width) * Height <= SIZE_MAX / 4;
		}
	} // namespace

	bool IService::DecodeAnimated(const std::vector<std::uint8_t> &Bytes, FDecodedAnimatedImage &Result,
								  std::string &Error, const FAnimatedDecodeOptions &Options) const
	{
		Error.clear();
		if (Options.MaxFrames == 0)
		{
			Error = "image.frame_limit_exceeded";
			return false;
		}
		FDecodedImage Single;
		if (!Decode(Bytes, Single, Error, Options.FrameOptions))
		{
			return false;
		}
		if (Single.Rgba.size() > Options.MaxTotalBytes)
		{
			Error = "image.memory_limit_exceeded";
			return false;
		}
		FDecodedAnimatedImage Candidate;
		Candidate.Width = Single.Width;
		Candidate.Height = Single.Height;
		Candidate.LoopCount = 1;
		Candidate.bAnimated = false;
		FAnimatedFrame Frame;
		Frame.Rgba = std::move(Single.Rgba);
		Frame.DelayMilliseconds = 0;
		Candidate.Frames.push_back(std::move(Frame));
		Result = std::move(Candidate);
		return true;
	}

	bool Validate(const FDecodedImage &Value, std::string &Error, const FDecodeOptions &Options)
	{
		Error.clear();
		if (!Dimensions(Value.Width, Value.Height, Options) ||
			Value.Rgba.size() != static_cast<std::uint64_t>(Value.Width) * Value.Height * 4)
		{
			Error = "image.invalid_pixels";
			return false;
		}
		return true;
	}

	bool ValidateAnimated(const FDecodedAnimatedImage &Value, std::string &Error, const FAnimatedDecodeOptions &Options)
	{
		Error.clear();
		if (!Dimensions(Value.Width, Value.Height, Options.FrameOptions))
		{
			Error = "image.invalid_pixels";
			return false;
		}
		if (Value.Frames.empty() || Value.Frames.size() > Options.MaxFrames)
		{
			Error = "image.frame_limit_exceeded";
			return false;
		}
		const auto FrameBytes = static_cast<std::uint64_t>(Value.Width) * Value.Height * 4;
		std::uint64_t TotalBytes = 0;
		for (const auto &Frame : Value.Frames)
		{
			if (Frame.Rgba.size() != FrameBytes)
			{
				Error = "image.invalid_pixels";
				return false;
			}
			if (FrameBytes > Options.MaxTotalBytes || TotalBytes > Options.MaxTotalBytes - FrameBytes)
			{
				Error = "image.memory_limit_exceeded";
				return false;
			}
			TotalBytes += FrameBytes;
		}
		return true;
	}

} // namespace VeroScript::Image
