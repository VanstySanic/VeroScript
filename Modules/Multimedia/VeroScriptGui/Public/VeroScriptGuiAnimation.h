// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiTypes.h"

namespace VeroScript::Gui
{
	enum class EEasing : std::uint8_t
	{
		Linear,
		EaseIn,
		EaseOut,
		EaseInOut
	};
	enum class EAnimationOutcome : std::uint8_t
	{
		Completed,
		Cancelled,
		Replaced
	};
	struct FAnimationEvent
	{
		EProperty Property = EProperty::Width;
		std::uint64_t PlayId = 0;
		EAnimationOutcome Outcome = EAnimationOutcome::Completed;
	};
	using FAnimationCallback = std::function<bool(const FAnimationEvent&, std::string&)>;
	struct FAnimationOptions
	{
		double Duration = 0.25, Delay = 0, MaxStep = 0.25;
		EEasing Easing = EEasing::Linear;
		// Otherwise completion removes the presentation layer and reveals the current base value.
		bool bHoldEnd = false;
		FAnimationCallback OnComplete;
	};

	struct FStyleTransition
	{
		bool operator==(const FStyleTransition& Other) const noexcept
		{
			return Property == Other.Property && Duration == Other.Duration &&
			       Delay == Other.Delay && Easing == Other.Easing;
		}
		EProperty Property = EProperty::Opacity;
		double Duration = 0.0;
		double Delay = 0.0;
		EEasing Easing = EEasing::Linear;
	};

	bool ParseStyleTransitions(std::string_view Spec, std::vector<FStyleTransition>& Out, std::string& Error);

	struct FTransform2D
	{
		bool operator==(const FTransform2D& Other) const noexcept
		{
			return TranslateX == Other.TranslateX && TranslateY == Other.TranslateY &&
			       ScaleX == Other.ScaleX && ScaleY == Other.ScaleY &&
			       RotateDegrees == Other.RotateDegrees;
		}
		double TranslateX = 0.0, TranslateY = 0.0;
		double ScaleX = 1.0, ScaleY = 1.0;
		double RotateDegrees = 0.0;
	};

	bool ParseTransform2D(std::string_view Text, FTransform2D& Out, std::string& Error);
	std::string FormatTransform2D(const FTransform2D& Value);

	bool InterpolateProperty(const FPropertyValue& From, const FPropertyValue& To, double Progress,
							 FPropertyValue& Value, std::string& Error);

	class FAnimationTrack final
	{
	public:
		static std::optional<FAnimationTrack> Create(EProperty Property, FPropertyValue From, FPropertyValue To,
													 const FAnimationOptions& Options, std::string& Error);
		bool Sample(double ElapsedSeconds, std::optional<FPropertyValue>& Presentation, std::string& Error);
		void CompleteImmediately(std::optional<FPropertyValue>& Presentation) noexcept;
		void Pause() noexcept;
		bool IsFinished() const noexcept;
		bool IsImplicitTransition() const noexcept
		{
			return bImplicitTransition;
		}
		void SetImplicitTransition(bool Value) noexcept
		{
			bImplicitTransition = Value;
		}

	private:
		FPropertyValue From, To;
		std::optional<std::pair<FTransform2D, FTransform2D>> CachedTransform;
		FAnimationOptions Options;
		std::optional<double> LastTime;
		double Age = 0;
		bool bFinished = false;
		bool bImplicitTransition = false;
	};
} // namespace VeroScript::Gui
