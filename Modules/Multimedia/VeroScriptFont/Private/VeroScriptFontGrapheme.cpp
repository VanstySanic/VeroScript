// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptFontGrapheme.h"
#include "VeroScriptFontGraphemeData.h"
#include <algorithm>

namespace VeroScript::Font
{
	namespace
	{
		enum class EGcb : std::uint8_t
		{
			Other = 0,
			CR = 1,
			LF = 2,
			Control = 3,
			Extend = 4,
			ZWJ = 5,
			RegionalIndicator = 6,
			Prepend = 7,
			SpacingMark = 8,
			L = 9,
			V = 10,
			T = 11,
			LV = 12,
			LVT = 13
		};

		enum class EIncb : std::uint8_t
		{
			None = 0,
			Linker = 1,
			Consonant = 2,
			Extend = 3
		};

		struct FCodePointProps
		{
			EGcb Gcb = EGcb::Other;
			EIncb Incb = EIncb::None;
			bool bExtPic = false;
		};

		FCodePointProps LookupProperties(std::uint32_t CodePoint) noexcept
		{
			const auto* Begin = GraphemeDetail::kGraphemeRanges;
			const auto* End = Begin + std::size(GraphemeDetail::kGraphemeRanges);
			const auto* It = std::lower_bound(Begin, End, CodePoint,
			    [](const GraphemeDetail::FGraphemeRange& Range, std::uint32_t Value)
			{
				return Range.End < Value;
			});
			if (It == End || CodePoint < It->Start)
			{
				return {};
			}
			const std::uint8_t Packed = It->Properties;
			FCodePointProps Props;
			Props.Gcb = static_cast<EGcb>(Packed & 0x0Fu);
			Props.Incb = static_cast<EIncb>((Packed >> 4) & 0x03u);
			Props.bExtPic = ((Packed >> 6) & 0x01u) != 0;
			return Props;
		}

		// Decodes one UTF-8 code point starting at Offset; advances Offset by at least 1 byte.
		std::uint32_t DecodeUtf8(std::string_view Utf8, std::size_t& Offset) noexcept
		{
			const unsigned char Lead = static_cast<unsigned char>(Utf8[Offset]);
			if (Lead < 0x80u)
			{
				++Offset;
				return Lead;
			}
			if ((Lead & 0xE0u) == 0xC0u && Offset + 1 < Utf8.size())
			{
				const unsigned char B1 = static_cast<unsigned char>(Utf8[Offset + 1]);
				if ((B1 & 0xC0u) == 0x80u)
				{
					const std::uint32_t Cp = ((Lead & 0x1Fu) << 6) | (B1 & 0x3Fu);
					if (Cp >= 0x80u)
					{
						Offset += 2;
						return Cp;
					}
				}
			}
			else if ((Lead & 0xF0u) == 0xE0u && Offset + 2 < Utf8.size())
			{
				const unsigned char B1 = static_cast<unsigned char>(Utf8[Offset + 1]);
				const unsigned char B2 = static_cast<unsigned char>(Utf8[Offset + 2]);
				if ((B1 & 0xC0u) == 0x80u && (B2 & 0xC0u) == 0x80u)
				{
					const std::uint32_t Cp = ((Lead & 0x0Fu) << 12) | ((B1 & 0x3Fu) << 6) | (B2 & 0x3Fu);
					if (Cp >= 0x800u && !(Cp >= 0xD800u && Cp <= 0xDFFFu))
					{
						Offset += 3;
						return Cp;
					}
				}
			}
			else if ((Lead & 0xF8u) == 0xF0u && Offset + 3 < Utf8.size())
			{
				const unsigned char B1 = static_cast<unsigned char>(Utf8[Offset + 1]);
				const unsigned char B2 = static_cast<unsigned char>(Utf8[Offset + 2]);
				const unsigned char B3 = static_cast<unsigned char>(Utf8[Offset + 3]);
				if ((B1 & 0xC0u) == 0x80u && (B2 & 0xC0u) == 0x80u && (B3 & 0xC0u) == 0x80u)
				{
					const std::uint32_t Cp = ((Lead & 0x07u) << 18) | ((B1 & 0x3Fu) << 12) |
					    ((B2 & 0x3Fu) << 6) | (B3 & 0x3Fu);
					if (Cp >= 0x10000u && Cp <= 0x10FFFFu)
					{
						Offset += 4;
						return Cp;
					}
				}
			}
			++Offset;
			return 0xFFFDu;
		}

