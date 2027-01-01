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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayPlazaViewport, "GardenOfRealms.Art.BayPlazaViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBayPlazaViewport
{
struct FView
{
	const TCHAR* Name;
	FVector Center;
	bool bEntrance;
};

const FView Views[] = {
	{TEXT("WestPlaza"), {0., -6000., 0.}, false},
	{TEXT("EastPlaza"), {0., 6000., 0.}, false},
	{TEXT("WestEntrance"), {-920., -3100., 0.}, true},
	{TEXT("EastEntrance"), {-920., 3100., 0.}, true}
};
constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 WidthCount = UE_ARRAY_COUNT(Widths);
constexpr int32 PerTide = UE_ARRAY_COUNT(Views) * WidthCount;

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
			Test.AddError(FString::Printf(TEXT("Plaza viewport stalled at %d %s"), Index, *Pending));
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
		if (!Test.TestTrue(TEXT("Both plazas, span and scout retained"), West.IsValid() && East.IsValid() && Span.IsValid() && Scout.IsValid()))
		{
			return Finish();
		}

		const FView& Scene = Views[(Index % PerTide) / WidthCount];
		const int32 Width = Widths[Index % WidthCount];
		const bool bOpen = Index >= PerTide;
		const FVector Stop = Scene.Center;
		const double Facing = Stop.Y < 0. ? 1. : -1.;
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Width);
			View->FocusGround(Stop);
			Nav->Bay()->SetOldRoad(bOpen);
			// The real FED_U02 rig turns on short movements, ignoring teleports.
			if (Index % WidthCount == 0 && !bApproaching)
			{
				Scout->SetActorLocation(Stop - FVector(0., Facing * 180., 0.));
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
		if (Index == 1 && Timing.bEnabled)
		{
			Timing.Start();
			if (Timing.Times.Num() < 240)
			{
				return false;
			}
			Timing.Stop();
			Timing.Report(&Test, TEXT("BAY_Plaza"));
		}
		const FString Label = FString::Printf(TEXT("%s-%s-%dm"), bOpen ? TEXT("Open") : TEXT("Normal"), Scene.Name, Width);
		Test.AddInfo(Label);
		Test.TestEqual(TEXT("Requested old road state"), Nav->Bay()->IsOldRoadOpen(), bOpen);
		Test.TestTrue(TEXT("Requested view width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1));
		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		CheckPlaza(*West, -6000., Hidden);
		CheckPlaza(*East, 6000., Hidden);
		if (Scene.bEntrance)
		{
			CheckEntrance(*Player, *Nav->Bay(), Hidden, Stop.Y < 0. ? -1. : 1., bOpen);
		}
		const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
		const auto* Body = Bodies.Num() == 1 ? Cast<UStaticMeshComponent>(Bodies[0]) : nullptr;
		Test.TestTrue(Label + TEXT(" visible scout facing along the lane"), Visible(Body, Hidden)
			&& Scout->IsVisibleTo(Player->GetSeatId()) && Scout->GetActorLocation().Equals(Stop, .5)
			&& Body->GetForwardVector().Y * Facing > .9);
		const auto Wheels = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutWheel"));
		Test.TestEqual(TEXT("Four wheel hubs"), Wheels.Num(), 4);
		for (auto* Wheel : Wheels)
		{
			const double Contact = CastChecked<UStaticMeshComponent>(Wheel)->GetComponentLocation().Z - 42.;
			Test.TestTrue(Label + TEXT(" wheel tread reaches visible ground"),
				FMath::IsNearlyEqual(Contact, Scene.bEntrance ? 0. : 37.8, .5));
		}
		Test.TestTrue(TEXT("Previous selection cleared"), Player->GetSelectedIds().IsEmpty());
		FVector2D Pixel = FVector2D::ZeroVector;
		if (Test.TestTrue(TEXT("Scout centered"), Player->ProjectWorldLocationToScreen(Stop, Pixel)
			&& (Pixel - ScreenCenter).Size() < 3.))
		{
			// The plaza and the foot of the approach are both on the bank.
			CheckRay(*Player, *Nav->Bay(), Pixel, ERealmBayRoute::Shore, 0, true);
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
	void CheckRay(ARealmPlayerController& Player, const FRealmRoadGraph& Graph, FVector2D Pixel,
		ERealmBayRoute Route, uint8 Layer, bool bExpected)
	{
		// DeprojectScreenPositionToWorld accepts floats, then UE truncates
		// the screen coordinates before applying the inverse view matrix.
		const float X = static_cast<float>(Pixel.X);
		const float Y = static_cast<float>(Pixel.Y);
		const FVector2D Sample(FMath::TruncToInt(X), FMath::TruncToInt(Y));
		FVector Origin, Direction;
		if (!Test.TestTrue(TEXT("Deproject viewport sample"), Player.DeprojectScreenPositionToWorld(X, Y, Origin, Direction)))
		{
			return;
		}
		const auto Hit = Graph.TraceLayer(FRay(Origin, Direction), Layer);
		if (!Test.TestEqual(TEXT("Road availability"), Hit.bHit, bExpected) || !bExpected)
		{
			return;
		}
		FVector2D Reprojected = FVector2D::ZeroVector;
		const bool bProjected = Player.ProjectWorldLocationToScreen(Hit.Position, Reprojected);
		const double Error = (Reprojected - Sample).Size();
		Test.TestTrue(TEXT("Road route, layer and ground elevation"), Hit.Route == Route && Hit.Layer == Layer
			&& FMath::Abs(Hit.Position.Z) < .01);
		Test.TestTrue(TEXT("Road hit reprojects to truncated pixel"), bProjected && Error < .05);
		Test.AddInfo(FString::Printf(TEXT("Plaza ray layer %d z %.4f reprojection %.5f px"), Hit.Layer, Hit.Position.Z, Error));
	}

	void CheckPlaza(AActor& Plaza, double Y, const TSet<FPrimitiveComponentId>& Hidden)
	{
		const FVector Center(0., Y, 0.);
		Test.TestTrue(TEXT("Plaza on quay"), Plaza.GetActorLocation().Equals(Center, .1));
		for (const FName Tag : {FName(TEXT("Paving")), FName(TEXT("Inlay"))})
		{
			const auto Pieces = Plaza.GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			const auto* Mesh = Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
			Test.TestTrue(Tag.ToString() + TEXT(" centered and decorative"), Visible(Mesh, Hidden)
				&& Mesh->GetRelativeLocation().IsNearlyZero(.1) && Mesh->GetComponentLocation().Equals(Center, .1)
				&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Mesh->CanEverAffectNavigation());
		}
	}

	void CheckEntrance(ARealmPlayerController& Player, const FRealmRoadGraph& Graph,
		const TSet<FPrimitiveComponentId>& Hidden, double Side, bool bOpen)
	{
		const auto Lower = Span->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BayLower"));
		Test.TestTrue(TEXT("Lower crossing remains visible"), Lower.Num() == 1 && Visible(Cast<UStaticMeshComponent>(Lower[0]), Hidden));
		const auto Signals = Span->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BaySignal"));
		Test.TestEqual(TEXT("Two signals"), Signals.Num(), 2);
		const FName Expected(bOpen ? TEXT("MI_Aqua") : TEXT("MI_Clay"));
		int32 Banks = 0;
		for (auto* Part : Signals)
		{
			const auto* Lamp = CastChecked<UStaticMeshComponent>(Part);
			const FVector Position = Lamp->GetComponentLocation();
			const double Bank = Position.Y < 0. ? -1. : 1.;
			Banks |= Bank < 0. ? 1 : 2;
			const int32 Slot = Lamp->GetMaterialIndex(TEXT("amber"));
			const auto* Material = Slot >= 0 ? Lamp->GetMaterial(Slot) : nullptr;
			Test.TestTrue(TEXT("Signal stays in place and amber slot tracks old road"), Visible(Lamp, Hidden)
				&& Position.Equals({-1330., Bank * 2720., 0.}, .1)
				&& Lamp->GetMaterialSlotNames().Contains(FName(TEXT("amber"))) && Material && Material->GetFName() == Expected);
			if (Bank == Side)
			{
				FVector2D Pixel = FVector2D::ZeroVector;
				Test.TestTrue(TEXT("Approach signal in frame"), Player.ProjectWorldLocationToScreen(Position, Pixel)
					&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < 2. * ScreenCenter.X && Pixel.Y < 2. * ScreenCenter.Y);
			}
		}
		Test.TestEqual(TEXT("One signal per bank"), Banks, 3);
		// Probe inside the river, away from the overlapping upper deck.
		FVector2D Sample = FVector2D::ZeroVector;
		if (Test.TestTrue(TEXT("Project lower entrance"), Player.ProjectWorldLocationToScreen({-920., Side * 2250., 0.}, Sample)))
		{
			CheckRay(Player, Graph, Sample, ERealmBayRoute::OldRoad, 1, bOpen);
		}
	}

	void CheckOriginals(UWorld* World)
	{
		// Original approach, roadway, quay and lane marks from L_BAY.
		// Resolve them by transform so this also works outside the editor.
		TArray<FVector> Retained = {
			{1000., -4600., 3.},
			{0., -3100., 13.},
			{1000., 4600., 3.},
			{0., 3100., 13.},
			{-3500., -6000., 4.5},
			{-3500., -6000., 7.},
			{0., -4400., 10.5},
			{-3500., 6000., 4.5},
			{-3500., 6000., 7.},
			{0., 4400., 10.5}
		};
		int32 Rings[2] = {};
		int32 Rays[2] = {};
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			const FVector Position = It->GetActorLocation();
			const auto* Piece = It->GetStaticMeshComponent();
			const int32 Match = Retained.IndexOfByPredicate([&](const FVector& P) { return Position.Equals(P, .1); });
			if (Match != INDEX_NONE)
			{
				Test.TestTrue(TEXT("Existing road and entrance remain visible"), !It->IsHidden() && Piece->IsVisible() && !Piece->bHiddenInGame);
				Retained.RemoveAtSwap(Match);
				continue;
			}
			const int32 Bank = Position.Y < 0. ? 0 : 1;
			const double Radius = FVector::Dist2D(Position, FVector(0., Bank ? 6000. : -6000., 0.));
			const FVector Scale = It->GetActorScale3D();
			const bool bRing = Radius < .1 && Position.Z >= 13.9 && Position.Z <= 27.1 && FMath::IsNearlyEqual(Scale.Z, .22, .001);
			const bool bRay = FMath::IsNearlyEqual(Radius, 675., .1) && FMath::IsNearlyEqual(Position.Z, 32.5, .1)
				&& Scale.Equals({3.55,.85,.15}, .001);
			if (bRing || bRay)
			{
				Test.TestTrue(TEXT("Original coin ring or ray retired"), It->IsHidden() && !Piece->IsVisible());
				Rings[Bank] += bRing;
				Rays[Bank] += bRay;
			}
		}
		Test.TestTrue(TEXT("All retained road pieces found"), Retained.IsEmpty());
		for (int32 Bank : {0, 1})
		{
			Test.TestEqual(TEXT("Five rings per bank"), Rings[Bank], 5);
			Test.TestEqual(TEXT("Twelve rays per bank"), Rays[Bank], 12);
		}
	}

	bool Prepare(ARealmPlayerController& Player, ARealmCameraPawn& View, URealmNavigationSubsystem& Nav)
	{
		auto* World = Player.GetWorld();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BayPlaza")))
			{
				auto& Bank = It->GetActorLocation().Y < 0. ? West : East;
				Test.TestFalse(TEXT("One plaza per bank"), Bank.IsValid());
				Bank = *It;
				Test.TestEqual(TEXT("Two plaza parts"), TInlineComponentArray<UStaticMeshComponent*>(*It).Num(), 2);
			}
			else if (It->ActorHasTag(TEXT("BayBridgeSpan")))
			{
				Test.TestFalse(TEXT("One span"), Span.IsValid());
				Span = *It;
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
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BayPlaza")
			/ FString::Printf(TEXT("%dx%d"), Width, Height) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_BAY_5.DA_BAY_5"));
		FRealmLayoutData Sites;
		if (!Test.TestTrue(TEXT("Five-seat plazas, span and FED scout"), Layout && Layout->Resolve(TEXT("BAY"), 5, Sites)
			&& Nav.Bay()->MapHalfExtent() == Sites.HalfExtent && West.IsValid() && East.IsValid() && Span.IsValid() && Scout.IsValid())
			|| !Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		CheckOriginals(World);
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
	TWeakObjectPtr<AActor> West, East, Span;
	FVector Home = FVector::ZeroVector;
	FVector OriginalFocus = FVector::ZeroVector;
	FVector2D ScreenCenter = FVector2D::ZeroVector;
	FString Directory;
	FString Pending;
	FArtFrameSample Timing;
	double Next = .4;
	float OriginalWidth = 100.f;
	int32 Index = -1;
	bool bSettling = false;
	bool bApproaching = false;
	bool bWasOpen = false;
};
}

bool FRealmBayPlazaViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBayPlazaViewport::FSequence(*this));
	return true;
}

#endif
