// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptStb.h"
// Keep decoder symbols and configuration private to this backend.
#define STB_IMAGE_STATIC
#define STBIDEF [[maybe_unused]] static
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
// The service uses its own errors; some upstream failure strings use shared scratch data.
#define STBI_NO_FAILURE_STRINGS
#include <climits>
#include <cstring>
#include <memory>
#include <utility>
#include <stb_image.h>
#ifndef STBI_THREAD_LOCAL
#include <mutex>
#endif

namespace VeroScript::Stb
{
	using namespace Image;
	namespace
	{
		bool Dimensions(std::int32_t Width, std::int32_t Height, const FDecodeOptions &Options)
		{
			return Width > 0 && Height > 0 && Width <= Options.MaxWidth && Height <= Options.MaxHeight &&
			    static_cast<std::uint64_t>(Width) * Height <= Options.MaxPixels &&
			    static_cast<std::uint64_t>(Width) * Height <= SIZE_MAX / 4;
		}
		#ifndef STBI_NO_PNM
		int ReadPnmMaximum(const std::vector<std::uint8_t> &Bytes)
		{
			// The pinned loader discards Maxval. Reuse its header parsing so normalization
			// interprets comments and separators exactly as the subsequent load does.
			stbi__context Context;
			stbi__start_mem(&Context, Bytes.data(), static_cast<int>(Bytes.size()));
			stbi__skip(&Context, 2);
			char Next = static_cast<char>(stbi__get8(&Context));
			int Value = 0;
			for (int Field = 0; Field < 3; ++Field)
			{
				stbi__pnm_skip_whitespace(&Context, &Next);
				Value = stbi__pnm_getinteger(&Context, &Next);
			}
			return stbi__pnm_isspace(Next) ? Value : 0;
		}
		#endif
		#ifndef STBI_NO_TGA
		bool CompleteTga(const std::vector<std::uint8_t> &Bytes, std::int32_t Width, std::int32_t Height)
		{
			// Other enabled formats have distinctive signatures with a second byte greater than one.
			if (Bytes.size() < 3 || Bytes[1] > 1)
			{
				return true;
			}
			const bool bIndexed = Bytes[1] == 1;
			const auto Type = Bytes[2];
			if (bIndexed ? Type != 1 && Type != 9 : Type != 2 && Type != 3 && Type != 10 && Type != 11)
			{
				return true;
			}
			if (Bytes.size() < 18)
			{
				return false;
			}
			if (bIndexed && (Bytes[3] != 0 || Bytes[4] != 0))
			{
				return false; // The pinned decoder only handles zero-based palettes correctly.
			}
			// stb can ignore missing pixel bytes. Check stored payload bounds before decoding.
			const auto PaletteEntries = static_cast<std::size_t>(Bytes[5]) + (static_cast<std::size_t>(Bytes[6]) << 8);
			const auto PaletteBytes = bIndexed ? PaletteEntries * ((Bytes[7] + 7) / 8) : 0;
			const auto HeaderBytes = 18 + static_cast<std::size_t>(Bytes[0]) + PaletteBytes;
			const auto PixelBytes = static_cast<std::size_t>((Bytes[16] + 7) / 8);
			if (PixelBytes == 0 || HeaderBytes > Bytes.size())
			{
				return false;
			}
			auto Remaining = static_cast<std::uint64_t>(Width) * Height;
			if (Type < 8)
			{
				return Remaining <= (Bytes.size() - HeaderBytes) / PixelBytes;
			}
			auto Cursor = HeaderBytes;
			while (Remaining != 0)
			{
				if (Cursor >= Bytes.size())
				{
					return false;
				}
				const auto Packet = Bytes[Cursor++];
				const auto Count = static_cast<std::size_t>(Packet & 127) + 1;
				const auto Stored = (Packet & 128) ? 1 : Count;
				if (Count > Remaining || Stored > (Bytes.size() - Cursor) / PixelBytes)
				{
					return false;
				}
				Cursor += Stored * PixelBytes;
				Remaining -= Count;
			}
			return true;
		}
		#endif
	} // namespace

