#include "UI/RealmSelectionHUD.h"
#include "Art/RealmBridgeVisual.h"
#include "Engine/Canvas.h"
#include "Blueprint/WidgetLayoutLibrary.h"

#include "Commands/RealmPlayerController.h"
#include "Core/RealmEntity.h"
#include "Core/RealmCatalogAsset.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Framework/Application/SlateApplication.h"
#include "Units/RealmUnit.h"
#include "Camera/RealmCameraPawn.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"
#include "UI/RealmBattleVisuals.h"

FString ARealmSelectionHUD::ReconCaption(const FRealmObservedEntity& Scout, uint8 Seat)
{
	// Concealment is public only on current, detected contacts. Timers stay private.
	if (Scout.bRemembered)
	{
		return {};
	}
	if (Scout.bConcealed && Scout.Owner != Seat)
	{
		return TEXT("已探测");
	}
	if (Scout.bConcealed && !Scout.ReconSteps)
	{
		return TEXT("隐形");
	}
	if (Scout.Owner != Seat || !Scout.ReconSteps)
	{
		return {};
	}
	// Round up to tenths so the last 50 ms never read as zero.
	const int32 Tenths = FMath::DivideAndRoundUp(int32(Scout.ReconSteps), 2);
	return Scout.ScanRadius
		? FString::Printf(TEXT("反隐 %d 米   %d.%d 秒"), Scout.ScanRadius / 100, Tenths / 10, Tenths % 10)
		: FString::Printf(TEXT("隐形 %d.%d 秒"), Tenths / 10, Tenths % 10);
}

