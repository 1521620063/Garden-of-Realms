#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Civilizations/RealmFactionProfile.h"
#include "Combat/RealmCombatComponent.h"
#include "Network/RealmSeatView.h"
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
	auto* Healer = Spawn(TEXT("TAI_U09"), FVector(2050, 100, 0));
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
	auto* Scout = World->SpawnActor<ARealmUnit>(FVector(2800, 0, 0), FRotator::ZeroRotator);
	Scout->Initialize(1, TEXT("FED_U02"));
	Scout->SetMaxHealth(1000);
	Fog->Refresh(State->Step(), Nav->RoadLayers());
	TestTrue(TEXT("Caster sees target"), Fog->CanObserve(0, EnemyId));

	FRealmOrder Formation;
	Formation.Kind = ERealmOrderKind::Ability;
	Formation.Sequence = 1;
	Formation.UnitIds = {AnchorId};
	Formation.DefinitionId = TEXT("TAI_A16");
	TestTrue(TEXT("Formation starts"), Router->Submit(0, Formation) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Sword formation active"), Civ->Cultivation.InSwordFormation(First->GetEntityId())
		&& Civ->Cultivation.InSwordFormation(Second->GetEntityId())
		&& Civ->Cultivation.InSwordFormation(Third->GetEntityId()));
	TestEqual(TEXT("Master casts but cannot take disciple damage bonus"), Civ->Cultivation.DamageFactor(Master->GetEntityId()), 1.);
	const auto Own = FRealmSeatView::Build(0, *Harvest, *Lines);
	const auto Other = FRealmSeatView::Build(1, *Harvest, *Lines);
	const auto* Disciple = Own.Own(TEXT("TAI_U03"));
	TestTrue(TEXT("Owner sees sword formation and cultivation"), Disciple && Disciple->Cultivation == 100
		&& Disciple->Formation == static_cast<uint8>(ERealmFormationKind::Sword));
	const auto* Seen = Other.Entities.FindByPredicate([First](const auto& Item) { return Item.Id == First->GetEntityId(); });
	TestTrue(TEXT("Enemy sees disciple without private points"), Seen && Seen->Cultivation == 0);
	FRealmOrder Storm = Formation;
	Storm.Sequence = 2;
	Storm.UnitIds = {Master->GetEntityId()};
	Storm.DefinitionId = TEXT("TAI_A13");
	const int32 BeforeStorm = Enemy->GetHealth();
	TestTrue(TEXT("Sword formation casts storm"), Router->Submit(0, Storm) == ERealmOrderResult::Accepted);
	Nav->Step();
	TestTrue(TEXT("Storm damages nearby enemy"), Enemy->GetHealth() < BeforeStorm);
	AddInfo(TEXT("AbilityEffect: TAI_A13"));
	TestEqual(TEXT("Fifty second storm cooldown"), Civ->Cultivation.Cooldown(Master->GetEntityId()), 999);
	Storm.Sequence = 3;
	TestFalse(TEXT("Storm cooldown"), Router->Submit(0, Storm) == ERealmOrderResult::Accepted);

	FRealmOrder Retreat = Formation;
	Retreat.Sequence = 4;
	Retreat.UnitIds = {First->GetEntityId()};
	Retreat.TargetEntityId = AnchorId;
	TestTrue(TEXT("Retreat starts"), Router->Submit(0, Retreat) == ERealmOrderResult::Accepted);
	First->ApplyDamagePoints(20);
	const int32 Wounded = First->GetHealth();
	FRealmOrder Pill = Retreat;
	Pill.Sequence = 5;
	Pill.UnitIds = {Healer->GetEntityId()};
	Pill.TargetEntityId = First->GetEntityId();
	Pill.DefinitionId = TEXT("TAI_A09");
	TestTrue(TEXT("Retreat rejects medicine before fog refresh"), Router->Submit(0, Pill) == ERealmOrderResult::InvalidTarget
		&& First->GetHealth() == Wounded && Civ->Support.Cooldown(Healer->GetEntityId()) == 0);
	TestTrue(TEXT("Retreating blocks movement"), Router->GetQueue(First->GetEntityId()).IsEmpty());
	Fog->Refresh(State->Step(), Nav->RoadLayers());
	TestFalse(TEXT("Retreating unit grants vision"), Fog->CanObserve(0, First->GetEntityId()));
	TestFalse(TEXT("Detection cannot reveal a retreating disciple"), Fog->CanObserve(1, First->GetEntityId()));
	TestFalse(TEXT("Master does not replace a missing disciple"), Civ->Cultivation.InSwordFormation(Master->GetEntityId()));

	const auto During = FRealmSeatView::Build(0, *Harvest, *Lines);
	const auto* Training = During.Own(TEXT("TAI_B04"));
	TestTrue(TEXT("Owner sees occupant timer without losing population"), Training && Training->RetreatSteps == 400
		&& During.FreePopulation == Own.FreePopulation);
	Scout->SetActorLocation(FVector(12100, 500, 0));
	FRealmOrder Stop = Retreat;
	Stop.Sequence = 6;
	Stop.Kind = ERealmOrderKind::Stop;
	Stop.DefinitionId = NAME_None;
	Stop.TargetEntityId = 0;
	TestTrue(TEXT("Manual interruption accepted"), Router->Submit(0, Stop) == ERealmOrderResult::Accepted);
	TestFalse(TEXT("Retreat interrupted"), Civ->Cultivation.Retreating(First->GetEntityId()));
	TestTrue(TEXT("Visibility waits for local fog refresh"), First->IsHidden());

	Enemy->SetActorLocation(FVector(12000, 100, 0));
	Retreat.Sequence = 7;
	TestTrue(TEXT("Retreat retries"), Router->Submit(0, Retreat) == ERealmOrderResult::Accepted);
	for (int32 Step = 0; Step < 379; ++Step)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Anchor destruction scheduled"), Combat->ScheduleImpact(1, AnchorId, 10000, State->Step() + 1));
	Nav->Step();
	TestNull(TEXT("Anchor destroyed"), World->GetSubsystem<URealmEntityRegistry>()->Find(AnchorId));
	TestEqual(TEXT("Interrupted retreat preserves points"), Civ->Cultivation.Points(First->GetEntityId()), 100);
	TestEqual(TEXT("No breakthrough after anchor loss"), Civ->Cultivation.Rank(First->GetEntityId()), 0);
	TestFalse(TEXT("Formation fails immediately when anchor is gone"), Civ->Cultivation.InSwordFormation(Second->GetEntityId()));

	TestFalse(TEXT("Destroyed anchor releases its hidden occupant"), Civ->Cultivation.Retreating(First->GetEntityId()));
	TestTrue(TEXT("Owner can select the released disciple"), Fog->CanObserve(0, First->GetEntityId()));
	for (int32 Step = 0; Step < 21; ++Step)
	{
		Nav->Step();
	}
	TestEqual(TEXT("Destroyed anchor cannot complete later"), Civ->Cultivation.Rank(First->GetEntityId()), 0);

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuTrainingTest, "GardenOfRealms.Taixu.Breakthrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuTrainingTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto* Profile = LoadObject<URealmFactionProfile>(nullptr, TEXT("/Game/Civilizations/Taixu/DA_TAI.DA_TAI"));
	TestTrue(TEXT("Taixu orders registered"), Profile && Profile->CivilizationId == TEXT("TAI")
		&& Profile->Orders.Contains(TEXT("TAI_A16")) && Profile->Orders.Contains(TEXT("TAI_A13")));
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
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	Seat.SeatId = 1;
	Seat.CivilizationId = TEXT("FED");
	Harvest->OpenSeat(Seat, FVector(18000., 0., 0.));
	const FVector Site(9000., 0., 0.);
	const uint32 Anchor = World->SpawnActor<ARealmBuilding>(Site, FRotator::ZeroRotator)->Initialize(0, TEXT("TAI_B04"));
	auto Spawn = [&](FName Def, double X, double Y)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Site + FVector(X, Y, 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Def);
		return Unit;
	};
	auto* First = Spawn(TEXT("TAI_U03"), 900., 0.);
	const uint32 Id = First->GetEntityId();
	auto* Second = Spawn(TEXT("TAI_U04"), -600., 0.);
	auto* Third = Spawn(TEXT("TAI_U05"), 0., -600.);
	Spawn(TEXT("TAI_U09"), 0., 550.);
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	Fog->Configure(Data, 2);
	Combat->Configure(Data, Harvest, Lines, State);
	auto& Rules = Civ->Cultivation;
	auto Advance = [&](int32 Steps)
	{
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Civ->AdvanceOneStep();
		}
	};
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.DefinitionId = TEXT("TAI_A16");
	auto Submit = [&](uint32 Source, uint32 Target = 0)
	{
		++Order.Sequence;
		Order.UnitIds = {Source};
		Order.TargetEntityId = Target;
		return Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	Advance(10000);
	const int32 Population = Lines->Population(0);
	First->SetActorLocation(Site + FVector(3200., 0., 0.));
	TestFalse(TEXT("Remote retreat rejected"), Submit(Id, Anchor));
	First->SetActorLocation(Site + FVector(900., 0., 0.));
	TestTrue(TEXT("Sword"), Submit(Anchor) && Rules.InSwordFormation(Id));
	TestTrue(TEXT("Sword damage"), FMath::IsNearlyEqual(Rules.DamageFactor(Id), 1.15));
	Third->SetActorLocation(Site + FVector(0., -1100., 0.));
	Advance(1);
	TestFalse(TEXT("Support unit cannot replace a missing disciple"), Rules.InSwordFormation(Id));
	Third->SetActorLocation(Site + FVector(0., -600., 0.));
	Advance(1);
	TestTrue(TEXT("Rejoining restores sword formation"), Rules.InSwordFormation(Third->GetEntityId()));
	TestTrue(TEXT("Defense"), Submit(Anchor) && FMath::IsNearlyEqual(Rules.Reduction(Id), .15));
	TestEqual(TEXT("Anchor itself does not gain disciple defense"), Rules.Reduction(Anchor), 0.);
	TestTrue(TEXT("Gathering replaces defense"), Submit(Anchor) && Rules.Reduction(Id) == 0.);
	Advance(1998);
	TestEqual(TEXT("Twenty guard awards gain three extra points"), Rules.Points(Id), 123);
	TestTrue(TEXT("Begin retreat"), Submit(Id, Anchor));
	TestFalse(TEXT("Only one slot"), Submit(Second->GetEntityId(), Anchor));
	Fog->Refresh(1, Nav->RoadLayers());
	TestFalse(TEXT("No sight beyond the building"), Fog->Visible(0, Site + FVector(2200., 0., 0.), 0));
	Advance(399);
	TestEqual(TEXT("Population during retreat"), Lines->Population(0), Population);
	TestEqual(TEXT("Still waiting"), Rules.Rank(Id), 0);
	TestEqual(TEXT("Unspent before 20 seconds"), Rules.Points(Id), 123);
	Advance(1);
	TestEqual(TEXT("Rank one"), Rules.Rank(Id), 1);
	AddInfo(TEXT("AbilityEffect: TAI_A16"));
	TestEqual(TEXT("Exact payment"), Rules.Points(Id), 23);
	TestEqual(TEXT("New health"), First->GetHealth(), 171);
	TestTrue(TEXT("Exit clears blocked doorway"), First->GetActorLocation().Y >= 405.
		&& FVector::Dist2D(First->GetActorLocation(), Site + FVector(0., 550., 0.)) >= 210.);
	Advance(10000);
	TestTrue(TEXT("Second training"), Submit(Id, Anchor));
	Advance(401);
	TestEqual(TEXT("Second rank uses base health"), First->GetHealth(), 186);
	TestEqual(TEXT("Exactly two ranks"), Rules.Rank(Id), 2);
	Advance(10000);
	TestFalse(TEXT("No third breakthrough"), Submit(Id, Anchor));
	TestEqual(TEXT("Population after retreat"), Lines->Population(0), Population);
	Second->ApplyDamagePoints(108);
	TestTrue(TEXT("Wounded disciple enters"), Submit(Second->GetEntityId(), Anchor));
	Advance(400);
	TestEqual(TEXT("Quarter health remains quarter health"), Second->GetHealth(), 40);
	Third->SetActorLocation(Site + FVector(0., -600., 150.));
	TestTrue(TEXT("Enter from ramp"), Submit(Third->GetEntityId(), Anchor));
	Advance(400);
	TestTrue(TEXT("Ground exit uses doorway elevation"), Rules.Rank(Third->GetEntityId()) == 1
		&& FMath::IsNearlyZero(Third->GetActorLocation().Z));
	const FVector Door = Site + FVector(950., 0., 0.);
	const uint32 Academy = World->SpawnActor<ARealmBuilding>(Door - FVector(0., 550., 0.), FRotator::ZeroRotator)->Initialize(0, TEXT("TAI_B03"));
	Second->SetActorLocation(Door);
	TestTrue(TEXT("Retreat from adjacent academy exit"), Submit(Second->GetEntityId(), Anchor));
	TestTrue(TEXT("Queue at academy"), Lines->Queue(0, Academy, TEXT("TAI_U03")) != 0);
	for (int32 Step = 0; Step < 120; ++Step)
	{
		Lines->AdvanceOneStep();
	}
	TestTrue(TEXT("Hidden disciple does not obstruct deployment"), Lines->GetJobs(Academy).IsEmpty());
	Advance(400);
	Fog->Refresh(2, Nav->RoadLayers());
	const auto View = FRealmSeatView::Build(0, *Harvest, *Lines);
	const auto* Record = View.Entities.FindByPredicate([Id](const auto& Entry) { return Entry.Id == Id; });
	TestTrue(TEXT("Client health cap follows rank"), Record && Record->MaxHealth == 186);
	const uint32 Lab = World->SpawnActor<ARealmBuilding>(FVector(2100,0,0), FRotator::ZeroRotator)->Initialize(0, TEXT("TAI_B06"));
	auto* Fighter = Spawn(TEXT("TAI_U03"), 5000., 0.);
	Fighter->SetMaxHealth(155);
	Third->SetActorLocation(Site + FVector(0., -600., 0.));
	TestTrue(TEXT("Enter retreat while study is pending"), Submit(Third->GetEntityId(), Anchor));
	TestTrue(TEXT("Research golden body"), Lines->Queue(0, Lab, TEXT("TAI_T07")) != 0);
	for (int32 Step = 0; Step < 400; ++Step)
	{
		Lines->AdvanceOneStep();
	}
	TestEqual(TEXT("Golden body and two ranks multiply once"), First->GetMaxHealth(), 205);
	TestEqual(TEXT("Golden body at rank two"), Second->GetMaxHealth(), 190);
	TestEqual(TEXT("Wounded rank two remains at quarter health"), Second->GetHealth(), 48);
	TestTrue(TEXT("Hidden disciple benefits once"), Rules.Retreating(Third->GetEntityId()) && Third->GetMaxHealth() == 160);
	Advance(400);
	TestTrue(TEXT("Exit recalculates both multipliers from base"), Rules.Rank(Third->GetEntityId()) == 2 && Third->GetMaxHealth() == 174);
	auto* Rival = World->SpawnActor<ARealmUnit>(Site + FVector(5600., 0., 0.), FRotator::ZeroRotator);
	Rival->Initialize(1, TEXT("FED_U03"));
	Rival->SetMaxHealth(1000);
	Nav->CombatPhase.AddUObject(Combat, &URealmCombatComponent::ResolveStep);
	Fog->Refresh(3, Nav->RoadLayers());
	for (int32 Step = 0; Step < 21; ++Step)
	{
		Nav->Step();
	}
	TestEqual(TEXT("An engaged second grants two points"), Rules.Points(Fighter->GetEntityId()), 2);
	TestEqual(TEXT("No golden body without breakthrough"), Fighter->GetMaxHealth(), 155);
	World->DestroyWorld(false);
	return true;
}

#endif
