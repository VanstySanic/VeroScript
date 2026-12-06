// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

namespace VeroScript::Tooling
{
	struct FLspStdioRunOptions;
}

namespace VeroScript::Cli
{
	void ConfigurePackageProjectEnvironments(Tooling::FLspStdioRunOptions&);
}
