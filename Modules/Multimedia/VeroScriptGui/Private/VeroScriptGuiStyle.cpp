// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiStyle.h"
#include "VeroScriptGuiContext.h"
#include "VeroScriptGuiWidget.h"
#include "Compilation/VeroScriptGuiMarkupInternal.h"
#include "VeroScriptFloatParsing.h"
#include <charconv>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace VeroScript::Gui
{
	bool FContext::FindStyleSheetSlot(const std::vector<std::shared_ptr<FWidget>>& Widgets, const std::uint64_t Scope,
	    const std::string_view SourceIdentity, FStyleSheetSlot& Slot, std::string& Error) const
	{
		Slot = {};
		for (const auto& Widget : Widgets)
		{
			if (const auto Found = Widget->StyleSheets.find(Scope); Found != Widget->StyleSheets.end())
			{
				for (auto& Sheet : Found->second)
				{
					if (!Sheet || !Sheet->Data || Sheet->Data->Source.Identity != SourceIdentity)
					{
						continue;
					}
					if (Slot.Attached || Slot.Scoped)
					{
						Error = "gui.invalid_style_scope: ambiguous attached stylesheet";
						return false;
					}
					Slot.Attached = &Sheet;
				}
			}
			if (!Widget->Markup)
			{
				continue;
			}
			for (const auto& Definition : Widget->Markup->Scopes)
			{
				if (Definition->Id != Scope || Definition->Root.lock() != Widget)
				{
					continue;
				}
				for (auto& Sheet : Definition->Styles)
				{
					if (!Sheet || Sheet->Source.Identity != SourceIdentity)
					{
						continue;
					}
					if (Slot.Attached || Slot.Scoped)
					{
						Error = "gui.invalid_style_scope: ambiguous attached stylesheet";
						return false;
					}
					Slot.Scoped = &Sheet;
					Slot.Markup = Widget->Markup.get();
				}
			}
		}
		if (!Slot.Attached && !Slot.Scoped)
		{
			Error = "gui.invalid_style_scope: stylesheet is not attached in this scope";
			return false;
		}
		return true;
	}

	bool FContext::ReplaceStyleSheet(const std::uint64_t Scope, const std::string_view SourceIdentity,
	    std::shared_ptr<const FStyleSheet> Replacement, std::string& Error)
	{
		const auto KeepAlive = weak_from_this().lock();
		if (!Check(Error)) return false;
		if (!Scope || SourceIdentity.empty() || !Replacement || !Replacement->Data ||
		    Replacement->Data->Source.Identity != SourceIdentity)
		{
			Error = "gui.invalid_style_scope: replacement requires the attached scope and source identity";
			return false;
		}
		std::vector<std::shared_ptr<FWidget>> Widgets;
		if (!Gather(Widgets, Error)) return false;
		FStyleSheetSlot Slot;
		if (!FindStyleSheetSlot(Widgets, Scope, SourceIdentity, Slot, Error)) return false;
		const auto ValidateReplacement = [&](auto& TargetSlot, auto Candidate)
		{
			// Candidate sheets are visible only to a fresh style evaluation. A
			// decoder cannot modify the live tree during this synchronous check.
			struct FRestore
			{
				~FRestore()
				{
					Slot.swap(Previous);
				}

				decltype(Candidate)& Slot;
				decltype(Candidate) Previous;
			};
			FRestore Restore{TargetSlot, std::exchange(TargetSlot, std::move(Candidate))};
			return ValidateCandidate([&](std::string& Failure)
			{
				if (Slot.Markup)
				{
					FMarkupRuntime Preview;
					Preview.Nodes = Slot.Markup->Nodes;
					Preview.Scopes = Slot.Markup->Scopes;
					Preview.Theme = Slot.Markup->Theme;
					return Preview.Apply(*this, Round, Failure, true);
				}
				return FMarkupRuntime::BuildScene(Widgets, Theme)->Apply(*this, Round, Failure, true);
			}, Error);
		};
		if (Slot.Attached)
		{
			if (!ValidateReplacement(*Slot.Attached, Replacement)) return false;
			*Slot.Attached = std::move(Replacement);
			SceneStyles.reset();
		}
		else
		{
			if (!ValidateReplacement(*Slot.Scoped, Replacement->Data)) return false;
			*Slot.Scoped = Replacement->Data;
			Slot.Markup->LastContext.reset();
		}
		bDirty = true;
		bReady = false;
		return true;
	}

	bool FWidget::SetStyleType(std::uint64_t Scope, std::string Type, std::string Mark, std::string& Error)
	{
		if (!Check(Error, true, true))
		{
			return false;
		}
		if (!Scope || Type.empty())
		{
			Error = "gui.invalid_style_scope";
			return false;
		}
		for (auto& Membership : StyleMemberships)
		{
			if (Membership.Scope == Scope)
			{
				Membership.Type = std::move(Type);
				Membership.Mark = std::move(Mark);
				MarkDirty();
				return true;
			}
		}
		StyleMemberships.push_back({Scope, std::move(Type), std::move(Mark)});
		MarkDirty();
		return true;
	}

	bool FWidget::AttachStyleSheet(std::uint64_t Scope, std::shared_ptr<const FStyleSheet> Sheet, std::string& Error)
	{
		if (!Check(Error, true, true))
		{
			return false;
		}
		if (!Scope || !Sheet)
		{
			Error = "gui.invalid_style_scope";
			return false;
		}
		StyleSheets[Scope].push_back(std::move(Sheet));
		if (std::none_of(StyleMemberships.begin(), StyleMemberships.end(),
		        [Scope](const auto& Entry)
		{
			return Entry.Scope == Scope;
		}))
		{
			StyleMemberships.push_back({Scope, "Widget", {}});
		}
		MarkDirty();
		return true;
	}

	bool FWidget::RegisterStyleProperty(FStyleProperty Property, std::string& Error)
	{
		if (!Check(Error, true, true))
		{
			return false;
		}
		if (!IsMarkupName(Property.Name) || (!Property.Mark.empty() && !IsMarkupName(Property.Mark)) ||
		    !Property.Decode)
		{
			Error = "gui.invalid_style_property";
			return false;
		}
		EProperty Native;
		std::string Ignored;
		if (FindMarkupProperty(Property.Name, Native, false, Ignored) ||
		    (!Property.Mark.empty() && FindMarkupProperty(Property.Mark, Native, false, Ignored)))
		{
			Error = "gui.reserved_style_property: " + Property.Name;
			return false;
		}
		for (const auto& Existing : StyleProfile)
		{
			if (Property.Name == Existing.first || Property.Name == Existing.second.Mark ||
			    (!Property.Mark.empty() && (Property.Mark == Existing.first || Property.Mark == Existing.second.Mark)))
			{
				Error = "gui.duplicate_style_property: " + Property.Name;
				return false;
			}
		}
		StyleProfile.emplace(Property.Name, std::move(Property));
		if (StyleMutationToken)
		{
			++StyleMutationToken;
		}
		return true;
	}

	bool FWidget::GetStyleValue(const std::string& Name, std::optional<FStyleValue>& Value, std::string& Error) const
	{
		if (!Check(Error))
		{
			return false;
		}
		if (!StyleProfile.count(Name))
		{
			Error = "gui.unknown_style_property: " + Name;
			return false;
		}
		const auto Found = StyleValues.find(Name);
		Value = Found == StyleValues.end() ? std::optional<FStyleValue>{} : std::optional<FStyleValue>(Found->second);
		return true;
	}

	bool FWidget::Invalidate(std::string& Error)
	{
		if (!Check(Error, true))
		{
			return false;
		}
		MarkDirty();
		return true;
	}

	std::uint64_t FWidget::GetSynchronizationToken() const noexcept
	{
		return SynchronizationToken;
	}

	std::uint64_t FWidget::GetMutationToken() const noexcept
	{
		return MutationToken;
	}

	std::uint64_t FWidget::GetStyleMutationToken() const noexcept
	{
		return StyleMutationToken;
	}

	bool FWidget::SetCompiledStyle(EProperty Property, std::optional<FPropertyValue> Value, std::string& Error)
	{
		if (!Check(Error, true))
		{
			return false;
		}
		const auto Index = static_cast<std::size_t>(Property);
		if (Index >= Properties.size() || !GetPropertyDefinition(Property).bStyle)
		{
			Error = "gui.property_not_styleable";
			return false;
		}
		if (Value && !ValidateProperty(Property, *Value, Error))
		{
			return false;
		}
		auto& Cell = Properties[Index];
		if (Cell.CompiledStyle.has_value() == Value.has_value() &&
		    (!Value || PropertyValuesEqual(*Value, *Cell.CompiledStyle)))
		{
			return true;
		}
		Cell.CompiledStyle = std::move(Value);
		++Cell.Revision;
		MarkDirty();
		return true;
	}

	FStyleProperty MakeStyleProperty(std::string Name, std::string Mark, EStyleValueType Type,
	    std::map<std::string, std::int64_t> EnumValues)
	{
		FStyleProperty Result{std::move(Name), std::move(Mark), {}};
		Result.Decode = [Name = Result.Name, Type, EnumValues = std::move(EnumValues)](
		                    std::string_view Input, FStyleValue& Out, std::string& Error)
		{
			const auto Text = TrimMarkup(Input);
			Error.clear();
			EProperty Builtin;
			if (FindMarkupProperty(Name, Builtin, true, Error) && Builtin >= EProperty::Text)
			{
				FPropertyValue Value;
				if (!ParseMarkupProperty(Name, Input, Builtin, Value, true, Error))
				{
					return false;
				}
				if (const auto* TextValue = std::get_if<std::string>(&Value))
				{
					Out = *TextValue;
				}
				else
				{
					Out = std::move(Value);
				}
				return true;
			}
			Error.clear();
			if (Type == EStyleValueType::Raw)
			{
				Out = std::string(Text);
				return true;
			}
			if (Type == EStyleValueType::String)
			{
				if (Text.size() < 2 || (Text.front() != '\'' && Text.front() != '"') || Text.back() != Text.front())
				{
					Error = "gui.style_string_requires_quotes";
					return false;
				}
				std::string Value;
				for (std::size_t Index = 1; Index + 1 < Text.size(); ++Index)
				{
					char C = Text[Index];
					if (C == '\\')
					{
						if (++Index + 1 >= Text.size())
						{
							Error = "gui.invalid_style_escape";
							return false;
						}
						C = Text[Index];
						if (C == 'n')
						{
							C = '\n';
						}
						else if (C == 'r')
						{
							C = '\r';
						}
						else if (C == 't')
						{
							C = '\t';
						}
						else if (C != '\\' && C != '\'' && C != '"')
						{
							Error = "gui.invalid_style_escape";
							return false;
						}
					}
					else if (C == Text.front())
					{
						Error = "gui.invalid_style_string";
						return false;
					}
					Value += C;
				}
				Out = std::move(Value);
				return true;
			}
			if (Type == EStyleValueType::Enum)
			{
				const auto Found = EnumValues.find(Text);
				if (Found != EnumValues.end())
				{
					Out = Found->second;
					return true;
				}
			}
			else if (Type == EStyleValueType::Int || Type == EStyleValueType::Int64)
			{
				std::int64_t Value = 0;
				const auto Parsed = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
				if (Parsed.ec == std::errc{} && Parsed.ptr == Text.data() + Text.size() &&
				    (Type != EStyleValueType::Int || (Value >= INT32_MIN && Value <= INT32_MAX)))
				{
					Out = Value;
					return true;
				}
			}
			else if (Type == EStyleValueType::UInt64)
			{
				std::uint64_t Value = 0;
				const auto Parsed = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
				if (Parsed.ec == std::errc{} && Parsed.ptr == Text.data() + Text.size())
				{
					Out = Value;
					return true;
				}
			}
			else if (Type == EStyleValueType::Double || Type == EStyleValueType::Float)
			{
				double Value = 0;
				const auto Parsed = FloatParsingDetail::FromCharsDecimal(Text, Value);
				if (Parsed.ec == std::errc{} && Parsed.ptr == Text.data() + Text.size() && std::isfinite(Value) &&
				    (Type != EStyleValueType::Float || std::abs(Value) <= std::numeric_limits<float>::max()))
				{
					Out = FPropertyValue(Value);
					return true;
				}
			}
			else
			{
				const char* Native = Type == EStyleValueType::Bool ? "Enabled"
				    : Type == EStyleValueType::Length              ? "Width"
				    : Type == EStyleValueType::Insets              ? "Padding"
				                                                   : "Background";
				EProperty Property;
				FPropertyValue Value;
				if (ParseMarkupProperty(Native, Text, Property, Value, false, Error))
				{
					Out = std::move(Value);
					return true;
				}
			}
			if (Error.empty())
			{
				Error = "gui.invalid_style_value: " + Text;
			}
			return false;
		};
		return Result;
	}
} // namespace VeroScript::Gui
