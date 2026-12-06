// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <string>

namespace VeroScript
{
	struct FProgram;
}

std::string EmitTypeScript(const VeroScript::FProgram& Program);
