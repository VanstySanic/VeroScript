// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiAnimation.h"
#include "VeroScriptFloatParsing.h"
#include "VeroScriptFloatFormatting.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace VeroScript::Gui
{
	namespace
	{
		constexpr double kPi = 3.14159265358979323846;

		void SkipWs(std::string_view Text, std::size_t& Pos)
		{
			while (Pos < Text.size() && (Text[Pos] == ' ' || Text[Pos] == '\t' || Text[Pos] == '\n' || Text[Pos] == '\r'))
			{
				++Pos;
			}
		}

		bool ParseTransformNumber(std::string_view Token, double& Value, std::string_view& Unit)
		{
			std::size_t Begin = 0, End = Token.size();
			while (Begin < End && (Token[Begin] == ' ' || Token[Begin] == '\t')) ++Begin;
			while (End > Begin && (Token[End - 1] == ' ' || Token[End - 1] == '\t')) --End;
			Token = Token.substr(Begin, End - Begin);
			if (Token.empty()) return false;
			std::size_t NumEnd = 0;
			if (Token[NumEnd] == '+' || Token[NumEnd] == '-') ++NumEnd;
			bool bHasDigit = false;
			while (NumEnd < Token.size() && Token[NumEnd] >= '0' && Token[NumEnd] <= '9')
			{
				bHasDigit = true;
				++NumEnd;
			}
			if (NumEnd < Token.size() && Token[NumEnd] == '.')
			{
				++NumEnd;
				while (NumEnd < Token.size() && Token[NumEnd] >= '0' && Token[NumEnd] <= '9')
				{
					bHasDigit = true;
					++NumEnd;
				}
			}
			if (!bHasDigit) return false;
			if (NumEnd < Token.size() && (Token[NumEnd] == 'e' || Token[NumEnd] == 'E'))
			{
				std::size_t ExpEnd = NumEnd + 1;
				if (ExpEnd < Token.size() && (Token[ExpEnd] == '+' || Token[ExpEnd] == '-')) ++ExpEnd;
				bool bExpDigit = false;
				while (ExpEnd < Token.size() && Token[ExpEnd] >= '0' && Token[ExpEnd] <= '9')
				{
					bExpDigit = true;
					++ExpEnd;
				}
				if (bExpDigit) NumEnd = ExpEnd;
			}
			const auto NumView = Token.substr(0, NumEnd);
			Unit = Token.substr(NumEnd);
			const auto Parsed = FloatParsingDetail::FromCharsDecimal(NumView, Value);
			return Parsed.ec == std::errc{} && Parsed.ptr == NumView.data() + NumView.size() && std::isfinite(Value);
		}

		std::string FormatNum(double Value)
		{
			if (std::abs(Value) < 1e-9) Value = 0.0;
			char Buf[64];
			const auto Res = FloatFormattingDetail::ToCharsGeneral(Buf, Buf + sizeof(Buf), Value);
			return std::string(Buf, Res.ptr);
		}

		bool ParseTimeSeconds(std::string_view Token, double& Seconds)
		{
			if (Token.empty()) return false;
			double Scale = 1.0;
			std::string_view Num = Token;
			if (Token.size() > 2 && Token.substr(Token.size() - 2) == "ms")
			{
				Scale = 0.001;
				Num = Token.substr(0, Token.size() - 2);
			}
			else if (Token.size() > 1 && Token.back() == 's')
			{
				Scale = 1.0;
				Num = Token.substr(0, Token.size() - 1);
			}
			else
			{
				return false;
			}
			double Val = 0.0;
			const auto Parsed = FloatParsingDetail::FromCharsDecimal(Num, Val);
			if (Parsed.ec != std::errc{} || Parsed.ptr != Num.data() + Num.size() || !std::isfinite(Val) || Val < 0.0 || Val > 3600000.0)
			{
				return false;
			}
			Seconds = Val * Scale;
			return std::isfinite(Seconds);
		}
	} // namespace

	bool ParseStyleTransitions(std::string_view Spec, std::vector<FStyleTransition>& Out, std::string& Error)
	{
		Error.clear();
		Out.clear();
		std::size_t Begin = 0, End = Spec.size();
		while (Begin < End && (Spec[Begin] == ' ' || Spec[Begin] == '\t' || Spec[Begin] == '\n' || Spec[Begin] == '\r')) ++Begin;
		while (End > Begin && (Spec[End - 1] == ' ' || Spec[End - 1] == '\t' || Spec[End - 1] == '\n' || Spec[End - 1] == '\r')) --End;
		const std::string_view Trimmed = Spec.substr(Begin, End - Begin);
		if (Trimmed.empty() || Trimmed == "none")
		{
			return true;
		}
		std::size_t Pos = 0;
		while (Pos < Trimmed.size())
		{
			const std::size_t Comma = Trimmed.find(',', Pos);
			const std::string_view Clause = Comma == std::string_view::npos ? Trimmed.substr(Pos) : Trimmed.substr(Pos, Comma - Pos);
			Pos = Comma == std::string_view::npos ? Trimmed.size() : Comma + 1;
			std::vector<std::string_view> Tokens;
			std::size_t TPos = 0;
			while (TPos < Clause.size())
			{
				while (TPos < Clause.size() && (Clause[TPos] == ' ' || Clause[TPos] == '\t' || Clause[TPos] == '\n' || Clause[TPos] == '\r')) ++TPos;
				if (TPos >= Clause.size()) break;
				const std::size_t TStart = TPos;
				while (TPos < Clause.size() && Clause[TPos] != ' ' && Clause[TPos] != '\t' && Clause[TPos] != '\n' && Clause[TPos] != '\r') ++TPos;
				Tokens.push_back(Clause.substr(TStart, TPos - TStart));
			}
			if (Tokens.empty() || Tokens.size() > 4)
			{
				Error = "gui.invalid_transition_syntax";
				Out.clear();
				return false;
			}
			std::vector<EProperty> Props;
			if (Tokens[0] == "opacity" || Tokens[0] == "Opacity")
			{
				Props.push_back(EProperty::Opacity);
			}
			else if (Tokens[0] == "background-color" || Tokens[0] == "background" || Tokens[0] == "Background")
			{
				Props.push_back(EProperty::Background);
			}
			else if (Tokens[0] == "transform" || Tokens[0] == "Transform")
			{
				Props.push_back(EProperty::Transform);
			}
			else if (Tokens[0] == "all")
			{
				Props = {EProperty::Opacity, EProperty::Background, EProperty::Transform};
			}
			else
			{
				Error = "gui.invalid_transition_property: " + std::string(Tokens[0]);
				Out.clear();
				return false;
			}
			if (Tokens.size() < 2)
			{
				Error = "gui.invalid_transition_duration";
				Out.clear();
				return false;
			}
			double Duration = 0.0;
			if (!ParseTimeSeconds(Tokens[1], Duration))
			{
				Error = "gui.invalid_transition_duration: " + std::string(Tokens[1]);
				Out.clear();
				return false;
			}
			EEasing Easing = EEasing::Linear;
			double Delay = 0.0;
			bool bHasEasing = false, bHasDelay = false;
			for (std::size_t I = 2; I < Tokens.size(); ++I)
			{
				double ParsedDelay = 0.0;
				if (!bHasDelay && ParseTimeSeconds(Tokens[I], ParsedDelay))
				{
					Delay = ParsedDelay;
					bHasDelay = true;
				}
				else if (!bHasEasing && (Tokens[I] == "linear" || Tokens[I] == "ease" || Tokens[I] == "ease-in" || Tokens[I] == "ease-out" || Tokens[I] == "ease-in-out"))
				{
					Easing = Tokens[I] == "linear" ? EEasing::Linear
					    : Tokens[I] == "ease-in"   ? EEasing::EaseIn
					    : Tokens[I] == "ease-out"  ? EEasing::EaseOut
					                               : EEasing::EaseInOut;
					bHasEasing = true;
				}
				else
				{
					Error = "gui.invalid_transition_easing: " + std::string(Tokens[I]);
					Out.clear();
					return false;
				}
			}
			for (const auto Prop : Props)
			{
				auto It = std::find_if(Out.begin(), Out.end(), [Prop](const FStyleTransition& Item) { return Item.Property == Prop; });
				if (It != Out.end())
				{
					*It = {Prop, Duration, Delay, Easing};
				}
				else
				{
					Out.push_back({Prop, Duration, Delay, Easing});
				}
			}
		}
		return true;
	}

	bool ParseTransform2D(std::string_view Text, FTransform2D& Out, std::string& Error)
	{
		Error.clear();
		Out = {};
		std::size_t Pos = 0;
		SkipWs(Text, Pos);
		if (Pos >= Text.size())
		{
			return true;
		}
		if (Text.substr(Pos) == "none")
		{
			return true;
		}
		while (Pos < Text.size())
		{
			SkipWs(Text, Pos);
			if (Pos >= Text.size()) break;
			const std::size_t NameStart = Pos;
			while (Pos < Text.size() && ((Text[Pos] >= 'a' && Text[Pos] <= 'z') || (Text[Pos] >= 'A' && Text[Pos] <= 'Z') || Text[Pos] == '-'))
			{
				++Pos;
			}
			const std::string_view Name = Text.substr(NameStart, Pos - NameStart);
			SkipWs(Text, Pos);
			if (Name.empty() || Pos >= Text.size() || Text[Pos] != '(')
			{
				Error = "gui.invalid_transform";
				return false;
			}
			++Pos;
			const std::size_t ArgStart = Pos;
			const std::size_t ArgEnd = Text.find(')', ArgStart);
			if (ArgEnd == std::string_view::npos)
			{
				Error = "gui.invalid_transform";
				return false;
			}
			const std::string_view ArgsView = Text.substr(ArgStart, ArgEnd - ArgStart);
			Pos = ArgEnd + 1;
			std::vector<std::string_view> Args;
			std::size_t APos = 0;
			while (APos < ArgsView.size())
			{
				const std::size_t Comma = ArgsView.find(',', APos);
				if (Comma == std::string_view::npos)
				{
					Args.push_back(ArgsView.substr(APos));
					break;
				}
				Args.push_back(ArgsView.substr(APos, Comma - APos));
				APos = Comma + 1;
			}
			if (Args.empty() || Args.size() > 2)
			{
				Error = "gui.invalid_transform";
				return false;
			}
			double V0 = 0.0, V1 = 0.0;
			std::string_view U0, U1;
			if (!ParseTransformNumber(Args[0], V0, U0))
			{
				Error = "gui.invalid_transform";
				return false;
			}
			if (Args.size() == 2 && !ParseTransformNumber(Args[1], V1, U1))
			{
				Error = "gui.invalid_transform";
				return false;
			}
			if (Name == "translate")
			{
				if ((!U0.empty() && U0 != "px") || (Args.size() == 2 && !U1.empty() && U1 != "px"))
				{
					Error = "gui.invalid_transform";
					return false;
				}
				Out.TranslateX += V0;
				if (Args.size() == 2) Out.TranslateY += V1;
			}
			else if (Name == "translateX")
			{
				if (Args.size() != 1 || (!U0.empty() && U0 != "px"))
				{
					Error = "gui.invalid_transform";
					return false;
				}
				Out.TranslateX += V0;
			}
			else if (Name == "translateY")
			{
				if (Args.size() != 1 || (!U0.empty() && U0 != "px"))
				{
					Error = "gui.invalid_transform";
					return false;
				}
				Out.TranslateY += V0;
			}
			else if (Name == "scale")
			{
				if (!U0.empty() || (Args.size() == 2 && !U1.empty()))
				{
					Error = "gui.invalid_transform";
					return false;
				}
				Out.ScaleX *= V0;
				Out.ScaleY *= (Args.size() == 2 ? V1 : V0);
			}
			else if (Name == "scaleX")
			{
				if (Args.size() != 1 || !U0.empty())
				{
					Error = "gui.invalid_transform";
					return false;
				}
				Out.ScaleX *= V0;
			}
			else if (Name == "scaleY")
			{
				if (Args.size() != 1 || !U0.empty())
				{
					Error = "gui.invalid_transform";
					return false;
				}
				Out.ScaleY *= V0;
			}
			else if (Name == "rotate")
			{
				if (Args.size() != 1)
				{
					Error = "gui.invalid_transform";
					return false;
				}
				if (U0 == "rad")
				{
					Out.RotateDegrees += V0 * (180.0 / kPi);
				}
				else if (U0.empty() || U0 == "deg")
				{
					Out.RotateDegrees += V0;
				}
				else
				{
					Error = "gui.invalid_transform";
					return false;
				}
			}
			else
			{
				Error = "gui.invalid_transform";
				return false;
			}
		}
		return true;
	}

	std::string FormatTransform2D(const FTransform2D& Value)
	{
		std::string Out;
		const auto Append = [&](const std::string& Part)
		{
			if (!Out.empty()) Out += ' ';
			Out += Part;
		};
		if (std::abs(Value.TranslateX) >= 1e-9 || std::abs(Value.TranslateY) >= 1e-9)
		{
			Append("translate(" + FormatNum(Value.TranslateX) + "px, " + FormatNum(Value.TranslateY) + "px)");
		}
		if (std::abs(Value.RotateDegrees) >= 1e-9)
		{
			Append("rotate(" + FormatNum(Value.RotateDegrees) + "deg)");
		}
		if (std::abs(Value.ScaleX - 1.0) >= 1e-9 || std::abs(Value.ScaleY - 1.0) >= 1e-9)
		{
			Append("scale(" + FormatNum(Value.ScaleX) + ", " + FormatNum(Value.ScaleY) + ")");
		}
		return Out;
	}

	bool InterpolateProperty(const FPropertyValue& From, const FPropertyValue& To, double Progress,
	    FPropertyValue& Value, std::string& Error)
	{
		Error.clear();
		if (From.index() != To.index() || !std::isfinite(Progress) || Progress < 0 || Progress > 1)
		{
			Error = "gui.invalid_animation_values";
			return false;
		}
		const auto Mix = [&](double A, double B)
		{
			return A * (1 - Progress) + B * Progress;
		};
		if (const auto* Number = std::get_if<double>(&From))
		{
			Value = Mix(*Number, std::get<double>(To));
		}
		else if (const auto* Length = std::get_if<FLength>(&From))
		{
			const auto& B = std::get<FLength>(To);
			if (Length->Unit != B.Unit || Length->Unit == ELengthUnit::Auto)
			{
				Error = "gui.animation_length_units";
				return false;
			}
			Value = FLength{Length->Unit, Mix(Length->Value, B.Value)};
		}
		else if (const auto* Insets = std::get_if<FInsets>(&From))
		{
			const auto& B = std::get<FInsets>(To);
			Value = FInsets{Mix(Insets->Top, B.Top), Mix(Insets->Right, B.Right), Mix(Insets->Bottom, B.Bottom),
			    Mix(Insets->Left, B.Left)};
		}
		else if (const auto* Color = std::get_if<Graphics::FColor>(&From))
		{
			const auto& B = std::get<Graphics::FColor>(To);
			Value = Graphics::FColor{static_cast<float>(Mix(Color->R, B.R)), static_cast<float>(Mix(Color->G, B.G)),
			    static_cast<float>(Mix(Color->B, B.B)), static_cast<float>(Mix(Color->A, B.A))};
		}
		else if (const auto* Text = std::get_if<std::string>(&From))
		{
			FTransform2D A, B;
			if (!ParseTransform2D(*Text, A, Error) || !ParseTransform2D(std::get<std::string>(To), B, Error))
			{
				return false;
			}
			FTransform2D Mixed{
			    Mix(A.TranslateX, B.TranslateX),
			    Mix(A.TranslateY, B.TranslateY),
			    Mix(A.ScaleX, B.ScaleX),
			    Mix(A.ScaleY, B.ScaleY),
			    Mix(A.RotateDegrees, B.RotateDegrees)};
			Value = FormatTransform2D(Mixed);
		}
		else
		{
			Error = "gui.property_not_animatable";
			return false;
		}
		return true;
	}

	std::optional<FAnimationTrack> FAnimationTrack::Create(EProperty Property, FPropertyValue From, FPropertyValue To,
	    const FAnimationOptions& Options, std::string& Error)
	{
		if (!ValidateProperty(Property, From, Error) || !ValidateProperty(Property, To, Error))
		{
			return {};
		}
		if (std::holds_alternative<std::string>(From) && Property != EProperty::Transform)
		{
			Error = "gui.property_not_animatable";
			return {};
		}
		if (!std::isfinite(Options.Duration) || Options.Duration <= 0 || !std::isfinite(Options.Delay) ||
		    Options.Delay < 0 || !std::isfinite(Options.Delay + Options.Duration) || !std::isfinite(Options.MaxStep) ||
		    Options.MaxStep <= 0 || Options.Easing > EEasing::EaseInOut)
		{
			Error = "gui.invalid_animation_options";
			return {};
		}
		std::optional<std::pair<FTransform2D, FTransform2D>> Parsed;
		if (Property == EProperty::Transform)
		{
			FTransform2D A, B;
			if (!ParseTransform2D(std::get<std::string>(From), A, Error) ||
			    !ParseTransform2D(std::get<std::string>(To), B, Error))
			{
				return {};
			}
			Parsed = std::make_pair(A, B);
		}
		else
		{
			FPropertyValue Checked;
			if (!InterpolateProperty(From, To, 0, Checked, Error))
			{
				return {};
			}
		}
		FAnimationTrack Result;
		Result.From = std::move(From);
		Result.To = std::move(To);
		Result.CachedTransform = std::move(Parsed);
		Result.Options = Options;
		return Result;
	}

	bool FAnimationTrack::Sample(double ElapsedSeconds, std::optional<FPropertyValue>& Presentation, std::string& Error)
	{
		Error.clear();
		if (!std::isfinite(ElapsedSeconds) || ElapsedSeconds < 0 || (LastTime && ElapsedSeconds < *LastTime))
		{
			Error = "gui.invalid_time";
			return false;
		}
		if (LastTime && !bFinished)
		{
			// A foreground resume advances by a bounded step. Detached widgets pause.
			Age =
			    std::min(Options.Delay + Options.Duration, Age + std::min(ElapsedSeconds - *LastTime, Options.MaxStep));
		}
		LastTime = ElapsedSeconds;
		bFinished = Age >= Options.Delay + Options.Duration;
		if (bFinished && !Options.bHoldEnd)
		{
			Presentation.reset();
			return true;
		}
		double T = std::clamp((Age - Options.Delay) / Options.Duration, 0.0, 1.0);
		if (Options.Easing == EEasing::EaseIn)
		{
			T *= T;
		}
		else if (Options.Easing == EEasing::EaseOut)
		{
			T = 1 - (1 - T) * (1 - T);
		}
		else if (Options.Easing == EEasing::EaseInOut)
		{
			T = T * T * (3 - 2 * T);
		}
		if (CachedTransform)
		{
			const auto& A = CachedTransform->first;
			const auto& B = CachedTransform->second;
			const auto Mix = [&](double L, double R) { return L * (1.0 - T) + R * T; };
			FTransform2D Mixed{
			    Mix(A.TranslateX, B.TranslateX),
			    Mix(A.TranslateY, B.TranslateY),
			    Mix(A.ScaleX, B.ScaleX),
			    Mix(A.ScaleY, B.ScaleY),
			    Mix(A.RotateDegrees, B.RotateDegrees)};
			Presentation = FPropertyValue(FormatTransform2D(Mixed));
			return true;
		}
		FPropertyValue Value;
		if (!InterpolateProperty(From, To, T, Value, Error))
		{
			return false;
		}
		Presentation = std::move(Value);
		return true;
	}

	void FAnimationTrack::CompleteImmediately(std::optional<FPropertyValue>& Presentation) noexcept
	{
		bFinished = true;
		if (Options.bHoldEnd)
		{
			Presentation = To;
		}
		else
		{
			Presentation.reset();
		}
	}

	void FAnimationTrack::Pause() noexcept
	{
		LastTime.reset();
	}
	bool FAnimationTrack::IsFinished() const noexcept
	{
		return bFinished;
	}
} // namespace VeroScript::Gui
