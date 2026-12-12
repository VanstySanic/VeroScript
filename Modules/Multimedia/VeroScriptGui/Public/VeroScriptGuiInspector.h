// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiTypes.h"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace VeroScript::Gui
{
	struct FInspectorPropertyEntry
	{
		EProperty Property = EProperty::Width;
		std::string Name;
		std::string Value;
		// "local", "binding", "style", "compiled-style", "animation", or "default".
		std::string Source;
	};

	struct FInspectorNode
	{
		std::uint64_t WidgetId = 0;
		std::uint64_t ParentWidgetId = 0;
		std::string Id;
		std::string ControlKind;
		std::vector<std::string> Classes;
		FRect BorderBox;
		FRect ContentBox;
		double ScrollX = 0.0, ScrollY = 0.0, ScrollWidth = 0.0, ScrollHeight = 0.0;
		bool bFocused = false;
		bool bVisible = true;
		std::string SourceLocation;
		std::vector<FInspectorPropertyEntry> Properties;
		std::vector<std::uint64_t> ChildWidgetIds;
	};

	/** Read-only runtime logical tree, layout box, focus, and property-source snapshot (GUI-25). */
	struct FInspectorSnapshot
	{
		std::uint64_t WindowId = 0;
		FViewport Viewport;
		std::uint64_t FocusedWidgetId = 0;
		std::uint64_t RootWidgetId = 0;
		std::vector<FInspectorNode> Nodes;

		const FInspectorNode* FindNode(std::uint64_t WidgetId) const noexcept;
		const FInspectorNode* FindById(std::string_view Id) const noexcept;
		std::string ToJson() const;
	};
} // namespace VeroScript::Gui
