// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptNativeScriptServices.h"

namespace VeroScript::Gui
{
	bool InitializeNativeScriptServices(const INativeExtensionHost&, std::string& Error);
	const FNativeScriptServices& GetNativeScriptServices() noexcept;
	const FNativePackagePreparationServices* GetNativePackagePreparationServices() noexcept;
}
