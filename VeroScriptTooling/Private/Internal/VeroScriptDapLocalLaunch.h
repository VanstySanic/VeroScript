// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptDapStdio.h"

#include <functional>

namespace VeroScript::Tooling::Internal
{
	// The standalone host may prepare an environment for an ordinary file launch.
	// The optional staged catalog is borrowed for this call only. The resulting
	// module environment owns its callbacks and must outlive program execution.
	using FDapLocalLaunchPreparation = std::function<bool(
		FDapLaunchArgs&, const FHostBindingRegistry*, std::string&)>;

	int RunDapStdioWithLocalLaunchPreparation(std::istream& In, std::ostream& Out,
		const FDapStdioRunOptions& Options, const FDapLocalLaunchPreparation& PrepareLocalLaunch);
}
