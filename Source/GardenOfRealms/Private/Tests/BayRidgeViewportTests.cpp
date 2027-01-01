#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Core/RealmLayout.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "HAL/FileManager.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/ArtFrameSample.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayRidgeViewport, "GardenOfRealms.Art.BayRidgeViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBayRidgeViewport
{
struct FView
{
	const TCHAR* Name;
	double Y;
	double Direction;
};

// Inspect both slopes and both lanes on the summit with the same old-road settings.
const FView Views[] = {
	{TEXT("WestSlope"), -2100., 1.}, {TEXT("Eastbound"), 0., 1.},
	{TEXT("EastSlope"), 2100., -1.}, {TEXT("Westbound"), 0., -1.}
};
constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 WidthCount = UE_ARRAY_COUNT(Widths);
constexpr int32 PerTide = UE_ARRAY_COUNT(Views) * WidthCount;

FVector Lane(double Y, double Direction)
{
	return {-19500. + Direction * 170., Y, 400. * FMath::Clamp((2800. - FMath::Abs(Y)) / 1400., 0., 1.)};
}

template <typename T>
T* Panel(UWorld* World)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, T::StaticClass(), true);
	return Widgets.Num() == 1 ? Cast<T>(Widgets[0]) : nullptr;
}

bool Visible(const UStaticMeshComponent* Mesh, const TSet<FPrimitiveComponentId>& Hidden)
{
	return Mesh && Mesh->GetStaticMesh() && Mesh->IsRegistered() && Mesh->IsVisible()
		&& !Mesh->bHiddenInGame && !Mesh->GetOwner()->IsHidden() && !Hidden.Contains(Mesh->GetPrimitiveSceneId());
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
			Test.AddError(FString::Printf(TEXT("Ridge viewport stalled at %d %s"), Index, *Pending));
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
		if (Index == 2 * PerTide)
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
			return !Test.TestTrue(TEXT("Launch five-seat BAY"), Setup && Setup->SelectBattle(TEXT("BAY"), 5, TEXT("FED"), 0)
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
		if (!Test.TestTrue(TEXT("Ridge and scout retained"), Ridge.IsValid() && Scout.IsValid()))
		{
			return Finish();
		}

		const FView& Scene = Views[(Index % PerTide) / WidthCount];
		const int32 Width = Widths[Index % WidthCount];
		const bool bOpen = Index >= PerTide;
		const FVector Stop = Lane(Scene.Y, Scene.Direction);
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Width);
			View->FocusGround(Stop);
			Nav->Bay()->SetOldRoad(bOpen);
			// The real FED_U02 rig turns on short movements, ignoring teleports.
			if ((Index % WidthCount == 0) && !bApproaching)
			{
				Scout->SetActorLocation(Lane(Scene.Y - 180. * Scene.Direction, Scene.Direction));
				bApproaching = true;
				Next = Now + .15;
				return false;
			}
			Scout->SetActorLocation(Stop);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bApproaching = false;
			bSettling = true;
			Next = Now + .55;
			return false;
		}

		// Sample the settled game viewport with no capture, selection or geometry checks in flight.
		if (Index == 4 && Timing.bEnabled)
		{
			Timing.Start();
			if (Timing.Times.Num() < 240)
			{
				return false;
			}
			Timing.Stop();
			Timing.Report(&Test, TEXT("BAY_Ridge"));
		}
		const FString Label = FString::Printf(TEXT("%s-%s-%dm"), bOpen ? TEXT("Open") : TEXT("Normal"), Scene.Name, Width);
		Test.AddInfo(Label);
		Test.TestEqual(TEXT("Requested old road state"), Nav->Bay()->IsOldRoadOpen(), bOpen);
		Test.TestTrue(TEXT("Requested view width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1));
		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		for (const TCHAR* Part : {TEXT("Road"), TEXT("Rock"), TEXT("Rails"), TEXT("Beacons")})
		{
			const auto Parts = Ridge->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Part);
			const auto* Mesh = Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
			Test.TestTrue(Label + TEXT(" ") + Part, Visible(Mesh, Hidden)
				&& Mesh->GetComponentLocation().Equals({-19500.,0.,0.}, .1)
				&& Mesh->GetStaticMesh()->GetName() == FString(TEXT("BAY_Ridge_")) + Part);
			if (FName(Part) == TEXT("Beacons") && Mesh)
			{
				Test.TestTrue(TEXT("Beacon alignment unchanged"), Mesh->GetComponentTransform().Equals(BeaconTransform, .01));
				for (int32 I = 0; I < BeaconMaterials.Num(); ++I)
				{
					Test.TestTrue(TEXT("Permanent beacon material"), Mesh->GetMaterial(I) == BeaconMaterials[I].Get());
				}
			}
		}
		const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
		const auto* Body = Bodies.Num() == 1 ? Cast<UStaticMeshComponent>(Bodies[0]) : nullptr;
		Test.TestTrue(Label + TEXT(" visible scout facing along the lane"), Visible(Body, Hidden)
			&& Scout->IsVisibleTo(Player->GetSeatId()) && Scout->GetActorLocation().Equals(Stop, .5)
			&& Body->GetForwardVector().Y * Scene.Direction > .9);
		const auto Wheels = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutWheel"));
		Test.TestEqual(TEXT("Four wheels"), Wheels.Num(), 4);
		for (auto* Wheel : Wheels)
		{
			const FVector Hub = CastChecked<UStaticMeshComponent>(Wheel)->GetComponentLocation();
			const double Grade = Scene.Y == 0. ? 0. : 400. / 1400.;
			const double Clearance = (Hub.Z - Lane(Hub.Y, Scene.Direction).Z) / FMath::Sqrt(1. + Grade * Grade);
			Test.TestTrue(Label + TEXT(" tyre contacts road"), FMath::IsNearlyEqual(Clearance, 42., .1));
		}
		Test.TestTrue(TEXT("Previous selection cleared"), Player->GetSelectedIds().IsEmpty());
		FVector2D Pixel = FVector2D::ZeroVector;
		if (Test.TestTrue(TEXT("Scout projects inside frame"), Player->ProjectWorldLocationToScreen(Stop, Pixel)
			&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < 2. * ScreenCenter.X && Pixel.Y < 2. * ScreenCenter.Y))
		{
			FVector Origin, Direction;
			const bool bRay = Player->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Direction);
			const auto Hit = bRay ? Nav->Bay()->TraceLayer(FRay(Origin, Direction), 0) : FRealmRoadHit();
			// Deprojection truncates both pixel coordinates. At 180 m a pixel spans over 9 cm.
			const FVector2D Sample(FMath::TruncToFloat(Pixel.X), FMath::TruncToFloat(Pixel.Y));
			FVector2D Reprojected;
			Test.TestTrue(Label + TEXT(" screen ray returns to the same road pixel"), bRay && Hit.bHit
				&& Hit.Route == ERealmBayRoute::Ridge && Hit.Layer == 0
				&& FMath::IsNearlyEqual(Hit.Position.Z, Lane(Hit.Position.Y, Scene.Direction).Z, .1)
				&& Player->ProjectWorldLocationToScreen(Hit.Position, Reprojected) && Reprojected.Equals(Sample, .05));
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
			if (It->ActorHasTag(TEXT("BayRidge")))
			{
				Test.TestFalse(TEXT("Single ridge actor"), Ridge.IsValid());
				Ridge = *It;
			}
		}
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
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BayRidge")
			/ FString::Printf(TEXT("%dx%d"), Width, Height) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_BAY_5.DA_BAY_5"));
		FRealmLayoutData Sites;
		if (!Test.TestTrue(TEXT("Five-seat ridge and FED scout"), Layout && Layout->Resolve(TEXT("BAY"), 5, Sites)
			&& Nav.Bay()->MapHalfExtent() == Sites.HalfExtent && Ridge.IsValid() && Scout.IsValid()
			&& TInlineComponentArray<UStaticMeshComponent*>(Ridge.Get()).Num() == 4)
			|| !Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		const auto Parts = Ridge->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("Beacons"));
		if (!Test.TestEqual(TEXT("One beacon assembly"), Parts.Num(), 1))
		{
			return false;
		}
		const auto* Lights = CastChecked<UStaticMeshComponent>(Parts[0]);
		BeaconTransform = Lights->GetComponentTransform();
		for (int32 I = 0; I < Lights->GetNumMaterials(); ++I)
		{
			BeaconMaterials.Add(Lights->GetMaterial(I));
		}
		Test.TestFalse(TEXT("Lamps have materials"), BeaconMaterials.IsEmpty());
		int32 Retired = 0;
		int32 Water = 0;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			const FVector P = It->GetActorLocation();
			if (P.X < -22000. || P.X > -17100. || FMath::Abs(P.Y) > 3500.)
			{
				continue;
			}
			const auto* Part = It->GetStaticMeshComponent();
			Retired += It->IsHidden() && !Part->IsVisible() && !It->GetActorEnableCollision();
			if (Part->GetMaterial(0) && Part->GetMaterial(0)->GetFName() == TEXT("MI_Aqua"))
			{
				Water += !It->IsHidden() && Part->IsVisible();
			}
		}
		Test.TestEqual(TEXT("Retired ridge shapes"), Retired, 36);
		Test.TestEqual(TEXT("Retained water glints"), Water, 19);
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
	TWeakObjectPtr<ARealmCameraPawn> Camera;
	TWeakObjectPtr<ARealmEntity> Scout;
	TWeakObjectPtr<AActor> Ridge;
	FVector Home = FVector::ZeroVector;
	FVector OriginalFocus = FVector::ZeroVector;
	FVector2D ScreenCenter = FVector2D::ZeroVector;
	FString Directory;
	FString Pending;
	FTransform BeaconTransform;
	TArray<TWeakObjectPtr<UMaterialInterface>> BeaconMaterials;
	FArtFrameSample Timing;
	double Next = .4;
	float OriginalWidth = 100.f;
	int32 Index = -1;
	bool bSettling = false;
	bool bApproaching = false;
	bool bWasOpen = false;
};
}

bool FRealmBayRidgeViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBayRidgeViewport::FSequence(*this));
	return true;
}

#endif
