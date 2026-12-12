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
	class FContext;

	enum class EAccessibilityRole : std::uint8_t
	{
		Window,
		Group,
		Text,
		Image,
		Button,
		CheckBox,
		Switch,
		RadioButton,
		RadioGroup,
		ProgressBar,
		Slider,
		ScrollBar,
		ScrollView,
		TextBox,
		TextArea,
		PasswordBox,
		NumberBox,
		Popup,
		Dialog,
		ToolTip,
		Splitter,
		List,
		ListItem,
		Tab,
		TabList,
		Table,
		Tree,
		Custom
	};

	enum class EAccessibilityState : std::uint32_t
	{
		None = 0,
		Focusable = 1u << 0,
		Focused = 1u << 1,
		Disabled = 1u << 2,
		Checked = 1u << 3,
		Indeterminate = 1u << 4,
		Selected = 1u << 5,
		Expanded = 1u << 6,
		Collapsed = 1u << 7,
		ReadOnly = 1u << 8,
		Password = 1u << 9,
		Modal = 1u << 10,
		Hidden = 1u << 11,
		Offscreen = 1u << 12
	};

	enum class EAccessibilityAction : std::uint32_t
	{
		None = 0,
		Invoke = 1u << 0,
		Toggle = 1u << 1,
		Focus = 1u << 2,
		SetValue = 1u << 3,
		Expand = 1u << 4,
		Collapse = 1u << 5,
		Select = 1u << 6
	};

	struct FAccessibilityNode
	{
		std::uint64_t WidgetId = 0;
		std::uint64_t ParentWidgetId = 0;
		std::uint64_t MountGeneration = 0;
		std::string LogicalKey;
		EAccessibilityRole Role = EAccessibilityRole::Group;
		std::string Name;
		std::string Description;
		// Masked/empty for password controls so plaintext secrets never leak into accessibility trees.
		std::string Value;
		std::uint32_t StateFlags = 0;
		std::uint32_t SupportedActions = 0;
		FRect Bounds;
		bool bFocused = false;
		std::vector<std::uint64_t> ChildWidgetIds;

		bool HasState(EAccessibilityState State) const noexcept
		{
			return (StateFlags & static_cast<std::uint32_t>(State)) != 0;
		}
		bool SupportsAction(EAccessibilityAction Action) const noexcept
		{
			return (SupportedActions & static_cast<std::uint32_t>(Action)) != 0;
		}
	};

	struct FAccessibilitySnapshot
	{
		std::uint64_t WindowId = 0;
		std::uint64_t SnapshotGeneration = 0;
		std::uint64_t FocusedWidgetId = 0;
		std::uint64_t ActiveModalRootId = 0;
		std::uint64_t RootWidgetId = 0;
		std::vector<FAccessibilityNode> Nodes;

		const FAccessibilityNode* FindNode(std::uint64_t WidgetId) const noexcept;
		const FAccessibilityNode* FindByKey(std::string_view Key) const noexcept;
	};

	const char* AccessibilityRoleName(EAccessibilityRole Role) noexcept;
} // namespace VeroScript::Gui
