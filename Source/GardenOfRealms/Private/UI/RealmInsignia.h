#pragma once

#include "Widgets/SLeafWidget.h"

class SRealmInsignia final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRealmInsignia) : _Seat(MAX_uint8), _Civilization(NAME_None) {}
		SLATE_ATTRIBUTE(uint8, Seat)
		SLATE_ATTRIBUTE(FName, Civilization)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	static FLinearColor SeatTint(uint8 Index);
	static TArray<FVector2f> SeatOutline(uint8 Index, FVector2f Center, float Radius);
	static FLinearColor FactionTint(FName Faction);
	uint8 SeatId() const { return Seat.Get(); }
	FName Nation() const { return Civilization.Get(); }
	virtual FVector2D ComputeDesiredSize(float) const override { return {100, 48}; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle&, bool) const override;

private:
	TAttribute<uint8> Seat;
	TAttribute<FName> Civilization;
};

class SRealmCivilizationFrame final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRealmCivilizationFrame) {}
		SLATE_ATTRIBUTE(FName, Civilization)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle&, bool) const override;

private:
	TAttribute<FName> Civilization;
};
