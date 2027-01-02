#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AI/RealmScoutPlanner.h"
#include "AI/RealmTacticsPlanner.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Navigation/RealmRoadGraph.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpotterTest, "GardenOfRealms.AI.SpotForSiege",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpotterTest::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	FRealmSeatView View;
	View.Seat = 0;
	View.Core = 1;
	View.Civilization = TEXT("FED");
	auto Add = [&](const TCHAR* Type, FVector Location)
	{
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Owner = 0;
		Item.Definition = Type;
		Item.Id = View.Entities.Num();
		Item.Location = Location;
		Item.Health = Item.MaxHealth = 100;
		Item.bIdle = true;
	};
	Add(TEXT("FED_B01"), {0,-18500,0});
	Add(TEXT("FED_U02"), {0,-11500,0});
	Add(TEXT("FED_U08"), {-500,15250,0});
	const TArray<FVector> Sites{{1050,18500,0}, {-14450,-21000,0}};
	FRealmScoutPlanner Scout;
	auto& Spotter = View.Entities[1];
	auto& Cannon = View.Entities[2];
	Spotter.bIdle = false;
	Spotter.OrderKind = K::Move;
	Spotter.Goal = FVector(0,0,0);
	const auto Order = Scout.Choose(View, 12000, Sites);
	if (!TestTrue(TEXT("Spot for a forward battery even during a patrol"), Order && Order->Kind == K::Move
		&& Order->UnitIds.Contains(Spotter.Id) && !Order->TargetEntityId
		&& FVector::Dist2D(Order->Destination, Sites[0]) < 2200.))
	{
		return false;
	}
	Spotter.Goal = Order->Destination;
	TestFalse(TEXT("Do not replace a valid scouting path every half second"), Scout.Choose(View, 12010, Sites).IsSet());
	const auto Detour = Scout.Choose(View, 12100, Sites);
	if (!TestTrue(TEXT("Use another lookout after five seconds without progress"),
		Detour && Detour->Kind == K::Move && !Detour->TargetEntityId && Detour->Destination != Spotter.Goal))
	{
		return false;
	}
	Spotter.Goal = Detour->Destination;
	TestFalse(TEXT("Do not cancel the detour on the next decision"), Scout.Choose(View, 12110, Sites).IsSet());
	const auto Retry = Scout.Choose(View, 12200, Sites);
	TestTrue(TEXT("Retry the primary lookout if the alternate also stalls"),
		Retry && Retry->Kind == K::Move && Retry->Destination == Sites[0]);
	Spotter.Goal = Sites[0];
	Spotter.Location = Spotter.Goal;
	Spotter.bIdle = true;
	TestFalse(TEXT("Stay on station while the battery is close"), Scout.Choose(View, 12210, Sites).IsSet());
	Cannon.Health = 29;
	const auto Resume = Scout.Choose(View, 12220, Sites);
	TestTrue(TEXT("Resume patrol after the battery withdraws"), Resume && Resume->Destination != Spotter.Location);
	Cannon.Owner = 1;
	Cannon.Health = 100;
	FRealmScoutPlanner Fresh;
	const auto Normal = Fresh.Choose(View, 12230, Sites);
	TestTrue(TEXT("Enemy siege cannot request a spotter"), Normal && Normal->Destination == FVector(12500,-8200,0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSeededSurveyTest, "GardenOfRealms.AI.SeededSurvey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSeededSurveyTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	TSet<FVector> FirstLegs[2];
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		FVector First[2]{};
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			// Swap controllers while keeping the civilization and geography at each spawn fixed.
			auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("FED"), Pass, Seed);
			for (auto& Seat : Config.Seats)
			{
				Seat.ControllerKind = ERealmControllerKind::AI;
				Seat.CivilizationId = Seat.SpawnIndex == 0 ? TEXT("FED") : TEXT("EMR");
			}
			FOfflineWorld Game(*Data);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
			ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
			if (!TestTrue(TEXT("Two AI with swapped controllers"), Game.Start(Config)
				&& Game.Match.Strategies.Num() == 2 && Config.Seats[0].SpawnIndex == Pass))
			{
				return false;
			}
			for (const auto& Seat : Config.Seats)
			{
				const auto View = FRealmSeatView::Build(Seat.SeatId, Game.Match.Harvest, Game.Match.Production);
				const auto* Scout = View.Own(View.Type(TEXT("_U02")));
				if (!TestNotNull(TEXT("Starting scout"), Scout))
				{
					return false;
				}
				Game.Match.Strategies[Seat.SeatId]->Think(View, 10);
				const auto& Orders = Game.World->GetSubsystem<URealmOrderRouter>()->GetQueue(Scout->Id);
				if (!TestTrue(TEXT("One untargeted survey move"), Orders.Num() == 1 && !Orders[0].TargetEntityId
					&& Orders[0].Kind == ERealmOrderKind::Move))
				{
					return false;
				}
				const int32 Spawn = Seat.SpawnIndex;
				if (Pass == 0)
				{
					First[Spawn] = Orders[0].Destination;
					FirstLegs[Spawn].Add(First[Spawn]);
				}
				else
				{
					TestTrue(TEXT("Repeatable opening by spawn on a fresh world"), First[Spawn] == Orders[0].Destination);
				}
			}
		}
	}
	for (const auto& Legs : FirstLegs)
	{
		TestTrue(TEXT("Different seeds survey multiple approaches from each bank"), Legs.Num() >= 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEscortTest, "GardenOfRealms.AI.EscortSiegeCrossing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEscortTest::RunTest(const FString& Parameters)
{
	FRealmSeatView View;
	View.Seat = 0;
	View.Core = 1;
	View.Civilization = TEXT("FED");
	for (const TCHAR* Type : {TEXT("FED_B01"), TEXT("FED_U08"), TEXT("FED_U03"), TEXT("FED_U04"), TEXT("FED_U06")})
	{
		auto& Unit = View.Entities.AddDefaulted_GetRef();
		Unit.Id = View.Entities.Num();
		Unit.Owner = View.Seat;
		Unit.Definition = Type;
		Unit.bBuilding = Unit.Id == View.Core;
		Unit.Health = Unit.MaxHealth = 100;
		Unit.bIdle = true;
		Unit.Location = FVector(0., -18500., 0.);
		Unit.Targets = TEXT("地");
	}
	for (double X : {-1050., 1050.})
	{
		FRealmTacticsPlanner Planner;
		const TArray<FVector> Sites{{X,18500.,0.}};
		const auto Orders = Planner.Choose(View, 5300, 2, 0, nullptr, Sites);
		auto Goal = [&](uint32 Id)
		{
			const auto* March = Orders.FindByPredicate([Id](const auto& O) { return O.UnitIds.Contains(Id); });
			return March && March->Kind == ERealmOrderKind::AttackMove && !March->TargetEntityId
				? March->Destination : FVector::ZeroVector;
		};
		TestTrue(TEXT("Protected flank carries siege and first escort on a permanent heavy route"),
			Goal(2) == Goal(3) && Goal(2).Y > 0. && (X < 0. ? Goal(2).X == -19500. : Goal(2).X == 12500.));
		TestTrue(TEXT("Keep pressure on the bridge"), Goal(4) == Sites[0]);
		TestTrue(TEXT("Armored escort stays with guns"), Goal(5) == Goal(2));
		View.Entities[1].Location = Goal(2);
		const auto Across = Planner.Choose(View, 5310, 2, 0, nullptr, Sites);
		TestTrue(TEXT("Battery leaves the crossing to close on the selected site"), Across.ContainsByPredicate([&](const auto& O)
		{
			return O.UnitIds.Contains(2) && O.Destination == Sites[0] && !O.TargetEntityId;
		}));
		View.Entities[1].Location = View.Entities[0].Location;

		FRealmTacticsPlanner March;
		for (int32 I = 1; I < View.Entities.Num(); ++I)
		{
			auto& Unit = View.Entities[I];
			Unit.bIdle = false;
			Unit.OrderKind = ERealmOrderKind::AttackMove;
			Unit.Goal = Goal(Unit.Id);
		}
		March.Choose(View, 5400, 2, 0, nullptr, Sites);
		View.Entities[2].Health = 29;
		const auto Casualty = March.Choose(View, 5410, 2, 0, nullptr, Sites);
		TestFalse(TEXT("A withdrawal does not swap the surviving columns mid-march"),
			Casualty.ContainsByPredicate([](const auto& O) { return O.UnitIds.Contains(4) || O.UnitIds.Contains(5); }));
		auto& Core = View.Entities.AddDefaulted_GetRef();
		Core.Owner = 1;
		Core.Id = 6;
		Core.Definition = TEXT("ARC_B01");
		Core.bBuilding = true;
		Core.Location = FVector(0.,18500.,0.);
		const auto Seen = March.Choose(View, 5420, 2, 0, nullptr, Sites);
		TestFalse(TEXT("A distant sighting keeps guns and escorts on the chosen flank"),
			Seen.ContainsByPredicate([](const auto& O) { return O.UnitIds.Contains(2) || O.UnitIds.Contains(5); }));
		const auto Blocked = March.Choose(View, 5500, 2, 0, nullptr, Sites);
		const auto* Alternate = Blocked.FindByPredicate([](const auto& O) { return O.UnitIds.Contains(2); });
		if (TestTrue(TEXT("A stalled battery switches to a different heavy crossing"), Alternate
			&& Alternate->Kind == ERealmOrderKind::AttackMove && !Alternate->TargetEntityId
			&& Alternate->Destination.X == (X < 0. ? 12500. : -19500.)))
		{
			View.Entities[1].Goal = Alternate->Destination;
			const auto Moving = March.Choose(View, 5510, 2, 0, nullptr, Sites);
			TestFalse(TEXT("Keep the alternate while en route"),
				Moving.ContainsByPredicate([](const auto& O) { return O.UnitIds.Contains(2); }));
		}
		View.Entities[1].Location = Goal(2);
		const auto Strike = March.Choose(View, 5520, 2, 0, nullptr, Sites);
		TestTrue(TEXT("Attack the visible core from the far bank"), Strike.ContainsByPredicate([](const auto& O)
		{
			return O.UnitIds.Contains(2) && O.Kind == ERealmOrderKind::Attack && O.TargetEntityId == 6;
		}));
		View.Entities.Pop();
		for (auto& Unit : View.Entities)
		{
			Unit.Location = View.Entities[0].Location;
			Unit.bIdle = true;
			Unit.Health = 100;
		}
	}
	// A battery can die after its escorts have crossed. Keep their objective without launching a new wave.
	View.Entities[1].Health = 25;
	View.Entities[2].Location = FVector(12500., 8200., 0.);
	View.Entities[3].Location = FVector(0., -15300., 0.);
	View.Entities[4].Location = FVector(-19500., 8200., 0.);
	View.Entities[4].Health = 29;
	FRealmTacticsPlanner Survivors;
	const TArray<FVector> Target{{1050.,18500.,0.}};
	const auto Finish = Survivors.Choose(View, 5600, 2, 0, nullptr, Target);
	TestTrue(TEXT("Healthy escort finishes the crossing after losing its battery"),
		Finish.ContainsByPredicate([&](const auto& O)
		{
			return O.UnitIds.Contains(3) && O.Kind == ERealmOrderKind::AttackMove
				&& O.Destination == Target[0] && !O.TargetEntityId;
		}));
	TestFalse(TEXT("Do not launch the home reserves without guns"),
		Finish.ContainsByPredicate([](const auto& O) { return O.UnitIds.Contains(4); }));
	TestTrue(TEXT("Wounded escort still withdraws"), Finish.ContainsByPredicate([](const auto& O)
	{
		return O.UnitIds.Contains(5) && O.Kind == ERealmOrderKind::Move && O.Destination.Y < 0.;
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenEscortTest, "GardenOfRealms.AI.OpenEscortRoutes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenEscortTest::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	const auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("FED"), 0, 2177);
	FRealmLayoutData Layout;
	if (!TestNotNull(TEXT("OPEN duel layout"), URealmLayout::LoadForMatch(Config, Layout)))
	{
		return false;
	}
	FRealmRoadGraph Graph;
	Graph.ConfigureLayout(Layout);
	for (int32 Spawn : {0, 1})
	{
		const FVector Home = Layout.Starts[Spawn];
		const FVector Flank = Layout.RichMines[Spawn];
		const FVector Site = Layout.Starts[1 - Spawn] + FVector(1050. * Layout.MineSide(1 - Spawn), 0., 0.);
		const TArray<FVector> Sites{Site};
		FRealmSeatView View;
		View.Seat = 0;
		View.Core = 1;
		View.Civilization = TEXT("FED");
		for (const TCHAR* Type : {TEXT("FED_B01"), TEXT("FED_U08"), TEXT("FED_U03"), TEXT("FED_U04"), TEXT("FED_U06")})
		{
			auto& Unit = View.Entities.AddDefaulted_GetRef();
			Unit.Id = View.Entities.Num();
			Unit.Owner = View.Seat;
			Unit.Definition = Type;
			Unit.bBuilding = Unit.Id == View.Core;
			Unit.Health = Unit.MaxHealth = 100;
			Unit.bIdle = true;
			Unit.Location = Home;
			Unit.Targets = TEXT("地");
		}
		FRealmTacticsPlanner Planner;
		auto Decide = [&](int64 Step) { return Planner.Choose(View, Step, 2, 0, nullptr, Sites, &Graph); };
		const auto Opening = Decide(5300);
		for (int32 I = 1; I < View.Entities.Num(); ++I)
		{
			auto& Unit = View.Entities[I];
			const auto* Order = Opening.FindByPredicate([&](const auto& O) { return O.UnitIds.Contains(Unit.Id); });
			if (!TestTrue(TEXT("Guns and alternating escorts use the rich mine, others march directly"),
				Order && Order->Kind == K::AttackMove && !Order->TargetEntityId && Order->Destination == (Unit.Id == 4 ? Site : Flank)))
			{
				return false;
			}
			Unit.bIdle = false;
			Unit.OrderKind = Order->Kind;
			Unit.Goal = Order->Destination;
			Unit.OrderSequence = Unit.Id;
			Unit.Location += (Unit.Goal - Home).GetSafeNormal2D() * (2000. + I * 400.);
		}
		TestTrue(TEXT("Steady columns keep their orders"), Decide(5310).IsEmpty());
		View.Entities[2].Health = 29;
		const auto Withdrawal = Decide(5320);
		TestTrue(TEXT("The wounded escort heads home"), Withdrawal.ContainsByPredicate([&](const auto& O)
		{
			return O.UnitIds.Contains(3) && O.Kind == K::Move && FVector::Dist2D(O.Destination, Home) < 1250.;
		}));
		TestFalse(TEXT("The direct escort stays on the direct route after a withdrawal"),
			Withdrawal.ContainsByPredicate([](const auto& O) { return O.UnitIds.Contains(4); }));
		TestFalse(TEXT("The rear escort stays with the guns after a withdrawal"),
			Withdrawal.ContainsByPredicate([](const auto& O) { return O.UnitIds.Contains(5); }));

		auto Changed = View;
		Changed.Entities[3].Goal = Home + FVector(1000., 500., 0.);
		Changed.Entities[4].bIdle = true;
		const auto Rejoined = Planner.Choose(Changed, 5330, 2, 0, nullptr, Sites, &Graph);
		TestTrue(TEXT("A different waypoint does not establish a direct column"),
			Rejoined.ContainsByPredicate([&](const auto& O) { return O.UnitIds.Contains(4) && O.Destination == Flank; }));
		TestTrue(TEXT("A finished order does not reserve a place in the flank"),
			Rejoined.ContainsByPredicate([&](const auto& O) { return O.UnitIds.Contains(5) && O.Destination == Site; }));

		auto Sighted = View;
		auto& Core = Sighted.Entities.AddDefaulted_GetRef();
		Core.Id = 6;
		Core.Owner = 1;
		Core.Definition = TEXT("EMR_B01");
		Core.bBuilding = true;
		Core.Location = Layout.Starts[1 - Spawn];
		const auto Strike = Planner.Choose(Sighted, 5330, 2, 0, nullptr, Sites, &Graph);
		TestTrue(TEXT("The direct column can attack a newly visible core"),
			Strike.ContainsByPredicate([&](const auto& O) { return O.UnitIds.Contains(4) && O.Kind == K::Attack && O.TargetEntityId == Core.Id; }));
		Sighted.Entities[3].OrderKind = K::Attack;
		Sighted.Entities[3].Target = Core.Id;
		const auto Locked = Planner.Choose(Sighted, 5340, 2, 0, nullptr, Sites, &Graph);
		TestFalse(TEXT("A visible core stays targeted after the front changes"),
			Locked.ContainsByPredicate([](const auto& O) { return O.UnitIds.Contains(4); }));

		Core.bRemembered = true;
		Core.ObservedAt = 5340;
		auto& Direct = Sighted.Entities[3];
		Direct.OrderKind = K::AttackMove;
		Direct.Target = 0;
		Direct.Goal = Site;
		const auto Hidden = Planner.Choose(Sighted, 5350, 2, 0, nullptr, Sites, &Graph);
		TestTrue(TEXT("Direct escort follows a remembered core by position alone"), Hidden.ContainsByPredicate([&](const auto& O)
		{
			return O.UnitIds.Contains(4) && O.Kind == K::AttackMove && !O.TargetEntityId && O.Destination == Core.Location;
		}));
		Direct.Goal = Core.Location;
		const auto Expired = Planner.Choose(Sighted, 11340, 2, 0, nullptr, Sites, &Graph);
		TestTrue(TEXT("An expired sighting no longer holds the direct route"), Expired.ContainsByPredicate([&](const auto& O)
		{
			return O.UnitIds.Contains(4) && O.Kind == K::AttackMove && !O.TargetEntityId && O.Destination == Flank;
		}));

		// Check an alternative decision with a nearby raid, leaving the march intact.
		auto Raided = View;
		auto& Raider = Raided.Entities.AddDefaulted_GetRef();
		Raider.Id = 6;
		Raider.Owner = 1;
		Raider.Definition = TEXT("EMR_U03");
		Raider.Health = Raider.MaxHealth = 100;
		Raider.Location = Home + (Site - Home).GetSafeNormal2D() * 3500.;
		auto Defenders = Planner;
		const auto Defense = Defenders.Choose(Raided, 5330, 2, 0, nullptr, Sites, &Graph);
		for (uint32 Id : {4u, 5u})
		{
			TestTrue(TEXT("Nearby escorts respond to an immediate threat"), Defense.ContainsByPredicate([&](const auto& O)
			{
				return O.UnitIds.Contains(Id) && O.Kind == K::Attack && O.TargetEntityId == Raider.Id;
			}));
		}

		for (int32 I : {1, 4})
		{
			View.Entities[I].Location = Flank + (Site - Flank).GetSafeNormal2D() * (I * 400.);
		}
		const auto Beyond = Decide(6800);
		for (uint32 Id : {2u, 5u})
		{
			TestTrue(TEXT("Guns and escort advance beyond the mine without turning back"), Beyond.ContainsByPredicate([&](const auto& O)
			{
				return O.UnitIds.Contains(Id) && O.Kind == K::AttackMove && !O.TargetEntityId && O.Destination == Site;
			}));
		}
	}
	return true;
}

static uint32 AddEscortUnit(FOfflineWorld& Game, FVector Home, FName Type, double X)
{
	auto* Unit = Game.World->SpawnActor<ARealmUnit>(Home + FVector(X, 2000., 0.), FRotator::ZeroRotator);
	const auto Id = Unit->Initialize(1, Type);
	Unit->SetMaxHealth(Game.Match.Data.GetCatalog().GetUnits().FindChecked(Type).Health);
	return Id;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenEscortRestore, "GardenOfRealms.AI.OpenEscortRestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenEscortRestore::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("EMR"), 0, 2177);
	FOfflineWorld Live(*Data);
	FOfflineWorld Copy(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Live.World);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Copy.World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(Copy.World);
		GEngine->DestroyWorldContext(Live.World);
	};
	if (!TestTrue(TEXT("Start an OPEN duel against the Federation"), Live.Start(Config)))
	{
		return false;
	}
	const auto& Map = *Live.Nav->Bay();
	const FVector Home = Map.PublicStarts()[1];
	AddEscortUnit(Live, Home, TEXT("FED_U08"), -900.);
	const uint32 First = AddEscortUnit(Live, Home, TEXT("FED_U03"), -300.);
	const uint32 Direct = AddEscortUnit(Live, Home, TEXT("FED_U04"), 300.);
	const uint32 Rear = AddEscortUnit(Live, Home, TEXT("FED_U06"), 900.);
	for (int32 Step = 1; Step <= 19; ++Step)
	{
		Live.Nav->Step();
	}
	auto Order = [](FOfflineWorld& Game, uint32 Id)
	{
		const auto& Queue = Game.World->GetSubsystem<URealmOrderRouter>()->GetQueue(Id);
		return Queue.IsEmpty() ? FRealmOrder{} : Queue[0];
	};
	const auto A = Order(Live, Direct);
	const auto B = Order(Live, Rear);
	FRealmOfflineSnapshot Snapshot;
	if (!TestTrue(TEXT("Two active approaches before saving"), A.Sequence && B.Sequence
		&& A.Kind == ERealmOrderKind::AttackMove && B.Kind == ERealmOrderKind::AttackMove
		&& FVector::Dist2D(A.Destination, Map.PublicStarts()[0]) < 1100. && B.Destination == Map.PublicRichMines()[1])
		|| !TestTrue(TEXT("Restore before the next tactics update"), Live.Match.Capture(Config, Snapshot)
			&& Snapshot.Step == 19 && Copy.Match.RestoreFresh(Snapshot)))
	{
		return false;
	}
	for (auto* Game : {&Live, &Copy})
	{
		auto* Unit = Cast<ARealmUnit>(Game->World->GetSubsystem<URealmEntityRegistry>()->Find(First));
		if (!TestNotNull(TEXT("Front escort"), Unit))
		{
			return false;
		}
		Unit->ApplyDamagePoints(Unit->GetHealth() - 1);
		Game->Nav->Step();
		const auto Retreat = Order(*Game, First);
		TestTrue(TEXT("The front escort withdraws"), Retreat.Sequence && Retreat.Kind == ERealmOrderKind::Move
			&& FVector::Dist2D(Retreat.Destination, Home) < 1250.);
		const auto AfterA = Order(*Game, Direct);
		const auto AfterB = Order(*Game, Rear);
		TestTrue(TEXT("Both active orders survive the withdrawal"), AfterA.Sequence == A.Sequence
			&& AfterA.Destination == A.Destination && AfterB.Sequence == B.Sequence && AfterB.Destination == B.Destination);
	}
	FRealmOfflineSnapshot Original, Restored;
	return TestTrue(TEXT("The resumed simulation matches uninterrupted play"), Live.Match.Capture(Config, Original)
		&& Copy.Match.Capture(Config, Restored) && Original.Simulation == Restored.Simulation);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenEscortTakeover, "GardenOfRealms.AI.OpenEscortTakeover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenEscortTakeover::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("EMR"), 0, 2177);
	Config.Seats[1].ControllerKind = ERealmControllerKind::Human;
	FRealmLayoutData Layout;
	FOfflineWorld Game(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
	if (!TestTrue(TEXT("Two human seats"), URealmLayout::LoadForMatch(Config, Layout) && Game.Start(Config)))
	{
		return false;
	}
	const FVector Home = Layout.Starts[1];
	const FVector Rich = Layout.RichMines[1];
	AddEscortUnit(Game, Home, TEXT("FED_U08"), -600.);
	const uint32 First = AddEscortUnit(Game, Home, TEXT("FED_U03"), 0.);
	const uint32 Second = AddEscortUnit(Game, Home, TEXT("FED_U04"), 600.);
	Game.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
	FRealmOrder March;
	March.Kind = ERealmOrderKind::AttackMove;
	March.UnitIds = {Second};
	March.Destination = Rich;
	March.Sequence = 407;
	if (!TestTrue(TEXT("Human orders the second escort to the mine"),
		Router->Submit(1, March) == ERealmOrderResult::Accepted && Game.State->TakeOver(Config, 1)))
	{
		return false;
	}
	auto* AI = NewObject<URealmAIStrategyComponent>(Game.State);
	AI->Configure(Config.Seats[1], Layout.NearMines[1], &Game.Match.Harvest, &Game.Match.Production, Config.Seed);
	auto Observe = [&]() { return FRealmSeatView::Build(1, Game.Match.Harvest, Game.Match.Production); };
	const auto Before = Observe();
	const auto* Human = Before.Own(TEXT("FED_U04"));
	if (!TestTrue(TEXT("The inherited order is still queued"), Human && Human->OrderSequence == March.Sequence))
	{
		return false;
	}
	AI->Think(Before, 5310);
	const auto After = Observe();
	const auto* Direct = After.Own(TEXT("FED_U04"));
	const auto* Flank = After.Own(TEXT("FED_U03"));
	if (!TestTrue(TEXT("The human waypoint does not lock both escorts to the flank"),
		Direct && Flank && Flank->Id == First && Flank->Goal.Equals(Rich, 1.)
		&& Direct->OrderKind == ERealmOrderKind::AttackMove && Direct->OrderSequence > March.Sequence
		&& FVector::Dist2D(Direct->Goal, Layout.Starts[0]) < 1100.))
	{
		return false;
	}
	auto Wounded = After;
	for (auto& Unit : Wounded.Entities)
	{
		if (Unit.Id == First)
		{
			Unit.Health = 1;
		}
	}
	AI->Think(Wounded, 5330);
	const auto& Orders = Router->GetQueue(Second);
	return TestTrue(TEXT("The AI's own subsequent direct order holds after a withdrawal"),
		Orders.Num() == 1 && Orders[0].Sequence == Direct->OrderSequence && AI->RejectedOrders() == 0);
}

#endif
