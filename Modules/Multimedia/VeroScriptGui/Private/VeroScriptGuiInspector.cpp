// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiInspector.h"
#include "VeroScriptGuiContext.h"
#include <sstream>
#include <unordered_map>

namespace VeroScript::Gui
{
	namespace
	{
		const char* ControlKindName(EControlKind Kind) noexcept
		{
			switch (Kind)
			{
			case EControlKind::None: return "widget";
			case EControlKind::Button: return "button";
			case EControlKind::CheckBox: return "checkbox";
			case EControlKind::ToggleSwitch: return "toggle-switch";
			case EControlKind::ProgressBar: return "progress-bar";
			case EControlKind::Slider: return "slider";
			case EControlKind::ScrollBar: return "scroll-bar";
			case EControlKind::ScrollView: return "scroll-view";
			case EControlKind::TextBox: return "text-box";
			case EControlKind::TextArea: return "text-area";
			case EControlKind::Grid: return "grid";
			case EControlKind::Wrap: return "wrap";
			case EControlKind::Splitter: return "splitter";
			case EControlKind::RadioButton: return "radio-button";
			case EControlKind::RadioGroup: return "radio-group";
			case EControlKind::NumberBox: return "number-box";
			case EControlKind::PasswordBox: return "password-box";
			case EControlKind::Popup: return "popup";
			case EControlKind::ToolTip: return "tooltip";
			default: return "widget";
			}
		}

		std::string FormatPropertyValue(const FPropertyValue& Value, bool bMaskText)
		{
			if (const auto* S = std::get_if<std::string>(&Value))
			{
				return bMaskText && !S->empty() ? "******" : *S;
			}
			if (const auto* B = std::get_if<bool>(&Value))
			{
				return *B ? "true" : "false";
			}
			if (const auto* D = std::get_if<double>(&Value))
			{
				std::ostringstream Os;
				Os << *D;
				return Os.str();
			}
			if (const auto* L = std::get_if<FLength>(&Value))
			{
				if (L->Unit == ELengthUnit::Auto) return "auto";
				std::ostringstream Os;
				Os << L->Value << (L->Unit == ELengthUnit::Percent ? "%" : "px");
				return Os.str();
			}
			if (const auto* I = std::get_if<FInsets>(&Value))
			{
				std::ostringstream Os;
				Os << I->Top << "," << I->Right << "," << I->Bottom << "," << I->Left;
				return Os.str();
			}
			if (const auto* C = std::get_if<Graphics::FColor>(&Value))
			{
				std::ostringstream Os;
				Os << "rgba(" << C->R << "," << C->G << "," << C->B << "," << C->A << ")";
				return Os.str();
			}
			if (const auto* Lay = std::get_if<ELayout>(&Value))
			{
				return *Lay == ELayout::Horizontal ? "horizontal" : (*Lay == ELayout::Vertical ? "vertical" : "flow");
			}
			if (const auto* Vis = std::get_if<EVisibility>(&Value))
			{
				return *Vis == EVisibility::Visible ? "visible" : (*Vis == EVisibility::Hidden ? "hidden" : "collapsed");
			}
			if (const auto* Hit = std::get_if<EHitTestMode>(&Value))
			{
				return std::to_string(static_cast<int>(*Hit));
			}
			if (const auto* Cur = std::get_if<ECursor>(&Value))
			{
				return std::to_string(static_cast<int>(*Cur));
			}
			return {};
		}

		std::string EscapeJson(std::string_view Text)
		{
			std::string Out;
			Out.reserve(Text.size() + 4);
			for (const char C : Text)
			{
				switch (C)
				{
				case '"': Out += "\\\""; break;
				case '\\': Out += "\\\\"; break;
				case '\n': Out += "\\n"; break;
				case '\r': Out += "\\r"; break;
				case '\t': Out += "\\t"; break;
				default: Out.push_back(C); break;
				}
			}
			return Out;
		}
	} // namespace

	const FInspectorNode* FInspectorSnapshot::FindNode(std::uint64_t WidgetId) const noexcept
	{
		for (const auto& Node : Nodes)
		{
			if (Node.WidgetId == WidgetId) return &Node;
		}
		return nullptr;
	}

	const FInspectorNode* FInspectorSnapshot::FindById(std::string_view Id) const noexcept
	{
		if (Id.empty()) return nullptr;
		for (const auto& Node : Nodes)
		{
			if (Node.Id == Id) return &Node;
		}
		return nullptr;
	}

