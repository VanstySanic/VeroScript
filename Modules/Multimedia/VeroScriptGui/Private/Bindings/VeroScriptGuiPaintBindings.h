// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiScriptInternal.h"

namespace VeroScript::Gui::ScriptBindings
{
	struct FScriptPaint
	{
		FPaintContext* Active = nullptr;
	};
	bool RegisterPaintBindings(IBindingTarget& Registry, const std::shared_ptr<FBridge>& Bridge,
							   std::string& Error);
} // namespace VeroScript::Gui::ScriptBindings
