// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <map>
#include <set>
#include <string>

namespace VeroScript::Gui::Artifact
{
	inline constexpr const char* ManifestFormat = "veroscript.gui.resources:2";
	inline constexpr const char* ManifestKey = "veroscript.gui.resources";
	struct FModuleBase
	{
		std::string Path;
		bool bFramework = false;
	};
	struct FManifest
	{
		std::string Scope;
		std::map<std::string, FModuleBase> Modules;
		std::set<std::string> Resources;
		std::map<std::string, std::string> Assets;
	};
} // namespace VeroScript::Gui::Artifact
