#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/FileManager.h"
#include "Core/RealmLayout.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayCausewayViewport, "GardenOfRealms.Art.BayCausewayViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBayCausewayViewport
{
const FVector Center(12500., 0., 10.);
const FVector MineSite(12500., 0., 0.);
constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 WidthCount = UE_ARRAY_COUNT(Widths);

template <typename T>
T* Panel(UWorld* World)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, T::StaticClass(), true);
	return Widgets.Num() == 1 ? Cast<T>(Widgets[0]) : nullptr;
}

class FSequence : public IAutomationLatentCommand
{
public:
	explicit FSequence(FAutomationTestBase& InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		const double Now = GetCurrentRunTime();
		if (Now > Next + 30.)
		{
			Test.AddError(FString::Printf(TEXT("Causeway viewport stalled at %d %s"), Index, *Pending));
			return Finish();
		}
		if (Now < Next || FScreenshotRequest::IsScreenshotRequested())
		{
			return false;
		}
		if (!Pending.IsEmpty())
		{
			if (IFileManager::Get().FileSize(*Pending) <= 0)
			{
				return false;
			}
			Pending.Reset();
		}
		if (Index == 4 * WidthCount)
		{
			return Finish();
		}
		auto* World = AutomationCommon::GetAnyGameWorld();
		if (!World)
		{
			return false;
		}
		if (Index < 0)
		{
			auto* Menu = Panel<URealmBootMenu>(World);
			if (!Menu)
			{
				return false;
			}
			Menu->OpenSetup();
			auto* Setup = Panel<URealmMatchSetup>(World);
			Index = 0;
			Next = Now + .6;
			return !Test.TestTrue(TEXT("Launch BAY with a central rich deposit"), Setup && Setup->SelectBattle(TEXT("BAY"), Seats, TEXT("FED"), 0)
				&& Setup->LaunchSelected());
		}
		auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		auto* View = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Mode = World->GetAuthGameMode();
		auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		if (!View || !Harvest || !Nav || !Nav->Bay() || !Nav->SimulationStep())
		{
			return false;
		}
		if (!Camera.IsValid() && !Prepare(*Player, *View, *Nav))
		{
			return true;
		}
		if (!Test.TestTrue(TEXT("Causeway, rich mine and scout retained"), Causeway.IsValid() && Mine.IsValid() && Scout.IsValid()))
		{
			return Finish();
		}

		const int32 Width = Widths[Index % WidthCount];
		const bool bOpen = Index >= 2 * WidthCount;
		const double Direction = (Index / WidthCount) % 2 == 0 ? 1. : -1.;
		const FVector Stop(Center.X + 470. * Direction, 720. * Direction, 0.);
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Width);
			View->FocusGround(Center);
			Nav->Bay()->SetOldRoad(bOpen);
			// Stage each pass clear of the deposit. Short strides let the real
			// wheel rig face down the lane before we freeze the composition.
			const FVector Here = Scout->GetActorLocation();
			if (!FMath::IsNearlyEqual(Here.X, Stop.X, .5))
			{
				Scout->SetActorLocation({Stop.X, -1800. * Direction, 0.});
				return false;
			}
			if (FMath::Abs(Stop.Y - Here.Y) > 180.)
			{
				Scout->SetActorLocation(Here + FVector(0., 180. * Direction, 0.));
				return false;
			}
			Scout->SetActorLocation(Stop);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bSettling = true;
			Next = Now + .55;
			return false;
		}

		const FString Label = FString::Printf(TEXT("%s-%s-%dm"), bOpen ? TEXT("Open") : TEXT("Normal"),
			Direction > 0. ? TEXT("Eastbound") : TEXT("Westbound"), Width);
		Test.AddInfo(Label);
		Test.TestEqual(TEXT("Requested old road state"), Nav->Bay()->IsOldRoadOpen(), bOpen);
		Test.TestTrue(TEXT("Requested camera width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1));
		FVector2D Pixel = FVector2D::ZeroVector;
		Test.TestTrue(TEXT("Causeway deposit centered"), Player->ProjectWorldLocationToScreen(MineSite, Pixel)
			&& (Pixel - ScreenCenter).Size() < 3.);

		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		auto Visible = [&Hidden](const UStaticMeshComponent* Mesh)
		{
			return Mesh && Mesh->GetStaticMesh() && Mesh->IsRegistered() && Mesh->IsVisible()
				&& !Mesh->bHiddenInGame && !Mesh->GetOwner()->IsHidden() && !Hidden.Contains(Mesh->GetPrimitiveSceneId());
		};
		auto Part = [](AActor& Actor, FName Tag)
		{
			const auto Pieces = Actor.GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
		};
		for (const FName Tag : {FName(TEXT("Paving")), FName(TEXT("Edges")), FName(TEXT("NorthMarkers")), FName(TEXT("SouthMarkers"))})
		{
			const auto* Mesh = Part(*Causeway, Tag);
			const double Offset = Tag == TEXT("NorthMarkers") ? 750. : Tag == TEXT("SouthMarkers") ? -750. : 0.;
			Test.TestTrue(Label + TEXT(" ") + Tag.ToString(), Visible(Mesh)
				&& Mesh->GetComponentLocation().Equals(Center + FVector(Offset, 0., 0.), .5));
		}
		const TInlineComponentArray<UStaticMeshComponent*> Crystals(Mine.Get());
		Test.TestTrue(TEXT("Live visible rich deposit"), Mine->IsVisibleTo(Player->GetSeatId())
			&& Mine->GetActorLocation().Equals(MineSite, .5) && Harvest->Stock(Mine->GetEntityId()) == 18000
			&& Crystals.ContainsByPredicate(Visible));
		const auto* Body = Part(*Scout, TEXT("ScoutBody"));
		Test.TestTrue(TEXT("Scout visible facing along the permanent crossing"), Visible(Body)
			&& Scout->IsVisibleTo(Player->GetSeatId()) && Scout->GetActorLocation().Equals(Stop, .5)
			&& Body->GetForwardVector().Y * Direction > .9);
		Test.TestTrue(TEXT("Previous selection cleared"), Player->GetSelectedIds().IsEmpty());
		if (Test.TestTrue(TEXT("Scout on screen"), Player->ProjectWorldLocationToScreen(Scout->GetActorLocation(), Pixel)
			&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < 2. * ScreenCenter.X && Pixel.Y < 2. * ScreenCenter.Y))
		{
			Player->SelectScreen(Pixel, Pixel, false, false);
			Test.TestTrue(Label + TEXT(" picks only FED_U02"), Player->GetSelectedIds() == TArray<uint32>{Scout->GetEntityId()});
		}
		Pending = Directory / (Label + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Pending, false, false);
		bSettling = false;
		++Index;
		Next = Now + .1;
		return false;
	}

private:
	bool Prepare(ARealmPlayerController& Player, ARealmCameraPawn& View, URealmNavigationSubsystem& Nav)
	{
		auto* World = Player.GetWorld();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BayCauseway")))
			{
				Test.TestFalse(TEXT("One permanent causeway"), Causeway.IsValid());
				Causeway = *It;
			}
			else if (It->IsA<ARealmDeposit>() && It->GetActorLocation().Equals(MineSite, .5))
			{
				Test.TestFalse(TEXT("One central deposit"), Mine.IsValid());
				Mine = CastChecked<ARealmDeposit>(*It);
			}
		}
		int32 HiddenShapes = 0;
		int32 Preserved = 0;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			const FVector P = It->GetActorLocation();
			if (FMath::Abs(P.X - 12500.) <= 1000. && FMath::Abs(P.Y) <= 3080.)
			{
				HiddenShapes += It->IsHidden() && !It->GetStaticMeshComponent()->IsVisible() && !It->GetActorEnableCollision();
				if (P.Equals({12500., 0., -70.}, .5) || (FMath::IsNearlyEqual(FMath::Abs(P.X - 12500.), 750., .5)
					&& FMath::IsNearlyEqual(FMath::Abs(P.Y), 1400., .5) && FMath::IsNearlyEqual(P.Z, 10.5, .5)))
				{
					Preserved += !It->IsHidden() && It->GetStaticMeshComponent()->IsVisible();
				}
			}
		}
		Test.TestEqual(TEXT("Old gauges, edge bars and center stripes retired"), HiddenShapes, 39);
		Test.TestEqual(TEXT("Original road and four pier strips retained"), Preserved, 5);
		const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		for (uint32 Id : Registry->OwnedIds(Player.GetSeatId()))
		{
			auto* Unit = Registry->Find(Id);
			if (Unit && Unit->GetDefinitionId() == TEXT("FED_U02"))
			{
				Scout = Unit;
				break;
			}
		}
		int32 Width, Height;
		Player.GetViewportSize(Width, Height);
		ScreenCenter = FVector2D(Width * .5, Height * .5);
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BayCauseway")
			/ FString::Printf(TEXT("%dx%d"), Width, Height) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_BAY_%d.DA_BAY_%d"), Seats, Seats);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path);
		FRealmLayoutData Sites;
		if (!Test.TestTrue(TEXT("Crossing, mine and FED scout"), Layout && Layout->Resolve(TEXT("BAY"), Seats, Sites)
			&& Nav.Bay()->MapHalfExtent() == Sites.HalfExtent && Sites.Starts.Num() == Seats
			&& Sites.RichMines.ContainsByPredicate([](const FVector& P) { return P.Equals(MineSite, .5); })
			&& Causeway.IsValid() && Causeway->GetActorLocation().Equals(Center, .5) && Mine.IsValid() && Scout.IsValid())
			|| !Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		Camera = &View;
		OriginalFocus = View.GetActorLocation();
		OriginalWidth = View.GetViewExtent().Y / 50.;
		Home = Scout->GetActorLocation();
		bWasOpen = Nav.Bay()->IsOldRoadOpen();
		View.SetActorTickEnabled(false);
		return true;
	}

	bool Finish()
	{
		if (Scout.IsValid())
		{
			Scout->SetActorLocation(Home);
		}
		if (Camera.IsValid())
		{
			auto* World = Camera->GetWorld();
			if (auto* Graph = World->GetSubsystem<URealmNavigationSubsystem>()->Bay())
			{
				Graph->SetOldRoad(bWasOpen);
			}
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Camera->SetViewWidth(OriginalWidth);
			Camera->FocusGround(OriginalFocus);
			Camera->SetActorTickEnabled(true);
		}
		return true;
	}

	FAutomationTestBase& Test;
	const int32 Seats = FParse::Param(FCommandLine::Get(), TEXT("RealmBayFourSeats")) ? 4 : 5;
	TWeakObjectPtr<ARealmCameraPawn> Camera;
	TWeakObjectPtr<ARealmEntity> Scout;
	TWeakObjectPtr<ARealmDeposit> Mine;
	TWeakObjectPtr<AActor> Causeway;
	FVector Home = FVector::ZeroVector;
	FVector OriginalFocus = FVector::ZeroVector;
	FVector2D ScreenCenter = FVector2D::ZeroVector;
	FString Directory;
	FString Pending;
	double Next = .4;
	float OriginalWidth = 100.f;
	int32 Index = -1;
	bool bSettling = false;
	bool bWasOpen = false;
};
}

bool FRealmBayCausewayViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBayCausewayViewport::FSequence(*this));
	return true;
}

#endif
