// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <algorithm>
#include <string_view>

namespace VeroScript::Tooling::Detail
{
	inline bool IsGuiMarkupSourcePath(const std::string_view Path)
	{
		constexpr std::string_view Extension = ".vswml";
		return Path.size() >= Extension.size() &&
		    std::equal(Extension.begin(), Extension.end(), Path.end() - Extension.size(),
		        [](char Lower, char PathChar)
		{
			return Lower == (PathChar >= 'A' && PathChar <= 'Z' ? PathChar + ('a' - 'A') : PathChar);
		});
	}
}
