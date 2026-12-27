#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuRetreatTest, "GardenOfRealms.Taixu.RetreatInterrupted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuRetreatTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Civ = NewObject<URealmCivilizationComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Router->Start(2, 26000.);
	Nav->Configure(Data, false);
	FRealmSeat Seat;
	Seat.SeatId = 0;
	Seat.ControllerKind = ERealmControllerKind::Human;
	Seat.CivilizationId = TEXT("TAI");
	TestTrue(TEXT("Open TAI seat"), Harvest->OpenSeat(Seat, FVector::ZeroVector));
	Seat.SeatId = 1;
	Seat.ControllerKind = ERealmControllerKind::AI;
	Seat.CivilizationId = TEXT("FED");
	TestTrue(TEXT("Open FED seat"), Harvest->OpenSeat(Seat, FVector(9000, 0, 0)));

	auto* Anchor = World->SpawnActor<ARealmBuilding>(FVector(2200, 0, 0), FRotator::ZeroRotator);
	const uint32 AnchorId = Anchor->Initialize(0, TEXT("TAI_B04"));
	auto Spawn = [&](FName Definition, FVector Location)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Location, FRotator::ZeroRotator);
		Unit->Initialize(0, Definition);
		return Unit;
	};
	auto* First = Spawn(TEXT("TAI_U03"), FVector(2200, 100, 0));
	auto* Second = Spawn(TEXT("TAI_U04"), FVector(2300, 100, 0));
	auto* Third = Spawn(TEXT("TAI_U05"), FVector(2400, 100, 0));
	auto* Master = Spawn(TEXT("TAI_U13"), FVector(2500, 100, 0));
	// Keep the target outside ordinary weapon range while cultivation advances. It is
	// moved into the storm radius after the 100-point milestone is reached.
	auto* Enemy = World->SpawnActor<ARealmUnit>(FVector(12000, 100, 0), FRotator::ZeroRotator);
	const uint32 EnemyId = Enemy->Initialize(1, TEXT("FED_U01"));
	Enemy->SetVisibleTo(0, true);

	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	Fog->Configure(Data, 2);
	Combat->Configure(Data, Harvest, Lines, State);
	Nav->CombatPhase.AddUObject(Combat, &URealmCombatComponent::ResolveStep);

	for (int32 Step = 0; Step < 10000; ++Step)
	{
		Nav->Step();
	}
	TestEqual(TEXT("Cultivation reaches one hundred"), Civ->Cultivation.Points(First->GetEntityId()), 100);
	Enemy->SetActorLocation(FVector(3000, 100, 0));

	FRealmOrder Formation;
	Formation.Kind = ERealmOrderKind::Ability;
	Formation.Sequence = 1;
	Formation.UnitIds = {AnchorId};
	Formation.DefinitionId = TEXT("TAI_A16");
	TestTrue(TEXT("Formation starts"), Router->Submit(0, Formation) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Sword formation active"), Civ->Cultivation.InSwordFormation(First->GetEntityId())
		&& Civ->Cultivation.InSwordFormation(Second->GetEntityId())
		&& Civ->Cultivation.InSwordFormation(Third->GetEntityId()));
	FRealmOrder Storm = Formation;
	Storm.Sequence = 2;
	Storm.UnitIds = {Master->GetEntityId()};
	Storm.DefinitionId = TEXT("TAI_A13");
	const int32 BeforeStorm = Enemy->GetHealth();
	TestTrue(TEXT("Sword formation casts storm"), Router->Submit(0, Storm) == ERealmOrderResult::Accepted);
	Nav->Step();
	TestTrue(TEXT("Storm damages nearby enemy"), Enemy->GetHealth() < BeforeStorm);
	Storm.Sequence = 3;
	TestFalse(TEXT("Storm cooldown"), Router->Submit(0, Storm) == ERealmOrderResult::Accepted);

	FRealmOrder Retreat = Formation;
	Retreat.Sequence = 4;
	Retreat.UnitIds = {First->GetEntityId()};
	Retreat.TargetEntityId = AnchorId;
	TestTrue(TEXT("Retreat starts"), Router->Submit(0, Retreat) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Retreating blocks movement"), Router->GetQueue(First->GetEntityId()).IsEmpty());
	Fog->Refresh(State->Step(), Nav->RoadLayers());
	TestFalse(TEXT("Retreating unit grants vision"), Fog->CanObserve(0, First->GetEntityId()));

	FRealmOrder Stop = Retreat;
	Stop.Sequence = 5;
	Stop.Kind = ERealmOrderKind::Stop;
	Stop.DefinitionId = NAME_None;
	Stop.TargetEntityId = 0;
	TestTrue(TEXT("Manual interruption accepted"), Router->Submit(0, Stop) == ERealmOrderResult::Accepted);
	TestFalse(TEXT("Retreat interrupted"), Civ->Cultivation.Retreating(First->GetEntityId()));

	Retreat.Sequence = 6;
	TestTrue(TEXT("Retreat retries"), Router->Submit(0, Retreat) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Anchor destruction scheduled"), Combat->ScheduleImpact(1, AnchorId, 10000, State->Step() + 1));
	Nav->Step();
	TestNull(TEXT("Anchor destroyed"), World->GetSubsystem<URealmEntityRegistry>()->Find(AnchorId));
	TestEqual(TEXT("Interrupted retreat preserves points"), Civ->Cultivation.Points(First->GetEntityId()), 100);
	TestEqual(TEXT("No breakthrough after anchor loss"), Civ->Cultivation.Rank(First->GetEntityId()), 0);
	TestFalse(TEXT("Formation fails immediately when anchor is gone"), Civ->Cultivation.InSwordFormation(Second->GetEntityId()));

	TestTrue(TEXT("Formation fails immediately when anchor is gone"), !Civ->Cultivation.InSwordFormation(Master->GetEntityId()));

	World->DestroyWorld(false);
	return true;
}

#endif
