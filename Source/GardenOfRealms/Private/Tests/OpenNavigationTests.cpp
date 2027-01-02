#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenFieldRoutes, "GardenOfRealms.OpenMap.FieldRoutes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenFieldRoutes::RunTest(const FString& Parameters)
{
	FRealmLayoutData Layout;
	Layout.bOpenField = true;
	Layout.HalfExtent = 60000.;
	Layout.Starts = {FVector(0., -48000., 0.), FVector(0., 48000., 0.)};
	Layout.Rocks = {FVector(10000., 0., 0.), FVector(10000., 8000., 0.)};
	FRealmRoadGraph Graph;
	Graph.SetOldRoad(true);
	Graph.ConfigureLayout(Layout);
	Graph.SetOldRoad(true);
	TestTrue(TEXT("The open field never enables an underpass"), Graph.IsOpenField() && !Graph.IsOldRoadOpen());
	const auto Center = Graph.TraceLayer(FRay(FVector(0., 0., 5000.), FVector::DownVector), 1);
	TestTrue(TEXT("The former bridge is flat land"), Center.bHit && Center.Layer == 0 && Center.Position.IsNearlyZero());
	TestFalse(TEXT("No lower surface"), Graph.ProjectExistingEffect(FVector::ZeroVector, 1).IsSet());
	TestFalse(TEXT("No ground target in a rock"), Graph.ProjectSurface(Layout.Rocks[0], 0).IsSet());
	TestFalse(TEXT("Outside the map"), Graph.ProjectSurface(FVector(60001., 0., 0.), 0).IsSet());
	TestTrue(TEXT("Open ground inside the perimeter"), Graph.ProjectSurface(FVector(59999., 0., 0.), 0).IsSet());

	for (bool bHeavy : {false, true})
	{
		const FVector End(5700., 12000., 0.);
		const auto Direct = Graph.Route(FVector(5700., -12000., 0.), End, 0, 0, bHeavy);
		TestTrue(TEXT("No detour or height change over the old river"),
			Direct.Points.Num() == 1 && Direct.Points[0].Location.Equals(End) && !Direct.Points[0].Layer);
		for (int32 Side : {-1, 1})
		{
			FVector From(10000., Side * 18000., 0.);
			const FVector Goal(10000., -Side * 18000., 0.);
			const auto Path = Graph.Route(From, Goal, 0, 0, bHeavy);
			TestTrue(TEXT("Complete detour in both directions"), Path.Points.Num() > 1 && Path.Points.Last().Location.Equals(Goal));
			for (const auto& Point : Path.Points)
			{
				TestTrue(TEXT("Remain at ground level"), Point.Layer == 0 && Point.Location.Z == 0.);
				for (FVector Rock : Layout.Rocks)
				{
					TestTrue(TEXT("The entire segment clears the rock"), FMath::PointDistToSegment(Rock, From, Point.Location) > 2200.);
				}
				From = Point.Location;
			}
		}
		TestTrue(TEXT("Rock interior is unreachable"), Graph.Route(End, Layout.Rocks[0], 0, 0, bHeavy).Points.IsEmpty());
		TestTrue(TEXT("Each flank has a ground route"), Graph.CanReach(0, 1,
			bHeavy ? ERealmMobility::Heavy : ERealmMobility::Light, FRealmTideState{}));
	}
	for (int32 I = 0; I < 16; ++I)
	{
		const FVector Slot = Graph.FormationSlot(FVector(12300., 0., 0.), 0, false, I, 16, Layout.HalfExtent);
		TestTrue(TEXT("Formation clears rock"), Graph.ProjectSurface(Slot, 0).IsSet());
	}
	Graph.ConfigureLayout(2);
	Graph.SetOldRoad(true);
	TestTrue(TEXT("Legacy configuration restores the two layers"), !Graph.IsOpenField() && Graph.IsOldRoadOpen()
		&& Graph.ProjectSurface(FVector::ZeroVector, 1).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenFieldPlacement, "GardenOfRealms.OpenMap.FieldPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenFieldPlacement::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Validated catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(Data, false);
	FRealmLayoutData Layout;
	Layout.HalfExtent = 60000.;
	Layout.bOpenField = true;
	Layout.Starts.Add(FVector::ZeroVector);
	Nav->ConfigureOpenField(Layout);
	const auto* Tide = World->GetSubsystem<URealmTideSubsystem>();
	for (int64 Step : {3000, 3600, 4500})
	{
		const auto State = Tide->Evaluate(Step);
		TestTrue(TEXT("No tide, bell or countdown"), !State.bWarning && !State.bOpen && State.StepsLeft == 0);
	}
	auto* Harvest = NewObject<URealmHarvestComponent>(World->SpawnActor<AActor>());
	FRealmSeat Seat;
	Seat.CivilizationId = TEXT("FED");
	Seat.ControllerKind = ERealmControllerKind::Human;
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Data, 2);
	Fog->Refresh(1, {});
	FRealmPlacement Rules;
	Rules.Configure(World, Data, Harvest, Layout.HalfExtent);
	Rules.ApplyLayout(TEXT("OPEN"), Layout);
	const FIntPoint Cell(9, 7);
	const FName Barracks(TEXT("FED_B03"));
	const auto& Spec = Data->GetCatalog().GetBuildings().FindChecked(Barracks);
	const FVector Site = FRealmPlacement::FootprintCenter(Cell, Spec.Grid);
	const FVector Exit = FRealmPlacement::ExitPoint(Spec, Site);
	TestTrue(TEXT("No legacy road reservation"), Rules.Check(0, Barracks, Cell) == ERealmPlacementResult::Allowed);
	Layout.Rocks = {Exit + FVector(0., FRealmRoadGraph::RockRadius, 0.)};
	Nav->ConfigureOpenField(Layout);
	TestTrue(TEXT("Exit cannot face into a rock"), Rules.Check(0, Barracks, Cell) == ERealmPlacementResult::ProtectedExit);
	Layout.Rocks = {Site + FVector(FRealmRoadGraph::RockRadius + 50., 0., 0.)};
	Nav->ConfigureOpenField(Layout);
	TestTrue(TEXT("Reject a partially buried footprint"), Rules.Check(0, Barracks, Cell) == ERealmPlacementResult::InvalidSurface);
	World->DestroyWorld(false);
	return true;
}

#endif
