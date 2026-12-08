// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptRuntime.h"

namespace VeroScript::Runtime
{
	inline float ToFloat(const FValue& Value)
	{
		if (const auto* Single = std::get_if<float>(&Value))
		{
			return *Single;
		}
		// A double intermediate can round a 64-bit integer onto a float midpoint.
		if (const auto* Signed = std::get_if<std::int64_t>(&Value))
		{
			return static_cast<float>(*Signed);
		}
		if (const auto* Unsigned = std::get_if<std::uint64_t>(&Value))
		{
			return static_cast<float>(*Unsigned);
		}
		// All narrower integers are represented exactly as doubles.
		return static_cast<float>(ToDouble(Value));
	}
}
