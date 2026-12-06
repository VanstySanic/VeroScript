// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGraphics.h"
#include <cmath>

namespace VeroScript::Graphics
{
	bool ValidateColor(const FColor& Color, std::string& Error)
	{
		for (const float Component : {Color.R, Color.G, Color.B, Color.A})
		{
			if (!std::isfinite(Component) || Component < 0 || Component > 1)
			{
				Error = "graphics.invalid_color: RGBA components must be finite and in 0..1";
				return false;
			}
		}
		Error.clear();
		return true;
	}
} // namespace VeroScript::Graphics
