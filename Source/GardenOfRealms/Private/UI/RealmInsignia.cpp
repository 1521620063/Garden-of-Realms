#include "UI/RealmInsignia.h"

#include "Core/RealmTypes.h"
#include "Styling/CoreStyle.h"

void SRealmInsignia::Construct(const FArguments& Args)
{
	Seat = Args._Seat;
	Civilization = Args._Civilization;
	SetVisibility(EVisibility::HitTestInvisible);
}

FLinearColor SRealmInsignia::SeatTint(uint8 Index)
{
	static const FColor Colors[] = {
		{87,185,255}, {255,130,122}, {244,212,91}, {101,223,177}, {193,163,255}
	};
	static_assert(UE_ARRAY_COUNT(Colors) == MaxRealmSeats);
	return Index < MaxRealmSeats ? FLinearColor::FromSRGBColor(Colors[Index]) : FLinearColor::White;
}

TArray<FVector2f> SRealmInsignia::SeatOutline(uint8 Index, FVector2f Center, float Radius)
{
	static constexpr int32 Sides[] = {32, 4, 3, 4, 5};
	static_assert(UE_ARRAY_COUNT(Sides) == MaxRealmSeats);
	TArray<FVector2f> Points;
	if (Index < MaxRealmSeats)
	{
		const int32 Count = Sides[Index];
		const float Start = Index == 1 ? PI / 4.f : -PI / 2.f;
		Points.Reserve(Count + 1);
		for (int32 I = 0; I <= Count; ++I)
		{
			const float Angle = Start + 2.f * PI * I / Count;
			Points.Add(Center + Radius * FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)));
		}
	}
	return Points;
}

FLinearColor SRealmInsignia::FactionTint(FName Faction)
{
	if (Faction == TEXT("FED"))
	{
		return FLinearColor::FromSRGBColor({82,226,255});
	}
	if (Faction == TEXT("ARC"))
	{
		return FLinearColor::FromSRGBColor({189,151,255});
	}
	if (Faction == TEXT("TAI"))
	{
		return FLinearColor::FromSRGBColor({133,230,206});
	}
	if (Faction == TEXT("EMR"))
	{
		return FLinearColor::FromSRGBColor({255,195,109});
	}
	if (Faction == TEXT("NGT"))
	{
		return FLinearColor::FromSRGBColor({99,191,231});
	}
	return FLinearColor::White;
}

int32 SRealmInsignia::OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
	int32 Layer, const FWidgetStyle&, bool) const
{
	const uint8 Index = SeatId();
	if (Index >= MaxRealmSeats)
	{
		return Layer;
	}
	const FName Faction = Nation();
	const auto SeatColor = SeatTint(Index);
	auto Stroke = [&](TArray<FVector2f> Points, FLinearColor Tint)
	{
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Tint, true, 2.f);
	};
	auto Polygon = [&](FVector2f Center, int32 Sides, float Radius, float Start, FLinearColor Tint, int32 Skip = 0)
	{
		TArray<FVector2f> Points;
		for (int32 I = 0; I <= Sides - Skip; ++I)
		{
			const float A = Start + 2.f * PI * I / Sides;
			Points.Add(Center + Radius * FVector2f(FMath::Cos(A), FMath::Sin(A)));
		}
		Stroke(MoveTemp(Points), Tint);
	};
	const bool bTriangle = Index == 2;
	Stroke(SeatOutline(Index, {23, bTriangle ? 26.f : 24.f}, bTriangle ? 22.f : 19.f), SeatColor);
	FSlateDrawElement::MakeText(Out, ++Layer, Geo.ToPaintGeometry(FVector2f(16,23), FSlateLayoutTransform(FVector2f(17, bTriangle ? 14 : 12))),
		FString::FromInt(Index + 1), FCoreStyle::GetDefaultFontStyle("Bold", 14), ESlateDrawEffect::None, SeatColor);

	const FLinearColor Tint = FactionTint(Faction);
	const FVector2f Center(75,24);
	if (Faction == TEXT("FED"))
	{
		Polygon(Center, 6, 21, 0, Tint);
		Polygon(Center, 24, 12, -.95f, Tint, 5);
		Stroke({{72,10},{72,36}}, Tint);
		Stroke({{78,10},{78,36}}, Tint);
	}
	else if (Faction == TEXT("ARC"))
	{
		Polygon(Center, 3, 18, PI / 2.f, Tint);
		Polygon(Center, 3, 18, -PI / 2.f, Tint);
		Polygon(Center, 32, 20, 0, Tint);
		Stroke({{57,37},{93,11}}, Tint);
	}
	else if (Faction == TEXT("TAI"))
	{
		Polygon({75,20}, 28, 16, PI * .72f, Tint, 6);
		Stroke({{75,9},{75,33}}, Tint);
		Stroke({{59,34},{65,34},{71,40},{79,40},{85,34},{91,34}}, Tint);
	}
	else if (Faction == TEXT("EMR"))
	{
		Polygon({74,25}, 16, 6, 0, Tint);
		for (int32 I = 0; I < 7; ++I)
		{
			const float Angle = I * 2.f * PI / 7.f - PI / 2.f;
			const FVector2f Axis(FMath::Cos(Angle), FMath::Sin(Angle));
			const FVector2f Side(-Axis.Y, Axis.X);
			Stroke({Center + Axis * 7.f, Center + Axis * 13.f + Side * 4.f, Center + Axis * 21.f,
				Center + Axis * 13.f - Side * 4.f, Center + Axis * 7.f}, Tint);
		}
	}
	else if (Faction == TEXT("NGT"))
	{
		Stroke({{72,15},{64,15},{60,5},{70,10},{75,4},{80,10},{90,5},{86,15},{78,15}}, Tint);
		Stroke({{61,24},{87,43}}, Tint);
		Stroke({{89,24},{63,43}}, Tint);
		Stroke({{75,17},{70,25},{75,30},{80,25},{75,17}}, Tint);
	}
	return Layer;
}