	class FImageService final : public Image::IService
	{
	public:
		const char *GetBackendId() const noexcept override
		{
			return "stb";
		}
		bool Decode(const std::vector<std::uint8_t> &Bytes, FDecodedImage &Result, std::string &Error,
		    const FDecodeOptions &Options) const override;
		bool DecodeAnimated(const std::vector<std::uint8_t> &Bytes, FDecodedAnimatedImage &Result, std::string &Error,
		    const FAnimatedDecodeOptions &Options) const override;
	};
	bool FImageService::Decode(const std::vector<std::uint8_t> &Bytes, FDecodedImage &Result, std::string &Error,
	    const FDecodeOptions &Options) const
	{
		Error.clear();
		#ifndef STBI_THREAD_LOCAL
		// GIF headers also write stb's error pointer when failure strings are disabled.
		// Share this lock across service instances only on toolchains without TLS.
		static std::mutex DecoderMutex;
		const std::lock_guard<std::mutex> Lock(DecoderMutex);
		#endif
		int Width = 0, Height = 0, Channels = 0;
		if (Bytes.empty() || Bytes.size() > INT_MAX || Bytes.size() > Options.MaxSourceBytes ||
		    !stbi_info_from_memory(Bytes.data(), static_cast<int>(Bytes.size()), &Width, &Height, &Channels))
		{
			Error = "image.invalid_image";
			return false;
		}
		// BMP info preserves the signed height; loading normalizes top-down images.
		if (Height < 0 && Height != INT_MIN && Bytes.size() >= 2 && Bytes[0] == 'B' && Bytes[1] == 'M')
		{
			Height = -Height;
		}
		if (!Dimensions(Width, Height, Options))
		{
			Error = "image.invalid_image";
			return false;
		}
		#ifndef STBI_NO_TGA
		stbi__context FormatContext;
		stbi__start_mem(&FormatContext, Bytes.data(), static_cast<int>(Bytes.size()));
		const bool bTga = stbi__tga_test(&FormatContext) != 0;
		if (bTga && !CompleteTga(Bytes, Width, Height))
		{
			Error = "image.decode_failed";
			return false;
		}
		#endif
		bool bPnm = false;
		std::uint32_t PnmMaximum = 0;
		#ifndef STBI_NO_PNM
		bPnm = Bytes.size() >= 2 && Bytes[0] == 'P' && (Bytes[1] == '5' || Bytes[1] == '6');
		if (bPnm)
		{
			const auto Maximum = ReadPnmMaximum(Bytes);
			if (Maximum < 1 || Maximum > 65535)
			{
				Error = "image.invalid_image";
				return false;
			}
			PnmMaximum = static_cast<std::uint32_t>(Maximum);
		}
		#endif
		const bool bPnm16 = PnmMaximum > 255;
		const bool bNormalizePnm = bPnm && PnmMaximum != 255 && PnmMaximum != 65535;
		std::unique_ptr<void, decltype(&stbi_image_free)> Pixels(
		    bPnm16 ? static_cast<void *>(stbi_load_16_from_memory(Bytes.data(), static_cast<int>(Bytes.size()),
		                 &Width, &Height, &Channels, 0))
		           : static_cast<void *>(stbi_load_from_memory(Bytes.data(), static_cast<int>(Bytes.size()),
		                 &Width, &Height, &Channels, bNormalizePnm ? 0 : 4)),
		    stbi_image_free);
		if (!Pixels)
		{
			Error = "image.decode_failed";
			return false;
		}
		if (!Dimensions(Width, Height, Options) || (bPnm && Channels != 1 && Channels != 3))
		{
			Error = "image.invalid_image";
			return false;
		}
		FDecodedImage Candidate;
		Candidate.Width = Width;
		Candidate.Height = Height;
		const auto PixelCount = static_cast<std::size_t>(Width) * Height;
		const auto *Source = static_cast<const stbi_uc *>(Pixels.get());
		if (PnmMaximum == 65535)
		{
			// Preserve the full-range 16-bit fast path and its existing high-byte quantization.
			Candidate.Rgba.resize(PixelCount * 4);
			const auto Stride = static_cast<std::size_t>(Channels) * 2;
			for (std::size_t I = 0; I < PixelCount; ++I, Source += Stride)
			{
				Candidate.Rgba[I * 4] = Source[0];
				Candidate.Rgba[I * 4 + 1] = Source[Channels == 3 ? 2 : 0];
				Candidate.Rgba[I * 4 + 2] = Source[Channels == 3 ? 4 : 0];
				Candidate.Rgba[I * 4 + 3] = 255;
			}
		}
		else if (bNormalizePnm)
		{
			// PNM samples use their declared range. Its 16-bit loader preserves big-endian bytes.
			Candidate.Rgba.resize(PixelCount * 4);
			const auto SampleBytes = bPnm16 ? 2 : 1;
			const auto Stride = static_cast<std::size_t>(Channels) * SampleBytes;
			for (std::size_t I = 0; I < PixelCount; ++I, Source += Stride)
			{
				for (int Channel = 0; Channel < Channels; ++Channel)
				{
					const auto Offset = Channel * SampleBytes;
					const std::uint32_t Sample = bPnm16 ? (static_cast<std::uint32_t>(Source[Offset]) << 8) | Source[Offset + 1]
					                                    : Source[Offset];
					if (Sample > PnmMaximum)
					{
						Error = "image.invalid_image";
						return false;
					}
					Candidate.Rgba[I * 4 + Channel] =
					    static_cast<std::uint8_t>((Sample * 255 + PnmMaximum / 2) / PnmMaximum);
				}
				if (Channels == 1)
				{
					Candidate.Rgba[I * 4 + 1] = Candidate.Rgba[I * 4 + 2] = Candidate.Rgba[I * 4];
				}
				Candidate.Rgba[I * 4 + 3] = 255;
			}
		}
		else
		{
			Candidate.Rgba.assign(Source, Source + PixelCount * 4);
		}
		#ifndef STBI_NO_TGA
		if (bTga && (Bytes[17] & 0x10) != 0)
		{
			// The pinned decoder normalizes vertical origin but ignores the right-hand origin.
			const auto RowWidth = static_cast<std::size_t>(Width);
			for (std::size_t Row = 0; Row < PixelCount; Row += RowWidth)
			{
				for (std::size_t Column = 0; Column < RowWidth / 2; ++Column)
				{
					const auto Left = (Row + Column) * 4;
					const auto Right = (Row + RowWidth - 1 - Column) * 4;
					for (std::size_t Channel = 0; Channel < 4; ++Channel)
					{
						std::swap(Candidate.Rgba[Left + Channel], Candidate.Rgba[Right + Channel]);
					}
				}
			}
		}
		#endif
		Result = std::move(Candidate);
		return true;
	}

