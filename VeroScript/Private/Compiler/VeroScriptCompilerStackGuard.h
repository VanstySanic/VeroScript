// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

namespace VeroScript
{
#if defined(_WIN32) || defined(__APPLE__) || (defined(__linux__) && !defined(__EMSCRIPTEN__))
	bool HasCompilerStackHeadroom() noexcept;
#else
	inline constexpr bool HasCompilerStackHeadroom() noexcept
	{
		return true;
	}
#endif
}
