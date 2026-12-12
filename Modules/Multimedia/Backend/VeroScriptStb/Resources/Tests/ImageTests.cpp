// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptStb.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "../../ThirdParty/stb/stb_image.h"
#include <array>
#include <future>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>

namespace
{
	using FBytes = std::vector<std::uint8_t>;

	void AppendBigEndian(FBytes &Bytes, std::uint32_t Value)
	{
		for (int Shift = 24; Shift >= 0; Shift -= 8)
		{
			Bytes.push_back(static_cast<std::uint8_t>(Value >> Shift));
		}
	}

	void AppendLittleEndian(FBytes &Bytes, std::uint32_t Value)
	{
		for (int Shift = 0; Shift <= 24; Shift += 8)
		{
			Bytes.push_back(static_cast<std::uint8_t>(Value >> Shift));
		}
	}

	FBytes TopDownBmp(std::int32_t Height = -2)
	{
		FBytes Bytes{'B', 'M'};
		AppendLittleEndian(Bytes, 70); // File size.
		AppendLittleEndian(Bytes, 0); // Reserved words.
		AppendLittleEndian(Bytes, 54); // Pixel offset.
		AppendLittleEndian(Bytes, 40); // BITMAPINFOHEADER.
		AppendLittleEndian(Bytes, 2);
		AppendLittleEndian(Bytes, static_cast<std::uint32_t>(Height));
		Bytes.insert(Bytes.end(), {1, 0, 24, 0}); // One plane, BGR24.
		AppendLittleEndian(Bytes, 0); // BI_RGB.
		AppendLittleEndian(Bytes, 16); // Two padded rows.
		Bytes.resize(54, 0);
		Bytes.insert(Bytes.end(), {0, 0, 255, 0, 255, 0, 0, 0, // Top: red, green, padding.
		                              255, 0, 0, 255, 255, 255, 0, 0}); // Bottom: blue, white, padding.
		return Bytes;
	}

	FBytes Pnm16(bool bRgb)
	{
		const std::string Header = bRgb ? "P6\n2 1\n65535\n" : "P5\n4 1\n65535\n";
		FBytes Bytes(Header.begin(), Header.end());
		if (bRgb)
		{
			Bytes.insert(Bytes.end(), {0x12, 0x34, 0xab, 0xcd, 0, 0, 0xff, 0xff, 0x56, 0xef, 0x78, 0x9a});
		}
		else
		{
			Bytes.insert(Bytes.end(), {0, 0, 0x12, 0x34, 0xab, 0xcd, 0xff, 0xff});
		}
		return Bytes;
	}

	FBytes Pnm(bool bRgb, std::uint32_t Maximum, const std::vector<std::uint32_t> &Samples)
	{
		const auto Width = Samples.size() / (bRgb ? 3 : 1);
		const auto Header = std::string(bRgb ? "P6\n# RGB\n" : "P5\n# gray\n") + std::to_string(Width) +
		    " 1\n# maximum\n" + std::to_string(Maximum) + "\n";
		FBytes Bytes(Header.begin(), Header.end());
		for (const auto Sample : Samples)
		{
			if (Maximum > 255)
			{
				Bytes.push_back(static_cast<std::uint8_t>(Sample >> 8));
			}
			Bytes.push_back(static_cast<std::uint8_t>(Sample));
		}
		return Bytes;
	}

