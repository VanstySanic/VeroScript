// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiContext.h"
#include "VeroScriptGuiScriptInternal.h"
#include <string_view>
#include <unordered_set>

namespace VeroScript::Gui::ScriptBindings
{
	bool RegisterControlBindings(IBindingTarget &Registry, const std::shared_ptr<FBridge> &Bridge,
	    std::string &Error)
	{
		const auto Void = FNativeTypeDesc::Scalar(ENativeType::Void);
		const auto Int = FNativeTypeDesc::Scalar(ENativeType::Int);
		const auto Double = FNativeTypeDesc::Scalar(ENativeType::Double);
		const auto Bool = FNativeTypeDesc::Scalar(ENativeType::Bool);
		const auto String = FNativeTypeDesc::Scalar(ENativeType::String);
		if (!Member(Registry, Bridge->Types[0], "CompareText", EHostMemberKind::StaticMethod, Int, {String, String},
		        [](const auto &Call, auto &Out, auto &)
		{
			const int Order = std::get<std::string>(Call.Args[0]).compare(std::get<std::string>(Call.Args[1]));
			Out = std::int32_t(Order < 0 ? -1 : Order > 0 ? 1
			                                              : 0);
			return true;
		}, Error, true) ||
		    !Member(Registry, Bridge->Types[0], "ContainsTextIgnoreCase", EHostMemberKind::StaticMethod, Bool,
		        {String, String},
		        [](const auto &Call, auto &Out, auto &)
		{
			const auto &Haystack = std::get<std::string>(Call.Args[0]);
			const auto &Needle = std::get<std::string>(Call.Args[1]);
			if (Needle.empty())
			{
				Out = true;
				return true;
			}
			auto Lower = [](unsigned char C) -> unsigned char
			{
				return (C >= 'A' && C <= 'Z') ? static_cast<unsigned char>(C + ('a' - 'A')) : C;
			};
			const auto It = std::search(Haystack.begin(), Haystack.end(), Needle.begin(), Needle.end(),
			    [&](char A, char B)
			{
				return Lower(static_cast<unsigned char>(A)) == Lower(static_cast<unsigned char>(B));
			});
			Out = (It != Haystack.end());
			return true;
		}, Error, true) ||
		    !Member(Registry, Bridge->Types[0], "CharAt", EHostMemberKind::StaticMethod, String,
		        {String, FNativeTypeDesc::Scalar(ENativeType::Int64)},
		        [](const auto &Call, auto &Out, auto &)
		{
			const auto &Text = std::get<std::string>(Call.Args[0]);
			const auto Index = std::get<std::int64_t>(Call.Args[1]);
			if (Index < 0 || static_cast<std::size_t>(Index) >= Text.size())
			{
				Out = std::string();
			}
			else
			{
				Out = std::string(1, Text[static_cast<std::size_t>(Index)]);
			}
			return true;
		}, Error, true))
		{
			return false;
		}
		if (!Member(Registry, Bridge->Types[0], "GetControlKind", EHostMemberKind::Method, Int, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = static_cast<std::int32_t>(Widget->GetControlOptions().Kind);
			return true;
		}, Error))
		{
			return false;
		}
		if (!Member(Registry, Bridge->Types[0], "ConfigureItem", EHostMemberKind::Method, Void,
		        {Bool, Bool, Bool, FNativeTypeDesc::Host(TypeNames[3]), Bool},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			Options.bSelected = std::get<bool>(Call.Args[1]);
			Options.bExpandable = std::get<bool>(Call.Args[2]);
			Options.bExpanded = std::get<bool>(Call.Args[3]);
			Options.SelectionColor = Payload<Graphics::FColor>(Call.Args[4]);
			Options.bItemIndicator = std::get<bool>(Call.Args[5]);
			return Widget->SetControlOptions(std::move(Options), Failure);
		}, Error) ||
		    !Member(Registry, Bridge->Types[0], "ConfigurePopup", EHostMemberKind::Method, Void,
		        {Bool, Bool, Bool, String},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			Options.bModal = std::get<bool>(Call.Args[1]);
			Options.bDismissOnEscape = std::get<bool>(Call.Args[2]);
			Options.bMatchAnchorWidth = std::get<bool>(Call.Args[3]);
			const auto &Placement = std::get<std::string>(Call.Args[4]);
			if (Placement == "below" || Placement == "Below")
			{
				Options.Placement = FControlOptions::EPlacement::Below;
			}
			else if (Placement == "right" || Placement == "Right")
			{
				Options.Placement = FControlOptions::EPlacement::Right;
			}
			else if (Placement == "center" || Placement == "Center")
			{
				Options.Placement = FControlOptions::EPlacement::Center;
			}
			else
			{
				Failure = "gui.invalid_control_options";
				return false;
			}
			return Widget->SetControlOptions(std::move(Options), Failure);
		}, Error) ||
		    !Member(Registry, Bridge->Types[0], "SetFloatingOpen", EHostMemberKind::Method, Void, {Bool},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			return Widget->SetFloatingOpen(std::get<bool>(Call.Args[1]), Failure);
		}, Error))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[0], "InitializeControl", EHostMemberKind::Method, Void, {Int},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			const auto Kind = std::get<std::int32_t>(Call.Args[1]);
			if (!Widget || Kind < 0 || Kind > static_cast<int>(EControlKind::ToolTip))
			{
				Failure = "gui.invalid_control_kind";
				return false;
			}
			FControlOptions Options;
			Options.Kind = static_cast<EControlKind>(Kind);
			if (!Widget->SetControlOptions(Options, Failure))
			{
				return false;
			}
			const auto Set = [&](EProperty P, FPropertyValue V)
			{
				return Widget->SetStyle(P, std::move(V), Failure);
			};
			const bool bInteractive =
			    Options.Kind != EControlKind::None && Options.Kind != EControlKind::ProgressBar &&
			    Options.Kind != EControlKind::Grid && Options.Kind != EControlKind::Wrap &&
			    Options.Kind != EControlKind::RadioGroup && !IsFloatingControl(Options.Kind);
			if (!Widget->Set(EProperty::Focusable, bInteractive, Failure))
			{
				return false;
			}
			if (Options.Kind == EControlKind::Button || IsTextControl(Options.Kind))
			{
				if (!Set(EProperty::Padding, FInsets{6, 8, 6, 8}) ||
				    !Set(EProperty::Background, Graphics::FColor{.06f, .07f, .09f, 1}))
				{
					return false;
				}
			}
			if (Options.Kind == EControlKind::CheckBox || Options.Kind == EControlKind::ToggleSwitch ||
			    Options.Kind == EControlKind::RadioButton)
			{
				if (!Set(EProperty::Padding, FInsets{4, 4, 4, 4}) ||
				    !Set(EProperty::Height, FLength{ELengthUnit::Pixel, 28}))
				{
					return false;
				}
			}
			if (Options.Kind == EControlKind::ProgressBar || Options.Kind == EControlKind::Slider ||
			    Options.Kind == EControlKind::ScrollBar)
			{
				if (!Set(EProperty::Height, FLength{ELengthUnit::Pixel, 16}) ||
				    !Set(EProperty::Background, Graphics::FColor{.04f, .05f, .06f, 1}))
				{
					return false;
				}
			}
			if (Options.Kind == EControlKind::ScrollView || IsTextControl(Options.Kind))
			{
				if (!Set(EProperty::ClipContent, true) ||
				    !Set(EProperty::Height,
				        FLength{ELengthUnit::Pixel, Options.Kind == EControlKind::TextArea || Options.Kind == EControlKind::ScrollView ? 120.0 : 36.0}))
				{
					return false;
				}
			}
			if (Options.Kind == EControlKind::Wrap && !Set(EProperty::Layout, ELayout::Horizontal))
			{
				return false;
			}
			if (Options.Kind == EControlKind::ToolTip &&
			    !Widget->Set(EProperty::HitTest, EHitTestMode::None, Failure))
			{
				return false;
			}
			if (Options.Kind == EControlKind::Splitter &&
			    !Set(EProperty::Height, FLength{ELengthUnit::Pixel, 120}))
			{
				return false;
			}
			return true;
		},
		        Error))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[0], "InitializeLayout", EHostMemberKind::Method, Void, {Int},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			const auto Preset = std::get<std::int32_t>(Call.Args[1]);
			if (!Widget || Preset < 0 || Preset > 3)
			{
				Failure = "gui.invalid_layout_preset";
				return false;
			}
			if (Preset == 3)
			{
				return Widget->SetStyle(EProperty::BorderWidth, 1.0, Failure);
			}
			if (Preset == 0)
			{
				return Widget->SetStyle(EProperty::Layout, ELayout::Overlay, Failure);
			}
			return Widget->SetStyle(EProperty::Height, FLength{ELengthUnit::Pixel, Preset == 1 ? 8.0 : 1.0},
			           Failure) &&
			    Widget->Set(EProperty::HitTest, EHitTestMode::None, Failure) &&
			    (Preset != 2 ||
			        Widget->SetStyle(EProperty::Background, Graphics::FColor{.15f, .15f, .15f, 1}, Failure));
		},
		        Error))
		{
			return false;
		}
		for (const auto *Name : {"ConfigureControl", "ConfigureControlAndGetValue"})
		{
			const bool bReturnValue = std::string_view(Name) == "ConfigureControlAndGetValue";
			if (!Member(
			        Registry, Bridge->Types[0], Name, EHostMemberKind::Method, bReturnValue ? Double : Void,
			        {Bool, Double, Double, Double, Double, Bool, Bool, String, String, Double, Double, Double},
			        [bReturnValue](const auto &Call, auto &Out, auto &Failure)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget)
				{
					Failure = "gui.widget_expired";
					return false;
				}
				auto Options = Widget->GetControlOptions();
				Options.bChecked = std::get<bool>(Call.Args[1]);
				Options.Value = std::get<double>(Call.Args[2]);
				Options.Minimum = std::get<double>(Call.Args[3]);
				Options.Maximum = std::get<double>(Call.Args[4]);
				Options.Step = std::get<double>(Call.Args[5]);
				Options.bVertical = std::get<bool>(Call.Args[6]);
				Options.bReadOnly = std::get<bool>(Call.Args[7]);
				Options.Text = std::get<std::string>(Call.Args[8]);
				Options.Placeholder = std::get<std::string>(Call.Args[9]);
				Options.ScrollX = std::get<double>(Call.Args[10]);
				Options.ScrollY = std::get<double>(Call.Args[11]);
				Options.PageSize = std::get<double>(Call.Args[12]);
				if (!Widget->SetControlOptions(std::move(Options), Failure))
				{
					return false;
				}
				if (bReturnValue)
				{
					Out = Widget->GetControlOptions().Value;
				}
				return true;
			},
			        Error))
			{
				return false;
			}
		}
		if (!Member(
		        Registry, Bridge->Types[0], "ConfigureLayout", EHostMemberKind::Method, Void,
		        {FNativeTypeDesc::Scalar(ENativeType::Int64), Double},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto O = Widget->GetControlOptions();
			O.Columns = std::get<std::int64_t>(Call.Args[1]);
			O.DividerSize = std::get<double>(Call.Args[2]);
			return Widget->SetControlOptions(std::move(O), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "ConfigureChoice", EHostMemberKind::Method, Void, {String},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto O = Widget->GetControlOptions();
			O.ChoiceKey = std::get<std::string>(Call.Args[1]);
			return Widget->SetControlOptions(std::move(O), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "ConfigureFloating", EHostMemberKind::Method, Void,
		        {Bool, Bool, Bool, Double, Double, Double},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto O = Widget->GetControlOptions();
			O.bOpen = std::get<bool>(Call.Args[1]);
			O.bDismissOnOutside = std::get<bool>(Call.Args[2]);
			O.bAutoOpen = std::get<bool>(Call.Args[3]);
			O.OffsetX = std::get<double>(Call.Args[4]);
			O.OffsetY = std::get<double>(Call.Args[5]);
			O.Delay = std::get<double>(Call.Args[6]);
			return Widget->SetControlOptions(std::move(O), Failure);
		},
		        Error))
		{
			return false;
		}
		for (const auto *Name : {"GetControlChecked", "GetControlOpen", "GetControlIndeterminate"})
		{
			if (!Member(
			        Registry, Bridge->Types[0], Name, EHostMemberKind::Method, Bool, {},
			        [Name = std::string(Name)](const auto &Call, auto &Out, auto &Failure)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget || Widget->IsDisposed())
				{
					Failure = "gui.widget_expired";
					return false;
				}
				const auto &Options = Widget->GetControlOptions();
				Out = Name == "GetControlChecked" ? Options.bChecked
				    : Name == "GetControlOpen"    ? Options.bOpen
				                                  : Options.bIndeterminate;
				return true;
			},
			        Error, true))
			{
				return false;
			}
		}
		if (!Member(
		        Registry, Bridge->Types[0], "SetControlTriState", EHostMemberKind::Method, Void, {Bool, Bool},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			Options.bThreeState = std::get<bool>(Call.Args[1]);
			Options.bIndeterminate = std::get<bool>(Call.Args[2]);
			return Widget->SetControlOptions(std::move(Options), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "SetToolTipOpenOnFocus", EHostMemberKind::Method, Void, {Bool},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			Options.bOpenOnFocus = std::get<bool>(Call.Args[1]);
			return Widget->SetControlOptions(std::move(Options), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetToolTipOpenOnFocus", EHostMemberKind::Method, Bool, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->GetControlOptions().bOpenOnFocus;
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "SetDescription", EHostMemberKind::Method, Void, {String},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			return Widget->SetDescription(std::get<std::string>(Call.Args[1]), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetDescription", EHostMemberKind::Method, String, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->GetDescription();
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "ResolveDescription", EHostMemberKind::Method, String, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->ResolveDescription();
			return true;
		},
		        Error, true))
		{
			return false;
		}
		for (const auto *Name : {"Activate", "FocusControl"})
		{
			if (!Member(
			        Registry, Bridge->Types[0], Name, EHostMemberKind::Method, Void, {},
			        [Bridge, Name = std::string(Name)](const auto &Call, auto &, auto &Failure)
			{
				FInvokerScope Guard(*Bridge, Call.ScriptInvoker);
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget)
				{
					Failure = "gui.widget_expired";
					return false;
				}
				return Name == "Activate" ? Widget->Activate(Failure) : Widget->FocusControl(Failure);
			},
			        Error))
			{
				return false;
			}
		}
		if (!Member(
		        Registry, Bridge->Types[0], "GetControlValue", EHostMemberKind::Method, Double, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->GetControlOptions().Value;
			return true;
		},
		        Error, true))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[0], "GetControlText", EHostMemberKind::Method, String, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->GetControlOptions().Text;
			return true;
		},
		        Error, true))
		{
			return false;
		}
		const auto Int64 = FNativeTypeDesc::Scalar(ENativeType::Int64);
		const auto NativeWidget = FNativeTypeDesc::Host(TypeNames[0]);
		if (!Member(
		        Registry, Bridge->Types[0], "SetTabIndex", EHostMemberKind::Method, Void, {Bool, Int},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			if (std::get<bool>(Call.Args[1]))
			{
				Options.TabIndex = std::get<std::int32_t>(Call.Args[2]);
			}
			else
			{
				Options.TabIndex.reset();
			}
			return Widget->SetControlOptions(std::move(Options), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "HasTabIndex", EHostMemberKind::Method, Bool, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->GetControlOptions().TabIndex.has_value();
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetTabIndex", EHostMemberKind::Method, Int, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->GetControlOptions().TabIndex.value_or(0);
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "SetLabelFor", EHostMemberKind::Method, Void, {String},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			Options.LabelFor = std::get<std::string>(Call.Args[1]);
			return Widget->SetControlOptions(std::move(Options), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetLabelFor", EHostMemberKind::Method, String, {},
		        [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Out = Widget->GetControlOptions().LabelFor;
			return true;
		},
		        Error, true))
		{
			return false;
		}
		for (const auto *RefName : {"LabelTarget", "InitialFocus", "DefaultAction", "CancelAction", "ContextMenu"})
		{
			const std::string Name(RefName);
			if (!Member(
			        Registry, Bridge->Types[0], "Set" + Name, EHostMemberKind::Method, Void, {NativeWidget},
			        [Name](const auto &Call, auto &, auto &Failure)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget)
				{
					Failure = "gui.widget_expired";
					return false;
				}
				const auto &Handle = std::get<FHostObjectHandle>(Call.Args[1]);
				auto Target = Handle ? Payload<FWidgetView>(Call.Args[1]).lock() : nullptr;
				if (Name == "LabelTarget") return Widget->SetLabelTarget(std::move(Target), Failure);
				if (Name == "InitialFocus") return Widget->SetInitialFocus(std::move(Target), Failure);
				if (Name == "DefaultAction") return Widget->SetDefaultAction(std::move(Target), Failure);
				if (Name == "CancelAction") return Widget->SetCancelAction(std::move(Target), Failure);
				return Widget->SetContextMenu(std::move(Target), Failure);
			},
			        Error) ||
			    !Member(
			        Registry, Bridge->Types[0], "Get" + Name, EHostMemberKind::Method, NativeWidget, {},
			        [Bridge, Name](const auto &Call, auto &Out, auto &Failure)
			{
				const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
				if (!Widget || Widget->IsDisposed())
				{
					Failure = "gui.widget_expired";
					return false;
				}
				std::shared_ptr<FWidget> Target;
				if (Name == "LabelTarget") Target = Widget->GetLabelTarget();
				else if (Name == "InitialFocus") Target = Widget->GetInitialFocus();
				else if (Name == "DefaultAction") Target = Widget->GetDefaultAction();
				else if (Name == "CancelAction") Target = Widget->GetCancelAction();
				else Target = Widget->GetContextMenu();
				Out = Target ? Make(Bridge, 0, std::weak_ptr<FWidget>(Target)) : FValue(FHostObjectHandle{});
				return true;
			},
			        Error, true))
			{
				return false;
			}
		}
		const auto StringArray = FNativeTypeDesc::ArrayOf("string");
		const auto ReadStrings = [](const FValue &Value)
		{
			std::vector<std::string> Result;
			const auto &Array = std::get<FDynamicArrayHandle>(Value);
			if (Array)
			{
				Result.reserve(Array->Elements.size());
				for (const auto &Element : Array->Elements)
				{
					Result.push_back(std::get<std::string>(Element));
				}
			}
			return Result;
		};
		if (!Member(
		        Registry, Bridge->Types[0], "SetSelectionMode", EHostMemberKind::Method, Void, {Int},
		        [Bridge](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Mode = std::get<std::int32_t>(Call.Args[1]);
			if (Mode < 0 || Mode > static_cast<int>(ESelectionMode::Multiple))
			{
				Failure = "gui.invalid_selection_mode";
				return false;
			}
			Bridge->Runtime().MultiSelections[Widget->GetIdentity()].SetMode(static_cast<ESelectionMode>(Mode));
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetSelectionMode", EHostMemberKind::Method, Int, {},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Found = Bridge->Runtime().MultiSelections.find(Widget->GetIdentity());
			Out = Found == Bridge->Runtime().MultiSelections.end()
			    ? static_cast<std::int32_t>(ESelectionMode::Single)
			    : static_cast<std::int32_t>(Found->second.GetMode());
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "CommitSelection", EHostMemberKind::Method, Void,
		        {StringArray, String, String},
		        [Bridge, ReadStrings](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			Bridge->Runtime().MultiSelections[Widget->GetIdentity()].Commit(ReadStrings(Call.Args[1]),
			    std::get<std::string>(Call.Args[2]), std::get<std::string>(Call.Args[3]));
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetSelectedKeyCount", EHostMemberKind::Method, Int64, {},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Found = Bridge->Runtime().MultiSelections.find(Widget->GetIdentity());
			Out = Found == Bridge->Runtime().MultiSelections.end()
			    ? std::int64_t(0)
			    : static_cast<std::int64_t>(Found->second.GetSelectedKeys().size());
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetSelectedKeyAt", EHostMemberKind::Method, String, {Int64},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Found = Bridge->Runtime().MultiSelections.find(Widget->GetIdentity());
			const auto Index = std::get<std::int64_t>(Call.Args[1]);
			if (Found == Bridge->Runtime().MultiSelections.end() || Index < 0 ||
			    static_cast<std::size_t>(Index) >= Found->second.GetSelectedKeys().size())
			{
				Failure = "gui.invalid_index";
				return false;
			}
			Out = Found->second.GetSelectedKeys()[static_cast<std::size_t>(Index)];
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetPrimarySelectedKey", EHostMemberKind::Method, String, {},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Found = Bridge->Runtime().MultiSelections.find(Widget->GetIdentity());
			Out = Found == Bridge->Runtime().MultiSelections.end() ? std::string()
			                                                       : Found->second.GetPrimarySelectedKey();
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetFocusedSelectionKey", EHostMemberKind::Method, String, {},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Found = Bridge->Runtime().MultiSelections.find(Widget->GetIdentity());
			Out = Found == Bridge->Runtime().MultiSelections.end() ? std::string() : Found->second.GetFocusedKey();
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetAnchorSelectionKey", EHostMemberKind::Method, String, {},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Found = Bridge->Runtime().MultiSelections.find(Widget->GetIdentity());
			Out = Found == Bridge->Runtime().MultiSelections.end() ? std::string() : Found->second.GetAnchorKey();
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "IsKeySelected", EHostMemberKind::Method, Bool, {String},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Found = Bridge->Runtime().MultiSelections.find(Widget->GetIdentity());
			Out = Found != Bridge->Runtime().MultiSelections.end() &&
			    Found->second.IsSelected(std::get<std::string>(Call.Args[1]));
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "ReconcileSelection", EHostMemberKind::Method, Bool,
		        {StringArray, StringArray},
		        [Bridge, ReadStrings](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			const auto Logical = ReadStrings(Call.Args[1]);
			const auto Blocked = ReadStrings(Call.Args[2]);
			std::unordered_set<std::string> BlockedSet(Blocked.begin(), Blocked.end());
			auto &Runtime = Bridge->Runtime();
			Runtime.LastSelectionCandidate = Runtime.MultiSelections[Widget->GetIdentity()].Reconcile(
			    Logical, [&](const std::string &Key) { return BlockedSet.count(Key) == 0; });
			Out = Runtime.LastSelectionCandidate.bChanged;
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "ComputeSelectionCandidate", EHostMemberKind::Method, Bool,
		        {String, Bool, Bool, StringArray, StringArray},
		        [Bridge, ReadStrings](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget || Widget->IsDisposed())
			{
				Failure = "gui.widget_expired";
				return false;
			}
			FSelectionIntent Intent;
			Intent.TargetKey = std::get<std::string>(Call.Args[1]);
			Intent.bToggle = std::get<bool>(Call.Args[2]);
			Intent.bRange = std::get<bool>(Call.Args[3]);
			const auto Logical = ReadStrings(Call.Args[4]);
			const auto Blocked = ReadStrings(Call.Args[5]);
			std::unordered_set<std::string> BlockedSet(Blocked.begin(), Blocked.end());
			auto &Runtime = Bridge->Runtime();
			Runtime.LastSelectionCandidate = Runtime.MultiSelections[Widget->GetIdentity()].ComputeCandidate(
			    Intent, Logical, [&](const std::string &Key) { return BlockedSet.count(Key) == 0; });
			Out = Runtime.LastSelectionCandidate.bChanged;
			return true;
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetCandidateKeyCount", EHostMemberKind::Method, Int64, {},
		        [Bridge](const auto &, auto &Out, auto &)
		{
			Out = static_cast<std::int64_t>(Bridge->Runtime().LastSelectionCandidate.SelectedKeys.size());
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetCandidateKeyAt", EHostMemberKind::Method, String, {Int64},
		        [Bridge](const auto &Call, auto &Out, auto &Failure)
		{
			const auto &Keys = Bridge->Runtime().LastSelectionCandidate.SelectedKeys;
			const auto Index = std::get<std::int64_t>(Call.Args[1]);
			if (Index < 0 || static_cast<std::size_t>(Index) >= Keys.size())
			{
				Failure = "gui.invalid_index";
				return false;
			}
			Out = Keys[static_cast<std::size_t>(Index)];
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetCandidateFocusedKey", EHostMemberKind::Method, String, {},
		        [Bridge](const auto &, auto &Out, auto &)
		{
			Out = Bridge->Runtime().LastSelectionCandidate.FocusedKey;
			return true;
		},
		        Error, true) ||
		    !Member(
		        Registry, Bridge->Types[0], "GetCandidateAnchorKey", EHostMemberKind::Method, String, {},
		        [Bridge](const auto &, auto &Out, auto &)
		{
			Out = Bridge->Runtime().LastSelectionCandidate.AnchorKey;
			return true;
		},
		        Error, true))
		{
			return false;
		}
		if (!Member(
		        Registry, Bridge->Types[0], "SetTextSelection", EHostMemberKind::Method, Void, {Int64, Int64},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			return Widget->SetTextSelection(std::get<std::int64_t>(Call.Args[1]),
			    std::get<std::int64_t>(Call.Args[2]), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "ConfigureGridTracks", EHostMemberKind::Method, Void,
		        {String, String, String},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			const auto &ColSpec = std::get<std::string>(Call.Args[1]);
			const auto &RowSpec = std::get<std::string>(Call.Args[2]);
			const auto &BpSpec = std::get<std::string>(Call.Args[3]);
			Options.ColumnTracks.clear();
			Options.RowTracks.clear();
			Options.ResponsiveBreakpoints.clear();
			if (!ColSpec.empty() && !ParseGridTracks(ColSpec, Options.ColumnTracks, Failure))
			{
				return false;
			}
			if (!RowSpec.empty() && !ParseGridTracks(RowSpec, Options.RowTracks, Failure))
			{
				return false;
			}
			if (!BpSpec.empty() && !ParseGridBreakpoints(BpSpec, Options.ResponsiveBreakpoints, Failure))
			{
				return false;
			}
			return Widget->SetControlOptions(std::move(Options), Failure);
		},
		        Error) ||
		    !Member(
		        Registry, Bridge->Types[0], "SetGridSpan", EHostMemberKind::Method, Void, {Int64, Int64},
		        [](const auto &Call, auto &, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			if (!Widget)
			{
				Failure = "gui.widget_expired";
				return false;
			}
			auto Options = Widget->GetControlOptions();
			Options.ColumnSpan = std::get<std::int64_t>(Call.Args[1]);
			Options.RowSpan = std::get<std::int64_t>(Call.Args[2]);
			return Widget->SetControlOptions(std::move(Options), Failure);
		},
		        Error))
		{
			return false;
		}
		return Member(
		    Registry, Bridge->Types[0], "GetScrollGeometry", EHostMemberKind::Method, Double, {Int},
		    [](const auto &Call, auto &Out, auto &Failure)
		{
			const auto Widget = static_cast<const FWidgetView *>(Call.HostThis)->lock();
			FLayoutBox Box;
			if (!Widget || !Widget->GetLayout(Box, Failure))
			{
				if (Failure.empty())
				{
					Failure = "gui.widget_expired";
				}
				return false;
			}
			const auto Index = std::get<std::int32_t>(Call.Args[1]);
			if (Index < 0 || Index > 3)
			{
				Failure = "gui.invalid_geometry_member";
				return false;
			}
			Out = Index == 0 ? Box.ScrollX
			    : Index == 1 ? Box.ScrollY
			    : Index == 2 ? Box.ScrollWidth
			                 : Box.ScrollHeight;
			return true;
		},
		    Error, true);
	}
} // namespace VeroScript::Gui::ScriptBindings
