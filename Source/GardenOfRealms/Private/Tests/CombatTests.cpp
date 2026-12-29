#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Combat/RealmDamage.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Core/RealmMatchSummary.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCombatTest, "GardenOfRealms.Combat.SimultaneousCoreLoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCombatTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	const auto& Spec = Catalog->GetCatalog().GetUnits().FindChecked(TEXT("FED_U04"));
	const int32 Damage = FRealmDamage::Resolve({Spec.Damage, Spec.Weapon, TEXT("重甲")});
	TestEqual(TEXT("AP heavy armor"), Damage, 88);
	TestEqual(TEXT("Light heavy armor"), FRealmDamage::Resolve({14, TEXT("轻武"), TEXT("重甲")}), 5);
	TestEqual(TEXT("Zero multiplier"), FRealmDamage::Resolve({65, TEXT("穿甲"), TEXT("航空")}), 0);
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Production = NewObject<URealmProductionComponent>(State);
		auto* Combat = NewObject<URealmCombatComponent>(State);
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		Router->Start(3, 26000.);
		for (uint8 I = 0; I < 3; ++I)
		{
			FRealmSeat Seat;
			Seat.SeatId = I;
			Seat.CivilizationId = I == 0 ? TEXT("FED") : I == 1 ? TEXT("EMR") : TEXT("ARC");
			Seat.ControllerKind = I == 0 ? ERealmControllerKind::Human : ERealmControllerKind::AI;
			TestTrue(TEXT("Spawn"), Harvest->OpenSeat(Seat, FVector(0, I * 8000., 0)));
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Catalog, Harvest, 26000.);
		Production->Configure(Catalog, Harvest);
		Combat->Configure(Catalog, Harvest, Production, State);
		const uint32 A = Harvest->GetCore(0);
		const uint32 B = Harvest->GetCore(1);
		const uint32 C = Harvest->GetCore(2);
		const uint32 Worker = Harvest->GetWorkers(2)[0];
		FRealmOrder Move;
		Move.Sequence = 1;
		Move.UnitIds = {Worker};
		Move.Destination = FVector(0., 1000., 0.);
		Router->Submit(2, Move);
		Production->Queue(2, C, TEXT("ARC_U02"));
		Production->AdvanceOneStep();
		TestEqual(TEXT("Started job"), Production->Reserved(2), 1);
		TestTrue(TEXT("Incoming"), Combat->ScheduleImpact(0, C, 10000, 1));
		TestTrue(TEXT("In flight"), Combat->ScheduleImpact(2, A, 10000, 2));
		TestTrue(TEXT("First surrender"), Combat->Surrender(2));
		TestFalse(TEXT("Duplicate surrender"), Combat->Surrender(2));
		Combat->ResolveStep(1);
		TestEqual(TEXT("Still playing"), State->AliveCount(), 2);
		TestFalse(TEXT("No premature winner"), State->IsFinished());
		TestFalse(TEXT("Army gone"), Registry->Find(Worker) != nullptr);
		TestFalse(TEXT("Orders gone"), Router->ActiveIds().Contains(Worker));
		TestEqual(TEXT("Population freed"), Production->Reserved(2), 0);
		TestFalse(TEXT("No more shots"), Combat->ScheduleImpact(2, B, 10000, 3));
		Combat->ResolveStep(2);
		TestEqual(TEXT("Future shot removed"), State->AliveCount(), 2);
		if (Pass == 2)
		{
			Combat->Surrender(1);
			Combat->ResolveStep(3);
			TestTrue(TEXT("Sole survivor"), State->IsFinished() && State->Winner() == 0);
			TestFalse(TEXT("No postgame surrender"), Combat->Surrender(0));
			Move.UnitIds = {Harvest->GetWorkers(0)[0]};
			TestTrue(TEXT("Commands locked"), Router->Submit(0, Move) == ERealmOrderResult::Inactive);
		}
		else
		{
			for (int32 I = 0; I < 2; ++I)
			{
				const uint8 Attacker = uint8(I ^ Pass);
				Combat->ScheduleImpact(Attacker, Attacker ? A : B, 10000, 3);
			}
			Combat->ResolveStep(3);
			const int32 AliveCount = State->AliveCount();
			const bool bDraw = State->IsDraw();
			TestTrue(TEXT("Draw"), Damage == 88 && AliveCount == 0 && bDraw);
			TestTrue(TEXT("Only last two drew"), State->Drew(0) && State->Drew(1) && !State->Drew(2));
		}
		const auto Summary = BuildSummary(*State);
		if (Pass == 2)
		{
			TestEqual(TEXT("Survivor seat"), Summary.Outcome, FString(TEXT("第 1 席获胜")));
			TestEqual(TEXT("Earlier losses first"), Summary.LossOrder, FString(TEXT("3 → 2")));
		}
		else
		{
			TestEqual(TEXT("Draw participants"), Summary.Outcome, FString(TEXT("第 1、2 席平局")));
			TestEqual(TEXT("Draw excludes the early loss"), Summary.LossOrder, FString(TEXT("3")));
		}
		Combat->ResolveStep(4);
		TestEqual(TEXT("Final step frozen"), State->Step(), int64(3));
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWeaponTest, "GardenOfRealms.Combat.WeaponRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmWeaponTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Production = NewObject<URealmProductionComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	for (uint8 I = 0; I < 2; ++I)
	{
		FRealmSeat Seat;
		Seat.SeatId = I;
		Seat.CivilizationId = I ? TEXT("EMR") : TEXT("FED");
		Seat.ControllerKind = ERealmControllerKind::AI;
		Harvest->OpenSeat(Seat, FVector(10000., I * 8000., 0.));
	}
	auto Unit = [&](uint8 Seat, FName Name, double Y)
	{
		auto* Entity = World->SpawnActor<ARealmUnit>(FVector(0,Y,0), FRotator::ZeroRotator);
		Entity->Initialize(Seat, Name);
		return Entity;
	};
	auto* Infantry = Unit(0, TEXT("FED_U04"), 0.);
	auto* Air = Unit(1, TEXT("EMR_U10"), 500.);
	auto* Heavy = Unit(1, TEXT("EMR_U06"), 1601.);
	Air->SetVisibleTo(0, true);
	Heavy->SetVisibleTo(0, true);
	Production->Configure(Catalog, Harvest);
	Combat->Configure(Catalog, Harvest, Production, State);
	const int32 Initial = Catalog->GetCatalog().GetUnits().FindChecked(TEXT("EMR_U06")).Health;
	Combat->ResolveStep(1);
	TestEqual(TEXT("Outside range"), Heavy->GetHealth(), Initial);
	TestEqual(TEXT("Air excluded"), Air->GetHealth(), Catalog->GetCatalog().GetUnits().FindChecked(TEXT("EMR_U10")).Health);
	Heavy->SetActorLocation(FVector(0,1600,0));
	Heavy->SetVisibleTo(0, false);
	Combat->ResolveStep(2);
	TestEqual(TEXT("Cannot shoot blind"), Heavy->GetHealth(), Initial);
	Heavy->SetVisibleTo(0, true);
	Combat->ResolveStep(3);
	TestEqual(TEXT("At range"), Heavy->GetHealth(), Initial - 88);
	for (int64 Step = 4; Step <= 50; ++Step)
	{
		Combat->ResolveStep(Step);
	}
	TestEqual(TEXT("Reloading"), Heavy->GetHealth(), Initial - 88);
	Combat->ResolveStep(51);
	TestEqual(TEXT("Reloaded"), Heavy->GetHealth(), Initial - 176);
	TestTrue(TEXT("No return fire without sight"), Infantry->GetHealth() == 125);

	FRealmOrder Attack;
	Attack.Sequence = 1;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.UnitIds = {Infantry->GetEntityId()};
	Attack.TargetEntityId = Heavy->GetEntityId();
	Heavy->SetActorLocation(FVector(0,1900,0));
	TestTrue(TEXT("Attack accepted"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
	Combat->ResolveStep(52);
	TestTrue(TEXT("Approach observed target"), Router->GetApproach(Infantry->GetEntityId()) != nullptr);
	Heavy->SetVisibleTo(0, false);
	Heavy->SetActorLocation(FVector(0,2700,0));
	Combat->ResolveStep(53);
	const auto& Orders = Router->GetQueue(Infantry->GetEntityId());
	TestTrue(TEXT("Last observed position only"), Orders.Num() == 1 && Orders[0].Kind == ERealmOrderKind::Move
		&& Orders[0].TargetEntityId == 0 && Orders[0].Destination.Equals(FVector(0,1900,0)));
	Attack.Sequence = 2;
	Attack.TargetEntityId = Air->GetEntityId();
	Router->Submit(0, Attack);
	Combat->ResolveStep(54);
	TestTrue(TEXT("Cannot pursue aircraft"), Router->GetQueue(Infantry->GetEntityId()).IsEmpty());

	Heavy->SetVisibleTo(0, true);
	Attack.Sequence = 3;
	Attack.TargetEntityId = Heavy->GetEntityId();
	Router->Submit(0, Attack);
	Heavy->SetVisibleTo(0, false);
	Heavy->Destroy();
	Combat->ResolveStep(55);
	const auto& LastSeen = Router->GetQueue(Infantry->GetEntityId());
	TestTrue(TEXT("Hidden casualty does not disclose its fate"), LastSeen.Num() == 1
		&& LastSeen[0].Kind == ERealmOrderKind::Move && LastSeen[0].Destination.Equals(FVector(0,2700,0)));
	Router->Retire(Infantry->GetEntityId());
	auto* Observer = Unit(0, TEXT("FED_U01"), 600.);
	auto* Under = Unit(1, TEXT("EMR_U06"), 700.);
	Under->SetMaxHealth(Initial);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Catalog, 2);
	Fog->Refresh(56, {{Under->GetEntityId(), 1}, {Observer->GetEntityId(), 1}});
	TestTrue(TEXT("Underpass teammate sees target"), Fog->CanObserve(0, Under->GetEntityId()));
	for (int32 Step = 56; Step <= 100; ++Step)
	{
		Combat->ResolveStep(Step);
	}
	TestEqual(TEXT("Shared sight cannot shoot through deck"), Under->GetHealth(), Initial);
	Fog->Refresh(101, {});
	Combat->ResolveStep(101);
	TestEqual(TEXT("Open exit restores fire"), Under->GetHealth(), Initial - 88);
	// The shooter is isolated from all earlier observers. Movement precedes combat and fog refresh.
	auto* Rifle = Unit(0, TEXT("FED_U03"), -9000.);
	auto* Runner = Unit(1, TEXT("EMR_U02"), -10399.);
	const FVector LastObserved = Runner->GetActorLocation();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(Catalog, false);
	Nav->CombatPhase.AddLambda([Combat](int64 Step) { Combat->ResolveStep(101 + Step); });
	Fog->Advance();
	Attack.Sequence = 4;
	Attack.UnitIds = {Rifle->GetEntityId()};
	Attack.TargetEntityId = Runner->GetEntityId();
	TestTrue(TEXT("Acquire at sight limit"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
	FRealmOrder Flee;
	Flee.Sequence = 1;
	Flee.UnitIds = {Runner->GetEntityId()};
	Flee.Destination = FVector(0,-12000,0);
	TestTrue(TEXT("Run into fog"), Router->Submit(1, Flee) == ERealmOrderResult::Accepted);
	Nav->Step();
	TestFalse(TEXT("No observer left"), Fog->CanObserve(0, Runner->GetEntityId()));
	Nav->Step();
	const auto& Pursuit = Router->GetQueue(Rifle->GetEntityId());
	TestTrue(TEXT("Pursue last contact without hidden movement"), Pursuit.Num() == 1
		&& Pursuit[0].Kind == ERealmOrderKind::Move && Pursuit[0].Destination.Equals(LastObserved));
	World->DestroyWorld(false);
	return true;
}

#endif