	void CheckPnmMaximum(const std::shared_ptr<VeroScript::Image::IService> &Service)
	{
		struct FCase
		{
			bool bRgb;
			std::uint32_t Maximum;
			std::vector<std::uint32_t> Samples;
			FBytes Colors;
		};
		for (const auto &Case : std::vector<FCase>{
		         {false, 1, {0, 1}, {0, 0, 0, 255, 255, 255, 255, 255}},
		         {false, 100, {0, 50, 100}, {0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255}},
		         {true, 31, {31, 0, 15}, {255, 0, 123, 255}},
		         {true, 100, {100, 50, 0}, {255, 128, 0, 255}},
		         {false, 256, {0, 128, 256}, {0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255}},
		         {false, 1023, {0, 512, 1023}, {0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255}},
		         {true, 1023, {1023, 512, 0}, {255, 128, 0, 255}},
		         {false, 65534, {0, 32767, 65534}, {0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255}},
		         {false, 65535, {0xff00}, {255, 255, 255, 255}},
		         {true, 255, {10, 13, 35}, {10, 13, 35, 255}}})
		{
			std::string Error;
			VeroScript::Image::FDecodedImage Image;
			auto Bytes = Pnm(Case.bRgb, Case.Maximum, Case.Samples);
			if (!Service->Decode(Bytes, Image, Error) || !Error.empty() || Image.Height != 1 ||
			    Image.Width != static_cast<std::int32_t>(Case.Colors.size() / 4) || Image.Rgba != Case.Colors)
			{
				throw std::runtime_error("PNM maximum did not map black/white and intermediate samples correctly: " + Error);
			}
			Bytes.pop_back();
			if (Service->Decode(Bytes, Image, Error) || Error.empty() || Image.Rgba != Case.Colors)
			{
				throw std::runtime_error("truncated PNM was accepted or changed output");
			}
		}
		for (const auto Separator : {' ', '\t', '\r'})
		{
			auto Bytes = Pnm(true, 100, {100, 50, 0});
			Bytes[Bytes.size() - 4] = static_cast<std::uint8_t>(Separator);
			std::string Error;
			VeroScript::Image::FDecodedImage Image;
			if (!Service->Decode(Bytes, Image, Error) || Image.Rgba != FBytes{255, 128, 0, 255})
			{
				throw std::runtime_error("PNM raster separator was interpreted as a sample: " + Error);
			}
		}
		auto InvalidSeparator = Pnm(false, 100, {50});
		InvalidSeparator[InvalidSeparator.size() - 2] = 'x';
		for (const auto &Bytes : std::vector<FBytes>{Pnm(false, 0, {0}), Pnm(false, 65536, {0}),
		         Pnm(false, 100, {101}), Pnm(true, 1023, {1023, 1024, 0}), InvalidSeparator})
		{
			std::string Error;
			VeroScript::Image::FDecodedImage Image{1, 1, {1, 2, 3, 255}};
			if (Service->Decode(Bytes, Image, Error) || Error.empty() || Image.Width != 1 || Image.Height != 1 ||
			    Image.Rgba != FBytes{1, 2, 3, 255})
			{
				throw std::runtime_error("invalid PNM maximum/sample was accepted or changed output");
			}
		}
	}

	FBytes TgaBytes(std::uint8_t Type, std::uint8_t Bits, const FBytes &Pixels,
	    const FBytes &Palette = {}, std::uint8_t PaletteBits = 0, std::uint8_t Width = 2)
	{
		FBytes Bytes(18, 0);
		Bytes[0] = 3; // Image ID length.
		Bytes[1] = Palette.empty() ? 0 : 1;
		Bytes[2] = Type;
		Bytes[5] = Palette.empty() ? 0 : 2;
		Bytes[7] = PaletteBits;
		Bytes[12] = Width;
		Bytes[14] = 1;
		Bytes[16] = Bits;
		Bytes[17] = 0x20;
		if (Bits == 32 || ((Type == 3 || Type == 11) && Bits == 16))
		{
			Bytes[17] |= 8; // Eight alpha bits for RGBA or gray-alpha pixels.
		}
		Bytes.insert(Bytes.end(), {'I', 'D', '!'});
		Bytes.insert(Bytes.end(), Palette.begin(), Palette.end());
		Bytes.insert(Bytes.end(), Pixels.begin(), Pixels.end());
		return Bytes;
	}

