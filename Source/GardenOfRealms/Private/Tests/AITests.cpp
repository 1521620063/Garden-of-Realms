#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "AI/RealmTacticsPlanner.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmGameState.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Units/RealmUnit.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFactionOrdersTest, "GardenOfRealms.AI.FactionOrders",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFactionOrdersTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC")})
	{
		FResearchMatch M(Data, Code);
		auto* Strategy = NewObject<URealmAIStrategyComponent>(M.State);
		FRealmSeat Seat;
		Seat.ControllerKind = ERealmControllerKind::AI;
		Seat.CivilizationId = FName(Code);
		Strategy->Configure(Seat, FVector(0,3800,0), M.Harvest, M.Lines);
		auto Snapshot = [&]()
		{
			M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		};
		if (M.Code == TEXT("FED"))
		{
			const uint32 Barracks = M.Building(TEXT("_B03"), FVector(1600,1600,0));
			auto* Site = CastChecked<ARealmBuilding>(M.Registry->Find(Barracks));
			Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(Site->GetDefinitionId()).Health);
			M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
			TestTrue(TEXT("Queue infantry"), M.Lines->Queue(0, Barracks, TEXT("FED_U03")) != 0);
			const auto View = Snapshot();
			const auto* Factory = View.Own(TEXT("FED_B03"));
			TestTrue(TEXT("Completed barracks visible and working"), Factory && Factory->Health > 0
				&& Factory->Producing == TEXT("FED_U03") && !Factory->bPaused);
			const auto* Power = View.Own(TEXT("FED_B04"));
			if (!TestNotNull(TEXT("Power station"), Power))
			{
				return false;
			}
			Strategy->Think(View, 10);
			TestEqual(TEXT("Route power to the working barracks"), M.Civ->Power.Links().FindRef(Power->Id), Barracks);
			TestEqual(TEXT("Power assignment has a real cooldown"), M.Civ->Power.Cooldown(Power->Id), 100);
			const auto Next = Snapshot();
			Strategy->Think(Next, 20);
			TestEqual(TEXT("Reassessment preserves the circuit"), M.Civ->Power.Links().FindRef(Power->Id), Barracks);
		}
		else
		{
			auto* Mage = M.World->SpawnActor<ARealmUnit>(FVector(0,-1600,0), FRotator::ZeroRotator);
			Mage->Initialize(0, TEXT("ARC_U03"));
			Mage->SetMaxHealth(300);
			auto* Target = M.World->SpawnActor<ARealmUnit>(FVector(0,-2100,0), FRotator::ZeroRotator);
			Target->Initialize(1, TEXT("FED_U03"));
			Target->SetMaxHealth(300);
			for (int32 I = 0; I < 540; ++I)
			{
				M.Civ->AdvanceOneStep();
			}
			auto* Frost = M.World->SpawnActor<ARealmUnit>(FVector(300,-1600,0), FRotator::ZeroRotator);
			Frost->Initialize(0, TEXT("ARC_U04"));
			Frost->SetMaxHealth(300);
			auto View = Snapshot();
			if (!TestEqual(TEXT("Tower generates casting energy"), View.Elements, 9))
			{
				return false;
			}
			for (auto& Item : View.Entities)
			{
				if (Item.Owner == 1)
				{
					Item.bRemembered = true;
				}
			}
			Strategy->Think(View, 550);
			TestEqual(TEXT("Memory alone cannot trigger rain"), M.Civ->Elements.Energy(0), View.Elements);
			Strategy->Think(Snapshot(), 560);
			TestEqual(TEXT("Rain spends four elements"), M.Civ->Elements.Energy(0), View.Elements - 4);
			TestTrue(TEXT("Actual wet area covers the contact"), Snapshot().Surfaces.ContainsByPredicate([Target](const auto& Zone)
			{
				return Zone.Effect == TEXT("ARC_A03") && Zone.Layer == 0
					&& FVector::Dist2D(Zone.Center, Target->GetActorLocation()) <= Zone.Radius;
			}));
			Strategy->Think(Snapshot(), 570);
			TestEqual(TEXT("Frost uses remaining energy"), M.Civ->Elements.Energy(0), 0);
			TestTrue(TEXT("Wet frost slows the enemy"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Target), .65));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRecoveryTest, "GardenOfRealms.AI.RecoverHarvesters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmRecoveryTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const FName Code : {FName(TEXT("FED")), FName(TEXT("EMR"))})
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* Owner = World->SpawnActor<AActor>();
		auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
		auto* Production = NewObject<URealmProductionComponent>(Owner);
		auto* Strategy = NewObject<URealmAIStrategyComponent>(Owner);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Router->Start(2, 26000.);
		Nav->Configure(Data, false);
		Nav->AfterMovement.AddUObject(Harvest, &URealmHarvestComponent::AdvanceOneStep);
		FRealmSeat Seat;
		Seat.SeatId = 1;
		Seat.CivilizationId = Code;
		Seat.ControllerKind = ERealmControllerKind::AI;
		Harvest->OpenSeat(Seat, FVector::ZeroVector);
		const FVector NearMine(0,3800,0);
		const uint32 Deposit = Harvest->AddDeposit(NearMine, 12000, Seat.SeatId);
		for (uint32 Id : Harvest->GetWorkers(1))
		{
			Registry->Find(Id)->Destroy();
		}
		Registry->Find(Harvest->GetStation(1))->Destroy();
		auto* Wallet = Harvest->GetEconomy(1);
		Wallet->Spend(Wallet->GetBalance());
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Production->Configure(Data, Harvest);
		Fog->Configure(Data, 2);
		Fog->Advance();
		Strategy->Configure(Seat, NearMine, Harvest, Production);
		int32 ElapsedSeconds = 0;
		int32 ActiveHarvesters = 0;
		int32 Earned = 0;
		while (ElapsedSeconds < 400 && ActiveHarvesters == 0)
		{
			for (int32 Frame = 0; Frame < 20; ++Frame)
			{
				Nav->Step();
			}
			++ElapsedSeconds;
			const uint32 Station = Harvest->GetStation(1);
			int32 Spent = Station ? 400 : 0;
			if (const auto* Job = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.Current(1))
			{
				Spent += Job->Paid;
			}
			for (const auto& Job : Production->GetJobs(Station))
			{
				Spent += Job.Paid;
			}
			for (uint32 Id : Harvest->GetWorkers(1))
			{
				if (Registry->Find(Id))
				{
					Spent += 250;
					ActiveHarvesters += !Router->GetQueue(Id).IsEmpty();
				}
			}
			Earned = Wallet->GetBalance() + Spent;
			if (Earned != 2 * ElapsedSeconds)
			{
				AddError(FString::Printf(TEXT("Unexpected income for %s at %d s: %d"), *Code.ToString(), ElapsedSeconds, Earned));
				break;
			}
		}
		TestTrue(TEXT("Recovery"), Earned == 2 * ElapsedSeconds && ActiveHarvesters >= 1);
		AddInfo(FString::Printf(TEXT("%s active workers %d at %d s, core income %d"), *Code.ToString(), ActiveHarvesters, ElapsedSeconds, Earned));
		bool bDelivered = false;
		for (int32 Step = ElapsedSeconds * 20; Step < 8000; ++Step)
		{
			const int32 Before = Wallet->GetBalance();
			Nav->Step();
			bDelivered |= Wallet->GetBalance() - Before >= 90;
		}
		TestTrue(TEXT("Loaded and delivered"), Harvest->Stock(Deposit) < 12000 && bDelivered);
		const uint32 Issued = Strategy->OrdersIssued();
		Registry->Find(Harvest->GetCore(1))->Destroy();
		for (int32 Step = 0; Step < 140; ++Step)
		{
			Nav->Step();
		}
		TestEqual(TEXT("No more orders after core loss"), Strategy->OrdersIssued(), Issued);
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEconomyOrderTest, "GardenOfRealms.AI.ProtectRecoveryFunds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmEconomyOrderTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Owner = World->SpawnActor<AActor>();
	auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
	auto* Lines = NewObject<URealmProductionComponent>(Owner);
	auto* AI = NewObject<URealmAIStrategyComponent>(Owner);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Router->Start(2, 26000.);
	Nav->Configure(Data, false);
	FRealmSeat Seat;
	Seat.CivilizationId = TEXT("FED");
	Seat.ControllerKind = ERealmControllerKind::AI;
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	const uint32 Barracks = World->SpawnActor<ARealmBuilding>(FVector(-1700,0,0), FRotator::ZeroRotator)->Initialize(0, TEXT("FED_B03"));
	auto* Build = World->GetSubsystem<URealmConstructionSubsystem>();
	Build->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Fog->Configure(Data, 2);
	Fog->Advance();
	AI->Configure(Seat, {0,3800,0}, Harvest, Lines);
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Produce;
	Order.UnitIds = {Barracks};
	Order.Sequence = 1;
	Order.DefinitionId = TEXT("FED_U03");
	TestTrue(TEXT("Cross-seat production"), Router->Submit(1, Order) == ERealmOrderResult::InvalidSource);
	Order.Kind = ERealmOrderKind::Build;
	Order.UnitIds = {Harvest->GetCore(0)};
	Order.DefinitionId = TEXT("FED_B04");
	Order.Destination = {1600,-1600,0};
	++Order.Sequence;
	TestTrue(TEXT("Cross-seat construction"), Router->Submit(1, Order) == ERealmOrderResult::InvalidSource);
	Build->Rules.Begin(0, TEXT("FED_B04"), {8,-8});
	Lines->Queue(0, Barracks, TEXT("FED_U03"));
	Registry->Find(Harvest->GetStation(0))->Destroy();
	for (int32 I = 0; I < 100; ++I)
	{
		Nav->Step();
	}
	const auto& Jobs = Lines->GetJobs(Barracks);
	TestTrue(TEXT("Hold nonessential work"), Jobs.Num() == 1 && Jobs[0].bPaused && Jobs[0].Steps == 20);
	const auto* Job = Build->Rules.Current(0);
	TestTrue(TEXT("Free construction queue for station"), Job && Job->Definition == TEXT("FED_B02"));
	for (int32 I = 0; I < 490; ++I)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Resume once station ready"), Lines->GetJobs(Barracks).IsEmpty() && Lines->Population(0) == 4);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScoutFirstTest, "GardenOfRealms.AI.ScoutBeforeStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmScoutFirstTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	TArray<FVector> Paths[2];
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* Owner = World->SpawnActor<AActor>();
		auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
		auto* Lines = NewObject<URealmProductionComponent>(Owner);
		auto* AI = NewObject<URealmAIStrategyComponent>(Owner);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Router->Start(2, 26000.);
		Nav->Configure(Data, false);
		Nav->ConfigureBay(2);
		FRealmSeat Seat;
		Seat.CivilizationId = TEXT("EMR");
		Seat.ControllerKind = ERealmControllerKind::AI;
		Harvest->OpenSeat(Seat, FVector(0,-18500,0));
		auto Other = Seat;
		Other.SeatId = 1;
		Other.CivilizationId = TEXT("FED");
		Harvest->OpenSeat(Other, FVector(Pass ? 5000. : 0.,18500,0));
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Fog->Configure(Data, 2);
		Fog->Advance();
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Combat = NewObject<URealmCombatComponent>(State);
		Combat->Configure(Data, Harvest, Lines, State);
		Nav->CombatPhase.AddUObject(Combat, &URealmCombatComponent::ResolveStep);
		AI->Configure(Seat, {0,-14700,0}, Harvest, Lines);
		const auto View = FRealmSeatView::Build(0, *Harvest, *Lines);
		const auto* Scout = View.Own(TEXT("EMR_U02"));
		if (TestNotNull(TEXT("Own scout"), Scout))
		{
			for (int32 Tick = 0; Tick < 240; ++Tick)
			{
				Nav->Step();
				const auto& Queue = Router->GetQueue(Scout->Id);
				if (!Queue.IsEmpty())
				{
					Paths[Pass].Add(Queue[0].Destination);
					if (Queue[0].TargetEntityId || Queue[0].Destination.Y >= 17000.)
					{
						AddError(TEXT("Ordered against undiscovered base"));
						break;
					}
				}
			}
			TestTrue(TEXT("Scout leaves home"), Registry->Find(Scout->Id)->GetActorLocation().Y > -17000.);
			TestFalse(TEXT("Enemy absent"), Fog->CanObserve(0, Harvest->GetCore(1)));
			Registry->Find(Scout->Id)->SetActorLocation(Registry->Find(Harvest->GetCore(1))->GetActorLocation());
			auto Spawn = [&](uint8 OwnerSeat, FName Type, double X)
			{
				auto* Unit = World->SpawnActor<ARealmUnit>(FVector(X,-17500,0), FRotator::ZeroRotator);
				Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
				return Unit->Initialize(OwnerSeat, Type);
			};
			const uint32 Siege = Spawn(0, TEXT("EMR_U08"), 800.);
			const uint32 AntiAir = Spawn(0, TEXT("EMR_U05"), -800.);
			const uint32 Drone = Spawn(1, TEXT("FED_U09"), 0.);
			Fog->Advance();
			FRealmTacticsPlanner Planner;
			auto Attacks = [&](uint32 Source, uint32 Target)
			{
				return Planner.Choose(FRealmSeatView::Build(0, *Harvest, *Lines), 250).ContainsByPredicate([&](const auto& Order)
				{
					return Order.UnitIds.Contains(Source) && Order.Kind == ERealmOrderKind::Attack && Order.TargetEntityId == Target;
				});
			};
			TestTrue(TEXT("Siege ignores drone and attacks visible core"), Attacks(Siege, Harvest->GetCore(1)));
			TestTrue(TEXT("Anti-air intercepts drone"), Attacks(AntiAir, Drone));
			const uint32 Raider = Spawn(1, TEXT("FED_U04"), 1000.);
			Fog->Advance();
			TestTrue(TEXT("Ground defenders pick legal raider behind drone"), Attacks(Siege, Raider));
		}
		World->DestroyWorld(false);
	}
	TestTrue(TEXT("SameKnowledge"), !Paths[0].IsEmpty() && Paths[0] == Paths[1]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAISiegeTest, "GardenOfRealms.AI.SiegeFromEconomy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAISiegeTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* AI = NewObject<URealmAIStrategyComponent>(State);
		auto* Combat = NewObject<URealmCombatComponent>(State);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Router->Start(2, 26000.);
		Nav->Configure(Data, false);
		Nav->ConfigureBay(2);
		Nav->AfterMovement.AddUObject(Harvest, &URealmHarvestComponent::AdvanceOneStep);
		FRealmSeat Seat;
		Seat.CivilizationId = Pass ? TEXT("FED") : TEXT("EMR");
		Seat.ControllerKind = ERealmControllerKind::AI;
		const FVector Start(0, Pass ? -18500. : 18500., 0);
		const FVector Mine = Start + FVector(0,3800,0);
		Harvest->OpenSeat(Seat, Start);
		const uint32 OwnMine = Harvest->AddDeposit(Mine, 12000, 0);
		auto Other = Seat;
		Other.SeatId = 1;
		Other.CivilizationId = Pass ? TEXT("EMR") : TEXT("FED");
		Harvest->OpenSeat(Other, -Start);
		Harvest->AddDeposit(-Start + FVector(0,3800,0), 12000, 1);
		Harvest->AddDeposit(FVector(12500.,8200.,0), 9000, MAX_uint8);
		Harvest->AddDeposit(FVector(12500.,-8200.,0), 9000, MAX_uint8);
		Harvest->AddDeposit(FVector(0,0,800), 18000, MAX_uint8);
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Fog->Configure(Data, 2);
		Fog->Advance();
		Combat->Configure(Data, Harvest, Lines, State);
		Nav->CombatPhase.AddUObject(Combat, &URealmCombatComponent::ResolveStep);
		AI->Configure(Seat, Mine, Harvest, Lines);
		bool bSeen = false;
		bool bSiege = false;
		bool bLeftLocalMine = false;
		for (int32 Step = 0; Step < 12000 && !State->IsFinished(); ++Step)
		{
			Nav->Step();
			bSeen |= Fog->CanObserve(0, Harvest->GetCore(1));
			if (Step % 20 == 0)
			{
				const auto View = FRealmSeatView::Build(0, *Harvest, *Lines);
				if (Harvest->Stock(OwnMine) > 0)
				{
					bLeftLocalMine |= View.Entities.ContainsByPredicate([&](const auto& Item)
					{
						return Item.Owner == 0 && Item.Definition == View.Type(TEXT("_U01"))
							&& FVector::DistSquared2D(Item.Location, Start) > FMath::Square(5500.);
					});
				}
				bSiege |= View.Own(View.Type(TEXT("_U08"))) != nullptr;
			}
		}
		AddInfo(FString::Printf(TEXT("%s step %lld, age %d, units %d, funds %d, orders %u"),
			*Seat.CivilizationId.ToString(), State->Step(), Lines->Age(0), Lines->Population(0),
			Harvest->GetEconomy(0)->GetBalance(), AI->OrdersIssued()));
		TestFalse(TEXT("Scouting must not lure harvesters away from an active local mine"), bLeftLocalMine);
		TestTrue(TEXT("Discovered core"), bSeen);
		TestTrue(TEXT("Produced siege"), bSiege);
		TestTrue(TEXT("Victory by combat"), State->IsFinished() && State->Winner() == 0 && !Registry->Find(Harvest->GetCore(1)));
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDefenseTest, "GardenOfRealms.AI.DefendAndWithdraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDefenseTest::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	FRealmSeatView View;
	View.Seat = 0;
	View.Core = 1;
	View.Civilization = TEXT("FED");
	auto Add = [&](uint8 Seat, FName Type, double Y)
	{
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Id = View.Entities.Num();
		Item.Definition = Type;
		Item.Owner = Seat;
		Item.Location = FVector(0,Y,0);
		Item.Health = Item.MaxHealth = 100;
		Item.bBuilding = Type.ToString().Contains(TEXT("_B"));
		Item.Targets = TEXT("地");
		Item.bIdle = true;
	};
	Add(0, TEXT("FED_B01"), -18500);
	Add(0, TEXT("FED_U01"), -14900);
	Add(0, TEXT("FED_U03"), -16500);
	Add(0, TEXT("FED_U08"), -16800);
	Add(1, TEXT("EMR_B01"), 18500);
	Add(2, TEXT("ARC_B01"), 14000);
	Add(2, TEXT("ARC_U04"), -14500);
	FRealmTacticsPlanner Planner;
	auto Has = [&](uint32 Source, K Kind, uint32 Target)
	{
		return Planner.Choose(View, 120).ContainsByPredicate([&](const FRealmOrder& Order)
		{
			return Order.UnitIds.Contains(Source) && Order.Kind == Kind && Order.TargetEntityId == Target;
		});
	};
	TestTrue(TEXT("Protect exposed worker"), Has(3, K::Attack, 7));
	View.Entities[2].Health = 29;
	TestTrue(TEXT("Withdraw instead of attacking"), Has(3, K::Move, 0));
	View.Entities.Pop();
	TestTrue(TEXT("Attack closer visible core"), Has(4, K::Attack, 6));
	View.Entities.Pop();
	TestTrue(TEXT("Change target after elimination"), Has(4, K::Attack, 5));
	View.Entities.Last().bRemembered = true;
	TestFalse(TEXT("Never attack stale ID"), Has(4, K::Attack, 5));

	auto& Cannon = View.Entities[3];
	Cannon.bIdle = false;
	Cannon.OrderKind = K::AttackMove;
	Cannon.Goal = View.Entities.Last().Location;
	Planner.Choose(View, 140);
	const auto Detour = Planner.Choose(View, 240);
	TestTrue(TEXT("Blocked siege diverts to salt crossing"), Detour.ContainsByPredicate([](const auto& Order)
	{
		return Order.UnitIds.Contains(4) && Order.Kind == K::AttackMove && Order.Destination.X == 12500.;
	}));

	Add(0, TEXT("FED_U02"), 16400);
	FRealmScoutPlanner Scout;
	View.Entities[4].bRemembered = false;
	View.Entities.Last().bIdle = false;
	View.Entities.Last().OrderKind = K::Move;
	const auto Hold = Scout.Choose(View, 260);
	TestTrue(TEXT("Scout holds sight on visible core"), Hold && Hold->Kind == K::Stop);
	View.Entities[4].bRemembered = true;
	View.Entities.Last().bIdle = true;
	const auto First = Scout.Choose(View, 280);
	View.Entities.Last().bIdle = false;
	const auto Alternate = Scout.Choose(View, 380);
	TestTrue(TEXT("Stalled scout changes waypoint"), First && Alternate && First->Destination != Alternate->Destination);
	return true;
}

#endif
