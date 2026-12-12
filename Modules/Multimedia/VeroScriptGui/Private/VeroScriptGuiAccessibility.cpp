// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiAccessibility.h"
#include "VeroScriptGuiContext.h"
#include <algorithm>
#include <atomic>
#include <unordered_map>
#include <unordered_set>

namespace VeroScript::Gui
{
	namespace
	{
		bool HasClass(const std::vector<std::string>& Classes, std::string_view Name)
		{
			return std::find(Classes.begin(), Classes.end(), Name) != Classes.end();
		}

		bool ReadWidgetProperty(const std::shared_ptr<FWidget>& Widget, EProperty Property, FPropertyValue& Out)
		{
			if (!Widget || Widget->IsDisposed()) return false;
			std::string Ignored;
			return Widget->Get(Property, Out, Ignored);
		}

		EAccessibilityRole ResolveRole(const std::shared_ptr<FWidget>& Widget)
		{
			const auto& Control = Widget->GetControlOptions();
			switch (Control.Kind)
			{
			case EControlKind::Button: return Control.bSelected || Control.bExpandable || Control.bItemIndicator
			                                      ? EAccessibilityRole::ListItem
			                                      : EAccessibilityRole::Button;
			case EControlKind::CheckBox: return EAccessibilityRole::CheckBox;
			case EControlKind::ToggleSwitch: return EAccessibilityRole::Switch;
			case EControlKind::ProgressBar: return EAccessibilityRole::ProgressBar;
			case EControlKind::Slider: return EAccessibilityRole::Slider;
			case EControlKind::ScrollBar: return EAccessibilityRole::ScrollBar;
			case EControlKind::ScrollView: return EAccessibilityRole::ScrollView;
			case EControlKind::TextBox: return EAccessibilityRole::TextBox;
			case EControlKind::TextArea: return EAccessibilityRole::TextArea;
			case EControlKind::PasswordBox: return EAccessibilityRole::PasswordBox;
			case EControlKind::NumberBox: return EAccessibilityRole::NumberBox;
			case EControlKind::RadioButton: return EAccessibilityRole::RadioButton;
			case EControlKind::RadioGroup: return EAccessibilityRole::RadioGroup;
			case EControlKind::Popup: return Control.bModal ? EAccessibilityRole::Dialog : EAccessibilityRole::Popup;
			case EControlKind::ToolTip: return EAccessibilityRole::ToolTip;
			case EControlKind::Splitter: return EAccessibilityRole::Splitter;
			case EControlKind::Grid:
			case EControlKind::Wrap:
			case EControlKind::None:
			default:
				break;
			}
			const auto& Classes = Widget->GetClasses();
			if (HasClass(Classes, "gui-list-view")) return EAccessibilityRole::List;
			if (HasClass(Classes, "gui-table-view")) return EAccessibilityRole::Table;
			if (HasClass(Classes, "gui-tree-view")) return EAccessibilityRole::Tree;
			if (HasClass(Classes, "gui-tab-view")) return EAccessibilityRole::TabList;
			if (HasClass(Classes, "gui-tab-item") || HasClass(Classes, "gui-dock-panel")) return EAccessibilityRole::Tab;
			FPropertyValue TextVal;
			if (ReadWidgetProperty(Widget, EProperty::Text, TextVal) && std::holds_alternative<std::string>(TextVal) &&
			    !std::get<std::string>(TextVal).empty() && Widget->GetChildCount() == 0)
			{
				return EAccessibilityRole::Text;
			}
			FPropertyValue ImageVal;
			if (ReadWidgetProperty(Widget, EProperty::Image, ImageVal) && std::holds_alternative<std::string>(ImageVal) &&
			    !std::get<std::string>(ImageVal).empty() && Widget->GetChildCount() == 0)
			{
				return EAccessibilityRole::Image;
			}
			return EAccessibilityRole::Group;
		}

		bool IsDescendantOrSelf(const std::shared_ptr<FWidget>& Node, const std::shared_ptr<FWidget>& Ancestor)
		{
			auto Current = Node;
			while (Current)
			{
				if (Current == Ancestor) return true;
				Current = Current->GetParent();
			}
			return false;
		}
	} // namespace

	const FAccessibilityNode* FAccessibilitySnapshot::FindNode(std::uint64_t WidgetId) const noexcept
	{
		for (const auto& Node : Nodes)
		{
			if (Node.WidgetId == WidgetId)
			{
				return &Node;
			}
		}
		return nullptr;
	}