	void CheckTgaPayload(const std::shared_ptr<VeroScript::Image::IService> &Service)
	{
		struct FCase
		{
			FBytes Input, Expected;
		};
		const FBytes RedGreen{255, 0, 0, 255, 0, 255, 0, 255};
		const std::array<FCase, 12> Cases{{{TgaBytes(3, 8, {12, 34}), {12, 12, 12, 255, 34, 34, 34, 255}},
		    {TgaBytes(3, 16, {12, 128, 34, 255}), {12, 12, 12, 128, 34, 34, 34, 255}},
		    {TgaBytes(2, 15, {0, 0x7c, 0xe0, 3}), RedGreen},
		    {TgaBytes(2, 16, {0, 0x7c, 0xe0, 3}), RedGreen},
		    {TgaBytes(2, 24, {0, 0, 255, 0, 255, 0}), RedGreen},
		    {TgaBytes(2, 32, {0, 0, 255, 128, 0, 255, 0, 255}),
		        {255, 0, 0, 128, 0, 255, 0, 255}},
		    {TgaBytes(1, 8, {0, 1}, {0, 0, 255, 0, 255, 0}, 24), RedGreen},
		    {TgaBytes(1, 16, {0, 0, 1, 0}, {0, 0x7c, 0xe0, 3}, 16), RedGreen},
		    {TgaBytes(1, 8, {0, 1}, {0, 0, 255, 128, 0, 255, 0, 255}, 32),
		        {255, 0, 0, 128, 0, 255, 0, 255}},
		    {TgaBytes(10, 24, {0x81, 0, 0, 255, 0, 0, 255, 0}, {}, 0, 3),
		        {255, 0, 0, 255, 255, 0, 0, 255, 0, 255, 0, 255}},
		    {TgaBytes(11, 8, {0x80, 12, 1, 34, 56, 0x80, 78}, {}, 0, 4),
		        {12, 12, 12, 255, 34, 34, 34, 255, 56, 56, 56, 255, 78, 78, 78, 255}},
		    {TgaBytes(9, 8, {0x81, 0, 0, 1}, {0, 0, 255, 0, 255, 0}, 24, 3),
		        {255, 0, 0, 255, 255, 0, 0, 255, 0, 255, 0, 255}}}};
		for (const auto &Case : Cases)
		{
			VeroScript::Image::FDecodedImage Result;
			std::string Error;
			const auto Width = static_cast<std::int32_t>(Case.Expected.size() / 4);
			if (!Service->Decode(Case.Input, Result, Error) || Result.Width != Width || Result.Height != 1 ||
			    Result.Rgba != Case.Expected)
			{
				throw std::runtime_error("complete TGA was rejected or changed pixels: " + Error);
			}
			for (std::size_t Length = 0; Length < Case.Input.size(); ++Length)
			{
				const FBytes Prefix(Case.Input.begin(), Case.Input.begin() + Length);
				if (Service->Decode(Prefix, Result, Error) || Error.empty() || Result.Width != Width ||
				    Result.Height != 1 || Result.Rgba != Case.Expected)
				{
					throw std::runtime_error("truncated TGA was accepted or changed output");
				}
			}
		}
		VeroScript::Image::FDecodedImage Result{2, 1, RedGreen};
		std::string Error;
		auto ExcessRun = TgaBytes(10, 24, {0x82, 0, 0, 255}); // Three pixels in a two-pixel image.
		if (Service->Decode(ExcessRun, Result, Error) || Error.empty() || Result.Width != 2 || Result.Height != 1 ||
		    Result.Rgba != RedGreen)
		{
			throw std::runtime_error("TGA RLE packet exceeded remaining pixels or changed output");
		}
		auto NonZeroPalette = TgaBytes(1, 8, {1, 2}, {0, 0, 255, 0, 255, 0}, 24);
		NonZeroPalette[3] = 1;
		if (Service->Decode(NonZeroPalette, Result, Error) || Error.empty() || Result.Width != 2 || Result.Height != 1 ||
		    Result.Rgba != RedGreen)
		{
			throw std::runtime_error("unsupported nonzero TGA palette origin was accepted or changed output");
		}
		auto IgnoredPaletteOrigin = TgaBytes(2, 24, {0, 0, 255, 0, 255, 0});
		IgnoredPaletteOrigin[3] = 1; // Irrelevant when no color map is present.
		if (!Service->Decode(IgnoredPaletteOrigin, Result, Error) || Result.Width != 2 || Result.Height != 1 ||
		    Result.Rgba != RedGreen)
		{
			throw std::runtime_error("irrelevant TGA palette fields changed non-indexed decoding: " + Error);
		}
	}

