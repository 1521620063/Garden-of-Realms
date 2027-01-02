#include "UI/RealmTideWarning.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Commands/RealmPlayerController.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Sound/SoundWave.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UI/RealmUserSettings.h"
#include "UI/RealmBattleVisuals.h"

namespace
{
float BellVolume(const UWorld* World)
{
	return .7f * URealmUserSettings::For(World).Gain(&FRealmLocalOptions::Effects);
}
}

void URealmTideWarning::NativeConstruct()
{
	Super::NativeConstruct();
	GetGameInstance()->GetSubsystem<URealmUserSettings>()->OnOptionsApplied.AddUObject(this, &URealmTideWarning::UpdateBellVolume);
	// Background viewports can skip Slate ticks while the match continues.
	RefreshSignal();
	GetWorld()->GetTimerManager().SetTimer(SignalTimer, this, &URealmTideWarning::RefreshSignal, .05f, true);
}

void URealmTideWarning::NativeDestruct()
{
	if (auto* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SignalTimer);
	}
	if (auto* Settings = UGameInstance::GetSubsystem<URealmUserSettings>(GetGameInstance()))
	{
		Settings->OnOptionsApplied.RemoveAll(this);
	}
	if (ActiveBell.IsValid())
	{
		ActiveBell->Stop();
		ActiveBell.Reset();
	}
	Super::NativeDestruct();
}

void URealmTideWarning::UpdateBellVolume()
{
	if (ActiveBell.IsValid())
	{
		const float Volume = BellVolume(GetWorld());
		if (Volume > 0.f)
		{
			ActiveBell->SetVolumeMultiplier(Volume);
		}
		else
		{
			ActiveBell->Stop();
			ActiveBell.Reset();
		}
	}
}

void URealmTideWarning::RefreshSignal()
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Bay = Nav->Bay();
	if (!Player || !Bay || Bay->IsOpenField() || Player->IsEliminated())
	{
		Caption.Reset();
		Seconds = INDEX_NONE;
		return;
	}

	auto* Clock = GetWorld()->GetSubsystem<URealmTideSubsystem>();
	const auto Tide = Clock->Evaluate(Player->HasAuthority() ? Nav->SimulationStep() : Player->BattleView().Step);
	const bool bPassable = Bay->IsOldRoadOpen();
	if (StationBell && Clock->ConsumeStationBell(Tide, bPassable))
	{
		// Consume the warning even when muted so unmuting never replays it.
		const float Volume = BellVolume(GetWorld());
		if (Volume > 0.f)
		{
			ActiveBell = UGameplayStatics::SpawnSound2D(this, StationBell, Volume);
		}
	}

	// A manually switched road has no scheduled time for the next transition.
	const int32 Left = bPassable == Tide.bOpen ? FMath::DivideAndRoundUp(Tide.StepsLeft, 20) : 0;
	if (Left == Seconds && bOpen == bPassable && bWarning == Tide.bWarning)
	{
		return;
	}
	Seconds = Left;
	bOpen = bPassable;
	bWarning = Tide.bWarning;
	const TCHAR* Road = TEXT("桥下旧路");
	if (!Seconds)
	{
		Caption = bOpen ? TEXT("桥下旧路　已开放") : TEXT("桥下旧路　已关闭");
	}
	else if (bOpen)
	{
		Caption = FString::Printf(TEXT("%s通行　%d 秒后关闭"), Road, Seconds);
	}
	else if (bWarning)
	{
		Caption = FString::Printf(TEXT("界潮预警　%s %d 秒后开放"), Road, Seconds);
	}
	else
	{
		Caption = FString::Printf(TEXT("%s关闭　%d 秒后开放"), Road, Seconds + 30);
	}
}

int32 URealmTideWarning::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	if (Caption.IsEmpty())
	{
		return Layer;
	}
	// Leave room below the battle toolbar. Keep the lettering legible in small PIE windows.
	const float Scale = FMath::Max(1.f, FRealmBattleVisuals::MinTideScale / Geometry.GetAccumulatedLayoutTransform().GetScale());
	const FVector2f Size(348.f, FRealmBattleVisuals::TideHeight);
	const FVector2f Origin((Geometry.GetLocalSize().X - Size.X * Scale) * .5f, FRealmBattleVisuals::TideTop);
	const auto Panel = Geometry.MakeChild(Size, FSlateLayoutTransform(Scale, Origin));
	const FRealmBattleVisuals Visuals{URealmUserSettings::For(GetWorld())};
	const FLinearColor Signal = Visuals.Gate(bOpen, bWarning);
	auto Box = [&](FVector2D Offset, FVector2D Extent, FLinearColor Color)
	{
		FSlateDrawElement::MakeBox(Elements, ++Layer, Panel.ToPaintGeometry(FVector2f(Extent),
			FSlateLayoutTransform(FVector2f(Offset))), FCoreStyle::Get().GetBrush("WhiteBrush"),
			ESlateDrawEffect::None, Color);
	};
	Box({}, FVector2D(Size), {.006f,.018f,.035f,.96f});
	Box({}, {4, Size.Y}, Signal);
	Box({43, 8}, {1, 22}, {.15f,.25f,.28f});
	if (bWarning && !bOpen && !Visuals.Options.bReduceMotion)
	{
		Box({4, Size.Y - 2}, {(Size.X - 4.) * Seconds / 30., 2}, Signal);
	}
	FSlateDrawElement::MakeText(Elements, ++Layer, Panel.ToPaintGeometry(FVector2f(290, 28),
		FSlateLayoutTransform(FVector2f(54, 7))), Caption,
		FCoreStyle::GetDefaultFontStyle("Bold", 14), ESlateDrawEffect::None, Signal);

	FPaintContext Paint(Panel, Cull, Elements, Layer, Style, bEnabled);
	auto Line = [&](FVector2D A, FVector2D B)
	{
		UWidgetBlueprintLibrary::DrawLine(Paint, A, B, Signal, true, 2.f);
	};
	Line({13,19}, {33,19});
	if (!bOpen)
	{
		Line({33,9}, {33,29});
	}
	if (bOpen || bWarning)
	{
		Line({22,12}, {29,19});
		Line({22,26}, {29,19});
	}
	if (bOpen)
	{
		Line({20,12}, {13,19});
		Line({20,26}, {13,19});
	}
	return Paint.MaxLayer;
}
