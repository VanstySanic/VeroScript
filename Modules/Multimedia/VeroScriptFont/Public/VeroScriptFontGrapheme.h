// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace VeroScript::Font
{
	// Matches the vendored SheenBidi Unicode version (17.0.0) for UAX #29 Extended Grapheme Clusters.
	inline constexpr const char* kGraphemeUnicodeVersion = "17.0.0";

	/** Returns all Extended Grapheme Cluster byte boundaries in Utf8 (including 0 and Utf8.size() for non-empty text). */
	std::vector<std::size_t> FindGraphemeBoundaries(std::string_view Utf8);

	/** Returns true if ByteOffset is a valid Extended Grapheme Cluster boundary in Utf8. */
	bool IsGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset) noexcept;

	/** Returns the next Extended Grapheme Cluster byte boundary strictly after ByteOffset (or Utf8.size()). */
	std::size_t NextGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset) noexcept;

	/** Returns the previous Extended Grapheme Cluster byte boundary strictly before ByteOffset (or 0). */
	std::size_t PrevGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset) noexcept;

	/**
	 * Snaps ByteOffset to a grapheme cluster boundary.
	 * If ByteOffset is already a boundary, returns ByteOffset unchanged.
	 * Otherwise snaps forward (end of enclosing cluster) when bForward is true, or backward (start of cluster).
	 */
	std::size_t SnapToGraphemeBoundary(std::string_view Utf8, std::size_t ByteOffset, bool bForward) noexcept;

	/** Precomputed Extended Grapheme Cluster boundary index for O(log N) repeated queries on a fixed text snapshot. */
	class FGraphemeBoundaryIndex
	{
	public:
		void Reset(std::string_view Utf8);
		void Clear() noexcept;
		bool Empty() const noexcept { return Size == 0; }
		std::size_t TextSize() const noexcept { return Size; }
		std::size_t BoundaryCount() const noexcept { return Boundaries.size(); }
		bool IsBoundary(std::size_t ByteOffset) const noexcept;
		std::size_t NextBoundary(std::size_t ByteOffset) const noexcept;
		std::size_t PrevBoundary(std::size_t ByteOffset) const noexcept;
		std::size_t SnapBoundary(std::size_t ByteOffset, bool bForward) const noexcept;

	private:
		std::size_t Size = 0;
		std::vector<std::size_t> Boundaries;
	};
} // namespace VeroScript::Font