	const FAccessibilityNode* FAccessibilitySnapshot::FindByKey(std::string_view Key) const noexcept
	{
		if (Key.empty()) return nullptr;
		for (const auto& Node : Nodes)
		{
			if (Node.LogicalKey == Key)
			{
				return &Node;
			}
		}
		return nullptr;
	}

	const char* AccessibilityRoleName(EAccessibilityRole Role) noexcept
	{
		switch (Role)
		{
		case EAccessibilityRole::Window: return "window";
		case EAccessibilityRole::Group: return "group";
		case EAccessibilityRole::Text: return "text";
		case EAccessibilityRole::Image: return "image";
		case EAccessibilityRole::Button: return "button";
		case EAccessibilityRole::CheckBox: return "checkbox";
		case EAccessibilityRole::Switch: return "switch";
		case EAccessibilityRole::RadioButton: return "radio-button";
		case EAccessibilityRole::RadioGroup: return "radio-group";
		case EAccessibilityRole::ProgressBar: return "progress-bar";
		case EAccessibilityRole::Slider: return "slider";
		case EAccessibilityRole::ScrollBar: return "scroll-bar";
		case EAccessibilityRole::ScrollView: return "scroll-view";
		case EAccessibilityRole::TextBox: return "text-box";
		case EAccessibilityRole::TextArea: return "text-area";
		case EAccessibilityRole::PasswordBox: return "password-box";
		case EAccessibilityRole::NumberBox: return "number-box";
		case EAccessibilityRole::Popup: return "popup";
		case EAccessibilityRole::Dialog: return "dialog";
		case EAccessibilityRole::ToolTip: return "tooltip";
		case EAccessibilityRole::Splitter: return "splitter";
		case EAccessibilityRole::List: return "list";
		case EAccessibilityRole::ListItem: return "list-item";
		case EAccessibilityRole::Tab: return "tab";
		case EAccessibilityRole::TabList: return "tab-list";
		case EAccessibilityRole::Table: return "table";
		case EAccessibilityRole::Tree: return "tree";
		case EAccessibilityRole::Custom:
		default: return "custom";
		}
	}