void ARealmSelectionHUD::DrawHUD()
{
	Super::DrawHUD();
	auto* Player = Cast<ARealmPlayerController>(GetOwningPlayerController());
	if (!Player)
	{
		return;
	}
	if (Player->Countdown() != 0 && Canvas)
	{
		const FString Message = Player->Countdown() < 0 ? TEXT("等待所有玩家载入战场")
			: FString::Printf(TEXT("会战即将开始    %d"), Player->Countdown());
		DrawRect({.008f,.022f,.034f,.95f}, 0, 0, Canvas->SizeX, Canvas->SizeY);
		DrawText(Message, FLinearColor(1.f,.78f,.45f), Canvas->SizeX * .4f, Canvas->SizeY * .48f, nullptr, 2.f);
		return;
	}
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Camera = Cast<ARealmCameraPawn>(Player->GetPawn());
	if (Camera && Fog->Active())
	{
		const uint8 Seat = Player->GetSeatId();
		const FVector Center = Camera->GetActorLocation();
		const FVector2D Half = Camera->GetViewExtent();
		constexpr double Pitch = 200.;
		const int32 First = FMath::FloorToInt((Center.Y - Half.Y) / Pitch);
		const int32 Last = FMath::CeilToInt((Center.Y + Half.Y) / Pitch);
		// Merge adjacent fog cells into horizontal strips in the fixed orthographic view.
		for (int32 X = FMath::FloorToInt((Center.X - Half.X) / Pitch); X <= FMath::CeilToInt((Center.X + Half.X) / Pitch); ++X)
		{
			int32 Begin = First;
			int32 Prior = 0;
			for (int32 Y = First; Y <= Last + 1; ++Y)
			{
				const FVector Point(X * Pitch, Y * Pitch, 0.);
				const int32 Shade = Y > Last || Fog->Visible(Seat, Point, 0) ? 0 : Fog->Explored(Seat, Point, 0) ? 1 : 2;
				if (Prior != Shade)
				{
					if (Prior != 0)
					{
						FVector2D A, B;
						Player->ProjectWorldLocationToScreen({(X + .5) * Pitch, (Begin - .5) * Pitch, 0.}, A);
						Player->ProjectWorldLocationToScreen({(X - .5) * Pitch, (Y - .5) * Pitch, 0.}, B);
						DrawRect({.006f, .019f, .031f, Prior == 1 ? .54f : .94f}, A.X, A.Y, B.X - A.X, B.Y - A.Y);
					}
					Prior = Shade;
					Begin = Y;
				}
			}
		}
		for (const auto& Pair : Fog->Contacts(Seat))
		{
			const auto& Marker = Pair.Value;
			FVector2D P;
			if (Marker.bRemembered && Player->ProjectWorldLocationToScreen(Marker.Position, P))
			{
				FVector2D Edge;
				Player->ProjectWorldLocationToScreen(Marker.Position + FVector(0., 360., 0.), Edge);
				const float Radius = (Edge - P).Size();
				const FLinearColor Grey(.62f,.69f,.72f,.85f);
				DrawRect({.24f,.3f,.32f,.6f}, P.X - Radius, P.Y - Radius, Radius * 2, Radius * 2);
				for (int32 Side : {-1, 1})
				{
					DrawLine(P.X - Radius, P.Y + Radius * Side, P.X + Radius, P.Y + Radius * Side, Grey, 2);
					DrawLine(P.X + Radius * Side, P.Y - Radius, P.X + Radius * Side, P.Y + Radius, Grey, 2);
				}
			}
		}
	}
	const FRealmBattleVisuals Visuals{URealmUserSettings::For(GetWorld())};
	const bool bAssist = Visuals.Options.bColorAssist;
	const FLinearColor Mint = Visuals.Side(true);
	auto* Mode = GetWorld()->GetAuthGameMode();
	const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	const auto* Catalog = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	if (Catalog && Fog->Active())
	{
		const uint8 Seat = Player->GetSeatId();
		const auto* Entities = GetWorld()->GetSubsystem<URealmEntityRegistry>();
		auto DrawPower = [&](uint32 Source, uint32 Target, bool bRepair)
		{
			const auto From = Fog->CuePosition(Seat, Source);
			const auto To = Fog->CuePosition(Seat, Target);
			FVector2D A, B;
			if (!From || !To || !Player->ProjectWorldLocationToScreen(*From + FVector(0,0,420), A)
				|| !Player->ProjectWorldLocationToScreen(*To + FVector(0,0,420), B))
			{
				return;
			}
			const FLinearColor Light = bRepair ? Mint : bAssist ? FLinearColor(1.f,.86f,.35f) : FLinearColor(.13f,.85f,1.f);
			DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(.01f,.1f,.16f,.8f), 6.f);
			DrawLine(A.X, A.Y, B.X, B.Y, Light, 2.f);
			const FVector2D Direction = (B - A).GetSafeNormal();
			const FVector2D Normal(-Direction.Y, Direction.X);
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector2D P = FMath::Lerp(A, B, Visuals.LinkPosition(I, GetWorld()->GetTimeSeconds()));
				if (Visuals.Options.bReduceMotion)
				{
					for (double Sign : {-1., 1.})
					{
						const FVector2D Tail = P - Direction * 7. + Normal * Sign * 5.;
						DrawLine(Tail.X, Tail.Y, P.X, P.Y, Light, 2.f);
					}
				}
				else
				{
					const float Half = Visuals.Options.bReduceFlashes ? 2.f : 4.f;
					DrawRect(Light, P.X - Half, P.Y - Half, Half * 2.f, Half * 2.f);
				}
			}
		};
		if (const auto* Civ = Mode ? Mode->FindComponentByClass<URealmCivilizationComponent>() : nullptr)
		{
			for (const auto& Link : Civ->Power.Links())
			{
				DrawPower(Link.Key, Link.Value, Civ->Power.IsRepairing(Link.Value));
			}
		}
		else
		{
			for (const auto& Item : Player->BattleView().Entities)
			{
				if (Item.PowerTarget && !Item.bRemembered)
				{
					DrawPower(Item.Id, Item.PowerTarget, Item.bPowerRepair);
				}
			}
		}
		// Public warnings carry no caster or hit list. Allied restoration stays private.
		auto Stroke = [this](FVector2D A, FVector2D B, FLinearColor Color, float Width)
		{
			DrawLine(A.X, A.Y, B.X, B.Y, Color, Width);
		};
		struct FAreaLabel
		{
			FVector2D Point;
			FVector2D Center;
			FVector2D Direction;
			FLinearColor Tint;
			FString Message;
			int32 Batches;
			bool bOutside;
			bool bPublic;
			bool bHeal;
		};
		constexpr double HalfWidth = 146.;
		const float Scale = UWidgetLayoutLibrary::GetViewportScale(this);
		const double TopLimit = FRealmBattleVisuals::WarningCenterMin(Scale);
		TArray<FAreaLabel, TInlineAllocator<5>> Labels;
		for (const auto& Area : Player->BattleView().Areas)
		{
			const auto* Skill = Catalog->GetCatalog().GetAbilities().Find(Area.Ability);
			FVector2D Center;
			if (!Skill || !Canvas || !Player->ProjectWorldLocationToScreen(Area.Center, Center))
			{
				continue;
			}
			const bool bHeal = Area.Ability == TEXT("EMR_A17");
			const bool bStorm = Area.Ability == TEXT("TAI_A17");
			const bool bStars = Area.Ability == TEXT("ARC_A17");
			const bool bNightfall = Area.Ability == TEXT("NGT_A11");
			const bool bAsh = Area.Ability == TEXT("NGT_A15");
			// The published countdown stays at the cast site after the dragon turns or dies.
			const float Pulse = bAsh ? 1.f - (Area.Steps % 20) / 20.f : 0.f;
			const FLinearColor Tint = bAssist && Skill->TelegraphS > 0 ? Visuals.Side(false)
				: bAsh ? FLinearColor(.35f + .55f * Pulse, .49f + .45f * Pulse, 1.f)
				: bNightfall ? FLinearColor(.72f,.55f,1.f) : bHeal ? Mint : bStorm ? FLinearColor(.44f,.85f,1.f)
				: bStars ? FLinearColor(1.f,.61f,.92f) : FLinearColor(1.f,.48f,.2f);
			FVector2D Prior = Center;
			for (int32 I = 0; I <= 64; ++I)
			{
				FVector2D Pixel;
				if (Player->ProjectWorldLocationToScreen(Area.Outline(I, 64), Pixel))
				{
					if (I)
					{
						DrawLine(Prior.X, Prior.Y, Pixel.X, Pixel.Y, FLinearColor::Black, 5.f);
						DrawLine(Prior.X, Prior.Y, Pixel.X, Pixel.Y, Tint, 2.f);
					}
					if (bAsh && I > 1 && I < 63 && (I - 1) % 4 == 0)
					{
						const FVector2D Inward = (Center - Pixel).GetSafeNormal();
						const FVector2D Along(-Inward.Y, Inward.X);
						const FVector2D Tooth = Pixel + Inward * (5. + Pulse * 6.);
						Stroke(Pixel - Along * 3., Tooth, Tint, 2.f);
						Stroke(Pixel + Along * 3., Tooth, Tint, 2.f);
					}
					else if (!bAsh && I < 64 && I % (Skill->TelegraphS > 0 ? 4 : 16) == 0)
					{
						const FVector2D Inward = (Center - Pixel).GetSafeNormal();
						const FVector2D Along(-Inward.Y, Inward.X);
						const FVector2D Tick = Pixel + Inward * (bHeal ? -10. : 10.);
						if (bStars || bHeal)
						{
							Stroke(Pixel - Along * 5., Tick, Tint, 2.f);
							Stroke(Pixel + Along * 5., Tick, Tint, 2.f);
						}
						else if (bStorm)
						{
							Stroke(Pixel + Along * 5., Tick - Along * 2., Tint, 2.f);
							Stroke(Tick - Along * 2., Tick + Along * 4., Tint, 2.f);
							Stroke(Tick + Along * 4., Tick + Inward * 7. - Along * 2., Tint, 2.f);
						}
						else
						{
							Stroke(Pixel, Tick, Tint, 2.f);
						}
					}
					Prior = Pixel;
				}
			}
			const bool bPublic = Skill->TelegraphS > 0;
			const bool bOutside = Center.X < 0 || Center.X >= Canvas->SizeX || Center.Y < 0 || Center.Y >= Canvas->SizeY;
			if (bOutside && !bPublic)
			{
				continue;
			}
			if (!bOutside && Area.Ability == TEXT("FED_A17"))
			{
				for (double X : {-1., 1.})
				{
					for (double Y : {-1., 1.})
					{
						const FVector2D Corner = Center + FVector2D(X,Y) * 18.;
						Stroke(Corner, Corner - FVector2D(10. * X, 0), Tint, 3.f);
						Stroke(Corner, Corner - FVector2D(0, 10. * Y), Tint, 3.f);
					}
				}
			}
			const FString Kind = bHeal ? TEXT("己方") : bStorm ? TEXT("空地") : TEXT("地面");
			const double Seconds = FMath::DivideAndRoundUp(Area.Steps, 2) * .1;
			const FString Message = bNightfall ? FString::Printf(TEXT("夜幕 · 视野降低 30%% · %.1f 秒"), Seconds)
				: FString::Printf(TEXT("%s · %s · %.1f 秒 · %d 批"), *Skill->NameZh, *Kind, Seconds, Area.Pulses);
			const FVector2D Mid(Canvas->SizeX * .5, Canvas->SizeY * .5);
			const FVector2D Direction = (Center - Mid).GetSafeNormal();
			// Reserve both side panels when one warning fits between them.
			const double Margin = Canvas->SizeX >= 2. * HalfWidth + 704. * Scale ? 352. * Scale : 12.;
			const double Left = HalfWidth + Margin;
			const double Right = FMath::Max(Left, Canvas->SizeX - HalfWidth - Margin);
			const double Bottom = FMath::Max(TopLimit, Canvas->SizeY - FMath::Max(164., 274. * Scale));
			FVector2D Aim = Mid + Direction * FMath::Min(
				(Mid.X - HalfWidth) / FMath::Max(.001, FMath::Abs(Direction.X)),
				(Mid.Y - 70.) / FMath::Max(.001, FMath::Abs(Direction.Y)));
			if (!bOutside)
			{
				// Keep the sight line and impact point clear when attacks overlap.
				FVector2D Rim;
				const double Extent = Player->ProjectWorldLocationToScreen(Area.Center + FVector(0, Area.Radius, 0), Rim)
					? FMath::Abs(Rim.X - Center.X) : 0.;
				const double Offset = Extent + HalfWidth + 16.;
				const bool bLeft = Center.X < Mid.X;
				Aim = Center - FVector2D(0, 60.);
				if (bPublic || bHeal)
				{
					// Keep warning cards beyond the rim and away from unit health bars.
					FVector2D Top;
					const double Height = Player->ProjectWorldLocationToScreen(Area.Center + FVector(Area.Radius, 0, 0), Top)
						? FMath::Abs(Top.Y - Center.Y) : Extent;
					const double Gap = Height + 30.;
					if (Center.Y - Gap >= TopLimit && (Center.Y < Mid.Y || Center.Y + Gap > Bottom))
					{
						Aim.Y = Center.Y - Gap;
					}
					else if (Center.Y + Gap <= Bottom)
					{
						Aim.Y = Center.Y + Gap;
					}
					else if ((bLeft && Center.X - Offset >= Left) || (!bLeft && Center.X + Offset <= Right))
					{
						Aim = Center + FVector2D(bLeft ? -Offset : Offset, 0.);
					}
					else
					{
						Aim.Y = Center.Y < Mid.Y ? TopLimit : Bottom;
					}
				}
			}
			FVector2D Label(FMath::Clamp(Aim.X, Left, Right), FMath::Clamp(Aim.Y, TopLimit, Bottom));
			const double Shift = Label.Y > Mid.Y ? -36. : 36.;
			for (int32 Attempt = 0; Attempt < 2 * Labels.Num() + 1; ++Attempt)
			{
				const double Y = Label.Y + ((Attempt + 1) / 2) * (Attempt % 2 ? Shift : -Shift);
				if (Y >= TopLimit && Y <= Bottom && !Labels.ContainsByPredicate([&](const FAreaLabel& Used)
					{ return FMath::Abs(Used.Point.X - Label.X) < 300. && FMath::Abs(Used.Point.Y - Y) < 35.; }))
				{
					Label.Y = Y;
					break;
				}
			}
			Labels.Add(FAreaLabel{Label, Center, Direction, Tint, Message, Area.Pulses, bOutside, bPublic, bHeal});
		}
		// Paint labels last so later outlines and leader lines cannot cover earlier text.
		for (const auto& Item : Labels)
		{
			if (!Item.bOutside)
			{
				Stroke(Item.Point, Item.Center, FLinearColor::Black, 3.f);
				Stroke(Item.Point, Item.Center, Item.Tint, 1.5f);
			}
		}
		for (const auto& Item : Labels)
		{
			const auto Label = Item.Point;
			const auto Tint = Item.Tint;
			const auto Direction = Item.Direction;
			DrawRect({.008f,.016f,.028f,.96f}, Label.X - HalfWidth, Label.Y - 16., HalfWidth * 2., 32.);
			DrawRect(Tint, Label.X - HalfWidth, Label.Y - 16., 4., 32.);
			const FVector2D Mark = Label - FVector2D(HalfWidth - 21., 0.);
			if (Item.bOutside)
			{
				const FVector2D Side(-Direction.Y, Direction.X);
				const FVector2D Tip = Mark + Direction * 9.;
				Stroke(Mark - Direction * 9., Tip, Tint, 2.f);
				Stroke(Tip, Mark + Side * 6., Tint, 2.f);
				Stroke(Tip, Mark - Side * 6., Tint, 2.f);
			}
			else if (Item.bPublic)
			{
				for (int32 Index = 0; Index < Item.Batches; ++Index)
				{
					DrawRect(Tint, Mark.X - 9. + Index * 3., Mark.Y - 6., 2., 12.);
				}
			}
			else
			{
				DrawRect(Tint, Mark.X - 6., Mark.Y - 1., 12., 2.);
				if (Item.bHeal)
				{
					DrawRect(Tint, Mark.X - 1., Mark.Y - 6., 2., 12.);
				}
			}
			DrawText(Item.Message, Tint, Label.X - HalfWidth + 38., Label.Y - 10., nullptr, 1.1f);
		}
		const auto* Navigation = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
		const auto* Bay = Navigation ? Navigation->Bay() : nullptr;
		if (Bay && !Bay->IsOpenField() && Canvas)
		{
			const auto Tide = GetWorld()->GetSubsystem<URealmTideSubsystem>()->Evaluate(Player->BattleView().Step);
			const bool bOpen = Bay->IsOldRoadOpen();
			const FLinearColor Signal = Visuals.Gate(bOpen, Tide.bWarning);
			for (int32 Side : {-1, 1})
			{
				FVector2D Gate;
				if (!Player->ProjectWorldLocationToScreen(FVector(-920., Side * FRealmRoadGraph::Bank, 0.), Gate))
				{
					continue;
				}
				const float GX = Gate.X;
				const float GY = Gate.Y;
				DrawRect({.006f,.018f,.035f,.94f}, GX - 14.f, GY - 12.f, 28.f, 24.f);
				DrawLine(GX - 9.f, GY, GX + 9.f, GY, Signal, 2.f);
				if (bOpen || Tide.bWarning)
				{
					for (float Offset : {-7.f, 7.f})
					{
						DrawLine(GX - Side * 9.f, GY, GX, GY + Offset, Signal, 2.f);
					}
				}
				if (!bOpen)
				{
					DrawLine(GX - Side * 10.f, GY - 9.f, GX - Side * 10.f, GY + 9.f, Signal, 3.f);
				}
			}
		}
		for (const auto& Surface : Player->BattleView().Surfaces)
		{
			const auto VisibleSurface = [&](FVector Point) -> TOptional<FVector>
			{
				const auto Sample = Bay ? Bay->ProjectExistingEffect(Point, Surface.Layer) : TOptional<FVector>(Point);
				if (!Sample || !Fog->Visible(Seat, *Sample, Surface.Layer))
				{
					return {};
				}
				return Sample;
			};
			const bool bFire = Surface.Effect == TEXT("ARC_A08");
			const bool bIce = Surface.Effect == TEXT("ARC_A04");
			const auto Tint = bFire ? FLinearColor(1.f,.38f,.08f) :
				bIce ? FLinearColor(.81f,.97f,1.f) : FLinearColor(.14f,.62f,1.f);
			FVector2D Previous = FVector2D::ZeroVector;
			bool bConnected = false;
			for (int32 I = 0; I <= 64; ++I)
			{
				const double Angle = I * UE_DOUBLE_PI / 32.;
				const double Radius = Surface.Radius * (I % 2 && Surface.bFrozen ? .88 : 1.);
				const FVector Point = Surface.Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.) * Radius;
				FVector2D Pixel = FVector2D::ZeroVector;
				const auto Sample = VisibleSurface(Point);
				const bool bVisible = Sample && Player->ProjectWorldLocationToScreen(*Sample, Pixel);
				if (bVisible && bConnected && (!bIce || Surface.bFrozen || I % 4 < 2))
				{
					DrawLine(Previous.X, Previous.Y, Pixel.X, Pixel.Y, Tint, 2.f);
				}
				if (bVisible)
				{
					Previous = Pixel;
				}
				bConnected = bVisible;
			}
			// Leave the center clear for units. Stay on the visible part of this road layer.
			const auto Center = VisibleSurface(Surface.Center);
			const auto Upper = VisibleSurface(Surface.Center + FVector(Surface.Radius * .42, 0., 0.));
			FVector2D Mark;
			if (!Center || !Player->ProjectWorldLocationToScreen(Upper ? *Upper : *Center, Mark))
			{
				continue;
			}
			const float X = Mark.X;
			const float Y = Mark.Y;
			const bool bUnderpass = Surface.Layer == 1 && (!Bay || !Bay->IsOpenField());
			DrawRect({.006f,.018f,.035f,.92f}, X - 11.f, Y - 11.f, bUnderpass ? 60.f : 22.f, 22.f);
			if (bUnderpass)
			{
				DrawText(TEXT("桥下"), FLinearColor::White, X + 12.f, Y - 10.f);
			}
			auto DrawSymbolLine = [&](float AX, float AY, float BX, float BY)
			{
				DrawLine(X + AX, Y + AY, X + BX, Y + BY, Tint, 1.8f);
			};
			if (bIce)
			{
				DrawSymbolLine(0,-8,0,8);
				DrawSymbolLine(-7,-4,7,4);
				DrawSymbolLine(-7,4,7,-4);
				for (float Side : {-1.f, 1.f})
				{
					DrawSymbolLine(0,Side * 4,3,Side * 7);
					DrawSymbolLine(0,Side * 4,-3,Side * 7);
				}
			}
			else if (bFire)
			{
				DrawSymbolLine(-6,2,-4,-4);
				DrawSymbolLine(-4,-4,-2,-1);
				DrawSymbolLine(-2,-1,1,-8);
				DrawSymbolLine(1,-8,6,1);
				DrawSymbolLine(6,1,5,5);
				DrawSymbolLine(5,5,0,8);
				DrawSymbolLine(0,8,-5,5);
				DrawSymbolLine(-5,5,-6,2);
				DrawSymbolLine(-2,6,1,1);
				DrawSymbolLine(1,1,2,6);
			}
			else
			{
				for (float Side : {-1.f, 1.f})
				{
					DrawSymbolLine(0,-8,Side * 5,1);
					DrawSymbolLine(Side * 5,1,Side * 4,5);
					DrawSymbolLine(Side * 4,5,0,7);
				}
				DrawSymbolLine(-2,1,-1,4);
			}
		}
		for (const auto& Tower : Player->BattleView().Entities)
		{
			FVector2D Pixel;
			if (!Tower.TowerElement.IsNone() && Player->ProjectWorldLocationToScreen(Tower.Location + FVector(0,0,520), Pixel))
			{
				const bool bRain = Tower.TowerElement == TEXT("ARC_A03");
				const bool bBolt = Tower.TowerElement == TEXT("ARC_A05");
				const auto Color = bRain ? FLinearColor(.19f,.7f,1.f) :
					bBolt ? FLinearColor(1.f,.77f,.17f) : FLinearColor::White;
				DrawRect(FLinearColor(.025f,.03f,.08f,.94f), Pixel.X - 12, Pixel.Y - 12, 24, 24);
				DrawText(bRain ? TEXT("雨") : bBolt ? TEXT("雷") : TEXT("冰"), Color, Pixel.X - 8, Pixel.Y - 10, nullptr, 1.2f);
			}
		}
		auto DrawShot = [&](uint32 Source, uint32 Target)
		{
			const auto Start = Fog->CuePosition(Seat, Source);
			const auto End = Fog->CuePosition(Seat, Target);
			FVector2D A, B;
			if (Start && End && Player->ProjectWorldLocationToScreen(*Start + FVector(0,0,190), A)
				&& Player->ProjectWorldLocationToScreen(*End + FVector(0,0,140), B))
			{
				const auto Color = Visuals.Shot();
				DrawLine(A.X, A.Y, B.X, B.Y, Color, 2.f);
				if (Visuals.Options.bReduceFlashes || Visuals.Options.bReduceMotion)
				{
					const FVector2D Axis = (B - A).GetSafeNormal();
					const FVector2D Cross(-Axis.Y, Axis.X);
					for (double Sign : {-1., 1.})
					{
						const FVector2D EndWing = B - Axis * 9. + Cross * Sign * 5.;
						DrawLine(B.X, B.Y, EndWing.X, EndWing.Y, Color, 2.f);
					}
				}
			}
		};
		if (GetNetMode() != NM_Standalone)
		{
			for (const auto& Item : Player->BattleView().Entities)
			{
				for (uint32 Id : Item.ShotTargets)
				{
					DrawShot(Item.Id, Id);
				}
			}
		}
		else if (Combat)
		{
			for (const auto& Shot : Combat->RecentShots())
			{
				DrawShot(Shot.Source, Shot.Target);
			}
		}
		for (const auto& Scout : Player->BattleView().Entities)
		{
			const FString Caption = ReconCaption(Scout, Seat);
			if (Caption.IsEmpty())
			{
				continue;
			}
			const double Radius = Scout.ScanRadius ? Scout.ScanRadius : 145.;
			const FLinearColor Tint = Scout.Owner != Seat ? FLinearColor(1.f,.72f,.32f)
				: Scout.ScanRadius ? Mint : FLinearColor(.62f,.8f,1.f);
			FVector2D Prior = FVector2D::ZeroVector;
			bool bConnected = false;
			for (int32 I = 0; I <= 48; ++I)
			{
				const double Angle = I * UE_DOUBLE_PI / 24.;
				const FVector P = Scout.Location + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.) * Radius;
				FVector2D Pixel;
				if (Player->ProjectWorldLocationToScreen(P, Pixel))
				{
					if (bConnected && (Scout.ScanRadius || I % 2))
					{
						DrawLine(Prior.X, Prior.Y, Pixel.X, Pixel.Y, Tint, 2.f);
					}
					Prior = Pixel;
					bConnected = true;
				}
				else
				{
					bConnected = false;
				}
			}
			FVector2D Label;
			const bool bDetectedEnemy = Scout.Owner != Seat;
			const FVector Anchor = bDetectedEnemy ? Scout.Location : Scout.Location + FVector(0,0,460);
			if (Player->ProjectWorldLocationToScreen(Anchor, Label))
			{
				float Width = 0.f;
				float Height = 0.f;
				GetTextSize(Caption, Width, Height, nullptr, 1.f);
				const float IconWidth = Scout.ScanRadius ? 24.f : 0.f;
				const float Left = Label.X - (Width + IconWidth) * .5f;
				const float Top = bDetectedEnemy ? Label.Y + 17.f : Label.Y - Height - 5.f;
				DrawRect({.008f,.033f,.05f,.94f}, Left - 6.f, Top - 3.f, Width + IconWidth + 12.f, Height + 6.f);
				if (Scout.ScanRadius)
				{
					const float X = Left + 9.f;
					const float Y = Top + Height * .5f;
					for (float Side : {-1.f, 1.f})
					{
						DrawLine(X - 9.f, Y, X - 4.f, Y + Side * 4.f, Tint, 1.5f);
						DrawLine(X - 4.f, Y + Side * 4.f, X + 4.f, Y + Side * 4.f, Tint, 1.5f);
						DrawLine(X + 4.f, Y + Side * 4.f, X + 9.f, Y, Tint, 1.5f);
					}
					DrawRect(Tint, X - 2.f, Y - 2.f, 4.f, 4.f);
				}
				DrawText(Caption, Tint, Left + IconWidth, Top);
			}
		}
		const auto* Production = Player->GetProduction();
		const auto* Conditions = Mode ? Mode->FindComponentByClass<URealmCivilizationComponent>() : nullptr;
		const bool bBulwark = Production && Production->HasTechnology(Seat, TEXT("ARC_T08"));
		const bool bUnderBridge = ARealmBridgeVisual::WantsLower(GetWorld());
		for (const auto& Pair : Fog->Contacts(Seat))
		{
			const auto* Entity = Entities->Find(Pair.Key);
			if (!Entity || Pair.Value.bRemembered || ARealmBridgeVisual::OnOtherLevel(*Entity, bUnderBridge))
			{
				continue;
			}
			const auto* Lamp = Cast<ARealmSoulLamp>(Entity);
			bool bCarrying = false;
			if (Entity->GetDefinitionId() == TEXT("NGT_U09"))
			{
				const auto* Civ = Mode ? Mode->FindComponentByClass<URealmCivilizationComponent>() : nullptr;
				const auto* Row = Player->BattleView().Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Pair.Key; });
				bCarrying = Civ ? Civ->Souls.Carrying(Pair.Key) : Row && Row->bCarryingSoul;
			}
			FVector2D Label;
			if ((Lamp || bCarrying) && Player->ProjectWorldLocationToScreen(Entity->GetActorLocation() + FVector(0,0,bCarrying ? 420. : 230.), Label))
			{
				const FString Caption = Lamp ? FString::Printf(TEXT("%d 席 · 魂灯 %d 秒"), Entity->GetOwnerSeat() + 1,
					FMath::DivideAndRoundUp(Lamp->Remaining, 20)) : TEXT("携行魂灯");
				DrawRect({.01f,.03f,.09f,.9f}, Label.X - 53, Label.Y - 12, 106, 22);
				DrawText(Caption, Pair.Value.bOwned ? Mint : FLinearColor(1.f,.65f,.45f), Label.X - 48, Label.Y - 10);
			}
			const auto* Building = Cast<ARealmBuilding>(Entity);
			const auto* Unit = Cast<ARealmUnit>(Entity);
			const auto& Data = Catalog->GetCatalog();
			const FRealmEntityDefinition* Spec = Building ?
				static_cast<const FRealmEntityDefinition*>(Data.GetBuildings().Find(Entity->GetDefinitionId())) :
				Data.GetUnits().Find(Entity->GetDefinitionId());
			int32 Shield = Unit ? Unit->GetShield() : 0;
			int32 ShieldCapacity = Unit ? Unit->GetShieldCapacity() : 0;
			int32 Slow = Unit ? Unit->AirSlowSteps() : 0;
			int32 Cloud = Unit ? Unit->CloudSteps() : 0;
			int32 Corrosion = Building && Conditions ? Conditions->Abilities.CorrosionSteps(Pair.Key) : 0;
			int32 SlowPercent = Unit ? Unit->AirSlowPercent() : 0;
			bool bShieldWall = Unit && Unit->InShieldWall();
			bool bRestoration = Unit && Pair.Value.bOwned && Conditions && Conditions->Abilities.Protected(Pair.Key);
			bool bRunesArmed = Unit && Unit->RunesArmed();
			int32 Rune = Unit ? Unit->RuneSteps() : 0;
			int32 Bound = Unit ? Unit->BindSteps() : 0;
			int32 Broken = Unit ? Unit->ArmorBreakSteps() : 0;
			int32 Shattered = Unit ? Unit->ShatterSteps() : 0;
			uint8 Fields = Unit && Conditions ? Conditions->Abilities.FieldEffects(*Unit) : 0;
			int32 Stun = Unit ? Unit->StunSteps() : 0;
			bool bDimmed = Conditions && Conditions->Abilities.InNightfall(Entity->GetOwnerSeat(), Pair.Value.Position, Pair.Value.Layer);
			int32 Lock = Unit ? Unit->LockSteps() : 0;
			int32 Rush = Unit ? Unit->RushSteps() : 0;
			int32 MobileSteps = Unit ? Unit->MobileSteps() : 0;
			bool bRushArmed = Unit && Unit->RushArmed();
			int32 Root = Conditions ? Conditions->RootSteps(Pair.Key) : 0;
			int32 HP = Building ? Building->GetHealth() : Unit ? Unit->GetHealth() : 0;
			int32 MaxHP = Unit ? Unit->GetMaxHealth() : Building ? Building->GetMaxHealth() : 0;
			if (!Mode)
			{
				const auto* Item = Player->BattleView().Entities.FindByPredicate([&](const auto& Row) { return Row.Id == Pair.Key; });
				HP = Item ? Item->Health : 0;
				MaxHP = Item ? Item->MaxHealth : 0;
				Shield = Item ? Item->Shield : 0;
				ShieldCapacity = Item ? Item->ShieldCapacity : 0;
				Slow = Item ? Item->AirSlowSteps : 0;
				Cloud = Item ? Item->CloudSteps : 0;
				Corrosion = Item ? Item->CorrosionSteps : 0;
				SlowPercent = Item ? Item->AirSlowPercent : 0;
				bShieldWall = Item && Item->bShieldWall;
				bRestoration = Item && Item->bRestorationWard;
				bRunesArmed = Item && Item->bRunesArmed;
				Rune = Item ? Item->RuneSteps : 0;
				Bound = Item ? Item->BindSteps : 0;
				Broken = Item ? Item->ArmorBreakSteps : 0;
				Shattered = Item ? Item->ShatterSteps : 0;
				Fields = Item ? Item->FieldEffects : 0;
				Stun = Item ? Item->StunSteps : 0;
				bDimmed = Item && Item->bInNightfall;
				Lock = Item ? Item->LockSteps : 0;
				Rush = Item ? Item->RushSteps : 0;
				MobileSteps = Item ? Item->MobileSteps : 0;
				bRushArmed = Item && Item->bRushArmed;
				Root = Item ? Item->RootSteps : 0;
			}
			FVector2D P;
			const auto* Mobile = MobileSteps ? FRealmAbilityResolver::MobileFor(Entity->GetDefinitionId()) : nullptr;
			const bool bSwordFan = Unit && Unit->GetDefinitionId() == TEXT("TAI_U06");
			const bool bBone = Unit && (Unit->GetDefinitionId() == TEXT("NGT_U14") || Unit->GetDefinitionId() == TEXT("NGT_U15"));
			const double BarHeight = Building ? 880. : (bSwordFan || bBone ? 550. : 270.);
			const bool bProtected = bRestoration || Rune || bShieldWall || (Mobile && Mobile->Reduction)
				|| (bBulwark && Pair.Value.bOwned && Entity->GetDefinitionId() == TEXT("ARC_B04"));
			if (!Spec || !HP || !MaxHP || (HP >= MaxHP && !ShieldCapacity && !Slow && !bProtected && !Root
				&& !Cloud && !Corrosion && !Fields && !Bound && !Broken && !Shattered && !bRunesArmed && !Stun && !Rush && !bRushArmed && !Mobile && !Lock && !bDimmed)
				|| !Player->ProjectWorldLocationToScreen(
				Entity->GetActorLocation() + FVector(0,0,BarHeight), P))
			{
				continue;
			}
			if (bSwordFan)
			{
				// Keep the fixed-size health bar clear of the tips even at maximum zoom-out.
				P.Y -= 14.;
			}
			const float Width = Building ? 132.f : 52.f;
			if (bDimmed)
			{
				const float X = P.X + Width * .5f + 12.f;
				const FLinearColor Iris(.76f,.6f,1.f);
				DrawRect(FLinearColor::Black, X - 9.f, P.Y - 6.f, 18.f, 18.f);
				DrawLine(X - 6.f, P.Y, X, P.Y + 4.f, Iris, 2.f);
				DrawLine(X, P.Y + 4.f, X + 6.f, P.Y, Iris, 2.f);
				DrawLine(X, P.Y + 4.f, X, P.Y + 8.f, Iris, 2.f);
			}
			if (Lock)
			{
				DrawRect(FLinearColor::Black, P.X - Width * .5f - 1.f, P.Y - 10.f, Width + 2.f, 6.f);
				DrawRect(FLinearColor(1.f,.72f,.16f), P.X - Width * .5f, P.Y - 9.f,
					Width * (ARealmUnit::LockDuration - Lock) / ARealmUnit::LockDuration, 4.f);
			}
			DrawRect(FLinearColor(.01f,.02f,.03f,.94f), P.X - Width * .5f - 2.f, P.Y - 2.f, Width + 4.f, 10.f);
			DrawRect(Visuals.Side(Pair.Value.bOwned), P.X - Width * .5f,
				P.Y, Width * HP / MaxHP, 6.f);
			if (bAssist && !Pair.Value.bOwned)
			{
				for (int32 I = 1; I < 4; ++I)
				{
					DrawRect(FLinearColor::Black, P.X + Width * (I - 2) * .25f - 1.f, P.Y, 2.f, 6.f);
				}
			}
			if (Root)
			{
				DrawText(FString::Printf(TEXT("扎根 %.1f 秒"), Root * .05), Mint, P.X - 32.f, P.Y - 25.f);
			}
			const FLinearColor Violet(.78f,.61f,1.f);
			if (bRunesArmed || Rune)
			{
				DrawText(Rune ? FString::Printf(TEXT("符文甲 %.1f 秒"), Rune * .05) : FString(TEXT("符文待发")), Violet, P.X - 35.f, P.Y - 25.f);
			}
			if (Stun)
			{
				const FLinearColor Gold(1.f,.82f,.26f);
				const float Y = P.Y - 14.f - (Root || Rune || bRunesArmed ? 21.f : 0.f) - (Broken ? 21.f : 0.f) - (Shattered ? 21.f : 0.f);
				for (int32 I = 0; I < 16; ++I)
				{
					const float A = I * PI / 8.f;
					const float B = (I + 1) * PI / 8.f;
					DrawLine(P.X - 18.f + 12.f * FMath::Cos(A), Y + 5.f * FMath::Sin(A),
						P.X - 18.f + 12.f * FMath::Cos(B), Y + 5.f * FMath::Sin(B), Gold, 2.f);
				}
				DrawText(FString::Printf(TEXT("%.1f 秒"), Stun * .05), Gold, P.X, Y - 10.f);
			}
			if (Mobile && Mobile->IntervalReduction)
			{
				const float Y = P.Y - 26.f - (Stun ? 21.f : 0.f) - (Broken ? 21.f : 0.f) - (Shattered ? 21.f : 0.f);
				DrawText(FString::Printf(TEXT("间隔 -%d%%"), Mobile->IntervalReduction), Mint, P.X - 30.f, Y);
			}
			if (Mobile && Mobile->SpeedBonus)
			{
				DrawText(FString::Printf(TEXT("» +%d%%"), Mobile->SpeedBonus), Mint, P.X - 30.f, P.Y + (Bound ? 31.f : 10.f));
			}
			if (Rush || bRushArmed)
			{
				const FString Speed = Rush ? FString::Printf(TEXT("» %.1f"), Rush * .05) : FString();
				DrawText(Speed + (bRushArmed ? TEXT(" +35") : TEXT("")), Mint, P.X - 30.f, P.Y + (Bound ? 31.f : 10.f));
			}
			if (Corrosion)
			{
				DrawText(FString::Printf(TEXT("腐蚀 %.1f 秒"), Corrosion * .05), FLinearColor(.59f,.93f,.35f), P.X - 35.f, P.Y - 25.f);
			}
			if (Fields)
			{
				FString LabelText;
				using F = FRealmAbilityResolver;
				if (Fields & F::Roar) { LabelText += TEXT(" 咆哮"); }
				if (Fields & F::Law) { LabelText += TEXT(" 守律"); }
				if (Fields & F::Jam) { LabelText += TEXT(" 干扰"); }
				if (Fields & F::Wither) { LabelText += TEXT(" 凋零"); }
				if (Fields & F::Vines) { LabelText += TEXT(" 缠绕"); }
				if (Fields & F::Rebuild) { LabelText += TEXT(" 重构"); }
				if (Fields & F::Shelter)
				{
					LabelText += TEXT(" 庇护");
				}
				if (Fields & F::Escort)
				{
					LabelText += TEXT(" 护航火力");
				}
				DrawText(LabelText, FLinearColor(.95f,.83f,.53f), P.X - 35.f, P.Y + 53.f);
			}
			if (Shattered)
			{
				const float Y = P.Y - 25.f - (Rune || bRunesArmed || Root ? 21.f : 0.f) - (Broken ? 21.f : 0.f);
				DrawText(FString::Printf(TEXT("碎甲 穿甲+20%% %.1f 秒"), Shattered * .05),
					FLinearColor(1.f,.58f,.26f), P.X - 60.f, Y);
			}
			if (Broken)
			{
				const FLinearColor Amber(1.f,.65f,.24f);
				DrawText(FString::Printf(TEXT("破罡 %.1f 秒"), Broken * .05), Amber, P.X - 32.f, P.Y - (Rune || bRunesArmed || Root ? 46.f : 25.f));
			}
			if (Bound)
			{
				DrawText(FString::Printf(TEXT("定身 %.1f 秒"), Bound * .05), Violet, P.X - 32.f, P.Y + 10.f);
				for (float Side : {-1.f, 1.f})
				{
					const float X = P.X + Side * 36.f;
					DrawLine(X, P.Y + 10.f, X, P.Y + 25.f, Violet, 2.f);
					DrawLine(X, P.Y + 25.f, X - Side * 6.f, P.Y + 25.f, Violet, 2.f);
				}
			}
			if (bRestoration)
			{
				const float X = P.X - Width * .5f - 30.f;
				DrawRect(FLinearColor(.01f,.02f,.03f,.94f), X - 8.f, P.Y - 5.f, 16.f, 16.f);
				DrawRect(Mint, X - 5.f, P.Y + 1.5f, 10.f, 3.f);
				DrawRect(Mint, X - 1.5f, P.Y - 2.f, 3.f, 10.f);
			}
			if (bProtected || Root)
			{
				const float X = P.X - Width * .5f - 12.f;
				const FLinearColor Ward(.54f,.84f,1.f);
				DrawRect(FLinearColor(.01f,.02f,.03f,.94f), X - 8.f, P.Y - 5.f, 16.f, 16.f);
				for (float Y : {P.Y - 2.f, P.Y + 3.f})
				{
					DrawLine(X - 5.f, Y, X, Y + 3.f, Ward, 2.f);
					DrawLine(X, Y + 3.f, X + 5.f, Y, Ward, 2.f);
				}
			}
			if (ShieldCapacity > 0)
			{
				const FLinearColor Glass(.54f,.84f,1.f);
				const float X = P.X - Width * .5f;
				DrawRect(FLinearColor(.01f,.02f,.03f,.94f), X - 2.f, P.Y - 10.f, Width + 4.f, 8.f);
				DrawRect(Glass, X, P.Y - 8.f, Width * Shield / ShieldCapacity, 4.f);
				DrawLine(X - 10.f, P.Y - 6.f, X - 4.f, P.Y - 6.f, Glass, 2.f);
				DrawLine(X - 7.f, P.Y - 9.f, X - 7.f, P.Y - 3.f, Glass, 2.f);
			}
			if (Cloud)
			{
				DrawText(FString::Printf(TEXT("缓行云结 -20%% %.1f 秒"), Cloud * .05), FLinearColor(.5f,.9f,1.f),
					P.X - 60.f, P.Y - (Slow ? 54.f : 32.f));
			}
			if (Slow > 0)
			{
				DrawText(FString::Printf(TEXT("空速 -%d%% %.1f 秒"), SlowPercent, Slow * .05), FLinearColor::White, P.X - 52.f, P.Y - 32.f);
			}
		}
	}
	if (const auto Drag = Player->GetDragRect())
	{
		const FVector2D A = Drag->Min;
		const FVector2D B = Drag->Max;
		DrawRect({.12f, .85f, .68f, .13f}, A.X, A.Y, B.X - A.X, B.Y - A.Y);
		DrawLine(A.X, A.Y, B.X, A.Y, Mint, 2);
		DrawLine(B.X, A.Y, B.X, B.Y, Mint, 2);
		DrawLine(B.X, B.Y, A.X, B.Y, Mint, 2);
		DrawLine(A.X, B.Y, A.X, A.Y, Mint, 2);
	}
	const TArray<FVector> Path = Player->GetWaypoints();
	for (int32 Index = 1; Index < Path.Num(); ++Index)
	{
		FVector2D A, B;
		if (Player->ProjectWorldLocationToScreen(Path[Index - 1], A) && Player->ProjectWorldLocationToScreen(Path[Index], B))
		{
			DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor::Black, 3.f);
			DrawLine(A.X, A.Y, B.X, B.Y, Mint, 1.5f);
			DrawRect(FLinearColor::Black, B.X - 6, B.Y - 6, 12, 12);
			DrawRect(Mint, B.X - 4, B.Y - 4, 8, 8);
		}
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const auto* Job = Rules.Current(Player->GetSeatId());
	const auto Selected = Player->GetSelectedIds();
	if (Selected.Num() == 1 && Rules.GetData())
	{
		const auto* Gun = Cast<ARealmUnit>(Registry->Find(Selected[0]));
		if (Gun && Gun->GetDefinitionId() == TEXT("FED_U08"))
		{
			const auto* Row = Player->BattleView().Entities.FindByPredicate([Gun](const auto& Item) { return Item.Id == Gun->GetEntityId(); });
			const bool bBraced = Player->HasAuthority() ? Gun->Braced() : Row && Row->bSiegeLocked && !Row->DeploySteps;
			const auto* Cannon = Rules.GetData()->GetCatalog().FindUnit(Gun->GetDefinitionId());
			if (Cannon)
			{
				const double Reach = Cannon->RangeCm + (bBraced ? ARealmUnit::SiegeBonusCm : 0.);
				const FLinearColor Tint = bBraced ? FLinearColor(1.f,.76f,.27f) : Mint;
				FVector2D Prior = FVector2D::ZeroVector;
				bool bPrior = false;
				for (int32 Index = 0; Index <= 96; ++Index)
				{
					const double Angle = Index * UE_DOUBLE_PI / 48.;
					const FVector Point = Gun->GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.) * Reach;
					FVector2D Pixel;
					if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
					{
						bPrior = false;
						continue;
					}
					if (bPrior)
					{
						DrawLine(Prior.X, Prior.Y, Pixel.X, Pixel.Y, FLinearColor::Black, 4.f);
						DrawLine(Prior.X, Prior.Y, Pixel.X, Pixel.Y, Tint, 2.f);
					}
					Prior = Pixel;
					bPrior = true;
				}
			}
		}
	}
	bool bPreview = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsControlDown();
