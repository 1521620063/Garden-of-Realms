#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "AI/RealmDifficulties.h"
#include "AI/RealmEconomyPlanner.h"
#include "AI/RealmFactionPlanner.h"
#include "Engine/Engine.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRebuildPrerequisiteTest, "GardenOfRealms.AI.RebuildLostPrerequisite",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmRebuildPrerequisiteTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(M.World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(M.World); };
	const auto& Catalog = Data->GetCatalog();
	auto& Rules = M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	auto Observe = [&]()
	{
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	};
	const FName Workshop = TEXT("EMR_B03");
	const FName Spring = TEXT("EMR_B04");
	const FName Lab = TEXT("EMR_B06");
	M.Building(TEXT("_B03"), FVector(-1400., 1400., 0.));
	M.Building(TEXT("_B05"), FVector(-1400., -1400., 0.));
	M.Registry->Find(M.Lab)->Destroy();
	const auto Start = Observe();
	const auto* Fountain = Start.Own(Spring);
	const auto* Spec = Catalog.FindBuilding(Lab);
	const int32 Balance = M.Wallet->GetBalance();
	if (!TestTrue(TEXT("Rebuilding the lab starts with both prerequisites"), Spec && Fountain && Start.Own(Workshop)
		&& Rules.Begin(0, Lab, {8, -8}) == ERealmPlacementResult::Allowed))
	{
		return false;
	}
	const int32 Duration = Spec->Seconds * 20;
	for (int32 I = 1; I < Duration; ++I)
	{
		Rules.AdvanceOneStep();
	}
	auto Cancels = [&](const FRealmSeatView& View)
	{
		const auto Orders = FRealmEconomyPlanner::Choose(View, FVector::ZeroVector, 120, FRealmAIProfile{}, Catalog);
		return Orders.ContainsByPredicate([](const auto& O) { return O.Kind == ERealmOrderKind::CancelConstruction; });
	};
	auto Packed = Observe();
	TestFalse(TEXT("Keep valid construction on the last step"), Cancels(Packed));
	Packed.Entities.RemoveAll([&](const auto& Item) { return Item.Definition == Workshop; });
	for (int32 I = 0; I < 2; ++I)
	{
		auto& Beast = Packed.Entities.AddDefaulted_GetRef();
		Beast.Owner = 0;
		Beast.Definition = TEXT("EMR_U09");
	}
	auto& Carrier = Packed.Entities.Last();
	Carrier.CampPhase = uint8(ERealmCampPhase::Travelling);
	TestFalse(TEXT("A workshop in transit is not destroyed"), Cancels(Packed));
	Carrier.CampPhase = MAX_uint8;
	TestTrue(TEXT("Loss of the workshop also blocks the lab"), Cancels(Packed));

	M.Registry->Find(Fountain->Id)->Destroy();
	Rules.AdvanceOneStep();
	const auto Blocked = Observe();
	if (!TestTrue(TEXT("A destroyed spring prevents the last payment"), Blocked.Construction == Lab && !Blocked.Own(Spring)
		&& Blocked.BuildSteps == Duration - 1 && Blocked.BuildPaid == Balance - M.Wallet->GetBalance() && Blocked.BuildPaid > 0))
	{
		return false;
	}
	auto* AI = NewObject<URealmAIStrategyComponent>(M.State);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::AI;
	Seat.CivilizationId = TEXT("EMR");
	AI->Configure(Seat, {0,3800,0}, M.Harvest, M.Lines);
	AI->Think(Blocked, 120);
	if (!TestTrue(TEXT("Release the only construction queue and refund the paid amount once"),
		!Rules.Current(0) && M.Wallet->GetBalance() == Balance && AI->RejectedOrders() == 0))
	{
		return false;
	}
	AI->Think(Observe(), 240);
	if (!TestTrue(TEXT("Use the freed queue to rebuild the missing spring"),
		Rules.Current(0) && Rules.Current(0)->Definition == Spring && AI->RejectedOrders() == 0))
	{
		return false;
	}
	const auto& Energy = Catalog.GetBuildings().FindChecked(Spring);
	for (int32 I = 0; I < Energy.Seconds * 20; ++I)
	{
		Rules.AdvanceOneStep();
	}
	AI->Think(Observe(), 720);
	if (!TestTrue(TEXT("Requeue the lab after the spring is operational"), Rules.Current(0) && Rules.Current(0)->Definition == Lab))
	{
		return false;
	}
	for (int32 I = 0; I < Duration; ++I)
	{
		Rules.AdvanceOneStep();
	}
	const auto End = Observe();
	return TestTrue(TEXT("Both buildings finish and only completed construction is charged"),
		End.Own(Spring) && End.Own(Lab) && !Rules.Current(0) && AI->RejectedOrders() == 0
		&& Balance - M.Wallet->GetBalance() == Energy.Cost + Spec->Cost);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmClearFactoryExitTest, "GardenOfRealms.AI.ClearFactoryExit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmClearFactoryExitTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	for (const TCHAR* Code : {TEXT("NGT"), TEXT("EMR")})
	{
		FResearchMatch M(Data, Code);
		if (!TestTrue(TEXT("Queue age two"), M.Queue(TEXT("Age2")) != 0))
		{
			return false;
		}
		M.Work(2400);
		auto Observe = [&]()
		{
			M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		};
		const auto Start = Observe();
		const auto* Plant = Start.Own(M.Type(TEXT("_B07")));
		if (!TestTrue(TEXT("Working factory"), Plant && Start.Age == 2))
		{
			return false;
		}
		const FName Support = M.Type(TEXT("_U09"));
		const FName Gun = M.Type(TEXT("_U08"));
		if (!TestTrue(TEXT("Train support first"), M.Lines->Queue(0, Plant->Id, Support) != 0))
		{
			return false;
		}
		M.Work(600);
		const auto Ready = Observe();
		const auto* Helper = Ready.Own(Support);
		const auto Exit = FRealmPlacement::ExitPoint(*Catalog.FindBuilding(Plant->Definition), Plant->Location);
		if (!TestTrue(TEXT("Idle support stands in the doorway"), Helper && Helper->bIdle && Helper->Location.Equals(Exit, 1.))
			|| !TestTrue(TEXT("Queue siege"), M.Lines->Queue(0, Plant->Id, Gun) != 0))
		{
			return false;
		}
		auto Plan = [&](const FRealmSeatView& View)
		{
			return FRealmTacticsPlanner().Choose(View, 10, 2, 0, &Catalog).ContainsByPredicate([&](const auto& Order)
			{
				return Order.Kind == ERealmOrderKind::Move && Order.UnitIds.Contains(Helper->Id);
			});
		};
		M.Work(1);
		TestFalse(TEXT("Leave support alone during production"), Plan(Observe()));
		M.Work(600);
		const auto& Jobs = M.Lines->GetJobs(Plant->Id);
		const auto Blocked = Observe();
		if (!TestTrue(TEXT("Paid, reserved siege waits for exit"), Jobs.Num() == 1 && Jobs[0].bReserved
			&& Jobs[0].Steps == Jobs[0].Duration && Jobs[0].Paid == Jobs[0].Cost && !Blocked.Own(Gun)))
		{
			return false;
		}
		TestTrue(M.Code + TEXT(" clear the exit"), Plan(Blocked));
		auto Busy = Blocked;
		auto* Unit = Busy.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Helper->Id; });
		if (!TestNotNull(TEXT("Visible blocker"), Unit))
		{
			return false;
		}
		Unit->bIdle = false;
		TestFalse(TEXT("Do not interrupt another order"), Plan(Busy));
		Unit->bIdle = true;
		Unit->bCarryingSoul = true;
		TestFalse(TEXT("Keep the soul carrier on task"), Plan(Busy));
		Unit->bCarryingSoul = false;
		Unit->CampPhase = uint8(ERealmCampPhase::Travelling);
		TestFalse(TEXT("Keep a packed workshop on task"), Plan(Busy));
		Unit->CampPhase = MAX_uint8;
		Unit->Location.X += 2. * FRealmPlacement::ExitRadius;
		TestFalse(TEXT("Touching the clearance boundary is legal"), Plan(Busy));
		Unit->Location = Exit;
		Unit->Layer = 1;
		TestFalse(TEXT("Another layer is not blocking"), Plan(Busy));
		Unit->Layer = 0;
		Unit->bAir = true;
		TestFalse(TEXT("Air support cannot block a ground exit"), Plan(Busy));
		Unit->bAir = false;
		Unit->StunSteps = 1;
		TestFalse(TEXT("Do not move a stunned unit"), Plan(Busy));
		Unit->StunSteps = 0;
		Unit->Owner = 1;
		TestFalse(TEXT("Never move another seat's blocker"), Plan(Busy));

		auto* AI = NewObject<URealmAIStrategyComponent>(M.State);
		FRealmSeat Seat;
		Seat.ControllerKind = ERealmControllerKind::AI;
		Seat.CivilizationId = FName(Code);
		AI->Configure(Seat, {0.,3800.,0.}, M.Harvest, M.Lines);
		M.Nav->AfterVision.RemoveAll(AI);
		const int32 Balance = M.Wallet->GetBalance();
		AI->Think(Blocked, 10);
		for (int32 I = 0; I < 60 && !M.Lines->GetJobs(Plant->Id).IsEmpty(); ++I)
		{
			M.Nav->Step();
		}
		const auto Released = Observe();
		AddInfo(FString::Printf(TEXT("%s checked exit after %lld steps, siege count %d"),
			Code, M.Nav->SimulationStep(), Released.Count(Gun)));
		TestTrue(M.Code + TEXT(" release the original siege exactly once"), Released.Count(Gun) == 1
			&& Released.Count(Support) == 1 && M.Lines->GetJobs(Plant->Id).IsEmpty());
		TestEqual(TEXT("Release the population reservation"), M.Lines->Reserved(0), 0);
		TestEqual(TEXT("No second charge"), M.Wallet->GetBalance(), Balance);
		TestEqual(TEXT("All orders accepted"), AI->RejectedOrders(), 0u);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSupportRecruitTest, "GardenOfRealms.AI.RecruitFieldSupport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSupportRecruitTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI")})
	{
		FRealmSeatView View;
		View.Seat = 0;
		View.Civilization = Code;
		View.Core = 1;
		View.Age = 2;
		View.FreePopulation = 1;
		const FName Medic = View.Type(TEXT("_U09"));
		const auto& Support = Catalog.GetUnits().FindChecked(Medic);
		const FVector Base(0., -18500., 0.);
		for (const TCHAR* Suffix : {TEXT("_B01"), TEXT("_B02"), TEXT("_B03"), TEXT("_B04"), TEXT("_B05"),
			TEXT("_B06"), TEXT("_B07"), TEXT("_U01"), TEXT("_U01"), TEXT("_U01"), TEXT("_U08")})
		{
			auto& Item = View.Entities.AddDefaulted_GetRef();
			Item.Id = View.Entities.Num();
			Item.Owner = View.Seat;
			Item.Definition = View.Type(Suffix);
			Item.bBuilding = Item.Id <= 7;
			Item.Health = Item.MaxHealth = 100;
			Item.Location = Base;
			Item.bIdle = true;
		}
		auto Trains = [&](FName Type)
		{
			const auto Orders = FRealmEconomyPlanner::Choose(View, Base, 120, FRealmAIProfile{}, Catalog);
			return Orders.Num() == 1 && Orders[0].Kind == ERealmOrderKind::Produce
				&& Orders[0].DefinitionId == Type && Orders[0].UnitIds.Contains(7);
		};
		View.Balance = Support.Cost;
		auto& Patient = View.Entities.Last();
		TestFalse(TEXT("No support without casualties"), Trains(Medic));
		Patient.Health = 20;
		TestTrue(FString(Code) + TEXT(" treat a withdrawn gun when a replacement costs too much"), Trains(Medic));
		View.ConstructionDue = 1;
		TestFalse(TEXT("Keep construction funds reserved"), Trains(Medic));
		View.ConstructionDue = 0;
		View.FreePopulation = 0;
		TestFalse(TEXT("The medic must fit under the cap"), Trains(Medic));
		View.FreePopulation = 1;
		View.Balance = 3000;
		TestTrue(TEXT("First combat-ready siege retains priority"), Trains(Patient.Definition));
		View.Balance = Support.Cost;
		Patient.Definition = View.Type(TEXT("_U03"));
		TestEqual(TEXT("Infantry needs a healer, not a drone"), Trains(Medic), View.Civilization != TEXT("FED"));
		Patient.Definition = View.Type(TEXT("_U08"));
		Patient.Location.X += 8000.;
		TestFalse(TEXT("No recruitment for a distant casualty"), Trains(Medic));
		Patient.Location = Base;
		FRealmObservedEntity Existing = Patient;
		Existing.Id = 12;
		Existing.Definition = Medic;
		Existing.Health = 100;
		View.Entities.Add(Existing);
		TestFalse(TEXT("Only one specialist"), Trains(Medic));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAidOrdersTest, "GardenOfRealms.AI.TreatWithdrawnSiege",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAidOrdersTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	using K = ERealmOrderKind;
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI")})
	{
		FResearchMatch M(Data, Code);
		const bool bDrone = M.Code == TEXT("FED");
		const bool bPill = M.Code == TEXT("TAI");
		const double Range = bDrone ? 600. : 900.;
		auto Spawn = [&](const TCHAR* Suffix, FVector At, bool bHurt)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator);
			Unit->Initialize(0, M.Type(Suffix));
			Unit->SetMaxHealth(Catalog.GetUnits().FindChecked(M.Type(Suffix)).Health);
			if (bHurt)
			{
				Unit->ApplyDamagePoints(Unit->GetHealth() + Unit->GetShield() - 10);
			}
			return Unit;
		};
		auto* Guard = Spawn(TEXT("_U03"), {850.,600.,0.}, true);
		auto* Gun = Spawn(TEXT("_U08"), {900.,600.,0.}, true);
		auto* Medic = Spawn(TEXT("_U09"), {-1600.,600.,0.}, false);
		const uint32 Id = Medic->GetEntityId();
		auto* AI = NewObject<URealmAIStrategyComponent>(M.State);
		FRealmSeat Seat;
		Seat.ControllerKind = ERealmControllerKind::AI;
		Seat.CivilizationId = FName(Code);
		AI->Configure(Seat, {0,3800,0}, M.Harvest, M.Lines);
		M.Nav->AfterVision.RemoveAll(AI);
		auto View = [&]()
		{
			M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		};
		auto Snapshot = View();
		auto* Helper = Snapshot.Entities.FindByPredicate([Id](const auto& Unit) { return Unit.Id == Id; });
		if (!TestNotNull(TEXT("Support in view"), Helper))
		{
			return false;
		}
		auto NoOrder = [&]()
		{
			return !FRealmFactionPlanner::ChooseAbility(Snapshot, Catalog).IsSet();
		};
		Helper->StunSteps = 1;
		TestTrue(TEXT("No orders while stunned"), NoOrder());
		Helper->StunSteps = 0;
		Helper->AbilityCooldown = 1;
		TestTrue(TEXT("Observe cooldown"), NoOrder());
		Helper->AbilityCooldown = 0;
		Helper->Layer = 1;
		TestTrue(TEXT("No support across layers"), NoOrder());
		Helper->Layer = 0;
		for (auto& Item : Snapshot.Entities)
		{
			if (Item.Id == Guard->GetEntityId() || Item.Id == Gun->GetEntityId())
			{
				Item.bRemembered = true;
			}
		}
		const auto Standby = FRealmFactionPlanner::ChooseAbility(Snapshot, Catalog);
		TestTrue(TEXT("Vacate the production exit without treating remembered contacts"),
			Standby && Standby->Kind == K::Move && Standby->UnitIds.Contains(Id) && !Standby->TargetEntityId
			&& FVector::Dist2D(Standby->Destination, FVector::ZeroVector) < 1250.);
		AI->Think(View(), 10);
		const auto& Queue = M.Router->GetQueue(Id);
		TestTrue(M.Code + TEXT(" approach by coordinates"), Queue.Num() == 1 && Queue[0].Kind == K::Move
			&& !Queue[0].TargetEntityId && FVector::Dist2D(Queue[0].Destination, Gun->GetActorLocation()) <= Range);
		Medic->SetActorLocation(Gun->GetActorLocation() - FVector(Range,0,0));
		const int32 Funds = M.Wallet->GetBalance();
		AI->Think(View(), 30);
		if (bPill)
		{
			TestEqual(TEXT("Medicine reaches the gun at maximum range"), Gun->GetHealth(), 170);
			TestTrue(TEXT("Medicine enters cooldown"), M.Civ->Support.Cooldown(Id) > 0);
		}
		else
		{
			const auto& Channel = M.Router->GetQueue(Id);
			TestTrue(TEXT("Start aid on the gun first"), Channel.Num() == 1 && Channel[0].Kind == K::Ability
				&& Channel[0].TargetEntityId == Gun->GetEntityId() && Channel[0].DefinitionId == M.Type(TEXT("_A09")));
		}
		for (int32 I = 0; I < 20; ++I)
		{
			M.Civ->Support.AdvanceOneStep();
			if (I == 9)
			{
				AI->Think(View(), 50);
			}
		}
		TestEqual(M.Code + TEXT(" real healing after one second"), Gun->GetHealth(), bPill ? 170 : bDrone ? 25 : 28);
		TestEqual(TEXT("Only the drone spends crystals"), Funds - M.Wallet->GetBalance(), bDrone ? 2 : 0);
		TestEqual(TEXT("No second dose during cooldown"), Guard->GetHealth(), 10);
		TestEqual(TEXT("Support orders accepted"), AI->RejectedOrders(), 0u);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpringWithdrawalTest, "GardenOfRealms.AI.WithdrawToSpring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpringWithdrawalTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	auto* Patient = M.World->SpawnActor<ARealmUnit>(FVector(900.,600.,0.), FRotator::ZeroRotator);
	Patient->Initialize(0, TEXT("EMR_U08"));
	Patient->SetMaxHealth(310);
	Patient->ApplyDamagePoints(300);
	auto* AI = NewObject<URealmAIStrategyComponent>(M.State);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::AI;
	Seat.CivilizationId = TEXT("EMR");
	AI->Configure(Seat, {0,3800,0}, M.Harvest, M.Lines);
	M.Nav->AfterVision.RemoveAll(AI);
	auto View = [&]()
	{
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	};
	const auto Initial = View();
	const auto* Spring = Initial.Own(TEXT("EMR_B04"));
	if (!TestTrue(TEXT("Live spring"), Spring && Spring->Health > 0))
	{
		return false;
	}
	const uint32 Id = Patient->GetEntityId();
	auto Unsafe = Initial;
	auto& Enemy = Unsafe.Entities.AddDefaulted_GetRef();
	Enemy.Owner = 1;
	Enemy.Id = 500;
	Enemy.Definition = TEXT("FED_U03");
	Enemy.Location = Spring->Location;
	Enemy.Health = 100;
	const auto Retreat = FRealmTacticsPlanner().Choose(Unsafe, 10);
	TestFalse(TEXT("Do not send a casualty into an ambush"), Retreat.ContainsByPredicate([Id](const auto& Order)
	{
		return Order.UnitIds.Contains(Id);
	}));
	AI->Think(Initial, 10);
	const auto& Queue = M.Router->GetQueue(Id);
	if (!TestTrue(TEXT("Reach spring coverage without standing inside the building"),
		Queue.Num() == 1 && Queue[0].Kind == ERealmOrderKind::Move
		&& FVector::Dist2D(Queue[0].Destination, Spring->Location) <= 1000.
		&& FVector::Dist2D(Queue[0].Destination, Spring->Location) >= 500.))
	{
		return false;
	}
	for (int32 I = 0; I < 360 && Patient->GetHealth() == 10; ++I)
	{
		M.Nav->Step();
		if (I % 10 == 9)
		{
			AI->Think(View(), 30 + 20 * I);
		}
	}
	TestTrue(TEXT("Spring heals after movement"), Patient->GetHealth() >= 16);
	TestEqual(TEXT("All orders accepted"), AI->RejectedOrders(), 0u);
	return true;
}