	bool FContext::CaptureAccessibilitySnapshot(FAccessibilitySnapshot& OutSnapshot, std::string& Error) const
	{
		OutSnapshot = {};
		if (!Check(Error))
		{
			return false;
		}
		static std::atomic<std::uint64_t> NextGeneration{1};
		OutSnapshot.WindowId = WindowId;
		OutSnapshot.SnapshotGeneration = NextGeneration.fetch_add(1, std::memory_order_relaxed);
		if (!Root)
		{
			Error.clear();
			return true;
		}
		std::vector<std::shared_ptr<FWidget>> AllNodes;
		if (!Gather(AllNodes, Error))
		{
			return false;
		}
		const auto ModalRoot = GetModalRoot();
		const auto FocusedWidget = Focus.lock();
		OutSnapshot.ActiveModalRootId = ModalRoot ? ModalRoot->GetIdentity() : 0;

		// Build label-for lookup so controls inherit their associated label text as accessible Name.
		std::unordered_map<std::uint64_t, std::string> LabelNames;
		for (const auto& Widget : AllNodes)
		{
			if (!Widget || Widget->IsDisposed()) continue;
			auto Target = Widget->GetLabelTarget();
			if (!Target && !Widget->GetControlOptions().LabelFor.empty())
			{
				std::string Unused;
				Target = Widget->FindInScope(Widget->GetControlOptions().LabelFor, Widget->GetDeclarationScope(), Unused);
			}
			if (Target && !Target->IsDisposed())
			{
				FPropertyValue TextVal;
				if (ReadWidgetProperty(Widget, EProperty::Text, TextVal) &&
				    std::holds_alternative<std::string>(TextVal) && !std::get<std::string>(TextVal).empty())
				{
					LabelNames[Target->GetIdentity()] = std::get<std::string>(TextVal);
				}
			}
		}

		// Filter nodes by modal isolation and visibility (collapsed/closed popups excluded).
		std::unordered_set<std::uint64_t> IncludedIds;
		std::vector<std::shared_ptr<FWidget>> Included;
		Included.reserve(AllNodes.size());
		for (const auto& Widget : AllNodes)
		{
			if (!Widget || Widget->IsDisposed()) continue;
			if (ModalRoot && !IsDescendantOrSelf(Widget, ModalRoot))
			{
				continue;
			}
			if (!Widget->IsContentVisible())
			{
				continue;
			}
			FPropertyValue VisVal;
			if (ReadWidgetProperty(Widget, EProperty::Visibility, VisVal) &&
			    std::holds_alternative<EVisibility>(VisVal) &&
			    std::get<EVisibility>(VisVal) == EVisibility::Collapsed)
			{
				continue;
			}
			const auto& Control = Widget->GetControlOptions();
			if (IsFloatingControl(Control.Kind) && !Control.bOpen)
			{
				continue;
			}
			IncludedIds.insert(Widget->GetIdentity());
			Included.push_back(Widget);
		}

		OutSnapshot.RootWidgetId = ModalRoot ? ModalRoot->GetIdentity() : Root->GetIdentity();
		if (FocusedWidget && IncludedIds.count(FocusedWidget->GetIdentity()))
		{
			OutSnapshot.FocusedWidgetId = FocusedWidget->GetIdentity();
		}

		OutSnapshot.Nodes.reserve(Included.size());
		std::unordered_map<std::uint64_t, std::size_t> IndexById;
		for (const auto& Widget : Included)
		{
			FAccessibilityNode Node;
			Node.WidgetId = Widget->GetIdentity();
			Node.MountGeneration = Widget->GetMountGeneration();
			const auto& Control = Widget->GetControlOptions();
			Node.LogicalKey = !Widget->GetId().empty() ? Widget->GetId() : Control.ChoiceKey;
			Node.Role = ResolveRole(Widget);
			Node.Description = Widget->ResolveDescription();
			if (const auto Parent = Widget->GetParent(); Parent && IncludedIds.count(Parent->GetIdentity()))
			{
				Node.ParentWidgetId = Parent->GetIdentity();
			}

			FLayoutBox Layout;
			std::string Ignored;
			if (Widget->GetLayout(Layout, Ignored))
			{
				Node.Bounds = Layout.Border;
			}

			const bool bPassword = Control.Kind == EControlKind::PasswordBox;
			const bool bEnabled = IsEffectivelyEnabled(Widget);
			const bool bFocused = FocusedWidget && FocusedWidget == Widget;
			Node.bFocused = bFocused;

			// Name resolution: explicit label > Text property (non-password) > Placeholder > LogicalKey.
			if (const auto LabelIt = LabelNames.find(Node.WidgetId); LabelIt != LabelNames.end())
			{
				Node.Name = LabelIt->second;
			}
			else
			{
				FPropertyValue TextVal;
				if (!bPassword && ReadWidgetProperty(Widget, EProperty::Text, TextVal) &&
				    std::holds_alternative<std::string>(TextVal) && !std::get<std::string>(TextVal).empty())
				{
					Node.Name = std::get<std::string>(TextVal);
				}
				else if (!Control.Placeholder.empty())
				{
					Node.Name = Control.Placeholder;
				}
				else
				{
					Node.Name = Node.LogicalKey;
				}
			}

			// Value resolution: strictly mask PasswordBox values!
			if (bPassword)
			{
				Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Password);
				Node.Value = Control.Text.empty() ? std::string{} : std::string("******");
			}
			else if (Control.Kind == EControlKind::TextBox || Control.Kind == EControlKind::TextArea ||
			         Control.Kind == EControlKind::NumberBox)
			{
				Node.Value = Control.Text;
			}
			else if (Control.Kind == EControlKind::Slider || Control.Kind == EControlKind::ProgressBar)
			{
				Node.Value = FormatControlNumber(Control.Value);
			}

			// State flags.
			FPropertyValue FocusableVal;
			if (ReadWidgetProperty(Widget, EProperty::Focusable, FocusableVal) &&
			    std::holds_alternative<bool>(FocusableVal) && std::get<bool>(FocusableVal))
			{
				Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Focusable);
				Node.SupportedActions |= static_cast<std::uint32_t>(EAccessibilityAction::Focus);
			}
			if (bFocused) Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Focused);
			if (!bEnabled) Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Disabled);
			if (Control.bChecked) Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Checked);
			if (Control.bIndeterminate) Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Indeterminate);
			if (Control.bSelected) Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Selected);
			if (Control.bExpandable)
			{
				Node.StateFlags |= static_cast<std::uint32_t>(
				    Control.bExpanded ? EAccessibilityState::Expanded : EAccessibilityState::Collapsed);
				Node.SupportedActions |= static_cast<std::uint32_t>(
				    Control.bExpanded ? EAccessibilityAction::Collapse : EAccessibilityAction::Expand);
			}
			if (Control.bReadOnly) Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::ReadOnly);
			if (Control.bModal) Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Modal);
			FPropertyValue VisVal;
			if (ReadWidgetProperty(Widget, EProperty::Visibility, VisVal) &&
			    std::holds_alternative<EVisibility>(VisVal) && std::get<EVisibility>(VisVal) == EVisibility::Hidden)
			{
				Node.StateFlags |= static_cast<std::uint32_t>(EAccessibilityState::Hidden);
			}

			// Supported actions.
			if (bEnabled)
			{
				if (Control.Kind == EControlKind::Button || Control.Kind == EControlKind::RadioButton)
				{
					Node.SupportedActions |= static_cast<std::uint32_t>(EAccessibilityAction::Invoke);
				}
				if (Control.Kind == EControlKind::CheckBox || Control.Kind == EControlKind::ToggleSwitch)
				{
					Node.SupportedActions |= static_cast<std::uint32_t>(EAccessibilityAction::Toggle);
				}
				if ((IsTextControl(Control.Kind) || Control.Kind == EControlKind::Slider) && !Control.bReadOnly)
				{
					Node.SupportedActions |= static_cast<std::uint32_t>(EAccessibilityAction::SetValue);
				}
			}

			const std::size_t Idx = OutSnapshot.Nodes.size();
			IndexById.emplace(Node.WidgetId, Idx);
			OutSnapshot.Nodes.push_back(std::move(Node));
		}

		// Populate parent -> child links.
		for (const auto& Node : OutSnapshot.Nodes)
		{
			if (Node.ParentWidgetId != 0)
			{
				if (const auto Found = IndexById.find(Node.ParentWidgetId); Found != IndexById.end())
				{
					OutSnapshot.Nodes[Found->second].ChildWidgetIds.push_back(Node.WidgetId);
				}
			}
		}

		Error.clear();
		return true;
	}

	bool FContext::PerformAccessibilityAction(std::uint64_t WidgetId, std::uint64_t ExpectedMountGeneration,
	    EAccessibilityAction Action, const std::string& TextValue, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error))
		{
			return false;
		}
		if (bUpdating || bDispatching || FWidget::IsInLifecycle())
		{
			Error = "gui.reentrant_operation";
			return false;
		}
		std::vector<std::shared_ptr<FWidget>> AllNodes;
		if (!Gather(AllNodes, Error))
		{
			return false;
		}
		std::shared_ptr<FWidget> Target;
		for (const auto& Node : AllNodes)
		{
			if (Node && Node->GetIdentity() == WidgetId)
			{
				Target = Node;
				break;
			}
		}
		if (!Target || Target->IsDisposed() || !Target->IsMounted())
		{
			Error = "gui.accessibility_target_not_found";
			return false;
		}
		if (ExpectedMountGeneration != 0 && Target->GetMountGeneration() != ExpectedMountGeneration)
		{
			Error = "gui.accessibility_stale_target";
			return false;
		}
		if (const auto ModalRoot = GetModalRoot(); ModalRoot && !IsDescendantOrSelf(Target, ModalRoot))
		{
			Error = "gui.accessibility_blocked_by_modal";
			return false;
		}
		if (!IsEffectivelyEnabled(Target))
		{
			Error = "gui.accessibility_target_disabled";
			return false;
		}
		switch (Action)
		{
		case EAccessibilityAction::Focus:
			return SetFocus(Target, Error);
		case EAccessibilityAction::Invoke:
		case EAccessibilityAction::Toggle:
			return Target->Activate(Error);
		case EAccessibilityAction::SetValue:
		{
			auto Options = Target->GetControlOptions();
			if (Options.bReadOnly)
			{
				Error = "gui.accessibility_readonly";
				return false;
			}
			if (IsTextControl(Options.Kind))
			{
				Options.Text = TextValue;
				if (!Target->SetControlOptions(Options, Error))
				{
					return false;
				}
				FControlChange Change;
				Change.Action = EControlAction::TextChanged;
				Change.Text = TextValue;
				return NotifyControl(Target, std::move(Change), Error);
			}
			if (Options.Kind == EControlKind::Slider)
			{
				double Parsed = 0.0;
				if (!ParseControlNumber(TextValue, Parsed))
				{
					Error = "gui.accessibility_invalid_value";
					return false;
				}
				Options.Value = NormalizeControlValue(Options, Parsed);
				if (!Target->SetControlOptions(Options, Error))
				{
					return false;
				}
				FControlChange Change;
				Change.Action = EControlAction::ValueChanged;
				Change.Value = Options.Value;
				return NotifyControl(Target, std::move(Change), Error);
			}
			Error = "gui.accessibility_action_unsupported";
			return false;
		}
		default:
			Error = "gui.accessibility_action_unsupported";
			return false;
		}
	}
} // namespace VeroScript::Gui