		// UAX #29 (Unicode 17.0.0) Extended Grapheme Cluster state machine.
		struct FGraphemeState
		{
			bool bHasPrev = false;
			FCodePointProps Prev;
			// GB11: 0=none, 1=seen ExtPic (and optional Extend*), 2=seen ExtPic Extend* ZWJ
			std::uint8_t EmojiState = 0;
			// GB9c: 0=none, 1=seen InCB=Consonant (+ Extend*), 2=seen Consonant + ... + Linker (+ Extend/Linker*)
			std::uint8_t IndicState = 0;
			// GB12/GB13: count of consecutive unmatched Regional_Indicator code points.
			std::size_t RiCount = 0;

			// Returns true if there is a grapheme cluster boundary BEFORE Curr.
			bool ShouldBreakBefore(const FCodePointProps& Curr) noexcept
			{
				if (!bHasPrev)
				{
					return true;
				}
				const EGcb P = Prev.Gcb;
				const EGcb C = Curr.Gcb;

				// GB3: CR x LF
				if (P == EGcb::CR && C == EGcb::LF)
				{
					return false;
				}
				// GB4: (Control | CR | LF) ÷
				if (P == EGcb::Control || P == EGcb::CR || P == EGcb::LF)
				{
					return true;
				}
				// GB5: ÷ (Control | CR | LF)
				if (C == EGcb::Control || C == EGcb::CR || C == EGcb::LF)
				{
					return true;
				}
				// GB6: L x (L | V | LV | LVT)
				if (P == EGcb::L && (C == EGcb::L || C == EGcb::V || C == EGcb::LV || C == EGcb::LVT))
				{
					return false;
				}
				// GB7: (LV | V) x (V | T)
				if ((P == EGcb::LV || P == EGcb::V) && (C == EGcb::V || C == EGcb::T))
				{
					return false;
				}
				// GB8: (LVT | T) x T
				if ((P == EGcb::LVT || P == EGcb::T) && C == EGcb::T)
				{
					return false;
				}
				// GB9: x (Extend | ZWJ)
				if (C == EGcb::Extend || C == EGcb::ZWJ)
				{
					return false;
				}
				// GB9a: x SpacingMark
				if (C == EGcb::SpacingMark)
				{
					return false;
				}
				// GB9b: Prepend x
				if (P == EGcb::Prepend)
				{
					return false;
				}
				// GB9c: \p{InCB=Consonant} [\p{InCB=Extend}\p{InCB=Linker}]* \p{InCB=Linker} [\p{InCB=Extend}\p{InCB=Linker}]* x \p{InCB=Consonant}
				if (IndicState == 2 && Curr.Incb == EIncb::Consonant)
				{
					return false;
				}
				// GB11: \p{Extended_Pictographic} Extend* ZWJ x \p{Extended_Pictographic}
				if (EmojiState == 2 && Curr.bExtPic)
				{
					return false;
				}
				// GB12 & GB13: sot (RI RI)* RI x RI / [^RI] (RI RI)* RI x RI
				if (P == EGcb::RegionalIndicator && C == EGcb::RegionalIndicator && (RiCount % 2) == 1)
				{
					return false;
				}
				// GB999: Any ÷ Any
				return true;
			}

			void Advance(const FCodePointProps& Curr) noexcept
			{
				// Update GB11 emoji state.
				if (Curr.bExtPic)
				{
					EmojiState = 1;
				}
				else if (EmojiState == 1 && Curr.Gcb == EGcb::Extend)
				{
					EmojiState = 1;
				}
				else if (EmojiState == 1 && Curr.Gcb == EGcb::ZWJ)
				{
					EmojiState = 2;
				}
				else
				{
					EmojiState = 0;
				}

				// Update GB9c Indic conjunct state.
				if (Curr.Incb == EIncb::Consonant)
				{
					IndicState = 1;
				}
				else if (IndicState >= 1 && Curr.Incb == EIncb::Linker)
				{
					IndicState = 2;
				}
				else if (IndicState >= 1 && Curr.Incb == EIncb::Extend)
				{
					// Stay in state 1 or 2.
				}
				else
				{
					IndicState = 0;
				}

				// Update GB12/GB13 Regional Indicator parity counter.
				if (Curr.Gcb == EGcb::RegionalIndicator)
				{
					++RiCount;
				}
				else
				{
					RiCount = 0;
				}

				Prev = Curr;
				bHasPrev = true;
			}
		};
	} // namespace

