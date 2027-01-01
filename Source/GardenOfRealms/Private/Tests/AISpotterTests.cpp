#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AI/RealmScoutPlanner.h"
#include "AI/RealmTacticsPlanner.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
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

#endif