	void CheckTgaOrigins(const std::shared_ptr<VeroScript::Image::IService> &Service)
	{
		const FBytes Colors{255, 0, 0, 255, 0, 255, 0, 255,
		    0, 0, 255, 255, 255, 255, 255, 255};
		const FBytes Grays{12, 12, 12, 255, 34, 34, 34, 255,
		    56, 56, 56, 255, 78, 78, 78, 255};
		for (const auto Type : std::array<std::uint8_t, 4>{2, 10, 3, 11})
		{
			const bool bGray = Type == 3 || Type == 11;
			const auto &Expected = bGray ? Grays : Colors;
			for (const auto Origin : std::array<std::uint8_t, 4>{0, 0x10, 0x20, 0x30})
			{
				FBytes Pixels;
				for (int Row = 0; Row < 2; ++Row)
				{
					if (Type >= 8)
					{
						Pixels.push_back(1); // A raw RLE packet containing one complete two-pixel row.
					}
					const auto Y = (Origin & 0x20) ? Row : 1 - Row;
					for (int Column = 0; Column < 2; ++Column)
					{
						const auto X = (Origin & 0x10) ? 1 - Column : Column;
						const auto Offset = static_cast<std::size_t>(Y * 2 + X) * 4;
						if (bGray)
						{
							Pixels.push_back(Expected[Offset]);
						}
						else
						{
							Pixels.insert(Pixels.end(), {Expected[Offset + 2], Expected[Offset + 1], Expected[Offset]});
						}
					}
				}
				auto Bytes = TgaBytes(Type, bGray ? 8 : 24, Pixels);
				Bytes[14] = 2;
				Bytes[17] = Origin;
				VeroScript::Image::FDecodedImage Result;
				std::string Error;
				if (!Service->Decode(Bytes, Result, Error) || !Error.empty() || Result.Width != 2 ||
				    Result.Height != 2 || Result.Rgba != Expected)
				{
					throw std::runtime_error("TGA descriptor origin was not normalized: type=" +
					    std::to_string(Type) + " origin=" + std::to_string(Origin) + " " + Error);
				}
			}
		}
	}

	void AppendChunk(FBytes &Bytes, const char *Type, const FBytes &Data)
	{
		AppendBigEndian(Bytes, static_cast<std::uint32_t>(Data.size()));
		const auto Start = Bytes.size();
		Bytes.insert(Bytes.end(), Type, Type + 4);
		Bytes.insert(Bytes.end(), Data.begin(), Data.end());
		std::uint32_t Crc = UINT32_MAX;
		for (auto I = Start; I < Bytes.size(); ++I)
		{
			Crc ^= Bytes[I];
			for (int Bit = 0; Bit < 8; ++Bit)
			{
				Crc = (Crc >> 1) ^ ((Crc & 1) ? 0xedb88320u : 0u);
			}
		}
		AppendBigEndian(Bytes, ~Crc);
	}

	FBytes CgbiPng(const char *UnsupportedChunk = nullptr)
	{
		FBytes Bytes{137, 80, 78, 71, 13, 10, 26, 10};
		AppendChunk(Bytes, "CgBI", {0x40, 0, 0, 0});
		AppendChunk(Bytes, "IHDR", {0, 0, 0, 1, 0, 0, 0, 1, 8, 6, 0, 0, 0});
		if (UnsupportedChunk)
		{
			AppendChunk(Bytes, UnsupportedChunk, {});
		}
		// Final raw-DEFLATE stored block: filter byte, then premultiplied B,G,R,A.
		AppendChunk(Bytes, "IDAT", {1, 5, 0, 0xfa, 0xff, 0, 10, 20, 30, 128});
		AppendChunk(Bytes, "IEND", {});
		return Bytes;
	}

	void CheckConcurrentFailures(const std::shared_ptr<VeroScript::Image::IService> &Service)
	{
		std::array<std::future<void>, 2> Calls;
		for (std::size_t I = 0; I < Calls.size(); ++I)
		{
			Calls[I] = std::async(std::launch::async, [Service, I]
			{
				auto Decoder = I == 0 ? Service : VeroScript::Stb::CreateImageService();
				const auto Bytes = CgbiPng(I == 0 ? "ABCD" : "EFGH");
				// One opaque black pixel, including a two-entry global palette and LZW data.
				const FBytes Gif{
				    'G', 'I', 'F', '8', '9', 'a', 1, 0, 1, 0, 0x80, 0, 0,
				    0, 0, 0, 255, 255, 255,
				    0x2c, 0, 0, 0, 0, 1, 0, 1, 0, 0,
				    2, 2, 0x44, 1, 0, 0x3b};
				VeroScript::Image::FDecodedImage Result;
				Result.Width = 7;
				Result.Height = 5;
				Result.Rgba = {1, 2, 3, 4};
				std::string Error;
				// Exercise the unsupported critical-chunk branch under race detectors.
				for (int Repeat = 0; Repeat < 100; ++Repeat)
				{
					if (Decoder->Decode(Bytes, Result, Error) || Error.empty() || Result.Width != 7 ||
					    Result.Height != 5 || Result.Rgba != FBytes{1, 2, 3, 4})
					{
						throw std::runtime_error("concurrent decode failure changed output or lost its error");
					}
					VeroScript::Image::FDecodedImage GifResult;
					if (!Decoder->Decode(Gif, GifResult, Error) || !Error.empty() || GifResult.Width != 1 ||
					    GifResult.Height != 1 || GifResult.Rgba != FBytes{0, 0, 0, 255})
					{
						throw std::runtime_error("concurrent GIF decode failed");
					}
				}
			});
		}
		for (auto &Call : Calls)
		{
			Call.get();
		}
	}

