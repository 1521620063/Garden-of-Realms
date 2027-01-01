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
#include "Economy/RealmEconomyComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

namespace
{
struct FNightBattle
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ARealmGameState* State = World->SpawnActor<ARealmGameState>();
	URealmHarvestComponent* Harvest = NewObject<URealmHarvestComponent>(State);
	URealmProductionComponent* Lines = NewObject<URealmProductionComponent>(State);
	URealmCivilizationComponent* Civ = NewObject<URealmCivilizationComponent>(State);
	URealmCombatComponent* Combat = NewObject<URealmCombatComponent>(State);
	URealmOrderRouter* Router = World->GetSubsystem<URealmOrderRouter>();
	URealmNavigationSubsystem* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	URealmFogOfWarSubsystem* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	URealmEntityRegistry* Registry = World->GetSubsystem<URealmEntityRegistry>();
	uint32 Sequence = 0;

	FNightBattle()
	{
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	}

	~FNightBattle()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	ARealmBuilding* Building(FName Type, double X, double Y = 0.)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(FVector(X, Y, 0), FRotator::ZeroRotator);
		Site->Initialize(0, Type);
		return Site;
	}

	ARealmUnit* Unit(FName Type, double X, double Y = 0., uint8 Seat = 0)
	{
		auto* Recruit = World->SpawnActor<ARealmUnit>(FVector(X, Y, 0), FRotator::ZeroRotator);
		Recruit->Initialize(Seat, Type);
		return Recruit;
	}

	bool Start()
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return false;
		}
		Router->Start(2, 26000.);
		Nav->Configure(Data, false);
		FRealmSeat Seat;
		Seat.SeatId = 0;
		Seat.ControllerKind = ERealmControllerKind::Human;
		Seat.CivilizationId = TEXT("NGT");
		if (!Harvest->OpenSeat(Seat, FVector(-10000, -9000, 0)))
		{
			return false;
		}
		Seat.SeatId = 1;
		Seat.CivilizationId = TEXT("FED");
		if (!Harvest->OpenSeat(Seat, FVector(17000, 9000, 0)))
		{
			return false;
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		Fog->Configure(Data, 2);
		Combat->Configure(Data, Harvest, Lines, State);
		Nav->CombatPhase.AddUObject(Combat, &URealmCombatComponent::ResolveStep);
		return true;
	}

	void Tick(int32 Count = 1)
	{
		while (Count-- > 0)
		{
			Nav->Step();
		}
		Fog->Refresh(State->Step(), Nav->RoadLayers());
	}

	FRealmSeatView View(uint8 Seat = 0) const { return FRealmSeatView::Build(Seat, *Harvest, *Lines); }

	ERealmOrderResult CastOrder(uint32 Source, FName Ability, uint32 Target = 0)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Source};
		Order.DefinitionId = Ability;
		Order.TargetEntityId = Target;
		return Router->Submit(0, Order);
	}

	bool Kill(uint32 Id, int32 Delay = 1) { return Combat->ScheduleImpact(1, Id, 9999, State->Step() + Delay); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNameTowerWitness, "GardenOfRealms.Art.NameTowerWitness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNameTowerWitness::RunTest(const FString& Parameters)
{
	FNightBattle B;
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0)->GetEntityId();
	const uint32 Infantry = B.Unit(TEXT("NGT_U03"), 1050)->GetEntityId();
	auto* Scout = B.Unit(TEXT("FED_U09"), 14000., 9000., 1);
	if (!TestTrue(TEXT("Setup"), B.Start() && B.Kill(Infantry)))
	{
		return false;
	}
	B.Tick(40);
	auto& Souls = B.Civ->Souls;
	TestTrue(TEXT("Only the owner witnessed pickup"), Souls.TowerCue(Tower, 0).Lantern > 0
		&& !Souls.TowerCue(Tower, 1).Lantern && !B.Fog->CanObserve(1, Tower));
	Scout->SetActorLocation(FVector(700., -600., 1200.));
	B.Fog->RefreshCurrent();
	auto Observed = [&B, Tower]() -> FRealmTowerCue
	{
		const auto View = B.View(1);
		const auto* Row = View.Entities.FindByPredicate([Tower](const auto& Item) { return Item.Id == Tower; });
		return Row ? Row->TowerCue : FRealmTowerCue{};
	};
	TestTrue(TEXT("No pickup replay on reveal"), B.Fog->CanObserve(1, Tower) && !Observed().Lantern);
	TestTrue(TEXT("Request ground reform"), B.CastOrder(Tower, TEXT("NGT_A16"), Infantry) == ERealmOrderResult::Accepted);
	B.Tick(90);
	Scout->SetActorLocation(FVector(14000., 9000., 1200.));
	B.Fog->RefreshCurrent();
	B.Tick(10);
	TestTrue(TEXT("Deployment hidden at the instant of release"), !B.Fog->CanObserve(1, Tower)
		&& Souls.TowerCue(Tower, 0).Release && !Souls.TowerCue(Tower, 1).Release);
	Scout->SetActorLocation(FVector(700., -600., 1200.));
	B.Fog->RefreshCurrent();
	const auto Late = Observed();
	TestTrue(TEXT("No release or lane hint on reveal"), B.Fog->CanObserve(1, Tower) && !Late.Release && !Late.bAir);
	B.Tick(21);
	TestTrue(TEXT("Cues expire"), !Souls.TowerCue(Tower, 0).Release && !Souls.TowerCue(Tower, 0).Lantern);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBlackIronFoundryWitness, "GardenOfRealms.Art.BlackIronFoundryWitness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBlackIronFoundryWitness::RunTest(const FString& Parameters)
{
	FNightBattle B;
	const uint32 Lab = B.Building(TEXT("NGT_B06"), -3000.)->GetEntityId();
	const uint32 Foundry = B.Building(TEXT("NGT_B07"), 0.)->GetEntityId();
	auto* Scout = B.Unit(TEXT("FED_U09"), 14000., 9000., 1);
	auto* Blocker = B.Unit(TEXT("NGT_U01"), 0., 650.);
	if (!TestTrue(TEXT("Two seats and a working lab"), B.Start()))
	{
		return false;
	}
	B.Harvest->GetEconomy(0)->Refund(4000);
	if (!TestTrue(TEXT("Research second age"), B.Lines->Queue(0, Lab, TEXT("Age2")) != 0))
	{
		return false;
	}
	for (int32 Step = 0; Step < 1200; ++Step)
	{
		B.Lines->AdvanceOneStep();
	}
	B.Tick();
	auto Gate = [&B, Foundry](uint8 Seat)
	{
		const auto View = B.View(Seat);
		const auto* Row = View.Entities.FindByPredicate([Foundry](const auto& Item) { return Item.Id == Foundry; });
		return Row && !Row->bRemembered ? int32(Row->ExitSteps) : -1;
	};
	for (FName Unit : {TEXT("NGT_U06"), TEXT("NGT_U07"), TEXT("NGT_U08"), TEXT("NGT_U09")})
	{
		const uint32 Job = B.Lines->Queue(0, Foundry, Unit);
		B.Tick(2);
		TestTrue(Unit.ToString() + TEXT(" cancellation does not open the doors"), Job && B.Lines->Cancel(Job) && Gate(0) == 0);
	}
	if (!TestTrue(TEXT("Train a nightmare"), B.Lines->Queue(0, Foundry, TEXT("NGT_U07")) != 0))
	{
		return false;
	}
	B.Tick(290);
	const auto& Jobs = B.Lines->GetJobs(Foundry);
	TestTrue(TEXT("Paid but obstructed"), Jobs.Num() == 1 && Jobs[0].Steps == 280 && Jobs[0].Paid == 260 && Gate(0) == 0);
	Blocker->SetActorLocation(FVector(-1700., 650., 0.));
	B.Tick();
	TestTrue(TEXT("Only the owner saw the release"), B.Lines->GetJobs(Foundry).IsEmpty() && Gate(0) > 0 && Gate(1) == -1);
	Scout->SetActorLocation(FVector(700., -600., 1200.));
	B.Fog->RefreshCurrent();
	TestTrue(TEXT("A late scout cannot recover a hidden delivery"), Gate(0) > 0 && Gate(1) == 0);
	B.Tick(24);
	TestTrue(TEXT("Door signal expires"), Gate(0) == 0 && Gate(1) == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingNestWitness, "GardenOfRealms.Art.NightWingNestWitness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightWingNestWitness::RunTest(const FString& Parameters)
{
	FNightBattle B;
	const uint32 Lab = B.Building(TEXT("NGT_B06"), -3000.)->GetEntityId();
	const uint32 Nest = B.Building(TEXT("NGT_B08"), 0.)->GetEntityId();
	auto* Scout = B.Unit(TEXT("FED_U09"), 14000., 9000., 1);
	B.Unit(TEXT("NGT_U01"), 0., 750.);
	auto* Blocker = B.Unit(TEXT("NGT_U11"), 0., 750.);
	Blocker->SetActorLocation(FVector(0., 750., 1200.));
	if (!TestTrue(TEXT("Two seats and a working lab"), B.Start()))
	{
		return false;
	}
	B.Harvest->GetEconomy(0)->Refund(4000);
	if (!TestTrue(TEXT("Research second age"), B.Lines->Queue(0, Lab, TEXT("Age2")) != 0))
	{
		return false;
	}
	for (int32 Step = 0; Step < 1200; ++Step)
	{
		B.Lines->AdvanceOneStep();
	}
	B.Tick();
	auto Gate = [&B, Nest](uint8 Seat)
	{
		const auto View = B.View(Seat);
		const auto* Row = View.Entities.FindByPredicate([Nest](const auto& Item) { return Item.Id == Nest; });
		return Row && !Row->bRemembered ? int32(Row->ExitSteps) : -1;
	};
	for (FName Unit : {TEXT("NGT_U10"), TEXT("NGT_U11")})
	{
		const uint32 Job = B.Lines->Queue(0, Nest, Unit);
		B.Tick(2);
		TestTrue(Unit.ToString() + TEXT(" cancellation does not open the roof"), Job && B.Lines->Cancel(Job) && Gate(0) == 0);
	}
	if (!TestTrue(TEXT("Train a gargoyle"), B.Lines->Queue(0, Nest, TEXT("NGT_U10")) != 0))
	{
		return false;
	}
	B.Tick(490);
	const auto& Jobs = B.Lines->GetJobs(Nest);
	TestTrue(TEXT("The air lane is blocked even after payment"), Jobs.Num() == 1 && Jobs[0].Steps == 480 && Jobs[0].Paid == 520 && Gate(0) == 0);
	Blocker->SetActorLocation(FVector(-1700., 750., 1200.));
	B.Tick();
	TestTrue(TEXT("A ground cart does not obstruct takeoff and only the owner saw it"), B.Lines->GetJobs(Nest).IsEmpty() && Gate(0) > 0 && Gate(1) == -1);
	Scout->SetActorLocation(FVector(700., -600., 1200.));
	B.Fog->RefreshCurrent();
	TestTrue(TEXT("A late scout cannot recover a hidden delivery"), Gate(0) > 0 && Gate(1) == 0);
	B.Tick(24);
	TestTrue(TEXT("Takeoff signal expires"), Gate(0) == 0 && Gate(1) == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAncientTombWitness, "GardenOfRealms.Art.AncientTombWitness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAncientTombWitness::RunTest(const FString& Parameters)
{
	FNightBattle B;
	const uint32 Lab = B.Building(TEXT("NGT_B06"), -3000.)->GetEntityId();
	B.Building(TEXT("NGT_B07"), -5200.);
	const uint32 Tomb = B.Building(TEXT("NGT_B11"), 0.)->GetEntityId();
	auto* Scout = B.Unit(TEXT("FED_U09"), 14000., 9000., 1);
	auto* Cart = B.Unit(TEXT("NGT_U01"), 0., 750.);
	auto* Flyer = B.Unit(TEXT("NGT_U11"), 0., 750.);
	Flyer->SetActorLocation(FVector(0., 750., 1200.));
	if (!TestTrue(TEXT("A working tomb with both lanes blocked"), B.Start()))
	{
		return false;
	}
	B.Harvest->GetEconomy(0)->Refund(13000);
	for (const auto* Age : {TEXT("Age2"), TEXT("Age3")})
	{
		if (!TestTrue(Age, B.Lines->Queue(0, Lab, FName(Age)) != 0))
		{
			return false;
		}
		for (int32 Step = 0; Step < 1800 && !B.Lines->GetJobs(Lab).IsEmpty(); ++Step)
		{
			B.Lines->AdvanceOneStep();
		}
	}
	B.Tick();
	TestEqual(TEXT("The dragon still needs a palace"), B.Lines->Queue(0, Tomb, TEXT("NGT_U15")), 0u);
	B.Building(TEXT("NGT_B12"), -7100.);
	B.Tick();
	auto Exit = [this, &B, Tomb](uint8 Seat, bool bAir = false)
	{
		const auto View = B.View(Seat);
		const auto* Row = View.Entities.FindByPredicate([Tomb](const auto& Item) { return Item.Id == Tomb; });
		if (Row)
		{
			TestEqual(TEXT("Exit layer only accompanies a witnessed takeoff"), Row->bAirExit, bAir);
		}
		return Row && !Row->bRemembered ? int32(Row->ExitSteps) : -1;
	};
	for (FName Unit : {TEXT("NGT_U12"), TEXT("NGT_U13"), TEXT("NGT_U14"), TEXT("NGT_U15")})
	{
		const uint32 Job = B.Lines->Queue(0, Tomb, Unit);
		B.Tick(2);
		TestTrue(Unit.ToString() + TEXT(" cancellation leaves both exits shut"), Job && B.Lines->Cancel(Job) && Exit(0) == 0);
	}
	for (bool bAir : {false, true})
	{
		const FName Type(bAir ? TEXT("NGT_U15") : TEXT("NGT_U13"));
		if (!TestTrue(Type.ToString(), B.Lines->Queue(0, Tomb, Type) != 0))
		{
			return false;
		}
		const auto& Jobs = B.Lines->GetJobs(Tomb);
		const int32 Duration = Jobs[0].Duration;
		for (int32 I = 0; I < Duration + 5; ++I)
		{
			B.Lines->AdvanceOneStep();
		}
		TestTrue(TEXT("Paid job waiting at the matching exit"), Jobs.Num() == 1 && Jobs[0].Steps == Duration
			&& Jobs[0].Paid == (bAir ? 2520 : 665) && Exit(0) == 0);
		auto* Blocker = bAir ? Flyer : Cart;
		Blocker->SetActorLocation(FVector(-1700., 750., bAir ? 1200. : 0.));
		B.Tick();
		TestTrue(TEXT("Only the owner saw the release"), B.Lines->GetJobs(Tomb).IsEmpty() && Exit(0, bAir) > 0 && Exit(1) <= 0);
		Scout->SetActorLocation(FVector(700., -600., 1200.));
		B.Fog->RefreshCurrent();
		TestTrue(TEXT("A late scout cannot recover the release"), Exit(0, bAir) > 0 && Exit(1) == 0);
		Scout->SetActorLocation(FVector(14000., 9000., 1200.));
		B.Tick(ARealmBuilding::ExitDuration);
		TestEqual(TEXT("Exit signal expires"), Exit(0), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulPalaceWitness, "GardenOfRealms.Art.SoulPalaceWitness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSoulPalaceWitness::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	FNightBattle B;
	const uint32 Palace = B.Building(TEXT("NGT_B12"), -2000.)->GetEntityId();
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0.)->GetEntityId();
	auto* Scout = B.Unit(TEXT("FED_U09"), 14000., 9000., 1);
	const uint32 Victim = B.Unit(TEXT("NGT_U03"), 900.)->GetEntityId();
	if (!TestTrue(TEXT("Setup"), B.Start()))
	{
		return false;
	}
	auto CastReturn = [&]() { return B.CastOrder(Palace, TEXT("NGT_A17")); };
	auto Cue = [&B, Palace](uint8 Seat)
	{
		const auto View = B.View(Seat);
		const auto* Item = View.Entities.FindByPredicate([Palace](const auto& Row) { return Row.Id == Palace && !Row.bRemembered; });
		return Item ? Item->TowerCue : FRealmTowerCue{};
	};
	B.Tick(3599);
	TestTrue(TEXT("Last charge step, no book"), CastReturn() == R::Charging && !Cue(0).PalaceSteps);
	B.Tick();
	TestTrue(TEXT("Rejected without spending or stamping"), CastReturn() == R::NoStoredSoul
		&& !B.Civ->Souls.Cooldown(Palace) && !Cue(0).PalaceSteps && !Cue(0).SealCount);
	B.Kill(Victim);
	B.Tick(40);
	TestTrue(TEXT("Cast in fog"), !B.Fog->CanObserve(1, Palace) && CastReturn() == R::Accepted);
	TestTrue(TEXT("Single actual admission"), Cue(0).PalaceSteps == 48 && Cue(0).SealCount == 1
		&& B.Lines->GetJobs(Tower).Num() == 1 && B.Civ->Souls.Cooldown(Palace) == 3600);
	B.Tick(8);
	Scout->SetActorLocation(FVector(-1800., -600., 1200.));
	B.Fog->RefreshCurrent();
	TestTrue(TEXT("Late scout sees no book, progress or count"), B.Fog->CanObserve(1, Palace)
		&& !Cue(1).PalaceSteps && !Cue(1).SealCount && B.View(1).Souls.IsEmpty());
	TestTrue(TEXT("Rejection cannot replay the book"), CastReturn() == R::Charging && Cue(0).PalaceSteps == 40);
	B.Tick(39);
	TestTrue(TEXT("Last step"), Cue(0).PalaceSteps == 1 && Cue(0).SealCount == 1);
	B.Tick();
	TestTrue(TEXT("Both signals expired"), !Cue(0).PalaceSteps && !Cue(0).SealCount);

	Scout->SetActorLocation(FVector(14000., 9000., 1200.));
	B.Tick(3512);
	for (int32 I = 0; I < 6; ++I)
	{
		B.Kill(B.Unit(TEXT("NGT_U03"), 900., I * 50.)->GetEntityId());
		B.Tick(40);
	}
	Scout->SetActorLocation(FVector(-1800., -600., 1200.));
	B.Fog->RefreshCurrent();
	TestTrue(TEXT("Witnessed cast"), B.Fog->CanObserve(1, Palace) && CastReturn() == R::Accepted);
	const auto Public = B.View(1);
	const auto* Seen = Public.Entities.FindByPredicate([Palace](const auto& Row) { return Row.Id == Palace && !Row.bRemembered; });
	TestTrue(TEXT("Witness sees the book alone"), Seen && Seen->TowerCue.PalaceSteps == 48 && !Seen->TowerCue.SealCount
		&& !Seen->AbilityCooldown && Seen->Jobs.IsEmpty() && Public.Souls.IsEmpty());
	TestTrue(TEXT("Only five seals for six entries"), Cue(0).SealCount == 5 && B.View().Souls.Num() == 1);
	B.Tick(48);
	TestTrue(TEXT("Public book expired"), !Cue(1).PalaceSteps && !Cue(1).SealCount);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightOnce, "GardenOfRealms.EternalNight.ConsumeOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightOnce::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	FNightBattle B;
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0)->GetEntityId();
	const uint32 Other = B.Building(TEXT("NGT_B04"), 2000)->GetEntityId();
	const uint32 Yard = B.Building(TEXT("NGT_B03"), -4000)->GetEntityId();
	const uint32 Palace = B.Building(TEXT("NGT_B12"), -7000)->GetEntityId();
	const uint32 Lab = B.Building(TEXT("NGT_B06"), -9000)->GetEntityId();
	B.Building(TEXT("NGT_B07"), -11000);
	const uint32 Infantry = B.Unit(TEXT("NGT_U03"), 1000)->GetEntityId();
	const uint32 Dragon = B.Unit(TEXT("NGT_U15"), 5000)->GetEntityId();
	const uint32 Distant = B.Unit(TEXT("NGT_U03"), 8000)->GetEntityId();
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	TestTrue(TEXT("Confirmed casualties"), B.Kill(Infantry) && B.Kill(Infantry)
		&& B.Kill(Dragon) && B.Kill(Distant));
	B.Tick();
	TestEqual(TEXT("One lamp per eligible death, none for dragon"), B.View().Count(TEXT("SoulLamp")), 2);
	TestEqual(TEXT("Lamps take no population"), B.Lines->Population(0), 3);
	B.Tick(39);
	TestEqual(TEXT("Two towers collect only once"), B.View().Count(TEXT("SoulLamp")), 1);
	TestTrue(TEXT("First reform accepted"), B.CastOrder(Tower, TEXT("NGT_A16"), Infantry) == R::Accepted);
	AddInfo(TEXT("AbilityEffect: NGT_A16"));
	TestTrue(TEXT("No duplicate at second tower"), B.CastOrder(Other, TEXT("NGT_A16"), Infantry) != R::Accepted);
	auto* Wallet = B.Harvest->GetEconomy(0);
	const int32 Balance = Wallet->GetBalance();
	B.Tick(50);
	const auto& Work = B.Lines->GetJobs(Tower);
	if (TestEqual(TEXT("One paid job"), Work.Num(), 1))
	{
		const auto Job = Work[0];
		TestTrue(TEXT("Cost 54, duration 5 seconds, half paid"), Job.Cost == 54 && Job.Duration == 100 && Job.Paid == 27);
		TestTrue(TEXT("Single refund"), B.Lines->Cancel(Job.Id) && !B.Lines->Cancel(Job.Id));
		TestEqual(TEXT("Only refund money paid"), Wallet->GetBalance(), Balance);
		TestTrue(TEXT("Same record reusable"), B.CastOrder(Other, TEXT("NGT_A16"), Infantry) == R::Accepted);
		B.Tick(100);
		TestEqual(TEXT("One fresh recruit"), B.View().Count(TEXT("NGT_U03")), 1);
		const int32 Stored = B.View().Souls.Num();
		const int32 Queued = B.Lines->GetJobs(Tower).Num() + B.Lines->GetJobs(Other).Num();
		const int32 Consumed = B.View().Count(TEXT("NGT_U03"));
		const int32 Reserved = B.Lines->Reserved(0);
		TestTrue(TEXT("OneRecord"), Stored + Queued + Consumed <= 1 && Reserved <= 1);
		TestEqual(TEXT("Paid once"), Wallet->GetBalance(), Balance - 54);
		TestTrue(TEXT("Consumed record stays spent"), B.CastOrder(Tower, TEXT("NGT_A16"), Infantry) != R::Accepted);
	}
	B.Tick(600 - B.State->Step());
	TestEqual(TEXT("599 steps of life"), B.View().Count(TEXT("SoulLamp")), 1);
	B.Tick();
	TestEqual(TEXT("Expired at 30 seconds"), B.View().Count(TEXT("SoulLamp")), 0);
	TestTrue(TEXT("Empty ledger does not block recruitment"), B.Lines->Queue(0, Yard, TEXT("NGT_U03")) != 0);
	Wallet->Refund(5000);
	TestTrue(TEXT("Research age two"), B.Lines->Queue(0, Lab, TEXT("Age2")) != 0);
	B.Tick(1200);
	TestTrue(TEXT("Research age three"), B.Lines->Queue(0, Lab, TEXT("Age3")) != 0);
	B.Tick(1800);
	TestEqual(TEXT("Age three capacity"), B.Lines->Capacity(0), 80);
	for (int32 I = 0; I < 6; ++I)
	{
		B.Kill(B.Unit(TEXT("NGT_U03"), 900, 180. * I)->GetEntityId());
	}
	B.Tick(160);
	for (int32 I = B.Lines->Population(0); I < 79; ++I)
	{
		B.Unit(TEXT("NGT_U02"), 12000, 100. * I);
	}
	TestTrue(TEXT("Ultimate at 79/80"), B.CastOrder(Palace, TEXT("NGT_A17")) == R::Accepted);
	B.Tick();
	TestEqual(TEXT("One stamp for the one remaining place"), B.Civ->Souls.TowerCue(Palace, 0).SealCount, uint8(1));
	TestEqual(TEXT("One place left"), B.Lines->GetJobs(Tower).Num()
		+ B.Lines->GetJobs(Other).Num(), 1);
	TestEqual(TEXT("Population capped"), B.Lines->Population(0) + B.Lines->Reserved(0), 80);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightLampLifecycle, "GardenOfRealms.EternalNight.LampLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightLampLifecycle::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	FNightBattle B;
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0)->GetEntityId();
	const uint32 Priest = B.Unit(TEXT("NGT_U09"), 0, 3200)->GetEntityId();
	const uint32 Victim = B.Unit(TEXT("NGT_U04"), 0, 2700)->GetEntityId();
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	TestTrue(TEXT("Death creates lamp"), B.Kill(Victim));
	B.Tick();
	const auto View = B.View();
	const auto* Lamp = View.Own(TEXT("SoulLamp"));
	if (!TestNotNull(TEXT("One visible lamp"), Lamp))
	{
		return false;
	}
	TestTrue(TEXT("Priest collects once"), B.CastOrder(Priest, TEXT("NGT_A09"), Lamp->Id) == R::Accepted);
	TestTrue(TEXT("Second collect rejected"), B.CastOrder(Priest, TEXT("NGT_A09"), Lamp->Id) != R::Accepted);
	B.Tick();
	const auto Carrying = B.View();
	const auto* Carrier = Carrying.Own(TEXT("NGT_U09"));
	TestTrue(TEXT("Cargo not yet stored"), Carrier && Carrier->bCarryingSoul && Carrying.Souls.IsEmpty() && !Carrying.Own(TEXT("SoulLamp")));
	B.Tick(140);
	TestEqual(TEXT("Delivered to tower"), B.View().Souls.Num(), 1);
	AddInfo(TEXT("AbilityEffect: NGT_A09"));
	TestTrue(TEXT("Tower reforms delivered record"), B.CastOrder(Tower, TEXT("NGT_A16"), Victim) == R::Accepted);
	B.Tick(160);
	TestEqual(TEXT("Automatic return clears exit for recruit"), B.View().Count(TEXT("NGT_U04")), 1);
	const uint32 Second = B.Unit(TEXT("NGT_U04"), 8000)->GetEntityId();
	B.Kill(Second);
	B.Tick();
	const auto More = B.View();
	const auto* Target = More.Own(TEXT("SoulLamp"));
	if (!TestNotNull(TEXT("Second lamp"), Target))
	{
		return false;
	}
	TestFalse(TEXT("No lamp sight"), B.Fog->Visible(0, Target->Location, 0));
	TestTrue(TEXT("Too far away"), B.CastOrder(Priest, TEXT("NGT_A09"), Target->Id) == R::InvalidTarget);
	auto* Shooter = B.Unit(TEXT("FED_U03"), 8500, 0, 1);
	Shooter->SetMaxHealth(100);
	B.Tick();
	FRealmOrder Attack;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.Sequence = 1;
	Attack.UnitIds = {Shooter->GetEntityId()};
	Attack.TargetEntityId = Target->Id;
	TestTrue(TEXT("Enemy can target a visible lamp"), B.Router->Submit(1, Attack) == R::Accepted);
	B.Tick();
	TestTrue(TEXT("Destroyed lamp unavailable"), !B.Registry->Find(Target->Id) && !B.Civ->Souls.Collect(Second, Priest));
	TestTrue(TEXT("Surrender"), B.Combat->Surrender(0));
	B.Tick();
	TestTrue(TEXT("No elimination lamps or extra battle kills"), B.Registry->OwnedIds(0).IsEmpty() && B.Civ->Souls.Stored(0).IsEmpty()
		&& B.Combat->Report(1) && B.Combat->Report(1)->UnitsDestroyed == 2 && B.Combat->Report(1)->BuildingsDestroyed == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightProjection, "GardenOfRealms.EternalNight.Projection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightProjection::RunTest(const FString& Parameters)
{
	FNightBattle B;
	auto* Flier = B.Unit(TEXT("NGT_U10"), 6000);
	auto* Infantry = B.Unit(TEXT("NGT_U03"), -920, 2000);
	B.Building(TEXT("NGT_B04"), -920, 3400);
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	B.Nav->ConfigureBay(2);
	B.Nav->Bay()->SetOldRoad(true);
	Flier->SetActorLocation(FVector(6000,0,1200));
	B.Kill(Flier->GetEntityId());
	B.Kill(Infantry->GetEntityId());
	B.Tick();
	const auto View = B.View();
	TestEqual(TEXT("Air and ramp both drop"), View.Count(TEXT("SoulLamp")), 2);
	for (const auto& Item : View.Entities)
	{
		if (Item.Definition == TEXT("SoulLamp"))
		{
			TestTrue(TEXT("Nearest bank or legal ramp ground"), Item.Layer == 0 && Item.Location.Z == 0.
				&& (Item.Location.Equals(FVector(-920,2000,0)) || (Item.Location.X == 6000. && FMath::Abs(Item.Location.Y) == 2800.)));
		}
	}
	B.Tick(39);
	TestEqual(TEXT("Ramp shares collection layer with shore"), B.View().Souls.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightConstruction, "GardenOfRealms.EternalNight.Construction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightConstruction::RunTest(const FString& Parameters)
{
	FNightBattle B;
	const uint32 Victim = B.Unit(TEXT("NGT_U03"), -7600, -10400)->GetEntityId();
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	B.Tick();
	auto& Rules = B.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	TestTrue(TEXT("Tower site"), Rules.Begin(0, TEXT("NGT_B04"), {-43,-52}) == ERealmPlacementResult::Allowed);
	B.Tick(360);
	const auto Built = B.View();
	const auto* Tower = Built.Own(TEXT("NGT_B04"));
	if (!TestNotNull(TEXT("Tower built"), Tower))
	{
		return false;
	}
	TestEqual(TEXT("Full interval at completion"), Tower->AbilityCooldown, 40);
	B.Kill(Victim);
	B.Tick(39);
	TestEqual(TEXT("No early collection"), B.View().Souls.Num(), 0);
	B.Tick();
	TestEqual(TEXT("First pulse"), B.View().Souls.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPalaceCharge, "GardenOfRealms.EternalNight.PalaceRebuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmPalaceCharge::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	FNightBattle B;
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0)->GetEntityId();
	const uint32 Palace = B.Building(TEXT("NGT_B12"), -2000)->GetEntityId();
	const uint32 Soldier = B.Unit(TEXT("NGT_U03"), 1000)->GetEntityId();
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	auto* Wallet = B.Harvest->GetEconomy(0);
	const int32 Balance = Wallet->GetBalance();
	TestTrue(TEXT("Casualty"), B.Kill(Soldier));
	TestTrue(TEXT("Demolish one step before ready"), B.Kill(Palace, 3599));
	B.Tick(3599);
	TestNull(TEXT("Palace destroyed"), B.Registry->Find(Palace));
	TestTrue(TEXT("Stored soul survives"), B.View().Souls.Num() == 1);
	TestTrue(TEXT("Old palace rejected"), B.CastOrder(Palace, TEXT("NGT_A17")) == R::InvalidSource);
	auto* Replacement = B.Building(TEXT("NGT_B12"), -2000);
	Replacement->SetMaxHealth(2500);
	const uint32 NewId = Replacement->GetEntityId();
	auto CastReturn = [&]() { return B.CastOrder(NewId, TEXT("NGT_A17")); };
	TestTrue(TEXT("Unregistered palace cannot spend a soul"), CastReturn() == R::InvalidSource);
	const uint32 PendingTower = B.Building(TEXT("NGT_B04"), 4000)->GetEntityId();
	TestTrue(TEXT("Unregistered tower cannot spend a soul"), B.CastOrder(PendingTower, TEXT("NGT_A16"), Soldier) == R::InvalidSource);
	TestTrue(TEXT("No early batch"), B.Lines->GetJobs(Tower).IsEmpty()
		&& B.Lines->GetJobs(PendingTower).IsEmpty() && B.View().Souls.Num() == 1);
	B.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Replacement);
	B.Tick();
	TestEqual(TEXT("Fresh 180 seconds"), B.Civ->AbilityCooldown(*Replacement), 3600);
	B.Tick(3599);
	TestEqual(TEXT("One step remains"), B.Civ->AbilityCooldown(*Replacement), 1);
	TestTrue(TEXT("No inherited charge"), CastReturn() == R::Charging);
	TestEqual(TEXT("No refund on demolition"), Wallet->GetBalance(), Balance);
	B.Tick();
	TestTrue(TEXT("Ready at 3600"), CastReturn() == R::Accepted);
	B.Tick(20);
	const auto& Jobs = B.Lines->GetJobs(Tower);
	if (!TestEqual(TEXT("Exactly one accelerated job"), Jobs.Num(), 1))
	{
		return false;
	}
	const uint32 Job = Jobs[0].Id;
	TestTrue(TEXT("Original casualty partly paid"), Jobs[0].DeathId == Soldier && Jobs[0].bAccelerated
		&& Wallet->GetBalance() < Balance);
	TestTrue(TEXT("Cancel once"), B.Lines->Cancel(Job));
	TestFalse(TEXT("No duplicate cancellation"), B.Lines->Cancel(Job));
	const auto After = B.View();
	TestTrue(TEXT("Return one record and release population"), After.Souls.Num() == 1
		&& After.Souls[0].DeathId == Soldier && !B.Lines->Reserved(0));
	TestEqual(TEXT("Refund only what was paid"), Wallet->GetBalance(), Balance);
	TestEqual(TEXT("Cancellation does not refill the palace"), B.Civ->AbilityCooldown(*Replacement), 3580);
	TestTrue(TEXT("No second batch"), CastReturn() == R::Charging);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightReturn, "GardenOfRealms.EternalNight.DeadReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightReturn::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	FNightBattle B;
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0)->GetEntityId();
	const uint32 Palace = B.Building(TEXT("NGT_B12"), -2000)->GetEntityId();
	TArray<uint32> Casualties;
	for (int32 I = 0; I < 6; ++I)
	{
		Casualties.Add(B.Unit(TEXT("NGT_U03"), 1000, 300. * (I - 3))->GetEntityId());
	}
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	B.Tick(3599);
	TestTrue(TEXT("Full charge required"), B.CastOrder(Palace, TEXT("NGT_A17")) == R::Charging);
	B.Tick();
	TestTrue(TEXT("Empty library retains charge"), B.CastOrder(Palace, TEXT("NGT_A17")) == R::NoStoredSoul);
	for (int32 I = Casualties.Num() - 1; I >= 0; --I)
	{
		B.Kill(Casualties[I]);
		B.Tick(40);
	}
	TestEqual(TEXT("All six recovered"), B.View().Souls.Num(), 6);
	auto* Wallet = B.Harvest->GetEconomy(0);
	Wallet->Spend(Wallet->GetBalance());
	TestTrue(TEXT("Admit a single batch"), B.CastOrder(Palace, TEXT("NGT_A17")) == R::Accepted);
	TestTrue(TEXT("No repeat"), B.CastOrder(Palace, TEXT("NGT_A17")) == R::Charging);
	B.Tick(20);
	const auto& Jobs = B.Lines->GetJobs(Tower);
	if (!TestEqual(TEXT("At most five"), Jobs.Num(), 5))
	{
		return false;
	}
	for (int32 I = 0; I < Jobs.Num(); ++I)
	{
		TestTrue(TEXT("FIFO recovered, full cost, half duration"), Jobs[I].DeathId == Casualties[5 - I]
			&& Jobs[I].bAccelerated && Jobs[I].Duration == 50 && Jobs[I].Cost == 54);
	}
	AddInfo(TEXT("AbilityEffect: NGT_A17"));
	TestTrue(TEXT("Only first reserves and stalls"), Jobs[0].bNeedsFunds && Jobs[0].Steps == 0
		&& B.Lines->Reserved(0) == 1 && B.View().Souls.Num() == 1);
	const uint32 Cancelled = Jobs[0].Id;
	TestTrue(TEXT("Restore same position"), B.Lines->Cancel(Cancelled) && B.View().Souls.Num() == 2
		&& B.View().Souls[0].DeathId == Casualties[5]);
	Wallet->Refund(1000);
	auto* Blocker = B.Unit(TEXT("NGT_U01"), 0, 550);
	B.Tick(60);
	TestTrue(TEXT("Blocked after full payment"), Jobs.Num() == 4 && Jobs[0].Steps == 50 && Jobs[1].Steps == 0
		&& Wallet->GetBalance() == 946);
	Blocker->SetActorLocation(FVector(3000,0,0));
	B.Tick();
	TestTrue(TEXT("Deploy exactly once"), Jobs.Num() == 3 && B.View().Count(TEXT("NGT_U03")) == 1 && Wallet->GetBalance() == 946);
	B.Tick(20);
	B.Kill(Tower);
	B.Tick();
	TestTrue(TEXT("No refund or reservation after demolition"), Wallet->GetBalance() == 924
		&& B.Lines->GetJobs(Tower).IsEmpty() && !B.Lines->Reserved(0) && B.View().Souls.Num() == 2);
	TestTrue(TEXT("Missing tower feedback"), B.CastOrder(Palace, TEXT("NGT_A17")) == R::NoSoulTower);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightTechnology, "GardenOfRealms.EternalNight.Technology",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightTechnology::RunTest(const FString& Parameters)
{
	FNightBattle B;
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0)->GetEntityId();
	const uint32 Lab = B.Building(TEXT("NGT_B06"), -3000)->GetEntityId();
	B.Building(TEXT("NGT_B07"), -6000);
	const uint32 Victim = B.Unit(TEXT("NGT_U03"), 1800)->GetEntityId();
	const uint32 Far = B.Unit(TEXT("NGT_U03"), 6000)->GetEntityId();
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	auto* Wallet = B.Harvest->GetEconomy(0);
	Wallet->Refund(15000);
	for (const FName Research : {FName("Age2"), FName("Age3"), FName("NGT_T01"), FName("NGT_T02"), FName("NGT_T03"),
		FName("NGT_T10"), FName("NGT_T11"), FName("NGT_T12")})
	{
		if (!TestTrue(TEXT("Research accepted"), B.Lines->Queue(0, Lab, Research) != 0))
		{
			return false;
		}
		const int32 Steps = B.Lines->GetJobs(Lab)[0].Duration;
		for (int32 I = 0; I < Steps; ++I)
		{
			B.Lines->AdvanceOneStep();
		}
	}
	B.Kill(Victim);
	B.Kill(Far);
	B.Tick(40);
	const auto Stored = B.View();
	TestTrue(TEXT("18 m reach and 40 s lifetime"), Stored.Souls.Num() == 1 && Stored.Souls[0].DeathId == Victim
		&& Stored.Own(TEXT("SoulLamp")) && Stored.Own(TEXT("SoulLamp"))->LampSteps == 761);
	const int32 Balance = Wallet->GetBalance();
	TestTrue(TEXT("Reform"), B.Civ->Souls.QueueReform(Victim, Tower));
	B.Tick(99);
	TestEqual(TEXT("No early rebate"), Wallet->GetBalance(), Balance - 49);
	B.Tick();
	TestEqual(TEXT("Round up 49.5 and refund 20 on success"), Wallet->GetBalance(), Balance - 30);
	B.Tick(660);
	TestEqual(TEXT("Extended lamp survives 799 steps"), B.View().Count(TEXT("SoulLamp")), 1);
	B.Tick();
	TestEqual(TEXT("Extended lamp expires on 800"), B.View().Count(TEXT("SoulLamp")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightInterception, "GardenOfRealms.EternalNight.Interception",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightInterception::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	FNightBattle B;
	const uint32 Tower = B.Building(TEXT("NGT_B04"), 0)->GetEntityId();
	const uint32 Priest = B.Unit(TEXT("NGT_U09"), 3600)->GetEntityId();
	const uint32 Victim = B.Unit(TEXT("NGT_U03"), 3100)->GetEntityId();
	const uint32 Close = B.Unit(TEXT("NGT_U04"), 1200)->GetEntityId();
	B.Unit(TEXT("FED_U01"), 600, 0, 1);
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	B.Kill(Victim);
	B.Tick();
	const auto First = B.View();
	if (!TestNotNull(TEXT("Lamp"), First.Own(TEXT("SoulLamp"))))
	{
		return false;
	}
	TestTrue(TEXT("Priest carries"), B.CastOrder(Priest, TEXT("NGT_A09"), First.Own(TEXT("SoulLamp"))->Id) == R::Accepted);
	B.Kill(Priest);
	B.Tick();
	TestTrue(TEXT("Interception leaves only priest's own lamp"), B.View().Count(TEXT("SoulLamp")) == 1
		&& !B.Civ->Souls.Carrying(Priest) && B.View().Souls.IsEmpty());
	B.Kill(Close);
	B.Tick();
	const auto Nearby = B.View();
	const auto* Lamp = Nearby.Entities.FindByPredicate([](const auto& Item)
	{
		return Item.Definition == TEXT("SoulLamp") && Item.Location.X < 1500.;
	});
	if (!TestNotNull(TEXT("Lamp in tower range"), Lamp))
	{
		return false;
	}
	TestTrue(TEXT("Impact due on recovery step"), B.Kill(Lamp->Id, 37));
	B.Tick(37);
	const auto Stored = B.View();
	TestTrue(TEXT("Single outcome"), Stored.Souls.Num() == 1 && Stored.Souls[0].DeathId == Close && !B.Registry->Find(Lamp->Id));
	TestTrue(TEXT("No inventory disclosure"), B.View(1).Souls.IsEmpty());
	TestTrue(TEXT("Reform"), B.CastOrder(Tower, TEXT("NGT_A16"), Close) == R::Accepted);
	const auto Enemy = B.View(1);
	const auto* Visible = Enemy.Entities.FindByPredicate([Tower](const auto& Item) { return Item.Id == Tower; });
	TestTrue(TEXT("Visible tower has no enemy job data"), Visible && Visible->Jobs.IsEmpty() && !Visible->AbilityCooldown);
	TestTrue(TEXT("Lost cargo cannot be reformed"), B.CastOrder(Tower, TEXT("NGT_A16"), Victim) == R::NoStoredSoul);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightEligibility, "GardenOfRealms.EternalNight.Eligibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightEligibility::RunTest(const FString& Parameters)
{
	FNightBattle B;
	TArray<uint32> Victims;
	for (int32 I = 1; I <= 15; ++I)
	{
		const FName Type(*FString::Printf(TEXT("NGT_U%02d"), I));
		Victims.Add(B.Unit(Type, I * 600., 3000.)->GetEntityId());
	}
	if (!TestTrue(TEXT("Start"), B.Start()))
	{
		return false;
	}
	for (uint32 Id : Victims)
	{
		TestTrue(TEXT("Same-step hits"), B.Kill(Id) && B.Kill(Id));
	}
	B.Tick();
	const auto View = B.View();
	TestEqual(TEXT("Exactly twelve separate lamps"), View.Count(TEXT("SoulLamp")), 12);
	for (int32 I = 1; I <= 15; ++I)
	{
		const auto* Lamp = View.Entities.FindByPredicate([I](const auto& Item)
		{
			return Item.Definition == TEXT("SoulLamp") && Item.Location.Equals(FVector(I * 600.,3000.,0.));
		});
		TestEqual(*FString::Printf(TEXT("Eligibility NGT_U%02d"), I), Lamp != nullptr, I >= 3 && I <= 14);
		if (Lamp)
		{
			const auto* Actor = Cast<ARealmSoulLamp>(B.Registry->Find(Lamp->Id));
			TestTrue(TEXT("Lamp tied to original death"), Actor && Actor->DeathId == Victims[I - 1]);
		}
	}
	return true;
}

#endif
