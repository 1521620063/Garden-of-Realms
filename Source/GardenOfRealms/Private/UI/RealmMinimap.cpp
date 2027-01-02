#include "UI/RealmMinimap.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmTypes.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Styling/CoreStyle.h"
#include "UI/RealmInsignia.h"
#include "UI/RealmBattleVisuals.h"

namespace
{
const FVector2D Inset(10., 10.);
}

int32 URealmMinimap::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	const ARealmCameraPawn* Camera = Cast<ARealmCameraPawn>(GetOwningPlayerPawn());
	if (!Camera)
	{
		return Layer;
	}
	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Field = Size - Inset * 2.;
	auto Box = [&](FVector2D P, FVector2D S, FLinearColor Color)
	{
		FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(S),
			FSlateLayoutTransform(FVector2f(P))), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
	};
	const FLinearColor Gold(.86f, .65f, .32f);
	Box({}, Size, Gold);
	Box({2,2}, Size - FVector2D(4,4), {.008f, .022f, .026f});
	Box(Inset, Field, {.045f, .135f, .12f});
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const FRealmBattleVisuals Visuals{URealmUserSettings::For(GetWorld())};
	const bool bAssist = Visuals.Options.bColorAssist;
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	if (Player && Fog->Active())
	{
		Box(Inset, Field, {.008f, .023f, .032f});
	}
	const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	if (Bay && Bay->IsOpenField())
	{
		// Static geography only. The fog contacts below provide live observations.
		for (const FVector& Rock : Bay->PublicRocks())
		{
			const auto Point = Inset + Camera->GroundToMap(Rock) * Field;
			const FVector2D Radius = Field * (FRealmRoadGraph::RockRadius / (2. * Bay->MapHalfExtent()));
			Box(Point - Radius, Radius * 2., {.12f,.17f,.18f});
		}
		for (const auto& Sites : {Bay->PublicNearMines(), Bay->PublicExpansions()})
		{
			for (const FVector& Site : Sites)
			{
				const auto Point = Inset + Camera->GroundToMap(Site) * Field;
				Box(Point - FVector2D(2.5,2.5), {5.,5.}, {.14f,.6f,.48f});
			}
		}
		for (const FVector& Site : Bay->PublicRichMines())
		{
			const FVector2f Point(Inset + Camera->GroundToMap(Site) * Field);
			const FVector2f X(4,0), Y(0,4);
			FSlateDrawElement::MakeLines(Elements, ++Layer, Geometry.ToPaintGeometry(),
				{Point-X,Point-Y,Point+X,Point+Y,Point-X}, ESlateDrawEffect::None, Gold, true, 1.5f);
		}
	}
	else if (Bay)
	{
		// Public terrain stays visible under fog. Draw contacts on top of it.
		auto Road = [&](FVector Start, FVector End, FLinearColor Color, double Width)
		{
			const FVector2D A = Inset + Camera->GroundToMap(Start) * Field;
			const FVector2D B = Inset + Camera->GroundToMap(End) * Field;
			Box({FMath::Min(A.X, B.X) - Width * .5, FMath::Min(A.Y, B.Y) - Width * .5},
				{FMath::Abs(A.X - B.X) + Width, FMath::Abs(A.Y - B.Y) + Width}, Color);
		};
		const double Edge = Bay->MapHalfExtent();
		const double Bank = FRealmRoadGraph::Bank;
		const double RiverWidth = Bank * Field.X / Edge;
		Box({Size.X * .5 - RiverWidth * .5, Inset.Y}, {RiverWidth, Field.Y}, {.016f,.09f,.16f});
		for (double Side : {-1., 1.})
		{
			Road({-19500., Side * 6000., 0.}, {12500., Side * 6000., 0.}, {.12f,.23f,.22f}, 2.);
			if (Edge > 26000.)
			{
				const double X = Side * (Edge < 38000. ? FRealmRoadGraph::ShortRingRadius : 34000.);
				Road({X, -Bank, 0.}, {X, Bank, 0.}, {.28f,.39f,.35f}, 2.);
			}
		}
		for (double X : {-19500., -10500., 0., 12500.})
		{
			Road({X, -6000., 0.}, {X, 6000., 0.}, X == 0. ? Gold : FLinearColor(.41f,.51f,.45f),
				X == -10500. ? 1. : 3.);
		}
	}
	if (Player && Fog->Active())
	{
		const uint8 Seat = Player->GetSeatId();
		// Place at most one numbered badge per visible seat. Prefer a building, then the lowest id.
		TMap<uint8, uint32> Anchors;
		const auto& Contacts = Fog->Contacts(Seat);
		for (const auto& Pair : Contacts)
		{
			const auto& Marker = Pair.Value;
			const bool bActive = !Marker.bRemembered && Marker.Owner < MaxRealmSeats;
			const auto Color = !bActive ? FLinearColor(.42f,.48f,.5f) :
				bAssist ? Visuals.Side(Marker.Owner == Seat) : SRealmInsignia::SeatTint(Marker.Owner);
			if (bActive)
			{
				const uint32* Previous = Anchors.Find(Marker.Owner);
				const auto* Prior = Previous ? Contacts.Find(*Previous) : nullptr;
				if (!Prior || (Prior->bBuilding != Marker.bBuilding ? Marker.bBuilding : Pair.Key < *Previous))
				{
					Anchors.Add(Marker.Owner, Pair.Key);
				}
			}
			const double Radius = Marker.bBuilding ? 3. : 2.;
			const auto Point = Inset + Camera->GroundToMap(Marker.Position) * Field;
			Box(Point - FVector2D(Radius, Radius), FVector2D(Radius * 2., Radius * 2.), Color);
			if (bAssist && bActive && Marker.Owner != Seat)
			{
				Box(Point - FVector2D(1.,1.), {2.,2.}, FLinearColor::Black);
			}
		}
		for (const auto& Anchor : Anchors)
		{
			const auto& Marker = Contacts.FindChecked(Anchor.Value);
			const FVector2D Point = Inset + Camera->GroundToMap(Marker.Position) * Field;
			const FVector2D Offset(Point.X < Size.X * .5 ? 16. : -16., Point.Y < Size.Y * .5 ? 16. : -16.);
			const FVector2D Center = Point + Offset;
			const auto Tint = bAssist ? Visuals.Side(Anchor.Key == Seat) : SRealmInsignia::SeatTint(Anchor.Key);
			FSlateDrawElement::MakeLines(Elements, ++Layer, Geometry.ToPaintGeometry(),
				{FVector2f(Point), FVector2f(Center)}, ESlateDrawEffect::None, Tint, true, 1.f);
			Box(Center - FVector2D(12,12), {24,24}, {.008f,.023f,.032f,.92f});
			const bool bTriangle = Anchor.Key == 2;
			FSlateDrawElement::MakeLines(Elements, ++Layer, Geometry.ToPaintGeometry(),
				SRealmInsignia::SeatOutline(Anchor.Key, FVector2f(Center) + FVector2f(0, bTriangle ? 2 : 0),
					bTriangle || Anchor.Key == 1 ? 13.f : 11.f), ESlateDrawEffect::None, Tint, true, 1.75f);
			FSlateDrawElement::MakeText(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(12,16),
				FSlateLayoutTransform(FVector2f(Center) - FVector2f(4, bTriangle ? 6 : 8))),
				FString::FromInt(Anchor.Key + 1), FCoreStyle::GetDefaultFontStyle("Bold", 9), ESlateDrawEffect::None, Tint);
		}
	}
	FPaintContext Paint(Geometry, Cull, Elements, Layer, Style, bEnabled);
	auto Line = [&](FVector2D A, FVector2D B, FLinearColor Color, float Width)
	{
		UWidgetBlueprintLibrary::DrawLine(Paint, Inset + A * Field, Inset + B * Field, Color, true, Width);
	};
	const FLinearColor Grid(.5f, .76f, .67f, .2f);
	for (int32 I = 1; I < 10; ++I)
	{
		const double T = I / 10.;
		Line({T,0}, {T,1}, Grid, 1.f);
		Line({0,T}, {1,T}, Grid, 1.f);
	}
	if (!Fog->Active())
	{
		Line({.49,.5}, {.51,.5}, Gold, 3.f);
		Line({.5,.49}, {.5,.51}, Gold, 3.f);
	}
	const FVector Center = Camera->GetActorLocation();
	const FVector2D Half = Camera->GetViewExtent();
	const FVector2D A = Camera->GroundToMap(Center + FVector(Half.X, -Half.Y, 0.));
	const FVector2D B = Camera->GroundToMap(Center + FVector(-Half.X, Half.Y, 0.));
	Line(A, {B.X,A.Y}, FLinearColor::White, 2.f);
	Line({B.X,A.Y}, B, FLinearColor::White, 2.f);
	Line(B, {A.X,B.Y}, FLinearColor::White, 2.f);
	Line({A.X,B.Y}, A, FLinearColor::White, 2.f);
	if (Player)
	{
		if (Bay && !Bay->IsOpenField())
		{
			const auto Tide = GetWorld()->GetSubsystem<URealmTideSubsystem>()->Evaluate(Player->HasAuthority() ? GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep() : Player->BattleView().Step);
			const bool bOpen = Bay->IsOldRoadOpen();
			const FLinearColor Signal = Visuals.Gate(bOpen, Tide.bWarning);
			for (int32 Side : {-1, 1})
			{
				const FVector2D Gate = Camera->GroundToMap(FVector(-920., Side * FRealmRoadGraph::Bank, 0.));
				const FVector2D Along(Side * .024, 0.);
				const FVector2D Cross(0., .022);
				if (!bOpen)
				{
					Line(Gate - Cross, Gate + Cross, Signal, 2.f);
				}
				if (bOpen || Tide.bWarning)
				{
					Line(Gate - Along, Gate + Cross, Signal, 2.f);
					Line(Gate - Along, Gate - Cross, Signal, 2.f);
				}
			}
		}
		for (const auto& Area : Player->BattleView().Areas)
		{
			const FLinearColor Tint = Area.Ability == TEXT("NGT_A11") ? FLinearColor(.72f,.55f,1.f)
				: bAssist ? Visuals.Side(Area.Ability == TEXT("EMR_A17"))
				: Area.Ability == TEXT("EMR_A17") ? FLinearColor(.3f,1.f,.55f) : FLinearColor(1.f,.72f,.1f);
			FVector2D Prior = Camera->GroundToMap(Area.Outline(0, 24));
			for (int32 I = 1; I <= 24; ++I)
			{
				const FVector2D Next = Camera->GroundToMap(Area.Outline(I, 24));
				Line(Prior, Next, Tint, 2.f);
				Prior = Next;
			}
		}
	}
	return Paint.MaxLayer;
}

FReply URealmMinimap::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	ARealmCameraPawn* Camera = Cast<ARealmCameraPawn>(GetOwningPlayerPawn());
	if (Camera && Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		Camera->FocusGround(Camera->MapToGround((Local - Inset) / (Geometry.GetLocalSize() - Inset * 2.)));
	}
	return FReply::Handled();
}