	std::string FInspectorSnapshot::ToJson() const
	{
		std::ostringstream Os;
		Os << "{\"windowId\":" << WindowId
		   << ",\"viewport\":{\"pixelWidth\":" << Viewport.PixelWidth
		   << ",\"pixelHeight\":" << Viewport.PixelHeight
		   << ",\"displayScale\":" << Viewport.DisplayScale << "}"
		   << ",\"focusedWidgetId\":" << FocusedWidgetId
		   << ",\"rootWidgetId\":" << RootWidgetId
		   << ",\"nodes\":[";
		for (std::size_t I = 0; I < Nodes.size(); ++I)
		{
			if (I > 0) Os << ',';
			const auto& N = Nodes[I];
			Os << "{\"widgetId\":" << N.WidgetId
			   << ",\"parentWidgetId\":" << N.ParentWidgetId
			   << ",\"id\":\"" << EscapeJson(N.Id) << "\""
			   << ",\"controlKind\":\"" << EscapeJson(N.ControlKind) << "\""
			   << ",\"focused\":" << (N.bFocused ? "true" : "false")
			   << ",\"visible\":" << (N.bVisible ? "true" : "false")
			   << ",\"sourceLocation\":\"" << EscapeJson(N.SourceLocation) << "\""
			   << ",\"borderBox\":{\"x\":" << N.BorderBox.X << ",\"y\":" << N.BorderBox.Y
			   << ",\"width\":" << N.BorderBox.Width << ",\"height\":" << N.BorderBox.Height << "}"
			   << ",\"contentBox\":{\"x\":" << N.ContentBox.X << ",\"y\":" << N.ContentBox.Y
			   << ",\"width\":" << N.ContentBox.Width << ",\"height\":" << N.ContentBox.Height << "}"
			   << ",\"properties\":[";
			for (std::size_t P = 0; P < N.Properties.size(); ++P)
			{
				if (P > 0) Os << ',';
				const auto& Prop = N.Properties[P];
				Os << "{\"name\":\"" << EscapeJson(Prop.Name)
				   << "\",\"value\":\"" << EscapeJson(Prop.Value)
				   << "\",\"source\":\"" << EscapeJson(Prop.Source) << "\"}";
			}
			Os << "]}";
		}
		Os << "]}";
		return Os.str();
	}

	bool FContext::CaptureInspectorSnapshot(FInspectorSnapshot& OutSnapshot, std::string& Error) const
	{
		OutSnapshot = {};
		if (!Check(Error))
		{
			return false;
		}
		OutSnapshot.WindowId = WindowId;
		OutSnapshot.Viewport = Viewport;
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
		const auto FocusedWidget = Focus.lock();
		OutSnapshot.RootWidgetId = Root->GetIdentity();
		OutSnapshot.FocusedWidgetId = FocusedWidget ? FocusedWidget->GetIdentity() : 0;

		std::unordered_map<std::uint64_t, std::size_t> IndexById;
		OutSnapshot.Nodes.reserve(AllNodes.size());
		for (const auto& Widget : AllNodes)
		{
			if (!Widget || Widget->IsDisposed()) continue;
			FInspectorNode Node;
			Node.WidgetId = Widget->GetIdentity();
			if (const auto Parent = Widget->GetParent())
			{
				Node.ParentWidgetId = Parent->GetIdentity();
			}
			Node.Id = Widget->GetId();
			Node.ControlKind = ControlKindName(Widget->GetControlOptions().Kind);
			Node.Classes = Widget->GetClasses();
			Node.bFocused = FocusedWidget && FocusedWidget == Widget;
			Node.bVisible = Widget->IsContentVisible();
			Node.SourceLocation = Widget->GetSourceLocation();

			FLayoutBox Box;
			std::string Ignored;
			if (Widget->GetLayout(Box, Ignored))
			{
				Node.BorderBox = Box.Border;
				Node.ContentBox = Box.Content;
				Node.ScrollX = Box.ScrollX;
				Node.ScrollY = Box.ScrollY;
				Node.ScrollWidth = Box.ScrollWidth;
				Node.ScrollHeight = Box.ScrollHeight;
			}

			const bool bPassword = Widget->GetControlOptions().Kind == EControlKind::PasswordBox;
			for (std::size_t PropIdx = 0; PropIdx < Widget->Properties.size(); ++PropIdx)
			{
				const auto Prop = static_cast<EProperty>(PropIdx);
				const auto& Cell = Widget->Properties[PropIdx];
				std::string Source;
				const FPropertyValue* Effective = nullptr;
				if (Cell.Presentation)
				{
					Source = "animation";
					Effective = &(*Cell.Presentation);
				}
				else if (Cell.Getter)
				{
					Source = "binding";
					Effective = &Cell.Value;
				}
				else if (Cell.Local)
				{
					Source = "local";
					Effective = &(*Cell.Local);
				}
				else if (Cell.Style)
				{
					Source = "style";
					Effective = &(*Cell.Style);
				}
				else if (Cell.CompiledStyle)
				{
					Source = "compiled-style";
					Effective = &(*Cell.CompiledStyle);
				}
				else
				{
					continue;
				}
				FInspectorPropertyEntry Entry;
				Entry.Property = Prop;
				Entry.Name = GetPropertyDefinition(Prop).Name;
				Entry.Value = FormatPropertyValue(*Effective, bPassword && Prop == EProperty::Text);
				Entry.Source = std::move(Source);
				Node.Properties.push_back(std::move(Entry));
			}

			const std::size_t Idx = OutSnapshot.Nodes.size();
			IndexById.emplace(Node.WidgetId, Idx);
			OutSnapshot.Nodes.push_back(std::move(Node));
		}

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
} // namespace VeroScript::Gui
