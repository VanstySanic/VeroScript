// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace VeroScript::Image
{
	struct FDecodedImage
	{
		std::int32_t Width = 0, Height = 0;
		// Tightly packed RGBA8, sRGB color channels and straight alpha.
		std::vector<std::uint8_t> Rgba;
	};

	struct FDecodeOptions
	{
		std::int32_t MaxWidth = 16384, MaxHeight = 16384;
		std::uint64_t MaxPixels = 16 * 1024 * 1024, MaxSourceBytes = 64 * 1024 * 1024;
	};

	struct FAnimatedFrame
	{
		// Tightly packed RGBA8, sRGB color channels and straight alpha, matching parent Width x Height.
		std::vector<std::uint8_t> Rgba;
		// Frame display duration in milliseconds (0 if unspecified in source).
		std::uint32_t DelayMilliseconds = 0;
	};

	struct FDecodedAnimatedImage
	{
		std::int32_t Width = 0, Height = 0;
		// Loop count from animation metadata: 0 = infinite loop, >0 = finite repeat count (1 = play once).
		std::uint32_t LoopCount = 1;
		bool bAnimated = false;
		std::vector<FAnimatedFrame> Frames;
	};

	struct FAnimatedDecodeOptions
	{
		FDecodeOptions FrameOptions;
		// Maximum number of decoded frames allowed.
		std::uint32_t MaxFrames = 1024;
		// Maximum cumulative decoded RGBA byte budget across all frames.
		std::uint64_t MaxTotalBytes = 128 * 1024 * 1024;
	};

	// False with an empty error delegates an unrecognized format to the default decoder.
	using FImageDecoder =
		std::function<bool(const std::string &, const std::vector<std::uint8_t> &, FDecodedImage &, std::string &)>;

	inline constexpr const char *ServiceId = "image";
	inline constexpr const char *ContractId = "veroscript.image";
	inline constexpr const char *ContractVersion = "0.1.0";
	class IService
	{
	public:
		virtual ~IService() = default;
		virtual const char *GetBackendId() const noexcept = 0;
		// Failure preserves Result. Animated-format support is implementation dependent.
		virtual bool Decode(const std::vector<std::uint8_t> &Bytes, FDecodedImage &Result, std::string &Error,
							const FDecodeOptions &Options = {}) const = 0;
		// Decodes single-frame or bounded multi-frame animated images. Failure preserves Result.
		// Default implementation falls back to single-frame Decode().
		virtual bool DecodeAnimated(const std::vector<std::uint8_t> &Bytes, FDecodedAnimatedImage &Result,
									std::string &Error, const FAnimatedDecodeOptions &Options = {}) const;
	};
	// Null with an empty error means an optional service is not configured.
	// A configured provider must report failures through Error.
	using FServiceFactory = std::function<std::shared_ptr<IService>(const std::string &, std::string &)>;
	bool Validate(const FDecodedImage &Value, std::string &Error, const FDecodeOptions &Options = {});
	bool ValidateAnimated(const FDecodedAnimatedImage &Value, std::string &Error,
						  const FAnimatedDecodeOptions &Options = {});
} // namespace VeroScript::Image
