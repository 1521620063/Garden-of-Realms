#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCampTest, "GardenOfRealms.Emerald.MoveWorkshop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCampTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Owner = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
	auto* Lines = NewObject<URealmProductionComponent>(Owner);
	auto* Civ = NewObject<URealmCivilizationComponent>(Owner);
	auto* Combat = NewObject<URealmCombatComponent>(Owner);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Build = World->GetSubsystem<URealmConstructionSubsystem>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Router->Start(2, 26000.);
	Nav->Configure(Data, false);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::Human;
	Seat.CivilizationId = TEXT("EMR");
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	Seat.SeatId = 1;
	Seat.CivilizationId = TEXT("FED");
	Harvest->OpenSeat(Seat, FVector(-12000,0,0));
	auto* Shop = World->SpawnActor<ARealmBuilding>(FVector(1700,1000,0), FRotator::ZeroRotator);
	const uint32 Workshop = Shop->Initialize(0, TEXT("EMR_B03"));
	auto* Carrier = World->SpawnActor<ARealmUnit>(FVector(2400,1000,0), FRotator::ZeroRotator);
	const uint32 Beast = Carrier->Initialize(0, TEXT("EMR_U09"));
	Build->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	Combat->Configure(Data, Harvest, Lines, Owner);
	Fog->Configure(Data, 2);
	Fog->Advance();
	auto Step = [Nav](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Nav->Step();
		}
	};
	auto* Wallet = Harvest->GetEconomy(0);
	const uint32 Job = Lines->Queue(0, Workshop, TEXT("EMR_U03"));
	Step(60);
	const int32 Before = Wallet->GetBalance();
	TestEqual(TEXT("Half paid"), Before, 1950);
	FRealmOrder Order;
	Order.UnitIds = {Beast};
	Order.DefinitionId = TEXT("EMR_A09");
	Order.Kind = ERealmOrderKind::Ability;
	auto Migrate = [&](uint32 Target, FIntPoint Point = FIntPoint::ZeroValue)
	{
		++Order.Sequence;
		Order.TargetEntityId = Target;
		Order.Destination = FRealmPlacement::Center(Point);
		return Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	const bool bCorePacked = Migrate(Harvest->GetCore(0));
	TestTrue(TEXT("Pack"), Migrate(Workshop));
	TestFalse(TEXT("No duplicate pack"), Migrate(Workshop));
	auto* Archer = World->SpawnActor<ARealmUnit>();
	auto* Enemy = World->SpawnActor<ARealmUnit>(FVector(600,0,0), FRotator::ZeroRotator);
	FRealmOrder Attack;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.Sequence = ++Order.Sequence;
	Attack.UnitIds = {Beast, Archer->Initialize(0, TEXT("EMR_U03"))};
	Attack.TargetEntityId = Enemy->Initialize(1, TEXT("FED_U03"));
	Fog->Advance();
	TestTrue(TEXT("Packing carrier leaves archer free to attack"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted
		&& Router->GetQueue(Beast).IsEmpty() && !Router->GetQueue(Archer->GetEntityId()).IsEmpty());
	Router->Retire(Archer->GetEntityId());
	Archer->Destroy();
	Enemy->Destroy();
	Step(119);
	TestTrue(TEXT("Still on ground"), Registry->Find(Workshop) == Shop);
	Step(1);
	const int32 Paid = Wallet->GetBalance();
	const int32 Spawned = Lines->Population(0) - 4;
	TestTrue(TEXT("Paused"), Paid == Before && Spawned == 0 && !bCorePacked);
	TestNull(TEXT("No target while packed"), Registry->Find(Workshop));
	TestEqual(TEXT("Retain reservation"), Lines->Reserved(0), 1);
	TestFalse(TEXT("Cannot cancel cargo"), Lines->Cancel(Job));
	TestTrue(TEXT("Old footprint free"), Build->Rules.Check(0, TEXT("EMR_B03"), {9,5}) == ERealmPlacementResult::Allowed);
	FRealmOrder Move;
	Move.Sequence = ++Order.Sequence;
	Move.UnitIds = {Beast};
	Move.Destination = FVector(6000,1000,0);
	TestTrue(TEXT("Move"), Router->Submit(0, Move) == ERealmOrderResult::Accepted);
	Step(20);
	TestTrue(TEXT("Loaded speed"), FMath::IsNearlyEqual(Carrier->GetActorLocation().X, 2754.4, .1));
	Step(200);
	TestFalse(TEXT("Remote drop rejected"), Migrate(0, {9,5}));
	TestFalse(TEXT("No overlap"), Migrate(0, {30,5}));
	Build->Rules.ProtectExit({26,5});
	TestFalse(TEXT("Protected exit"), Migrate(0, {26,5}));
	const FIntPoint Cell(34,5);
	TestTrue(TEXT("Camp outside base"), Migrate(0, Cell));
	Step(119);
	TestNull(TEXT("Still deploying"), Registry->Find(Workshop));
	auto* Blocker = World->SpawnActor<ARealmUnit>(FRealmPlacement::Center(Cell), FRotator::ZeroRotator);
	Blocker->Initialize(0, TEXT("EMR_U02"));
	Step(1);
	TestNull(TEXT("Late collision keeps cargo"), Registry->Find(Workshop));
	Blocker->Destroy();
	TestTrue(TEXT("Retry"), Migrate(0, Cell));
	Step(120);
	TestTrue(TEXT("Single original workshop"), Registry->Find(Workshop) == Shop
		&& Shop->GetActorLocation().Equals(FRealmPlacement::FootprintCenter(Cell, {4,3})));
	AddInfo(TEXT("AbilityEffect: EMR_A09"));
	TestEqual(TEXT("Payment still held"), Wallet->GetBalance(), Before);
	Step(60);
	TestEqual(TEXT("One recruit"), Lines->Population(0), 5);
	TestEqual(TEXT("Paid only once"), Wallet->GetBalance(), 1900);
	Lines->Queue(0, Workshop, TEXT("EMR_U03"));
	Step(60);
	TestTrue(TEXT("Pack again"), Migrate(Workshop));
	Step(120);
	Combat->ScheduleImpact(1, Beast, 1000, 1);
	Combat->ResolveStep(1);
	TestNull(TEXT("Lost carrier"), Registry->Find(Beast));
	TestFalse(TEXT("Lost cargo"), IsValid(Shop));
	TestEqual(TEXT("No refund on death"), Wallet->GetBalance(), 1850);
	TestEqual(TEXT("Reservation released"), Lines->Reserved(0), 0);
	TestTrue(TEXT("Queue cleared"), Lines->GetJobs(Workshop).IsEmpty());
	auto* Lab = World->SpawnActor<ARealmBuilding>(FVector(0,-2000,0), FRotator::ZeroRotator);
	auto* Pen = World->SpawnActor<ARealmBuilding>(FVector(0,-4000,0), FRotator::ZeroRotator);
	Lines->Queue(0, Lab->Initialize(0, TEXT("EMR_B06")), TEXT("Age2"));
	Step(1200);
	const uint32 PenId = Pen->Initialize(0, TEXT("EMR_B07"));
	TestTrue(TEXT("Replacement accepted"), Lines->Queue(0, PenId, TEXT("EMR_U09")) > 0);
	Step(360);
	TestEqual(TEXT("Replacement trained"), Lines->Population(0), 5);
	TestEqual(TEXT("Rebuild cost"), Wallet->GetBalance(), 600);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWoodlandTest, "GardenOfRealms.Emerald.Woodland",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmWoodlandTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Owner = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
	auto* Lines = NewObject<URealmProductionComponent>(Owner);
	auto* Civ = NewObject<URealmCivilizationComponent>(Owner);
	auto* Combat = NewObject<URealmCombatComponent>(Owner);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Router->Start(2, 26000.);
	Nav->Configure(Data, false);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::Human;
	Seat.CivilizationId = TEXT("EMR");
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	Seat.SeatId = 1;
	Seat.CivilizationId = TEXT("FED");
	Harvest->OpenSeat(Seat, FVector(6500,0,0));
	auto* Hunter = World->SpawnActor<ARealmUnit>(FVector(5000,0,0), FRotator::ZeroRotator);
	const uint32 Id = Hunter->Initialize(0, TEXT("EMR_U12"));
	const uint32 Hauler = Harvest->GetWorkers(0)[0];
	auto* Worker = Registry->Find(Hauler);
	Worker->SetActorLocation(FVector(4000,250,0));
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	Civ->AddWoodland({5000,0,0}, FVector::ForwardVector);
	Combat->Configure(Data, Harvest, Lines, Owner);
	Fog->Configure(Data, 2);
	FRealmOrder Move;
	Move.UnitIds = {Hauler};
	Move.Sequence = 1;
	Move.Destination = FVector(6000,250,0);
	Router->Submit(0, Move);
	for (int32 Step = 1; Step <= 59; ++Step)
	{
		Nav->Step();
		if (Step == 20)
		{
			TestTrue(TEXT("15 percent faster on trail"), FMath::IsNearlyEqual(Worker->GetActorLocation().X, 4575., .1));
		}
	}
	TestTrue(TEXT("Not concealed early"), Fog->CanObserve(1, Id));
	Nav->Step();
	TestFalse(TEXT("Hidden after three seconds"), Fog->CanObserve(1, Id));
	AddInfo(TEXT("AbilityEffect: EMR_A12"));
	const auto* Contact = Fog->Contacts(0).Find(Id);
	TestTrue(TEXT("Hunter owner sees woodland camouflage"), Contact && Contact->bConcealed);
	TestFalse(TEXT("No marker for undetected hunter"), Fog->Contacts(1).Contains(Id));
	auto* Enemy = World->SpawnActor<ARealmUnit>(FVector(5900,0,0), FRotator::ZeroRotator);
	Enemy->Initialize(1, TEXT("FED_U03"));
	Enemy->SetMaxHealth(120);
	Fog->Advance();
	Combat->ResolveStep(1);
	Fog->Advance();
	TestTrue(TEXT("Firing reveals hunter"), Enemy->GetHealth() < 120 && Fog->CanObserve(1, Id));
	Contact = Fog->Contacts(1).Find(Id);
	TestTrue(TEXT("Hunter no longer marked after firing"), Contact && !Contact->bConcealed);
	for (int32 Step = 0; Step < 159; ++Step)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Concealment cooldown"), Fog->CanObserve(1, Id));
	Nav->Step();
	TestFalse(TEXT("Ready after eight seconds"), Fog->CanObserve(1, Id));
	Hunter->SetActorLocation(FVector(5010,0,0));
	Nav->Step();
	TestTrue(TEXT("Moving reveals hunter"), Fog->CanObserve(1, Id));
	Contact = Fog->Contacts(0).Find(Id);
	TestTrue(TEXT("Hunter owner loses cloak on move"), Contact && !Contact->bConcealed);
	World->DestroyWorld(false);
	return true;
}

#endif
