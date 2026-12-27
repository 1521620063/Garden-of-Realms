#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmBuilding.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPlacementTest, "GardenOfRealms.Placement.BlockedCorridor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmPlacementTest::RunTest(const FString& Parameters)
{
	using Result = ERealmPlacementResult;
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Catalog))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Harvest = NewObject<URealmHarvestComponent>(World->SpawnActor<AActor>());
	FRealmSeat Seat;
	Seat.CivilizationId = TEXT("FED");
	Seat.ControllerKind = ERealmControllerKind::Human;
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Catalog, 2);
	auto* Scout = World->SpawnActor<ARealmUnit>(FVector(8700., 0., 0.), FRotator::ZeroRotator);
	Scout->Initialize(0, TEXT("FED_U02"));
	auto* Enemy = World->SpawnActor<ARealmBuilding>(FVector(-10000., 0., 0.), FRotator::ZeroRotator);
	Enemy->Initialize(1, TEXT("EMR_B03"));
	Fog->Refresh(1, {});
	FRealmPlacement Build;
	Build.Configure(World, Catalog, Harvest, 26000.);
	Build.ProtectRoad({-7, 8});
	Build.ProtectExit({8, -9});
	Build.MarkExpansion({43, 0}, true);
	const FName Barracks(TEXT("FED_B03")), Outpost(TEXT("FED_B10"));
	auto Expect = [&](const TCHAR* What, FName Id, FIntPoint Point, Result Why)
	{
		TestTrue(What, Build.Check(0, Id, Point) == Why);
	};
	Expect(TEXT("Unknown occupied"), Barracks, {-50,0}, Result::Unknown);
	Expect(TEXT("Unknown empty"), Barracks, {-60,0}, Result::Unknown);
	Expect(TEXT("Hidden footprint edge"), Barracks, {-17,0}, Result::Unknown);
	Expect(TEXT("Road"), Barracks, {-8,8}, Result::ProtectedRoad);
	Expect(TEXT("Exit"), Barracks, {8,-8}, Result::ProtectedExit);
	Expect(TEXT("Occupied"), Barracks, {0,0}, Result::Occupied);
	Expect(TEXT("Cannot build over scout exit"), Barracks, {0,-5}, Result::ProtectedExit);
	Expect(TEXT("New producer cannot face the core"), Barracks, {0,-6}, Result::ProtectedExit);
	auto* Blocker = World->SpawnActor<ARealmBuilding>(FVector(-1900., 0., 0.), FRotator::ZeroRotator);
	Blocker->Initialize(0, TEXT("FED_B03"));
	Expect(TEXT("New producer faces existing barracks"), Barracks, {-9,-4}, Result::ProtectedExit);
	Expect(TEXT("Existing barracks exit"), Barracks, {-9,4}, Result::ProtectedExit);
	Blocker->Destroy();
	Expect(TEXT("Destroyed barracks releases exit"), Barracks, {-9,4}, Result::Allowed);
	Expect(TEXT("Outside radius"), Barracks, {43,0}, Result::OutOfRange);
	Expect(TEXT("Fixed core"), TEXT("FED_B01"), {9,7}, Result::FixedCore);
	Expect(TEXT("Wrong civilization"), TEXT("EMR_B03"), {9,7}, Result::Unavailable);
	Expect(TEXT("Outpost needs technology"), Outpost, {43,0}, Result::Unavailable);
	Expect(TEXT("Legal"), Barracks, {9,7}, Result::Allowed);
	auto* Economy = Harvest->GetEconomy(0);
	TestTrue(TEXT("Start"), Build.Begin(0, Barracks, {9,7}) == Result::Allowed);
	TestTrue(TEXT("One queue"), Build.Begin(0, Barracks, {-9,-7}) == Result::Busy);
	for (int32 I = 0; I < 160; ++I)
	{
		Build.AdvanceOneStep();
	}
	TestEqual(TEXT("Half paid"), Economy->GetBalance(), 1840);
	TestTrue(TEXT("Cancel once"), Build.Cancel(0));
	TestFalse(TEXT("No replay"), Build.Cancel(0));
	TestEqual(TEXT("Refund"), Economy->GetBalance(), 2000);
	Build.Begin(0, Barracks, {9,7});
	for (int32 I = 0; I < 320; ++I)
	{
		Build.AdvanceOneStep();
	}
	TestEqual(TEXT("Cost"), Economy->GetBalance(), 1680);
	Expect(TEXT("Completed footprint"), Barracks, {9,7}, Result::Occupied);
	auto* Lab = World->SpawnActor<ARealmBuilding>(FVector(0., -2000., 0.), FRotator::ZeroRotator);
	Lab->Initialize(0, TEXT("FED_B06"));
	Fog->Refresh(2, {});
	Build.SetTier(0, 2);
	Expect(TEXT("No expansion plot"), Outpost, {45,5}, Result::ExpansionOnly);
	Expect(TEXT("Scout blocks ground"), Outpost, {43,0}, Result::Occupied);
	Scout->SetActorLocation(FVector(8700., -900., 0.));
	Fog->Refresh(3, {});
	Expect(TEXT("Forward base"), Outpost, {43,0}, Result::Allowed);
	Build.MarkExpansion({43,0}, false);
	Expect(TEXT("No route"), Outpost, {43,0}, Result::Unreachable);
	auto* Core = CastChecked<ARealmBuilding>(Registry->Find(Harvest->GetCore(0)));
	Core->SetMaxHealth(6500);
	Core->ApplyDamagePoints(15);
	TestTrue(TEXT("Repair on"), Build.ToggleRepair(0, Core->GetEntityId()));
	for (int32 I = 0; I < 99; ++I)
	{
		Build.AdvanceOneStep();
	}
	TestEqual(TEXT("Damage lock"), Core->GetHealth(), 6485);
	for (int32 I = 0; I < 41; ++I)
	{
		Build.AdvanceOneStep();
	}
	TestEqual(TEXT("Repair capped"), Core->GetHealth(), 6500);
	TestEqual(TEXT("Two increments"), Economy->GetBalance(), 1678);
	World->DestroyWorld(false);
	return true;
}

#endif
