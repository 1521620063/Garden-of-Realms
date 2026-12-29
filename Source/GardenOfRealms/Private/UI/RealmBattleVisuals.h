#pragma once

#include "UI/RealmUserSettings.h"

// Local presentation only. Visibility and timing come from the player's existing view.
struct FRealmBattleVisuals
{
	const FRealmLocalOptions& Options;

	static constexpr float TideTop = 92.f;
	static constexpr float TideHeight = 40.f;
	static constexpr float MinTideScale = .82f;

	static float WarningCenterMin(float Scale)
	{
		// UMG positions the banner in scaled units, Canvas draws 32-pixel warning cards.
		return TideTop * Scale + TideHeight * FMath::Max(Scale, MinTideScale) + 16.f + 6.f;
	}

	FLinearColor Side(bool bOwn) const
	{
		if (Options.bColorAssist)
		{
			return bOwn ? FLinearColor(.12f,.68f,1.f) : FLinearColor(1.f,.52f,.07f);
		}
		return bOwn ? FLinearColor(.34f,1.f,.77f) : FLinearColor(1.f,.31f,.19f);
	}

	FLinearColor Gate(bool bOpen, bool bWarning) const
	{
		if (Options.bColorAssist)
		{
			return bWarning && !bOpen ? FLinearColor::White : Side(bOpen);
		}
		return bOpen ? FLinearColor(.25f,1.f,.66f) :
			bWarning ? FLinearColor(1.f,.78f,.22f) : FLinearColor(1.f,.45f,.34f);
	}

	FLinearColor Shot() const
	{
		return Options.bReduceFlashes ? FLinearColor(.48f,.41f,.29f,.56f) : FLinearColor(1.f,.8f,.4f,.83f);
	}

	double LinkPosition(int32 Index, double Time) const
	{
		return Options.bReduceMotion ? (Index + 1) * .25 : FMath::Frac(Time * .72 + Index / 3.);
	}
};
