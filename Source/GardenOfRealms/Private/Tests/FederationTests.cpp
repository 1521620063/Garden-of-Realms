#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmGameState.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPowerTest, "GardenOfRealms.Federation.DisconnectGrid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmPowerTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Owner = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
	auto* Production = NewObject<URealmProductionComponent>(Owner);
	auto* Civ = NewObject<URealmCivilizationComponent>(Owner);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::Human;
	Seat.CivilizationId = TEXT("FED");
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	Seat.SeatId = 1;
	Seat.CivilizationId = TEXT("EMR");
	Harvest->OpenSeat(Seat, FVector(0,12000,0));
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto Add = [&](FName Id, int32 X, uint8 SeatId = 0)
	{
		return World->SpawnActor<ARealmBuilding>(FVector(X,0,0), FRotator::ZeroRotator)->Initialize(SeatId, Id);
	};
	const uint32 Station = Add(TEXT("FED_B04"), 1800);
	const uint32 Extra = Add(TEXT("FED_B04"), 3000);
	const uint32 Factory = Add(TEXT("FED_B07"), -1800);
	const uint32 Lab = Add(TEXT("FED_B06"), -3000);
	const uint32 Tower = Add(TEXT("FED_B05"), -4000);
	const uint32 Enemy = Add(TEXT("EMR_B05"), -5000, 1);
	auto* Construction = World->GetSubsystem<URealmConstructionSubsystem>();
	Construction->Start(Data, Harvest, 26000.);
	Production->Configure(Data, Harvest);
	Civ->Configure(Harvest, Production);
	auto& Grid = Civ->Power;
	auto Step = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Construction->AdvanceOneStep();
			Civ->AdvanceOneStep();
			Production->AdvanceOneStep();
		}
	};
	Production->Queue(0, Lab, TEXT("Age2"));
	Step(1200);
	TestTrue(TEXT("Ready for vehicles"), Production->Age(0) == 2);
	auto* Wallet = Harvest->GetEconomy(0);
	TestFalse(TEXT("Enemy rejected"), Grid.Assign(Station, Enemy));
	TestTrue(TEXT("Power factory"), Grid.Assign(Station, Factory));
	TestFalse(TEXT("No stacking"), Grid.Assign(Extra, Factory));
	TestFalse(TEXT("Cooldown"), Grid.Assign(Station, Tower));
	Production->Queue(0, Factory, TEXT("FED_U06"));
	Step(80);
	auto Progress = [&]() { return Production->GetJobs(Factory).IsEmpty() ? -1 : Production->GetJobs(Factory)[0].Steps; };
	TestEqual(TEXT("25 percent power and matching line"), Progress(), 110);
	Step(20);
	TestTrue(TEXT("Retarget tower"), Grid.Assign(Station, Tower));
	TestEqual(TEXT("Faster defense"), Grid.ShotInterval(Tower, 20), 16);
	AddInfo(TEXT("AbilityEffect: FED_A16"));
	TestEqual(TEXT("Factory loses grid bonus"), Grid.Rate(Factory), 1.f);
	auto* Combat = NewObject<URealmCombatComponent>(Owner);
	Combat->Configure(Data, Harvest, Production, Owner);
	auto* Victim = CastChecked<ARealmBuilding>(Registry->Find(Enemy));
	Victim->SetVisibleTo(0, true);
	Combat->ResolveStep(1);
	const int32 AfterHit = Victim->GetHealth();
	TestTrue(TEXT("First shot"), AfterHit < 820);
	for (int64 Tick = 2; Tick <= 16; ++Tick)
	{
		Combat->ResolveStep(Tick);
	}
	TestEqual(TEXT("Still reloading"), Victim->GetHealth(), AfterHit);
	Combat->ResolveStep(17);
	TestTrue(TEXT("Powered shot at step 17"), Victim->GetHealth() < AfterHit);
	TestTrue(TEXT("Destroy station in combat"), Combat->ScheduleImpact(1, Station, 1000, 18));
	Combat->ResolveStep(18);
	TestNull(TEXT("Station gone"), Registry->Find(Station));
	for (int64 Tick = 19; Tick <= 33; ++Tick)
	{
		Combat->ResolveStep(Tick);
	}
	const int32 Unpowered = Victim->GetHealth();
	for (int64 Tick = 34; Tick <= 52; ++Tick)
	{
		Combat->ResolveStep(Tick);
	}
	TestEqual(TEXT("Normal reload"), Victim->GetHealth(), Unpowered);
	Combat->ResolveStep(53);
	TestTrue(TEXT("Basic shot after 20 steps"), Victim->GetHealth() < Unpowered);
	Step(1);
	const float BaseRate = Grid.Rate(Factory);
	const int32 ActiveBoosts = Grid.Links().Num();
	TestTrue(TEXT("Basic"), BaseRate == 1.f && ActiveBoosts == 0);
	TestEqual(TEXT("Tower stays functional"), Grid.ShotInterval(Tower, 20), 20);
	FRealmOrder Switch;
	Switch.Sequence = 1;
	Switch.Kind = ERealmOrderKind::Ability;
	Switch.UnitIds = {Factory};
	Switch.DefinitionId = TEXT("FED_A18");
	TestTrue(TEXT("Wrong seat rejected"), Router->Submit(1, Switch) == ERealmOrderResult::InvalidSource);
	TestTrue(TEXT("Switch accepted"), Router->Submit(0, Switch) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Replay blocked"), Router->Submit(0, Switch) == ERealmOrderResult::Replay);
	const int32 Paid = Wallet->GetBalance();
	const int32 Before = Progress();
	Step(100);
	TestEqual(TEXT("Switch holds payment"), Wallet->GetBalance(), Paid);
	TestEqual(TEXT("Switch holds progress"), Progress(), Before);
	TestTrue(TEXT("Heavy line"), Grid.IsHeavy(Factory));
	AddInfo(TEXT("AbilityEffect: FED_A18"));
	Step(20);
	TestEqual(TEXT("Unmatched resumes at base rate"), Progress(), Before + 20);
	Step(400);
	TestEqual(TEXT("Unit paid once"), Wallet->GetBalance(), 630);
	TestEqual(TEXT("Unit deployed without power"), Production->Population(0), 4);
	auto* Damaged = CastChecked<ARealmBuilding>(Registry->Find(Lab));
	Damaged->ApplyDamagePoints(30);
	TestFalse(TEXT("Core cannot be grid repaired"), Grid.Assign(Extra, Harvest->GetCore(0), true));
	TestTrue(TEXT("Repair lab"), Grid.Assign(Extra, Lab, true));
	Step(99);
	TestEqual(TEXT("Repair lock"), Damaged->GetHealth(), 1320);
	Step(20);
	TestEqual(TEXT("Restore twenty"), Damaged->GetHealth(), 1340);
	TestEqual(TEXT("Two crystals"), Wallet->GetBalance(), 628);
	Step(20);
	TestEqual(TEXT("No overheal"), Damaged->GetHealth(), 1350);
	TestEqual(TEXT("Three crystals total"), Wallet->GetBalance(), 627);
	World->DestroyWorld(false);
	return true;
}

#endif