#if WITH_DEV_AUTOMATION_TESTS
	bPreview |= TestDashAim.IsSet();
#endif
	if (Selected.Num() == 1 && Player->BlueprintId.IsNone() && bPreview)
	{
		const auto* Source = Registry->Find(Selected[0]);
		const auto* Burst = Source ? FRealmAbilityResolver::BurstFor(Source->GetDefinitionId()) : nullptr;
		const auto* Dash = Source ? FRealmAbilityResolver::DashFor(Source->GetDefinitionId()) : nullptr;
		float MouseX = 0.f, MouseY = 0.f;
		bool bHasAim = Player->GetMousePosition(MouseX, MouseY);
#if WITH_DEV_AUTOMATION_TESTS
		if (TestDashAim)
		{
			MouseX = TestDashAim->X;
			MouseY = TestDashAim->Y;
			bHasAim = true;
		}
#endif
		if (Dash && bHasAim)
		{
			const auto Goal = Player->SkillGroundPoint({MouseX, MouseY}, Selected[0]);
			FVector2D Start;
			const FVector Origin = Source->GetActorLocation();
			if (Player->ProjectWorldLocationToScreen(Origin, Start))
			{
				const auto* Unit = CastChecked<ARealmUnit>(Source);
				const auto* Row = Player->HasAuthority() ? nullptr : Player->BattleView().Entities.FindByPredicate(
					[Source](const auto& Item) { return Item.Id == Source->GetEntityId(); });
				const int32 Remaining = Row ? Row->AbilityCooldown : Unit->CombatSkillCooldown();
				const int32 Bound = Row ? Row->BindSteps : Unit->BindSteps();
				const int32 Stunned = Row ? Row->StunSteps : Unit->StunSteps();
				const bool bInRange = Goal && Dash->InRange(Origin, *Goal);
				const bool bWaiting = Remaining || Bound || Stunned;
				const bool bOccupied = bInRange && FRealmPlacement::VisibleUnitAtLanding(*Unit, *Goal);
				const FLinearColor Color = (!bInRange || bOccupied) ? FLinearColor(1.f,.17f,.12f)
					: bWaiting ? FLinearColor(1.f,.67f,.16f) : Mint;
				FString Hint;
				if (!Goal)
				{
					Hint = TEXT("请选择同层地面");
				}
				else if (!bInRange)
				{
					Hint = FVector::DistSquared2D(Origin, *Goal) < 1. ? TEXT("请选择其他落点")
						: FString::Printf(TEXT("超出 %d 米"), Dash->RangeCm / 100);
				}
				else if (bOccupied)
				{
					Hint = TEXT("落点已被占用");
				}
				else if (bWaiting)
				{
					const TCHAR* Status = Stunned ? TEXT("眩晕") : Bound ? TEXT("定身") : TEXT("冷却");
					Hint = FString::Printf(TEXT("%s %.1f 秒"), Status, (Stunned ? Stunned : Bound ? Bound : Remaining) * .05);
				}
				else
				{
					Hint = FString::Printf(TEXT("%.1f / %d 米"), FVector::Dist2D(Origin, *Goal) / 100., Dash->RangeCm / 100);
				}
				DrawLine(Start.X, Start.Y, MouseX, MouseY, FLinearColor::Black, 4.f);
				DrawLine(Start.X, Start.Y, MouseX, MouseY, Color, 2.f);
				DrawRect(FLinearColor::Black, MouseX - 5, MouseY - 5, 10, 10);
				DrawRect(Color, MouseX - 3, MouseY - 3, 6, 6);
				float Width, Height;
				GetTextSize(Hint, Width, Height, nullptr, 1.f);
				const float X = MouseX + Width + 32.f < Canvas->SizeX ? MouseX + 14.f : MouseX - Width - 30.f;
				const float Y = FMath::Clamp(MouseY - Height * .5f - 4.f, 0.f, FMath::Max(0.f, Canvas->SizeY - Height - 8.f));
				DrawRect(FLinearColor(.008f,.022f,.034f,.96f), X, Y, Width + 16.f, Height + 8.f);
				DrawText(Hint, Color, X + 8.f, Y + 4.f);
			}
		}
		else if (Source && Source->GetDefinitionId() == TEXT("NGT_U11") && bHasAim)
		{
			if (const auto Aim = Player->SkillGroundPoint({MouseX, MouseY}, Selected[0]))
			{
				FRealmAreaCue Preview;
				Preview.Center = *Aim;
				Preview.Radius = FRealmAbilityResolver::NightfallRadius;
				const auto Color = FVector::Dist2D(*Aim, Source->GetActorLocation()) <= 1300. ? Mint : FLinearColor::Red;
				FVector2D Previous = FVector2D::ZeroVector;
				for (int32 Index = 0; Index <= 32; ++Index)
				{
					FVector2D Pixel;
					if (!Player->ProjectWorldLocationToScreen(Preview.Outline(Index, 32), Pixel))
					{
						break;
					}
					if (Index)
					{
						DrawLine(Previous.X, Previous.Y, Pixel.X, Pixel.Y, Color, 2.f);
					}
					Previous = Pixel;
				}
			}
		}
		else if (Burst && Burst->Directed() && bHasAim)
		{
			const auto Aim = Player->SkillGroundPoint({MouseX, MouseY}, Selected[0]);
			const FVector Base(Source->GetActorLocation().X, Source->GetActorLocation().Y, 0.);
			const FVector Forward = Aim ? (*Aim - Base).GetSafeNormal2D() : FVector::ZeroVector;
			if (Aim && (!Forward.IsZero() || Burst->Shape == FRealmGroundBurst::EShape::Rain))
			{
				const auto* Cannon = Burst->Shape == FRealmGroundBurst::EShape::Rain && Catalog
					? Catalog->GetCatalog().FindUnit(Source->GetDefinitionId()) : nullptr;
				const bool bTooFar = Cannon && !FRealmGroundBurst::InRainRange(Base, *Aim, Cannon->RangeCm);
				const FLinearColor AimColor = bTooFar ? FLinearColor(1.f,.17f,.12f) : Mint;
				auto Edge = [&](FVector From, FVector To)
				{
					FVector2D Start, End;
					if (Player->ProjectWorldLocationToScreen(From, Start) && Player->ProjectWorldLocationToScreen(To, End))
					{
						DrawLine(Start.X, Start.Y, End.X, End.Y, FLinearColor::Black, 4.f);
						DrawLine(Start.X, Start.Y, End.X, End.Y, AimColor, 2.f);
					}
				};
				const FVector Axis = Forward * Burst->Radius;
				if (Burst->IsSalvo())
				{
					const bool bRun = Burst->Shape == FRealmGroundBurst::EShape::BombRun;
					const int32 Rings = bRun ? FRealmGroundBurst::SalvoCount : 1;
					if (bRun)
					{
						Edge(Base, Base + Axis * (2 * Rings));
					}
					for (int32 I = 0; I < Rings; ++I)
					{
						const FVector Center = Burst->ImpactPoint(Base, *Aim, I);
						FVector2D Mark;
						if (Player->ProjectWorldLocationToScreen(Center, Mark))
						{
							const FString Label = bRun ? FString::FromInt(I + 1)
								: bTooFar ? FString::Printf(TEXT("超出 %.0f 米"), Cannon->RangeCm / 100.)
								: FString::Printf(TEXT("%d 轮"), FRealmGroundBurst::SalvoCount);
							float Width, Height;
							GetTextSize(Label, Width, Height, nullptr, 1.f);
							DrawRect({.008f,.022f,.034f,.96f}, Mark.X - Width * .5f - 2.f, Mark.Y - Height * .5f - 1.f, Width + 4.f, Height + 2.f);
							DrawText(Label, AimColor, Mark.X - Width * .5f, Mark.Y - Height * .5f);
						}
						const FVector Arm(Burst->Radius, 0., 0.);
						FVector Previous = Center + Arm;
						for (int32 Angle = 15; Angle <= 360; Angle += 15)
						{
							const FVector Next = Center + Arm.RotateAngleAxis(Angle, FVector::UpVector);
							Edge(Previous, Next);
							Previous = Next;
						}
					}
				}
				else if (Burst->Shape == FRealmGroundBurst::EShape::Cone)
				{
					FVector Previous = Base;
					for (int32 Angle = -45; Angle <= 45; Angle += 5)
					{
						const FVector Next = Base + Axis.RotateAngleAxis(Angle, FVector::UpVector);
						Edge(Previous, Next);
						Previous = Next;
					}
					Edge(Previous, Base);
				}
				else
				{
					const FVector Wing = FVector(-Forward.Y, Forward.X, 0.) * Burst->HalfWidth;
					Edge(Base + Wing, Base + Wing + Axis);
					Edge(Base - Wing, Base - Wing + Axis);
					Edge(Base - Wing + Axis, Base + Wing + Axis);
					Edge(Base - Wing, Base + Wing);
				}
			}
		}
	}
	const auto* Civ = Mode ? Mode->FindComponentByClass<URealmCivilizationComponent>() : nullptr;
	const auto* Camp = Civ && Selected.Num() == 1 ? Civ->Workshops.Find(Selected[0]) : nullptr;
	const bool bCampPreview = Camp && Player->BlueprintId.IsNone() && (Camp->Phase == ERealmCampPhase::Deploying
		|| (Camp->Phase == ERealmCampPhase::Travelling && FSlateApplication::IsInitialized()
			&& FSlateApplication::Get().GetModifierKeys().IsControlDown()));
	if (Rules.GetData() && (Job || bCampPreview || !Player->BlueprintId.IsNone()))
	{
		const FName Building = bCampPreview ? FName(TEXT("EMR_B03")) : Job ? Job->Definition : Player->BlueprintId;
		const auto* Spec = Rules.GetData()->GetCatalog().GetBuildings().Find(Building);
		const auto Picked = bCampPreview ? (Camp->Phase == ERealmCampPhase::Deploying ? TOptional<FIntPoint>(Camp->Cell) : Player->BuildCell())
			: Job ? TOptional<FIntPoint>(Job->Cell) : Player->BuildCell();
		const bool bOutpost = Building.ToString().EndsWith(TEXT("_B10"));
		if (bOutpost && !Job)
		{
			for (const auto& Site : Rules.ExpansionSites())
			{
				const FVector Point = FRealmPlacement::Center(Site.Key);
				FVector2D Pixel;
				if (Site.Value && Fog->Visible(Player->GetSeatId(), Point, 0) && Player->ProjectWorldLocationToScreen(Point, Pixel))
				{
					DrawLine(Pixel.X - 12, Pixel.Y, Pixel.X + 12, Pixel.Y, Mint, 3.f);
					DrawLine(Pixel.X, Pixel.Y - 12, Pixel.X, Pixel.Y + 12, Mint, 3.f);
					DrawText(TEXT("据点落位"), Mint, Pixel.X + 16, Pixel.Y - 9);
				}
			}
		}
		for (uint32 Id : Registry->VisibleIds(Player->GetSeatId()))
		{
			const auto* Entity = Registry->Find(Id);
			const auto Name = Entity->GetDefinitionId().ToString();
			const bool bHub = Entity->GetOwnerSeat() == Player->GetSeatId()
				&& (Name.EndsWith(TEXT("_B01")) || Name.EndsWith(TEXT("_B10")));
			if (bOutpost || (bCampPreview ? Id != Selected[0] : !bHub))
			{
				continue;
			}
			const double Range = bCampPreview ? FRealmMobileWorkshop::ReachCm : Name.EndsWith(TEXT("_B01")) ? 3600. : 2400.;
			TOptional<FVector2D> Previous;
			for (int32 I = 0; I <= 96; ++I)
			{
				const double Angle = I * UE_DOUBLE_TWO_PI / 96.;
				FVector2D P;
				if (!Player->ProjectWorldLocationToScreen(Entity->GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.) * Range, P))
				{
					Previous.Reset();
					continue;
				}
				if (Previous)
				{
					DrawLine(Previous->X, Previous->Y, P.X, P.Y, Mint, 2.f);
				}
				Previous = P;
			}
		}
		if (Spec && Picked)
		{
			const bool bLegal = bCampPreview ? Civ->Workshops.CanDeploy(Selected[0], *Picked)
				: Rules.Check(Player->GetSeatId(), Building, *Picked) == ERealmPlacementResult::Allowed;
			const bool bBuilding = Job && !bCampPreview;
			FLinearColor Shade = bBuilding ? FLinearColor(1.f,.69f,.17f,.6f) :
				bLegal ? FLinearColor(.16f,1.f,.61f,.57f) : FLinearColor(.96f,.18f,.11f,.64f);
			if (bAssist && !bBuilding)
			{
				Shade = Visuals.Side(bLegal).CopyWithNewOpacity(.62f);
			}
			for (int32 X = 0; X < Spec->Grid.X; ++X)
			{
				for (int32 Y = 0; Y < Spec->Grid.Y; ++Y)
				{
					const auto Point = FRealmPlacement::Center(*Picked + FIntPoint(X - Spec->Grid.X / 2, Y - Spec->Grid.Y / 2));
					FVector2D A, B;
					Player->ProjectWorldLocationToScreen(Point + FVector(96,-96,0), A);
					Player->ProjectWorldLocationToScreen(Point + FVector(-96,96,0), B);
					DrawRect(Shade, A.X, A.Y, B.X - A.X, B.Y - A.Y);
					if (bAssist && !bLegal && !bBuilding)
					{
						DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor::Black, 1.5f);
						DrawLine(B.X, A.Y, A.X, B.Y, FLinearColor::Black, 1.5f);
					}
				}
			}
		}
	}
	const bool bInspectRoad = ARealmBridgeVisual::WantsLower(GetWorld());
	for (uint32 Id : Selected)
	{
		const ARealmEntity* Entity = Registry->Find(Id);
		if (!Entity || ARealmBridgeVisual::OnOtherLevel(*Entity, bInspectRoad))
		{
			continue;
		}
		const FVector Center = Entity->GetActorLocation();
		const double Radius = Entity->GetDefinitionId() == TEXT("EMR_U09") ? 260. : Entity->GetPickRadius() + 35.;
		FVector2D Origin, AxisX, AxisY;
		if (!Player->ProjectWorldLocationToScreen(Center, Origin)
			|| !Player->ProjectWorldLocationToScreen(Center + FVector(Radius, 0., 0.), AxisX)
			|| !Player->ProjectWorldLocationToScreen(Center + FVector(0., Radius, 0.), AxisY))
		{
			continue;
		}
		// Fixed orthographic projection is affine. Project three points per ring.
		FVector2D Previous = AxisY;
		for (int32 I = 1; I <= 24; ++I)
		{
			const double Angle = UE_DOUBLE_TWO_PI * I / 24.;
			const FVector2D Pixel = Origin + (AxisX - Origin) * FMath::Sin(Angle) + (AxisY - Origin) * FMath::Cos(Angle);
			DrawLine(Previous.X, Previous.Y, Pixel.X, Pixel.Y, FLinearColor::Black, 4);
			DrawLine(Previous.X, Previous.Y, Pixel.X, Pixel.Y, Mint, 2);
			Previous = Pixel;
		}
	}
}
