#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayStationViewport, "GardenOfRealms.Art.BayStationViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBayStationViewport
{
const FVector Center(-10500., 0., 5.);

struct FStop
{
	const TCHAR* Name;
	int32 Width;
	double Y;
};

// Repeat the same compositions with the old road closed and open.
constexpr FStop Stops[] = {
	{TEXT("01-Empty"), 45, 0.},
	{TEXT("02-ApproachWest"), 45, -1540.},
	{TEXT("03-Eastbound"), 45, -320.},
	{TEXT("04-Eastbound"), 100, -320.},
	{TEXT("05-Eastbound"), 180, -320.},
	{TEXT("06-RestoredEast"), 45, 1540.},
	{TEXT("07-Westbound"), 45, 320.},
	{TEXT("08-Westbound"), 100, 320.},
	{TEXT("09-Westbound"), 180, 320.},
	{TEXT("10-RestoredWest"), 45, -1540.}
};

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
			Test.AddError(FString::Printf(TEXT("Station viewport stalled at %d %s"), Index, *Pending));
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
			return !Test.TestTrue(TEXT("Launch FED on BAY"), Setup && Setup->SelectBattle(TEXT("BAY"), 2, TEXT("FED"), 0)
				&& Setup->LaunchSelected());
		}
		auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		auto* View = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		if (!View || !Nav || !Nav->Bay() || !Nav->SimulationStep())
		{
			return false;
		}
		if (!Camera.IsValid() && !Prepare(*Player, *View, *Nav))
		{
			return true;
		}
		if (!Test.TestTrue(TEXT("Station and starting scout retained"), Station.IsValid() && Scout.IsValid()))
		{
			return Finish();
		}
		constexpr int32 Count = UE_ARRAY_COUNT(Stops);
		if (Index == 2 * Count)
		{
			return Finish();
		}
		const auto& Stop = Stops[Index % Count];
		const bool bEmpty = Index % Count == 0;
		const bool bOpen = Index >= Count;
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Stop.Width);
			View->FocusGround(Center);
			Nav->Bay()->SetOldRoad(bOpen);
			const double Lane = Index % Count < 6 ? 170. : -170.;
			const FVector Goal = bEmpty ? Home : FVector(Center.X + Lane, Stop.Y, 0.);
			const FVector Here = Scout->GetActorLocation();
			// The scout rig ignores teleports. Advance in short strides on the
			// crossing so each return trip actually turns the car around.
			if ((Index % Count == 1 || Index % Count == 6) && !FMath::IsNearlyEqual(Here.X, Goal.X, .5))
			{
				Scout->SetActorLocation({Goal.X, Index % Count == 1 ? -1720. : 1540., 0.});
				return false;
			}
			if (!bEmpty && FMath::Abs(Goal.Y - Here.Y) > 180.)
			{
				Scout->SetActorLocation(Here + FVector(0., FMath::Sign(Goal.Y - Here.Y) * 180., 0.));
				return false;
			}
			Scout->SetActorLocation(Goal);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bSettling = true;
			Next = Now + .55;
			return false;
		}

		const FString Label = FString::Printf(TEXT("%s-%s-%dm"), bOpen ? TEXT("Open") : TEXT("Normal"), Stop.Name, Stop.Width);
		Test.AddInfo(Label);
		Test.TestEqual(TEXT("Old road state"), Nav->Bay()->IsOldRoadOpen(), bOpen);
		Test.TestTrue(TEXT("Requested camera width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Stop.Width * 50., .1));
		FVector2D Pixel = FVector2D::ZeroVector;
		Test.TestTrue(TEXT("Hall centered"), Player->ProjectWorldLocationToScreen(Center, Pixel)
			&& (Pixel - ScreenCenter).Size() < 3.);
		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		const bool bInside = !bEmpty && FMath::Abs(Stop.Y) < 1300.;
		for (const TCHAR* Tag : {TEXT("Platform"), TEXT("Colonnade"), TEXT("NearRoof"), TEXT("FarRoof"), TEXT("Benches"), TEXT("Case")})
		{
			const FName Part(Tag);
			const bool bCut = bInside && (Part == TEXT("NearRoof") || Part == TEXT("Colonnade"));
			Test.TestTrue(Label + TEXT(" ") + Tag, CheckPart(*Station, Part, Hidden, !bCut));
		}
		Test.TestTrue(TEXT("Previous selection cleared"), Player->GetSelectedIds().IsEmpty());
		if (!bEmpty)
		{
			Test.TestTrue(TEXT("Scout visible on hall lane"), Scout->IsVisibleTo(Player->GetSeatId())
				&& CheckPart(*Scout, TEXT("ScoutBody"), Hidden, true)
				&& Scout->GetActorLocation().Equals(FVector(Center.X + (Index % Count < 6 ? 170. : -170.), Stop.Y, 0.), .5));
			if (Test.TestTrue(TEXT("Scout projects inside viewport"), Player->ProjectWorldLocationToScreen(Scout->GetActorLocation(), Pixel)
				&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < 2. * ScreenCenter.X && Pixel.Y < 2. * ScreenCenter.Y))
			{
				Player->SelectScreen(Pixel, Pixel, false, false);
				Test.TestTrue(Label + TEXT(" picks only FED_U02"), Player->GetSelectedIds() == TArray<uint32>{Scout->GetEntityId()});
			}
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
			if (It->ActorHasTag(TEXT("BayStation")))
			{
				Test.TestFalse(TEXT("No duplicate hall"), Station.IsValid());
				Station = *It;
			}
		}
		int32 Retired = 0;
		int32 Retained = 0;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			const FVector P = It->GetActorLocation();
			if (P.Equals({-10500.,0.,-72.5}, .5) || P.Equals({-10115.88,-184.35,-135.5}, .5))
			{
				Retained += !It->IsHidden() && It->GetStaticMeshComponent()->IsVisible() && It->GetActorEnableCollision();
			}
			else if (FMath::Abs(P.X - Center.X) < 450. && FMath::Abs(P.Y) < 1050. && P.Z > 0.)
			{
				Retired += It->IsHidden() && !It->GetStaticMeshComponent()->IsVisible() && !It->GetActorEnableCollision();
			}
		}
		Test.TestEqual(TEXT("All old station shapes retired"), Retired, 30);
		Test.TestEqual(TEXT("Floor and water remain"), Retained, 2);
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
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BayStation")
			/ FString::Printf(TEXT("%dx%d"), Width, Height) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		if (!Test.TestTrue(TEXT("Hall and starting FED scout"), Station.IsValid() && Scout.IsValid()
			&& Station->GetActorLocation().Equals(Center, .1)) ||
			!Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		Camera = &View;
		OriginalFocus = View.GetActorLocation();
		Home = Scout->GetActorLocation();
		bWasOpen = Nav.Bay()->IsOldRoadOpen();
		View.SetActorTickEnabled(false);
		return true;
	}

	static bool CheckPart(AActor& Actor, FName Tag, const TSet<FPrimitiveComponentId>& Hidden, bool bExpected)
	{
		const auto Parts = Actor.GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		const auto* Mesh = Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
		return Mesh && Mesh->GetStaticMesh() && Mesh->IsRegistered()
			&& (!Actor.IsHidden() && Mesh->IsVisible() && !Mesh->bHiddenInGame && !Hidden.Contains(Mesh->GetPrimitiveSceneId())) == bExpected;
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
			Camera->SetViewWidth(100.f);
			Camera->FocusGround(OriginalFocus);
			Camera->SetActorTickEnabled(true);
		}
		return true;
	}

	FAutomationTestBase& Test;
	TWeakObjectPtr<ARealmCameraPawn> Camera;
	TWeakObjectPtr<ARealmEntity> Scout;
	TWeakObjectPtr<AActor> Station;
	FVector Home = FVector::ZeroVector;
	FVector OriginalFocus = FVector::ZeroVector;
	FVector2D ScreenCenter = FVector2D::ZeroVector;
	FString Directory;
	FString Pending;
	double Next = .4;
	int32 Index = -1;
	bool bSettling = false;
	bool bWasOpen = false;
};
}

bool FRealmBayStationViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBayStationViewport::FSequence(*this));
	return true;
}

#endif