	bool FImageService::DecodeAnimated(const std::vector<std::uint8_t> &Bytes, FDecodedAnimatedImage &Result,
	    std::string &Error, const FAnimatedDecodeOptions &Options) const
	{
		Error.clear();
		if (Options.MaxFrames == 0)
		{
			Error = "image.frame_limit_exceeded";
			return false;
		}
		if (Bytes.empty() || Bytes.size() > INT_MAX || Bytes.size() > Options.FrameOptions.MaxSourceBytes)
		{
			Error = "image.invalid_image";
			return false;
		}
		const bool bIsGif = Bytes.size() >= 6 && Bytes[0] == 'G' && Bytes[1] == 'I' && Bytes[2] == 'F' &&
		                    Bytes[3] == '8' && (Bytes[4] == '7' || Bytes[4] == '9') && Bytes[5] == 'a';
		if (!bIsGif)
		{
			return Image::IService::DecodeAnimated(Bytes, Result, Error, Options);
		}

		#ifndef STBI_THREAD_LOCAL
		static std::mutex DecoderMutex;
		const std::lock_guard<std::mutex> Lock(DecoderMutex);
		#endif

		stbi__context Context;
		stbi__start_mem(&Context, Bytes.data(), static_cast<int>(Bytes.size()));

		auto RemainingBytes = [](const stbi__context &Ctx) noexcept -> std::size_t
		{
			return Ctx.img_buffer_end >= Ctx.img_buffer ? static_cast<std::size_t>(Ctx.img_buffer_end - Ctx.img_buffer) : 0;
		};
		auto SkipSubBlocks = [&](stbi__context &Ctx) -> bool
		{
			for (;;)
			{
				if (RemainingBytes(Ctx) < 1)
				{
					return false;
				}
				const int SubLen = stbi__get8(&Ctx);
				if (SubLen == 0)
				{
					return true;
				}
				if (RemainingBytes(Ctx) < static_cast<std::size_t>(SubLen))
				{
					return false;
				}
				stbi__skip(&Ctx, SubLen);
			}
		};

		auto Gif = std::make_unique<stbi__gif>();
		std::memset(Gif.get(), 0, sizeof(stbi__gif));
		int Comp = 0;
		if (RemainingBytes(Context) < 13 || !stbi__gif_header(&Context, Gif.get(), &Comp, 0))
		{
			Error = "image.invalid_image";
			return false;
		}
		// Verify global color table wasn't truncated.
		if (stbi__at_eof(&Context))
		{
			Error = "image.decode_failed";
			return false;
		}
		const std::int32_t CanvasWidth = Gif->w;
		const std::int32_t CanvasHeight = Gif->h;
		if (!Dimensions(CanvasWidth, CanvasHeight, Options.FrameOptions))
		{
			Error = "image.invalid_image";
			return false;
		}
		const std::uint64_t PixelCount = static_cast<std::uint64_t>(CanvasWidth) * static_cast<std::uint64_t>(CanvasHeight);
		const std::uint64_t FrameBytes = PixelCount * 4;
		if (FrameBytes > Options.MaxTotalBytes)
		{
			Error = "image.memory_limit_exceeded";
			return false;
		}

		std::vector<std::uint8_t> Canvas(static_cast<std::size_t>(FrameBytes), 0);
		std::vector<std::uint8_t> PreviousCanvas(static_cast<std::size_t>(FrameBytes), 0);
		std::vector<std::uint8_t> History(static_cast<std::size_t>(PixelCount), 0);

		FDecodedAnimatedImage Candidate;
		Candidate.Width = CanvasWidth;
		Candidate.Height = CanvasHeight;
		Candidate.LoopCount = 1;
		Candidate.bAnimated = false;

		bool bHasNetscapeLoop = false;
		std::uint32_t NetscapeLoopCount = 1;
		std::uint64_t TotalDecodedBytes = 0;

		// Per-frame GCE state (reset after each image descriptor).
		int CurrentDisposal = 0;
		std::uint32_t CurrentDelayMs = 0;
		int CurrentTransparent = -1;

		// Previous frame disposal state.
		bool bHasPrevFrame = false;
		int PrevDisposal = 0;
		std::int32_t PrevX = 0, PrevY = 0, PrevW = 0, PrevH = 0;

		bool bSawTrailer = false;
		for (;;)
		{
			if (RemainingBytes(Context) < 1)
			{
				Error = "image.decode_failed";
				return false;
			}
			const int Tag = stbi__get8(&Context);
			if (Tag == 0x3B) // GIF Trailer
			{
				bSawTrailer = true;
				break;
			}
			if (Tag == 0x21) // Extension Introducer
			{
				if (RemainingBytes(Context) < 1)
				{
					Error = "image.decode_failed";
					return false;
				}
				const int ExtLabel = stbi__get8(&Context);
				if (ExtLabel == 0xF9) // Graphic Control Extension
				{
					if (RemainingBytes(Context) < 1)
					{
						Error = "image.decode_failed";
						return false;
					}
					const int BlockSize = stbi__get8(&Context);
					if (BlockSize == 4)
					{
						if (RemainingBytes(Context) < 4)
						{
							Error = "image.decode_failed";
							return false;
						}
						const int Flags = stbi__get8(&Context);
						const int DelayCentis = stbi__get16le(&Context);
						const int TranspIndex = stbi__get8(&Context);
						CurrentDisposal = (Flags >> 2) & 0x07;
						CurrentDelayMs = static_cast<std::uint32_t>(DelayCentis) * 10u;
						CurrentTransparent = (Flags & 0x01) ? TranspIndex : -1;
					}
					else
					{
						if (RemainingBytes(Context) < static_cast<std::size_t>(BlockSize))
						{
							Error = "image.decode_failed";
							return false;
						}
						stbi__skip(&Context, BlockSize);
					}
					if (!SkipSubBlocks(Context))
					{
						Error = "image.decode_failed";
						return false;
					}
				}
				else if (ExtLabel == 0xFF) // Application Extension
				{
					if (RemainingBytes(Context) < 1)
					{
						Error = "image.decode_failed";
						return false;
					}
					const int BlockSize = stbi__get8(&Context);
					if (RemainingBytes(Context) < static_cast<std::size_t>(BlockSize))
					{
						Error = "image.decode_failed";
						return false;
					}
					bool bNetscape = false;
					if (BlockSize == 11)
					{
						char AppId[11];
						for (int I = 0; I < 11; ++I)
						{
							AppId[I] = static_cast<char>(stbi__get8(&Context));
						}
						bNetscape = (std::memcmp(AppId, "NETSCAPE2.0", 11) == 0 ||
						             std::memcmp(AppId, "ANIMEXTS1.0", 11) == 0);
					}
					else
					{
						stbi__skip(&Context, BlockSize);
					}
					if (bNetscape)
					{
						bool bParsedLoop = false;
						for (;;)
						{
							if (RemainingBytes(Context) < 1)
							{
								Error = "image.decode_failed";
								return false;
							}
							const int SubLen = stbi__get8(&Context);
							if (SubLen == 0)
							{
								break;
							}
							if (RemainingBytes(Context) < static_cast<std::size_t>(SubLen))
							{
								Error = "image.decode_failed";
								return false;
							}
							if (!bParsedLoop && SubLen >= 3)
							{
								const int SubId = stbi__get8(&Context);
								const int LoopCount = stbi__get16le(&Context);
								if (SubLen > 3)
								{
									stbi__skip(&Context, SubLen - 3);
								}
								if (SubId == 1)
								{
									bHasNetscapeLoop = true;
									NetscapeLoopCount = static_cast<std::uint32_t>(LoopCount);
									bParsedLoop = true;
								}
							}
							else
							{
								stbi__skip(&Context, SubLen);
							}
						}
					}
					else if (!SkipSubBlocks(Context))
					{
						Error = "image.decode_failed";
						return false;
					}
				}
				else
				{
					if (!SkipSubBlocks(Context))
					{
						Error = "image.decode_failed";
						return false;
					}
				}
				continue;
			}
			if (Tag == 0x2C) // Image Descriptor
			{
				if (Candidate.Frames.size() >= Options.MaxFrames)
				{
					Error = "image.frame_limit_exceeded";
					return false;
				}
				if (TotalDecodedBytes > Options.MaxTotalBytes - FrameBytes)
				{
					Error = "image.memory_limit_exceeded";
					return false;
				}
				if (RemainingBytes(Context) < 9)
				{
					Error = "image.decode_failed";
					return false;
				}
				const std::int32_t FrameX = stbi__get16le(&Context);
				const std::int32_t FrameY = stbi__get16le(&Context);
				const std::int32_t FrameW = stbi__get16le(&Context);
				const std::int32_t FrameH = stbi__get16le(&Context);
				const int LocalFlags = stbi__get8(&Context);
				if (FrameW <= 0 || FrameH <= 0 || FrameX + FrameW > CanvasWidth || FrameY + FrameH > CanvasHeight)
				{
					Error = "image.decode_failed";
					return false;
				}

				// Apply previous frame's disposal to its sub-rectangle before compositing the new frame.
				if (bHasPrevFrame)
				{
					if (PrevDisposal == 2) // Restore to background (transparent)
					{
						for (std::int32_t Row = PrevY; Row < PrevY + PrevH; ++Row)
						{
							const std::size_t Offset = (static_cast<std::size_t>(Row) * CanvasWidth + PrevX) * 4;
							std::memset(Canvas.data() + Offset, 0, static_cast<std::size_t>(PrevW) * 4);
						}
					}
					else if (PrevDisposal == 3) // Restore to previous canvas
					{
						for (std::int32_t Row = PrevY; Row < PrevY + PrevH; ++Row)
						{
							const std::size_t Offset = (static_cast<std::size_t>(Row) * CanvasWidth + PrevX) * 4;
							std::memcpy(Canvas.data() + Offset, PreviousCanvas.data() + Offset,
							            static_cast<std::size_t>(PrevW) * 4);
						}
					}
				}

				// If the incoming frame specifies RestoreToPrevious, snapshot the canvas before drawing it.
				if (CurrentDisposal == 3)
				{
					PreviousCanvas = Canvas;
				}

				const bool bHasLocalPalette = (LocalFlags & 0x80) != 0;
				const bool bHasGlobalPalette = (Gif->flags & 0x80) != 0;
				if (bHasLocalPalette)
				{
					const int Entries = 2 << (LocalFlags & 7);
					if (RemainingBytes(Context) < static_cast<std::size_t>(Entries) * 3)
					{
						Error = "image.decode_failed";
						return false;
					}
					stbi__gif_parse_colortable(&Context, Gif->lpal, Entries, CurrentTransparent);
					Gif->color_table = reinterpret_cast<stbi_uc *>(Gif->lpal);
				}
				else if (bHasGlobalPalette)
				{
					if (CurrentTransparent >= 0 && CurrentTransparent < 256)
					{
						Gif->pal[CurrentTransparent][3] = 0;
					}
					Gif->color_table = reinterpret_cast<stbi_uc *>(Gif->pal);
				}
				else
				{
					Error = "image.decode_failed";
					return false;
				}

				Gif->out = Canvas.data();
				Gif->history = History.data();
				Gif->line_size = CanvasWidth * 4;
				Gif->start_x = FrameX * 4;
				Gif->start_y = FrameY * Gif->line_size;
				Gif->max_x = Gif->start_x + FrameW * 4;
				Gif->max_y = Gif->start_y + FrameH * Gif->line_size;
				Gif->cur_x = Gif->start_x;
				Gif->cur_y = Gif->start_y;
				Gif->lflags = LocalFlags;
				if (LocalFlags & 0x40)
				{
					Gif->step = 8 * Gif->line_size;
					Gif->parse = 3;
				}
				else
				{
					Gif->step = Gif->line_size;
					Gif->parse = 0;
				}

				if (RemainingBytes(Context) < 2)
				{
					Error = "image.decode_failed";
					return false;
				}
				stbi_uc *Decoded = stbi__process_gif_raster(&Context, Gif.get());
				if (!bHasLocalPalette && CurrentTransparent >= 0 && CurrentTransparent < 256)
				{
					Gif->pal[CurrentTransparent][3] = 255;
				}
				if (!Decoded)
				{
					Error = "image.decode_failed";
					return false;
				}

				FAnimatedFrame Frame;
				Frame.Rgba = Canvas;
				Frame.DelayMilliseconds = CurrentDelayMs;
				Candidate.Frames.push_back(std::move(Frame));
				TotalDecodedBytes += FrameBytes;

				bHasPrevFrame = true;
				PrevDisposal = CurrentDisposal;
				PrevX = FrameX;
				PrevY = FrameY;
				PrevW = FrameW;
				PrevH = FrameH;

				CurrentDisposal = 0;
				CurrentDelayMs = 0;
				CurrentTransparent = -1;
				continue;
			}
			// Unknown block tag
			Error = "image.decode_failed";
			return false;
		}

		if (!bSawTrailer || Candidate.Frames.empty())
		{
			Error = "image.decode_failed";
			return false;
		}
		Candidate.bAnimated = Candidate.Frames.size() > 1;
		Candidate.LoopCount = bHasNetscapeLoop ? NetscapeLoopCount : 1;
		Result = std::move(Candidate);
		return true;
	}
	std::shared_ptr<Image::IService> CreateImageService()
	{
		#ifndef STBI_NO_PNG
		// Configure the private decoder once, before any service can reach it.
		// This also works when a host toolchain disables stb thread-local storage.
		static const bool Configured = []
		{
			stbi_convert_iphone_png_to_rgb(1);
			stbi_set_unpremultiply_on_load(1);
			return true;
		}();
		static_cast<void>(Configured);
		#endif
		return std::make_shared<FImageService>();
	}
} // namespace VeroScript::Stb