#if WITH_EDITOR

#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMedicRouteTest, "GardenOfRealms.AI.AidAroundCore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmMedicRouteTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	for (const TCHAR* Code : {TEXT("ARC"), TEXT("TAI"), TEXT("FED")})
	{
		constexpr uint8 Seat = 1;
		auto Config = URealmMatchTravel::Duel(true, 0, 2177);
		Config.Seats[Seat].CivilizationId = FName(Code);
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Start BAY with a computer on the north bank"), Game.Start(Config)
			&& Game.Match.Strategies.Num() == 1 && Config.Seats[Seat].SpawnIndex == 1))
		{
			return false;
		}
		auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
		const FVector Home = Registry->Find(Game.Match.Harvest.GetCore(Seat))->GetActorLocation();
		auto Spawn = [&](const TCHAR* Suffix, FVector Offset)
		{
			const FName Type(*(FString(Code) + Suffix));
			auto* Unit = Game.World->SpawnActor<ARealmUnit>(Home + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(Catalog.GetUnits().FindChecked(Type).Health);
			return Unit;
		};
		// Observed in BAY_2_018.6. The straight line between them clips the core.
		auto* Gun = Spawn(TEXT("_U08"), {900.,-600.,0.});
		auto* Medic = Spawn(TEXT("_U09"), {-706.,-705.,0.});
		Gun->ApplyDamagePoints(Gun->GetHealth() + Gun->GetShield() - 10);
		int32 Moves = 0;
		uint32 Previous = 0;
		for (int32 I = 0; I < 360 && Gun->GetHealth() * 10 < Gun->GetMaxHealth() * 3; ++I)
		{
			Game.Nav->Step();
			const auto& Queue = Router->GetQueue(Medic->GetEntityId());
			if (!Queue.IsEmpty() && Queue[0].Kind == ERealmOrderKind::Move && Queue[0].Sequence != Previous)
			{
				Previous = Queue[0].Sequence;
				++Moves;
			}
		}
		AddInfo(FString::Printf(TEXT("%s moved %d times and restored siege to %d/%d at step %lld"),
			Code, Moves, Gun->GetHealth(), Gun->GetMaxHealth(), Game.Nav->SimulationStep()));
		TestTrue(FString(Code) + TEXT(" restore combat readiness"), Gun->GetHealth() * 10 >= Gun->GetMaxHealth() * 3);
		TestEqual(TEXT("One approach around the obstacle"), Moves, 1);
		TestEqual(TEXT("No rejected commands"), Game.Match.Strategies[0]->RejectedOrders(), 0u);
	}
	return true;
}

#endif

#endif
