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
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

namespace
{
void CheckSupportPatient(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer || Args.Num() != 1)
	{
		return;
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("ARC_U03") && Args[0] == TEXT("Barrier"))
		{
			It->ApplyDamagePoints(10);
			UE_LOG(LogTemp, Display, TEXT("Roster barrier %u shield %d/%d health %d"), It->GetEntityId(),
				It->GetShield(), It->GetShieldCapacity(), It->GetHealth());
		}
		if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("ARC_U10"))
		{
			if (Args[0] == TEXT("Wound"))
			{
				It->ApplyDamagePoints(90);
			}
			UE_LOG(LogTemp, Display, TEXT("Roster patient %u health %d/%d"), It->GetEntityId(), It->GetHealth(), It->GetMaxHealth());
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs SupportPatient(TEXT("Realm.TestPatient"), TEXT("Wound or observe the interceptor or test the apprentice barrier in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CheckSupportPatient));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFieldSupportTest, "GardenOfRealms.Roster.FieldSupport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFieldSupportTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	TestNotNull(TEXT("Clients receive the health cap"), FRealmObservedEntity::StaticStruct()->FindPropertyByName(TEXT("MaxHealth")));
	using R = ERealmOrderResult;
	using K = ERealmOrderKind;
	for (const FString Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI")})
	{
		const bool bDrone = Code == TEXT("FED");
		const bool bPill = Code == TEXT("TAI");
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* Civ = NewObject<URealmCivilizationComponent>(State);
		auto* Combat = NewObject<URealmCombatComponent>(State);
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		Nav->Configure(Data, false);
		Router->Start(2, 26000.);
		FRealmSeat Seat;
		Seat.ControllerKind = ERealmControllerKind::Human;
		Seat.CivilizationId = FName(*Code);
		Harvest->OpenSeat(Seat, FVector::ZeroVector);
		Seat.SeatId = 1;
		Seat.CivilizationId = TEXT("NGT");
		Harvest->OpenSeat(Seat, FVector(12000,0,0));
		const double Range = bDrone ? 600. : 900.;
		auto Spawn = [&](FName Type, double X, uint8 Owner = 0)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(FVector(X,0,0), FRotator::ZeroRotator);
			Unit->Initialize(Owner, Type);
			return Unit;
		};
		auto* Support = Spawn(FName(*(Code + TEXT("_U09"))), 0.);
		auto* Patient = Spawn(FName(*(Code + TEXT("_U06"))), Range);
		auto* Soldier = Spawn(FName(*(Code + TEXT("_U03"))), 100.);
		auto* Enemy = Spawn(TEXT("NGT_U01"), 200., 1);
		auto* Core = CastChecked<ARealmBuilding>(World->GetSubsystem<URealmEntityRegistry>()->Find(Harvest->GetCore(0)));
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		Combat->Configure(Data, Harvest, Lines, State);
		Fog->Configure(Data, 2);
		Fog->Advance();
		const uint32 Id = Support->GetEntityId();
		auto* Wallet = Harvest->GetEconomy(0);
		const int32 Cash = Wallet->GetBalance();
		FRealmOrder Action;
		Action.Kind = K::Ability;
		Action.UnitIds = {Id};
		Action.DefinitionId = FName(*(Code + TEXT("_A09")));
		auto Use = [&](const ARealmEntity* Target)
		{
			Action.TargetEntityId = Target->GetEntityId();
			++Action.Sequence;
			return Router->Submit(0, Action);
		};
		auto Step = [Nav](int32 Count)
		{
			while (Count-- > 0)
			{
				Nav->Step();
			}
		};
		Enemy->ApplyDamagePoints(50);
		Soldier->ApplyDamagePoints(10);
		Core->ApplyDamagePoints(80);
		TestTrue(TEXT("Reject enemies and healthy patients"), Use(Enemy) != R::Accepted && Use(Patient) != R::Accepted);
		TestTrue(TEXT("Reject wrong class"), Use(bDrone ? static_cast<ARealmEntity*>(Soldier) : Core) != R::Accepted);
		Patient->ApplyDamagePoints(190);
		const int32 Wounded = Patient->GetHealth();
		Action.UnitIds = {Soldier->GetEntityId()};
		TestTrue(TEXT("Cannot borrow spell"), Use(Patient) != R::Accepted);
		Action.UnitIds = {Id};
		Patient->SetActorLocation(FVector(Range + 1.,0,0));
		TestTrue(TEXT("Outside reach"), Use(Patient) != R::Accepted);
		Patient->SetActorLocation(FVector(Range,0,0));
		FRealmOrder Move;
		Move.Kind = K::Move;
		Move.Sequence = ++Action.Sequence;
		Move.UnitIds = {Id};
		Move.Destination = FVector(2000,0,0);
		TestTrue(TEXT("Route active"), Router->Submit(0, Move) == R::Accepted);
		Action.bAppend = true;
		TestTrue(TEXT("Unsupported append preserves route"), Use(Patient) == R::InvalidKind
			&& Router->GetQueue(Id).Num() == 1 && Router->GetQueue(Id)[0].Kind == K::Move);
		Action.bAppend = false;
		if (!TestTrue(*FString::Printf(TEXT("%s legal support at range limit"), *Code), Use(Patient) == R::Accepted))
		{
			World->DestroyWorld(false);
			continue;
		}
		if (bPill)
		{
			TestEqual(TEXT("Instant medicine"), Patient->GetHealth(), Wounded + 160);
			AddInfo(TEXT("AbilityEffect: TAI_A09"));
			const auto Own = FRealmSeatView::Build(0, *Harvest, *Lines);
			const auto Other = FRealmSeatView::Build(1, *Harvest, *Lines);
			const auto* Caster = Own.Own(TEXT("TAI_U09"));
			TestTrue(TEXT("Owner sees cooldown"), Caster && Caster->AbilityCooldown == 240);
			TestTrue(TEXT("Opponent sees unit only"), Other.Entities.ContainsByPredicate([Id](const auto& Row)
			{
				return Row.Id == Id && !Row.AbilityCooldown;
			}));
			Step(239);
			TestTrue(TEXT("Cooldown active"), Use(Patient) != R::Accepted);
			Step(1);
			TestTrue(TEXT("Cooldown expires and healing caps"), Use(Patient) == R::Accepted && Patient->GetHealth() == Patient->GetMaxHealth());
			TestEqual(TEXT("No charge for pills"), Wallet->GetBalance(), Cash);
		}
		else
		{
			const auto Own = FRealmSeatView::Build(0, *Harvest, *Lines);
			const auto Other = FRealmSeatView::Build(1, *Harvest, *Lines);
			const auto* Worker = Own.Own(Support->GetDefinitionId());
			TestTrue(TEXT("Own channel and patient"), Worker && Worker->SupportState == static_cast<uint8>(ERealmSupportState::Working) && Worker->Target == Patient->GetEntityId());
			TestTrue(TEXT("No enemy support orders"), Other.Entities.ContainsByPredicate([Id](const auto& Row)
			{
				return Row.Id == Id && !Row.SupportState && !Row.Target;
			}));
			Step(19);
			TestEqual(TEXT("No early pulse"), Patient->GetHealth(), Wounded);
			Step(1);
			const int32 Pulse = bDrone ? 15 : 18;
			TestEqual(TEXT("One second of work"), Patient->GetHealth(), Wounded + Pulse);
			TestEqual(TEXT("Service cost"), Wallet->GetBalance(), Cash - (bDrone ? 2 : 0));
			AddInfo(FString::Printf(TEXT("AbilityEffect: %s_A09"), *Code));
			Patient->SetActorLocation(FVector(Range + 1.,0,0));
			Step(1);
			Patient->SetActorLocation(FVector(Range,0,0));
			Step(20);
			TestTrue(TEXT("Leaving range ends work"), Patient->GetHealth() == Wounded + Pulse && Router->GetQueue(Id).IsEmpty());
			TestTrue(TEXT("Restart"), Use(Patient) == R::Accepted);
			Step(19);
			FRealmOrder Stop;
			Stop.Sequence = ++Action.Sequence;
			Stop.UnitIds = {Id};
			Stop.Kind = K::Stop;
			TestTrue(TEXT("Stop accepted"), Router->Submit(0, Stop) == R::Accepted);
			Step(1);
			TestEqual(TEXT("Stop cancels work"), Patient->GetHealth(), Wounded + Pulse);
			if (bDrone)
			{
				const int32 Before = Core->GetHealth();
				TestTrue(TEXT("Wait for repair lock"), Use(Core) == R::Accepted);
				TestTrue(TEXT("Locked status"), Civ->Support.State(Id) == ERealmSupportState::RepairLocked);
				Step(39);
				TestEqual(TEXT("No early building repair"), Core->GetHealth(), Before);
				Step(19);
				TestEqual(TEXT("Repair after lock"), Core->GetHealth(), Before + 15);
				Wallet->Spend(Wallet->GetBalance() - 1);
				Step(40);
				TestTrue(TEXT("No partial payments"), Wallet->GetBalance() == 1 && Core->GetHealth() == Before + 15);
				const auto Paused = FRealmSeatView::Build(0, *Harvest, *Lines);
				const auto* Drone = Paused.Own(TEXT("FED_U09"));
				TestTrue(TEXT("Owner sees funding pause"), Drone && Drone->SupportState == static_cast<uint8>(ERealmSupportState::NeedsFunds));
				Wallet->Refund(1);
				Step(1);
				TestTrue(TEXT("Resumes once paid"), Wallet->GetBalance() == 0 && Core->GetHealth() == Before + 30);
			}
			else
			{
				TestTrue(TEXT("Switch to infantry"), Use(Soldier) == R::Accepted);
				Step(20);
				TestTrue(TEXT("Stop at full"), Soldier->GetHealth() == Soldier->GetMaxHealth() && Router->GetQueue(Id).IsEmpty());
			}
			TestTrue(TEXT("Start on living patient"), Use(Patient) == R::Accepted);
			Patient->ApplyDamagePoints(99999);
			Step(20);
			TestTrue(TEXT("No resurrection"), Patient->GetHealth() == 0 && Router->GetQueue(Id).IsEmpty());
		}
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmLifeSpringTest, "GardenOfRealms.Roster.LifeSpring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmLifeSpringTest::RunTest(const FString& Parameters)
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
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(Data, false);
	World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::Human;
	Seat.CivilizationId = TEXT("EMR");
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	Seat.SeatId = 1;
	Seat.CivilizationId = TEXT("FED");
	Harvest->OpenSeat(Seat, FVector(12000,0,0));
	auto* Sites = World->GetSubsystem<URealmConstructionSubsystem>();
	Sites->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Data, 2);
	Fog->Advance();
	for (int32 Y : {-3, 3})
	{
		TestTrue(TEXT("Build spring"), Sites->Rules.Begin(0, TEXT("EMR_B04"), {10,Y}) == ERealmPlacementResult::Allowed);
		for (int32 Tick = 0; Tick < 360; ++Tick)
		{
			Nav->Step();
		}
	}
	auto* Patient = World->SpawnActor<ARealmUnit>(FVector(2800,0,0), FRotator::ZeroRotator);
	Patient->Initialize(0, TEXT("EMR_U03"));
	auto* Enemy = World->SpawnActor<ARealmUnit>(FVector(2500,0,0), FRotator::ZeroRotator);
	Enemy->Initialize(1, TEXT("FED_U03"));
	for (auto* Unit : {Patient, Enemy})
	{
		Unit->SetMaxHealth(100);
		Unit->ApplyDamagePoints(60);
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	TArray<ARealmBuilding*> Springs;
	for (uint32 Id : Registry->OwnedIds(0))
	{
		auto* Site = Cast<ARealmBuilding>(Registry->Find(Id));
		if (Site && Site->GetDefinitionId() == TEXT("EMR_B04"))
		{
			Site->ApplyDamagePoints(20);
			Springs.Add(Site);
		}
	}
	if (TestEqual(TEXT("Two living springs"), Springs.Num(), 2))
	{
		auto Step = [Nav](int32 Count)
		{
			while (Count-- > 0)
			{
				Nav->Step();
			}
		};
		const int32 BuildingHealth = Springs[0]->GetHealth();
		Step(19);
		TestEqual(TEXT("No early pulse"), Patient->GetHealth(), 40);
		Step(1);
		TestEqual(TEXT("Ten meters and overlap heals once"), Patient->GetHealth(), 46);
		AddInfo(TEXT("AbilityEffect: EMR_A16"));
		TestTrue(TEXT("No structures or enemies"), Enemy->GetHealth() == 40 && Springs[0]->GetHealth() == BuildingHealth);
		Patient->SetActorLocation(FVector(2801,0,0));
		Step(20);
		TestEqual(TEXT("Outside both springs"), Patient->GetHealth(), 46);
		Patient->SetActorLocation(FVector(2800,0,0));
		Step(10);
		Springs[0]->Destroy();
		Step(10);
		TestEqual(TEXT("Other spring maintains coverage"), Patient->GetHealth(), 52);
		Springs[1]->Destroy();
		Step(20);
		TestEqual(TEXT("No healing after loss"), Patient->GetHealth(), 52);
	}
	World->DestroyWorld(false);
	return true;
}

#endif