	// Builds a minimal uncompressed LZW sub-block stream for a small GIF frame (min code size 3 => 8-color palette).
	void AppendGifLzw(FBytes &Out, const std::vector<std::uint8_t> &Indices)
	{
		// Min LZW code size = 3 (clear=8, eoi=9, codes are 4 bits each while < 16 entries).
		// To keep codes strictly 4 bits without growing table size, emit a clear code before every pixel.
		Out.push_back(3);
		std::vector<std::uint8_t> Codes;
		Codes.push_back(8); // Clear
		for (std::uint8_t Idx : Indices)
		{
			Codes.push_back(Idx);
			Codes.push_back(8); // Clear keeps code width at 4 bits
		}
		Codes.push_back(9); // EOI

		FBytes Packed;
		std::uint32_t BitBuf = 0;
		int BitCount = 0;
		for (std::uint8_t Code : Codes)
		{
			BitBuf |= (static_cast<std::uint32_t>(Code) << BitCount);
			BitCount += 4;
			while (BitCount >= 8)
			{
				Packed.push_back(static_cast<std::uint8_t>(BitBuf & 0xFF));
				BitBuf >>= 8;
				BitCount -= 8;
			}
		}
		if (BitCount > 0)
		{
			Packed.push_back(static_cast<std::uint8_t>(BitBuf & 0xFF));
		}
		Out.push_back(static_cast<std::uint8_t>(Packed.size()));
		Out.insert(Out.end(), Packed.begin(), Packed.end());
		Out.push_back(0); // Block terminator
	}

	void AppendGifGce(FBytes &Out, std::uint8_t Disposal, std::uint16_t DelayCentis, bool bHasTransp,
	    std::uint8_t TranspIndex)
	{
		const std::uint8_t Flags = static_cast<std::uint8_t>(((Disposal & 7) << 2) | (bHasTransp ? 1 : 0));
		Out.insert(Out.end(), {0x21, 0xF9, 4, Flags, static_cast<std::uint8_t>(DelayCentis & 0xFF),
		                          static_cast<std::uint8_t>((DelayCentis >> 8) & 0xFF), TranspIndex, 0});
	}

	void AppendGifImage(FBytes &Out, std::uint16_t X, std::uint16_t Y, std::uint16_t W, std::uint16_t H,
	    const std::vector<std::uint8_t> &Indices)
	{
		Out.push_back(0x2C);
		Out.push_back(static_cast<std::uint8_t>(X & 0xFF));
		Out.push_back(static_cast<std::uint8_t>((X >> 8) & 0xFF));
		Out.push_back(static_cast<std::uint8_t>(Y & 0xFF));
		Out.push_back(static_cast<std::uint8_t>((Y >> 8) & 0xFF));
		Out.push_back(static_cast<std::uint8_t>(W & 0xFF));
		Out.push_back(static_cast<std::uint8_t>((W >> 8) & 0xFF));
		Out.push_back(static_cast<std::uint8_t>(H & 0xFF));
		Out.push_back(static_cast<std::uint8_t>((H >> 8) & 0xFF));
		Out.push_back(0); // Use global color table, non-interlaced
		AppendGifLzw(Out, Indices);
	}

