// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptNativeExtension.h"

namespace VeroScript::Gui
{
	void* CreatePackageAdapter(INativeExtensionHost&, std::string& Error);
	void DestroyPackageAdapter(void*);
}
