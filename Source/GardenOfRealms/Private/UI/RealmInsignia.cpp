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

void SRealmCivilizationFrame::Construct(const FArguments& Args)
{
	Civilization = Args._Civilization;
	SetVisibility(EVisibility::HitTestInvisible);
}

int32 SRealmCivilizationFrame::OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const
{
	const FName Nation = Civilization.Get();
	const float W = Geo.GetLocalSize().X;
	const float H = Geo.GetLocalSize().Y;
	if (Nation.IsNone() || W < 120.f || H < 40.f)
	{
		return Layer;
	}

	const auto Accent = SRealmInsignia::FactionTint(Nation);
	const auto Gold = FLinearColor::FromSRGBColor({222,184,112});
	const float Mid = H * .5f;
	auto Plate = [&](FColor Color)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"),
			ESlateDrawEffect::None, FLinearColor::FromSRGBColor(Color));
		++Layer;
	};
	auto Stroke = [&](TArray<FVector2f> Points, FLinearColor Color, float Width = 1.5f)
	{
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), MoveTemp(Points),
			ESlateDrawEffect::None, Color, true, Width);
	};
	auto Arc = [&](FVector2f Center, float Radius, float Start, float Span, FLinearColor Color)
	{
		TArray<FVector2f> Points;
		Points.Reserve(25);
		for (int32 I = 0; I <= 24; ++I)
		{
			const float A = Start + Span * I / 24.f;
			Points.Add(Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Radius);
		}
		Stroke(MoveTemp(Points), Color);
	};

	if (Nation == TEXT("FED"))
	{
		Plate({19,37,51});
		Stroke({{2,Mid},{2,14},{14,2},{W-14,2},{W-2,14},{W-2,H-14},{W-14,H-2},{14,H-2},{2,H-14},{2,Mid}}, Accent);
		for (int32 I = 0; I < 5; ++I)
		{
			const float X = W-53 + I * 8;
			Stroke({{X,H-9},{X-4,H-3}}, I == 4 ? FLinearColor::FromSRGBColor({255,135,64}) : Accent, 3.f);
		}
		Stroke({{7,18},{7,H-18}}, Accent, 3.f);
	}
	else if (Nation == TEXT("ARC"))
	{
		Plate({39,25,60});
		Stroke({{Mid,2},{W-Mid,2}}, Gold);
		Stroke({{Mid,H-2},{W-Mid,H-2}}, Gold);
		Arc({Mid,Mid}, Mid-2, PI*.5f, PI, Gold);
		Arc({W-Mid,Mid}, Mid-2, -PI*.5f, PI, Gold);
		Arc({95,Mid}, 26, 0, 2.f*PI, Gold);
		for (float X : {9.f,W-9})
		{
			Stroke({{X,Mid-8},{X+4,Mid},{X,Mid+8},{X-4,Mid},{X,Mid-8}}, Accent, 2.f);
		}
	}
	else if (Nation == TEXT("TAI"))
	{
		Plate({13,52,50});
		Stroke({{16,2},{W-16,2}}, Gold);
		Stroke({{16,H-2},{W-16,H-2}}, Gold);
		for (float X : {11.f,W-11})
		{
			Arc({X,Mid-8}, 8, PI*.25f, PI*1.75f, Accent);
			Arc({X,Mid+6}, 7, PI*1.25f, PI*1.7f, Gold);
		}
	}
	else if (Nation == TEXT("EMR"))
	{
		Plate({53,37,24});
		Stroke({{3,H-5},{3,5},{W-3,5},{W-3,H-5},{3,H-5}}, FLinearColor::FromSRGBColor({143,93,51}), 4.f);
		for (float X = 12; X < W-12; X += 18)
		{
			Stroke({{X,5},{X+7,5}}, Gold);
			Stroke({{X,H-5},{X+7,H-5}}, Gold);
		}
		Stroke({{W-15,9},{W-15,H-9}}, Accent);
		for (int32 I = 0; I < 7; ++I)
		{
			const float Y = Mid + (I-3)*5.f;
			const float Tip = W-15 + (I%2 ? 7.f : -7.f);
			Stroke({{W-15,Y+2},{Tip,Y-3},{W-15,Y-1}}, FLinearColor::FromSRGBColor({154,221,136}), 2.f);
		}
	}
	else if (Nation == TEXT("NGT"))
	{
		Plate({16,21,32});
		const auto Bone = FLinearColor::FromSRGBColor({217,216,198});
		Stroke({{12,2},{W-12,2}}, Bone);
		Stroke({{12,H-2},{W-12,H-2}}, Bone);
		for (float Side : {-1.f,1.f})
		{
			const float X = Side < 0 ? 3.f : W-3;
			for (int32 I = 0; I < 3; ++I)
			{
				const float Y = 6 + I * 12;
				Stroke({{X-Side*12,Y},{X,Y+5},{X-Side*3,Y+12},{X-Side*9,Y+18}}, Bone, 2.f);
			}
			Stroke({{X-Side*14,15},{X-Side*14,H-12}}, Accent);
		}
	}
	return Layer;
}