	std::vector<std::size_t> FindGraphemeBoundaries(std::string_view Utf8)
	{
		std::vector<std::size_t> Boundaries;
		if (Utf8.empty())
		{
			return Boundaries;
		}
		Boundaries.push_back(0);
		FGraphemeState State;
		std::size_t Offset = 0;
		while (Offset < Utf8.size())
		{
			const std::size_t Start = Offset;
			const std::uint32_t Cp = DecodeUtf8(Utf8, Offset);
			const FCodePointProps Props = LookupProperties(Cp);
			if (State.bHasPrev && State.ShouldBreakBefore(Props))
			{
				Boundaries.push_back(Start);
			}
			State.Advance(Props);
		}
		Boundaries.push_back(Utf8.size());
		return Boundaries;
	}

	bool IsGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset) noexcept
	{
		if (ByteOffset == 0 || ByteOffset == Utf8.size())
		{
			return true;
		}
		if (ByteOffset > Utf8.size())
		{
			return false;
		}
		FGraphemeState State;
		std::size_t Offset = 0;
		while (Offset < Utf8.size())
		{
			const std::size_t Start = Offset;
			const std::uint32_t Cp = DecodeUtf8(Utf8, Offset);
			const FCodePointProps Props = LookupProperties(Cp);
			const bool bBreak = !State.bHasPrev || State.ShouldBreakBefore(Props);
			if (Start == ByteOffset)
			{
				return bBreak;
			}
			if (Start > ByteOffset)
			{
				return false;
			}
			State.Advance(Props);
		}
		return false;
	}

	std::size_t NextGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset) noexcept
	{
		if (ByteOffset >= Utf8.size())
		{
			return Utf8.size();
		}
		FGraphemeState State;
		std::size_t Offset = 0;
		while (Offset < Utf8.size())
		{
			const std::size_t Start = Offset;
			const std::uint32_t Cp = DecodeUtf8(Utf8, Offset);
			const FCodePointProps Props = LookupProperties(Cp);
			if (State.bHasPrev && Start > ByteOffset && State.ShouldBreakBefore(Props))
			{
				return Start;
			}
			State.Advance(Props);
		}
		return Utf8.size();
	}

	std::size_t PrevGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset) noexcept
	{
		if (ByteOffset == 0 || Utf8.empty())
		{
			return 0;
		}
		const std::size_t Target = std::min(ByteOffset, Utf8.size());
		std::size_t LastBoundary = 0;
		FGraphemeState State;
		std::size_t Offset = 0;
		while (Offset < Utf8.size())
		{
			const std::size_t Start = Offset;
			const std::uint32_t Cp = DecodeUtf8(Utf8, Offset);
			const FCodePointProps Props = LookupProperties(Cp);
			if (State.bHasPrev && State.ShouldBreakBefore(Props))
			{
				if (Start >= Target)
				{
					return LastBoundary;
				}
				LastBoundary = Start;
			}
			State.Advance(Props);
		}
		return LastBoundary;
	}

	std::size_t SnapToGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset, bool bForward) noexcept
	{
		if (ByteOffset == 0)
		{
			return 0;
		}
		if (ByteOffset >= Utf8.size())
		{
			return Utf8.size();
		}
		std::size_t LastBoundary = 0;
		FGraphemeState State;
		std::size_t Offset = 0;
		while (Offset < Utf8.size())
		{
			const std::size_t Start = Offset;
			const std::uint32_t Cp = DecodeUtf8(Utf8, Offset);
			const FCodePointProps Props = LookupProperties(Cp);
			if (State.bHasPrev && State.ShouldBreakBefore(Props))
			{
				if (Start == ByteOffset)
				{
					return ByteOffset;
				}
				if (Start > ByteOffset)
				{
					return bForward ? Start : LastBoundary;
				}
				LastBoundary = Start;
			}
			State.Advance(Props);
		}
		return bForward ? Utf8.size() : LastBoundary;
	}
} // namespace VeroScript::Font
