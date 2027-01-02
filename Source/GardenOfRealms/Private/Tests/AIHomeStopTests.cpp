#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AI/RealmTacticsPlanner.h"
#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Navigation/RealmRoadGraph.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenHomeStopTest, "GardenOfRealms.AI.OpenHomeStop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenHomeStopTest::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 4, TEXT("TAI"), 2, 11);
	FRealmLayoutData Layout;
	if (!TestNotNull(TEXT("Catalog"), Data) || !TestNotNull(TEXT("OPEN four seats"), URealmLayout::LoadForMatch(Config, Layout)))
	{
		return false;
	}
	FRealmRoadGraph Graph;
	Graph.ConfigureLayout(Layout);
	const FVector Home = Layout.Starts[2];
	const TArray<FVector> Sites{Layout.Starts[3], Layout.Starts[0], Layout.Starts[1]};

	// OPEN_4_002.11, step 12000. The departing knight is just outside the wounded disciple's reach.
	FRealmSeatView View;
	View.Seat = 0;
	View.Core = 1;
	View.Civilization = TEXT("TAI");
	View.Entities.Reserve(4);
	View.Entities.SetNum(3);
	auto& Core = View.Entities[0];
	Core.Owner = View.Seat;
	Core.Id = View.Core;
	Core.Definition = TEXT("TAI_B01");
	Core.Location = Home;
	Core.Health = 4738;
	Core.bBuilding = true;
	auto& Contact = View.Entities[1];
	Contact.Owner = 3;
	Contact.Id = 100;
	Contact.Definition = TEXT("NGT_U06");
	Contact.Health = 162;
	Contact.Location = FVector(-18292., 42051., 0.);
	auto& Unit = View.Entities[2];
	Unit.Owner = View.Seat;
	Unit.Id = 128;
	Unit.Definition = TEXT("TAI_U03");
	Unit.Location = FVector(-18706., 43180., 0.);
	Unit.Health = 16;
	Unit.MaxHealth = 155;
	Unit.Targets = TEXT("地");
	TestTrue(TEXT("Inside home radius with target beyond 12 m"), FVector::Dist2D(Unit.Location, Home) < 1250.
		&& FVector::Dist2D(Unit.Location, Contact.Location) > 1200.);

	FRealmTacticsPlanner Planner;
	auto Decide = [&](int64 Step) { return Planner.Choose(View, Step, 2, 0, &Data->GetCatalog(), Sites, &Graph); };
	auto Active = [&](K Kind, FVector Goal)
	{
		Unit.bIdle = false;
		Unit.OrderKind = Kind;
		Unit.OrderSequence = 17;
		Unit.Target = Kind == K::Attack ? Contact.Id : 0;
		Unit.Goal = Goal;
	};
	auto ExpectStop = [&](const TCHAR* Label)
	{
		const auto Orders = Decide(12000);
		TestTrue(Label, Orders.Num() == 1 && Orders[0].Kind == K::Stop && !Orders[0].TargetEntityId
			&& Orders[0].UnitIds.Num() == 1 && Orders[0].UnitIds[0] == Unit.Id);
		// After Stop the next seat view has an empty queue.
		Unit.bIdle = true;
		Unit.OrderKind = K::Stop;
		Unit.OrderSequence = Unit.Target = 0;
		Unit.Goal = FVector::ZeroVector;
		TestTrue(TEXT("No repeat once resting"), Decide(12010).IsEmpty());
	};
	const FVector LastSeen(-18282., 42072., 0.);
	Active(K::Attack, LastSeen);
	ExpectStop(TEXT("Stop pursuing the departing knight"));
	Contact.Location = Unit.Location + FVector(600., 0., 0.);
	Active(K::Attack, Contact.Location);
	ExpectStop(TEXT("Clear attack tracking even with the raider still in range"));
	Contact.Location = FVector(-18292., 42051., 0.);
	Active(K::AttackMove, Sites[0]);
	ExpectStop(TEXT("Cancel the old assault inside the rally radius"));
	Active(K::Move, LastSeen);
	ExpectStop(TEXT("Stop following an old contact position"));

	Active(K::Move, Home + FVector(900., -600., 0.));
	TestTrue(TEXT("Finish moving to a free retreat slot"), Decide(12000).IsEmpty());
	Active(K::Attack, LastSeen);
	Unit.RetreatSteps = 10;
	TestTrue(TEXT("Do not interrupt cultivation"), Decide(12000).IsEmpty());
	Unit.RetreatSteps = 0;
	Active(K::Ability, Unit.Location);
	TestTrue(TEXT("Preserve a skill in progress"), Decide(12000).IsEmpty());
	Active(K::Stop, FVector::ZeroVector);
	TestTrue(TEXT("Leave a queue with a hidden target alone"), Decide(12000).IsEmpty());
	Unit.bAir = true;
	Unit.Definition = TEXT("TAI_U11");
	Active(K::Move, Home + FVector(900., 0., 0.));
	TestTrue(TEXT("Keep air movement within the treatment circle"), Decide(12000).IsEmpty());
	Active(K::Move, Home + FVector(1600., 0., 0.));
	ExpectStop(TEXT("Aircraft do not use the outer ground slots"));
	Unit.bAir = false;
	View.Civilization = TEXT("FED");
	Core.Definition = TEXT("FED_B01");
	Unit.Definition = TEXT("FED_U04");
	Unit.LockSteps = 12;
	Active(K::Attack, LastSeen);
	TestTrue(TEXT("Do not cancel a volley that is still locking on"), Decide(12000).IsEmpty());
	Unit.LockSteps = 0;
	Unit.Definition = TEXT("FED_U08");
	Unit.bSiegeLocked = true;
	const FVector Previous = Unit.Location;
	Unit.Location = FRealmPlacement::ExitPoint(*Data->GetCatalog().FindBuilding(Core.Definition), Home, false, &Graph);
	TestTrue(TEXT("Do not issue movement to a deployed gun at an exit"), Decide(12000).IsEmpty());
	Unit.Location = Previous;
	Unit.bSiegeLocked = false;
	Unit.Definition = TEXT("FED_U04");
	Unit.MaxHealth = 100;
	for (int32 Health : {30, 100})
	{
		Unit.Health = Health;
		TestTrue(TEXT("At or above 30 percent keep the active defense"), Decide(12000).IsEmpty());
	}

	View.Civilization = TEXT("EMR");
	Core.Definition = TEXT("EMR_B01");
	Contact.Owner = View.Seat;
	Contact.Definition = TEXT("EMR_B04");
	Contact.bBuilding = true;
	Contact.Location = Home + FVector(2400., 0., 0.);
	Unit.Definition = TEXT("EMR_U03");
	Unit.Health = 29;
	Unit.Location = Contact.Location - FVector(900., 0., 0.);
	Active(K::AttackMove, Sites[0]);
	ExpectStop(TEXT("Stay within a safe spring's healing area"));
	Active(K::Move, Sites[0]);
	ExpectStop(TEXT("Stop moving away from the spring"));
	Active(K::Move, Contact.Location - FVector(700., 0., 0.));
	TestTrue(TEXT("Finish the approach to the spring"), Decide(12000).IsEmpty());

	// A mobile workshop can reopen next to the spring after takeover.
	auto& Workshop = View.Entities.AddDefaulted_GetRef();
	Workshop.Owner = View.Seat;
	Workshop.Id = 130;
	Workshop.Definition = TEXT("EMR_B03");
	Workshop.bBuilding = true;
	Workshop.Health = 1100;
	Workshop.Location = Home + FVector(2400., 1300., 0.);
	const FVector Exit = FRealmPlacement::ExitPoint(*Data->GetCatalog().FindBuilding(Workshop.Definition), Workshop.Location, false, &Graph);
	View.Entities[1].Location = Exit + FVector(800., 0., 0.);
	auto& Archer = View.Entities[2];
	Archer.Location = Exit;
	Archer.bIdle = true;
	Archer.OrderKind = K::Stop;
	auto& Job = Workshop.Jobs.AddDefaulted_GetRef();
	Job.Definition = TEXT("EMR_U03");
	Job.bReserved = true;
	Job.Duration = Job.Steps = 120;
	Job.Cost = 100;
	Job.Paid = 99;
	TestTrue(TEXT("Stay at rest until the job is fully paid"), Decide(12010).IsEmpty());
	Job.Paid = Job.Cost;
	const auto Yield = Decide(12020);
	TestTrue(TEXT("A resting archer clears the workshop exit within the spring"), Yield.Num() == 1
		&& Yield[0].Kind == K::Move && Yield[0].UnitIds.Contains(Archer.Id)
		&& FVector::Dist2D(Yield[0].Destination, View.Entities[1].Location) <= 1000.
		&& FVector::Dist2D(Yield[0].Destination, Exit) >= 2. * FRealmPlacement::ExitRadius);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenHomeStopAidTest, "GardenOfRealms.AI.OpenHomeStopAid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenHomeStopAidTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("FED"), 0, 2177);
	auto& Seat = Config.Seats[1];
	Seat.CivilizationId = TEXT("TAI");
	Seat.ControllerKind = ERealmControllerKind::Human;
	FRealmLayoutData Layout;
	FOfflineWorld Game(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
	if (!TestTrue(TEXT("Two human seats"), URealmLayout::LoadForMatch(Config, Layout) && Game.Start(Config)))
	{
		return false;
	}
	const FVector Home = Layout.Starts[Seat.SpawnIndex];
	auto Spawn = [&](FName Type, double Y)
	{
		auto* Unit = Game.World->SpawnActor<ARealmUnit>(Home + FVector(900., Y, 0.), FRotator::ZeroRotator);
		Unit->Initialize(1, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Unit;
	};
	auto* Disciple = Spawn(TEXT("TAI_U03"), 600.);
	auto* Medic = Spawn(TEXT("TAI_U09"), 200.);
	Disciple->ApplyDamagePoints(Disciple->GetHealth() - 16);
	Game.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
	FRealmOrder March;
	March.Kind = ERealmOrderKind::AttackMove;
	March.UnitIds = {Disciple->GetEntityId()};
	March.Destination = Layout.RichMines[Seat.SpawnIndex];
	March.Sequence = 407;
	if (!TestTrue(TEXT("AI inherits a queued assault"), Router->Submit(1, March) == ERealmOrderResult::Accepted
		&& Game.State->TakeOver(Config, 1) && Router->GetQueue(Disciple->GetEntityId()).Num() == 1))
	{
		return false;
	}
	auto* AI = NewObject<URealmAIStrategyComponent>(Game.State);
	AI->Configure(Config.Seats[1], Layout.NearMines[Config.Seats[1].SpawnIndex], &Game.Match.Harvest, &Game.Match.Production, Config.Seed);
	auto View = [&]() { return FRealmSeatView::Build(1, Game.Match.Harvest, Game.Match.Production); };
	AI->Think(View(), 10);
	TestTrue(TEXT("Assault cleared before aid"), Router->GetQueue(Disciple->GetEntityId()).IsEmpty());
	TestEqual(TEXT("No aid while marching"), Disciple->GetHealth(), 16);
	AI->Think(View(), 20);
	TestEqual(TEXT("Next observation allows medicine"), Disciple->GetHealth(), Disciple->GetMaxHealth());
	TestTrue(TEXT("Medicine consumed"), Game.Match.Civ.Support.Cooldown(Medic->GetEntityId()) > 0);
	return TestEqual(TEXT("No rejected orders"), AI->RejectedOrders(), 0u);
}

#endif