	FBytes MakeAnimatedTestGif(std::uint16_t LoopCount = 0)
	{
		// 2x2 canvas, 8-entry global color table (0x82 -> GCT flag + size 2 => 8 colors):
		// 0=Red, 1=Green, 2=Blue, 3=White, 4=Yellow, 5=Cyan, 6=Magenta, 7=Black
		FBytes Gif{'G', 'I', 'F', '8', '9', 'a', 2, 0, 2, 0, 0x82, 0, 0,
		    255, 0, 0,       // 0: Red
		    0, 255, 0,       // 1: Green
		    0, 0, 255,       // 2: Blue
		    255, 255, 255,   // 3: White
		    255, 255, 0,     // 4: Yellow
		    0, 255, 255,     // 5: Cyan
		    255, 0, 255,     // 6: Magenta
		    0, 0, 0};        // 7: Black
		// NETSCAPE2.0 loop extension
		Gif.insert(Gif.end(), {0x21, 0xFF, 11, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0',
		                          3, 1, static_cast<std::uint8_t>(LoopCount & 0xFF),
		                          static_cast<std::uint8_t>((LoopCount >> 8) & 0xFF), 0});
		// Frame 0: full 2x2 [R, G, B, W], disposal=1 (do not dispose), delay=50ms
		AppendGifGce(Gif, 1, 5, false, 0);
		AppendGifImage(Gif, 0, 0, 2, 2, {0, 1, 2, 3});
		// Frame 1: partial (0,0,1,1) Yellow, disposal=3 (restore to previous), delay=100ms
		AppendGifGce(Gif, 3, 10, false, 0);
		AppendGifImage(Gif, 0, 0, 1, 1, {4});
		// Frame 2: partial (1,0,1,1) Cyan, disposal=2 (restore to background), delay=70ms
		// Frame 1's disposal=3 must restore (0,0) back to Red!
		AppendGifGce(Gif, 2, 7, false, 0);
		AppendGifImage(Gif, 1, 0, 1, 1, {5});
		// Frame 3: partial (1,0,1,1) Transparent (index 7), disposal=0, delay=40ms
		// Frame 2's disposal=2 must have cleared (1,0) to transparent {0,0,0,0}!
		AppendGifGce(Gif, 0, 4, true, 7);
		AppendGifImage(Gif, 1, 0, 1, 1, {7});
		Gif.push_back(0x3B);
		return Gif;
	}

	void CheckAnimatedGifDecode(const std::shared_ptr<VeroScript::Image::IService> &Service)
	{
		using namespace VeroScript::Image;
		const FBytes Gif = MakeAnimatedTestGif(0);
		FDecodedAnimatedImage Anim;
		std::string Error;
		if (!Service->DecodeAnimated(Gif, Anim, Error) || !Error.empty())
		{
			throw std::runtime_error("IMG-02 animated GIF decode failed: " + Error);
		}
		if (!ValidateAnimated(Anim, Error) || Anim.Width != 2 || Anim.Height != 2 || !Anim.bAnimated ||
		    Anim.LoopCount != 0 || Anim.Frames.size() != 4)
		{
			throw std::runtime_error("IMG-02 animated GIF metadata mismatch: " + Error);
		}
		const std::array<std::uint32_t, 4> ExpectedDelays{50, 100, 70, 40};
		for (std::size_t I = 0; I < 4; ++I)
		{
			if (Anim.Frames[I].DelayMilliseconds != ExpectedDelays[I])
			{
				throw std::runtime_error("IMG-02 frame delay mismatch at frame " + std::to_string(I));
			}
		}
		const FBytes ExpectedF0{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
		const FBytes ExpectedF1{255, 255, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
		const FBytes ExpectedF2{255, 0, 0, 255, 0, 255, 255, 255, 0, 0, 255, 255, 255, 255, 255, 255};
		const FBytes ExpectedF3{255, 0, 0, 255, 0, 0, 0, 0, 0, 0, 255, 255, 255, 255, 255, 255};
		if (Anim.Frames[0].Rgba != ExpectedF0 || Anim.Frames[1].Rgba != ExpectedF1 ||
		    Anim.Frames[2].Rgba != ExpectedF2 || Anim.Frames[3].Rgba != ExpectedF3)
		{
			throw std::runtime_error("IMG-02 GIF disposal composition mismatch");
		}
		// Finite loop count metadata check
		FDecodedAnimatedImage FiniteLoop;
		if (!Service->DecodeAnimated(MakeAnimatedTestGif(3), FiniteLoop, Error) || FiniteLoop.LoopCount != 3)
		{
			throw std::runtime_error("IMG-02 finite GIF loop count mismatch");
		}
		// Legacy first-frame Decode() remains compatible
		FDecodedImage FirstFrame;
		if (!Service->Decode(Gif, FirstFrame, Error) || FirstFrame.Width != 2 || FirstFrame.Height != 2 ||
		    FirstFrame.Rgba != ExpectedF0)
		{
			throw std::runtime_error("IMG-02 legacy first-frame GIF decode mismatch");
		}
		// Frame-count budget rejection preserves previous output
		FAnimatedDecodeOptions FrameLimit;
		FrameLimit.MaxFrames = 2;
		if (Service->DecodeAnimated(Gif, Anim, Error, FrameLimit) || Error != "image.frame_limit_exceeded" ||
		    Anim.Frames.size() != 4)
		{
			throw std::runtime_error("IMG-02 MaxFrames budget not enforced or output not preserved: " + Error);
		}
		// Total decoded bytes budget rejection preserves previous output
		FAnimatedDecodeOptions MemLimit;
		MemLimit.MaxTotalBytes = 32; // Only 2 frames of 16 bytes fit
		if (Service->DecodeAnimated(Gif, Anim, Error, MemLimit) || Error != "image.memory_limit_exceeded" ||
		    Anim.Frames.size() != 4)
		{
			throw std::runtime_error("IMG-02 MaxTotalBytes budget not enforced or output not preserved: " + Error);
		}
		// Per-frame pixel budget rejection
		FAnimatedDecodeOptions PixelLimit;
		PixelLimit.FrameOptions.MaxPixels = 2;
		if (Service->DecodeAnimated(Gif, Anim, Error, PixelLimit) || Error.empty() || Anim.Frames.size() != 4)
		{
			throw std::runtime_error("IMG-02 per-frame pixel budget not enforced");
		}
		// Truncated GIF rejection
		FBytes Truncated = Gif;
		Truncated.pop_back(); // Remove 0x3B trailer
		if (Service->DecodeAnimated(Truncated, Anim, Error) || Error.empty() || Anim.Frames.size() != 4)
		{
			throw std::runtime_error("IMG-02 truncated GIF was accepted");
		}
		// Non-GIF single-frame fallback via DecodeAnimated
		FDecodedAnimatedImage SingleBmp;
		if (!Service->DecodeAnimated(TopDownBmp(), SingleBmp, Error) || SingleBmp.bAnimated ||
		    SingleBmp.Frames.size() != 1 || SingleBmp.Width != 2 || SingleBmp.Height != 2)
		{
			throw std::runtime_error("IMG-02 non-GIF DecodeAnimated fallback failed: " + Error);
		}
	}
} // namespace

int main()
{
	try
	{
		using namespace VeroScript::Image;
		std::string Error;
		auto Service = VeroScript::Stb::CreateImageService();
		CheckPnmMaximum(Service);
		CheckTgaPayload(Service);
		CheckTgaOrigins(Service);
		CheckAnimatedGifDecode(Service);
		const auto Cgbi = CgbiPng();
		FDecodedImage Straight;
		if (!Service->Decode(Cgbi, Straight, Error) || Straight.Width != 1 || Straight.Height != 1 ||
		    Straight.Rgba != FBytes{60, 40, 20, 128})
		{
			throw std::runtime_error("CgBI PNG did not produce straight RGBA: " + Error);
		}
		int HostWidth = 0, HostHeight = 0, HostChannels = 0;
		std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> HostPixels(
		    stbi_load_from_memory(Cgbi.data(), static_cast<int>(Cgbi.size()), &HostWidth, &HostHeight,
		        &HostChannels, 4),
		    stbi_image_free);
		if (!HostPixels || HostWidth != 1 || HostHeight != 1 ||
		    FBytes(HostPixels.get(), HostPixels.get() + 4) != FBytes{10, 20, 30, 128})
		{
			throw std::runtime_error("service initialization changed the embedding host's stb defaults");
		}
		CheckConcurrentFailures(Service);
		const auto Bmp = TopDownBmp();
		FDecodedImage BmpImage;
		const FBytes BmpPixels{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
		if (!Service->Decode(Bmp, BmpImage, Error) || BmpImage.Width != 2 || BmpImage.Height != 2 ||
		    BmpImage.Rgba != BmpPixels)
		{
			throw std::runtime_error("top-down BMP dimensions or row order: " + Error);
		}
		FDecodeOptions BmpLimits;
		BmpLimits.MaxHeight = 1;
		if (Service->Decode(Bmp, BmpImage, Error, BmpLimits) || Error.empty() || BmpImage.Width != 2 ||
		    BmpImage.Height != 2 || BmpImage.Rgba != BmpPixels)
		{
			throw std::runtime_error("top-down BMP height limit or failure output preservation");
		}
		if (Service->Decode(TopDownBmp(std::numeric_limits<std::int32_t>::min()), BmpImage, Error) || Error.empty() ||
		    BmpImage.Width != 2 || BmpImage.Height != 2 || BmpImage.Rgba != BmpPixels)
		{
			throw std::runtime_error("BMP minimum signed height was accepted or changed output");
		}
		for (bool bRgb : {false, true})
		{
			auto Pnm = Pnm16(bRgb);
			FDecodedImage PnmImage;
			const auto PnmWidth = bRgb ? 2 : 4;
			const FBytes PnmPixels = bRgb ? FBytes{0x12, 0xab, 0, 255, 255, 0x56, 0x78, 255}
			                              : FBytes{0, 0, 0, 255, 0x12, 0x12, 0x12, 255, 0xab, 0xab, 0xab, 255,
			                                    255, 255, 255, 255};
			if (!Service->Decode(Pnm, PnmImage, Error) || PnmImage.Width != PnmWidth || PnmImage.Height != 1 ||
			    PnmImage.Rgba != PnmPixels)
			{
				throw std::runtime_error("16-bit PNM sample byte order or RGBA conversion: " + Error);
			}
			Pnm.pop_back();
			if (Service->Decode(Pnm, PnmImage, Error) || Error.empty() || PnmImage.Width != PnmWidth ||
			    PnmImage.Height != 1 || PnmImage.Rgba != PnmPixels)
			{
				throw std::runtime_error("truncated 16-bit PNM was accepted or changed output");
			}
		}
		std::vector<std::uint8_t> Tga(22, 0);
		Tga[2] = 2;
		Tga[12] = Tga[14] = 1;
		Tga[16] = 32;
		Tga[17] = 0x28;
		Tga[18] = 10;
		Tga[19] = 20;
		Tga[20] = 30;
		Tga[21] = 128;
		FDecodedImage Image;
		if (!Service->Decode(Tga, Image, Error) || Image.Width != 1 || Image.Height != 1 ||
		    Image.Rgba != std::vector<std::uint8_t>{30, 20, 10, 128})
		{
			throw std::runtime_error("independent TGA decode / straight alpha: " + Error);
		}
		const auto Original = Image.Rgba;
		// An embedding host can use its own stb implementation and decoder settings.
		auto Rows = Tga;
		Rows[14] = 2;
		Rows.insert(Rows.end(), {1, 2, 3, 255});
		stbi_set_flip_vertically_on_load(1);
		FDecodedImage Unflipped;
		if (!Service->Decode(Rows, Unflipped, Error) ||
		    Unflipped.Rgba != std::vector<std::uint8_t>{30, 20, 10, 128, 3, 2, 1, 255})
		{
			throw std::runtime_error("host stb decoder settings affected the image service");
		}
		int Width = 0, Height = 0, Channels = 0;
		std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> Flipped(
		    stbi_load_from_memory(Rows.data(), static_cast<int>(Rows.size()), &Width, &Height, &Channels, 4),
		    stbi_image_free);
		if (!Flipped || Width != 1 || Height != 2 || Flipped.get()[0] != 3)
		{
			throw std::runtime_error("embedding host's stb decoder settings were changed");
		}
		stbi_set_flip_vertically_on_load(0);
		if (Service->Decode({}, Image, Error) || Error.empty() || Image.Rgba != Original)
		{
			throw std::runtime_error("decode failure changed result");
		}
		FDecodeOptions Limits;
		Limits.MaxSourceBytes = 1;
		if (Service->Decode(Tga, Image, Error, Limits) || Error.empty())
		{
			throw std::runtime_error("source limit ignored");
		}
		Limits = {};
		Limits.MaxPixels = 0;
		if (Service->Decode(Tga, Image, Error, Limits) || Error.empty())
		{
			throw std::runtime_error("pixel limit ignored");
		}
		Image.Rgba.pop_back();
		if (Validate(Image, Error) || Error.empty())
		{
			throw std::runtime_error("invalid pixel buffer accepted");
		}
		std::cout << "Independent Image tests passed\n";
		return 0;
	}
	catch (const std::exception &Exception)
	{
		std::cerr << Exception.what() << '\n';
		return 1;
	}
}
