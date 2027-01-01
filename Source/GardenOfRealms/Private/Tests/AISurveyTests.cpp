#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAISurveyTest, "GardenOfRealms.AI.SurveyBay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAISurveyTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	int32 Searched = 0;
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), Count, TEXT("FED"), INDEX_NONE, 2177);
		for (auto& Seat : Config.Seats)
		{
			Seat.ControllerKind = ERealmControllerKind::AI;
		}
		FRealmLayoutData Layout;
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Load public geography"), URealmLayout::LoadForMatch(Config, Layout) && Game.Start(Config)))
		{
			return false;
		}
		auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
		for (const auto& Seat : Config.Seats)
		{
			auto* AI = Game.Match.Strategies[Seat.SeatId];
			const auto View = FRealmSeatView::Build(Seat.SeatId, Game.Match.Harvest, Game.Match.Production);
			const auto* Scout = View.Own(View.Type(TEXT("_U02")));
			if (!TestNotNull(TEXT("Scout"), Scout))
			{
				return false;
			}
			TSet<int32> Surveyed;
			// Present an idle scout eight times. No additional vision or entity locations are fed to the planner.
			for (int32 I = 0; I < 8; ++I)
			{
				AI->Think(View, 10 + I * 20);
				const auto& Orders = Router->GetQueue(Scout->Id);
				if (!TestTrue(TEXT("Survey by location only"), Orders.Num() == 1 && !Orders[0].TargetEntityId
					&& Orders[0].Kind == ERealmOrderKind::Move))
				{
					return false;
				}
				for (int32 Index = 0; Index < Count; ++Index)
				{
					if (Index != Seat.SpawnIndex && FVector::Dist2D(Orders[0].Destination, Layout.Starts[Index]) <= 1500.)
					{
						Surveyed.Add(Index);
					}
				}
			}
			Searched += Surveyed.Num();
			TestEqual(FString::Printf(TEXT("BAY_%d from spawn %d"), Count, Seat.SpawnIndex), Surveyed.Num(), Count - 1);
			TestEqual(TEXT("All scout orders accepted"), AI->RejectedOrders(), 0u);
		}
	}
	TestEqual(TEXT("All ordered pairs including same-bank starts"), Searched, 40);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAIApproachTest, "GardenOfRealms.AI.AdvanceBeyondCrossing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAIApproachTest::RunTest(const FString& Parameters)
{
	FRealmSeatView View;
	View.Seat = 0;
	View.Core = 1;
	View.Civilization = TEXT("FED");
	auto Add = [&](const TCHAR* Type, FVector Position)
	{
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Id = View.Entities.Num();
		Item.Definition = Type;
		Item.Owner = View.Seat;
		Item.Location = Position;
		Item.Health = Item.MaxHealth = 100;
		Item.bBuilding = Item.Id == View.Core;
		Item.Targets = TEXT("地");
		Item.bIdle = true;
	};
	Add(TEXT("FED_B01"), FVector(0,-18500,0));
	Add(TEXT("FED_U08"), FVector(0,15800,0));
	Add(TEXT("FED_U03"), FVector(12500,8200,0));
	const TArray<FVector> Sites{{1050,18500,0}, {-14450,-21000,0}};
	FRealmTacticsPlanner Planner;
	auto BothAdvance = [&](int64 Step, FVector Location)
	{
		const auto Orders = Planner.Choose(View, Step, 2, 0, nullptr, Sites);
		return Orders.Num() == 2 && !Orders.ContainsByPredicate([Location](const FRealmOrder& Order)
		{
			return Order.Kind != ERealmOrderKind::AttackMove || Order.TargetEntityId || Order.Destination != Location;
		});
	};
	TestTrue(TEXT("Siege and flank leave opposite crossing for the public approach"), BothAdvance(7199, Sites[0]));
	View.Entities[1].Location = View.Entities[2].Location = Sites[0];
	TestTrue(TEXT("Do not repeat an idle order at the destination"), Planner.Choose(View, 7199, 2, 0, nullptr, Sites).IsEmpty());
	TestTrue(TEXT("Patrol the next site on the home bank"), BothAdvance(7200, Sites[1]));
	auto& LastSeen = View.Entities.AddDefaulted_GetRef();
	LastSeen.Id = 4;
	LastSeen.bBuilding = true;
	LastSeen.bRemembered = true;
	LastSeen.Location = FVector(1500,17000,0);
	LastSeen.ObservedAt = 7150;
	TestTrue(TEXT("Fresh sighting guides motion without a target ID"), BothAdvance(7220, LastSeen.Location));
	TestTrue(TEXT("Expired sighting no longer overrides the route"), BothAdvance(13150, Sites[1]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAISurveyRestore, "GardenOfRealms.Save.BayPatrol",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAISurveyRestore::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 5, TEXT("FED"), 0, 791);
	FOfflineWorld Live(*Data);
	FOfflineWorld Copy(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Live.World);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Copy.World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(Copy.World);
		GEngine->DestroyWorldContext(Live.World);
	};
	if (!TestTrue(TEXT("Five seats with four AI"), Live.Start(Config) && Live.Match.Strategies.Num() == 4))
	{
		return false;
	}
	for (int32 Step = 1; Step <= 7199; ++Step)
	{
		Live.Nav->Step();
	}
	FRealmOfflineSnapshot Snapshot;
	if (!TestTrue(TEXT("Capture before area change"), Live.Match.Capture(Config, Snapshot) && Snapshot.Step == 7199)
		|| !TestTrue(TEXT("Restore complete match"), Copy.Match.RestoreFresh(Snapshot)))
	{
		return false;
	}
	for (int32 Step = 7200; Step <= 7320; ++Step)
	{
		Live.Nav->Step();
		Copy.Nav->Step();
		if (Step % 10 == 0)
		{
			FRealmOfflineSnapshot A, B;
			if (!TestTrue(FString::Printf(TEXT("Identical five-seat patrol at step %d"), Step),
				Live.Match.Capture(Config, A) && Copy.Match.Capture(Config, B) && A.Step == Step
				&& B.Step == Step && A.Simulation == B.Simulation))
			{
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAIHoldFront, "GardenOfRealms.AI.HoldSiegeFront",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAIHoldFront::RunTest(const FString& Parameters)
{
	FRealmSeatView View;
	View.Seat = 0;
	View.Core = 1;
	View.Civilization = TEXT("FED");
	auto Add = [&](uint8 Owner, FName Type, double Y)
	{
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Id = View.Entities.Num();
		Item.Definition = Type;
		Item.Owner = Owner;
		Item.Location = FVector(0,Y,0);
		Item.Health = Item.MaxHealth = 100;
		Item.bBuilding = Type.ToString().Contains(TEXT("_B"));
		Item.Targets = TEXT("地");
		Item.bIdle = true;
	};
	Add(0, TEXT("FED_B01"), -18500);
	Add(0, TEXT("FED_U08"), 15500);
	Add(1, TEXT("ARC_B01"), 18500);
	Add(0, TEXT("FED_U01"), -5800);
	Add(1, TEXT("ARC_U03"), -5200);
	Add(0, TEXT("FED_U03"), -6800);
	FRealmTacticsPlanner Planner;
	auto Attacks = [&](uint32 Source, uint32 Target)
	{
		return Planner.Choose(View, 3600, 2).ContainsByPredicate([&](const FRealmOrder& Order)
		{
			return Order.UnitIds.Contains(Source) && Order.Kind == ERealmOrderKind::Attack && Order.TargetEntityId == Target;
		});
	};
	TestTrue(TEXT("Nearby guard protects remote worker"), Attacks(6, 5));
	TestTrue(TEXT("Distant skirmish does not recall siege already in range"), Attacks(2, 3));
	View.Entities[2].bRemembered = true;
	TestFalse(TEXT("Keep marching after losing vision of the far core"), Attacks(2, 5));
	View.Entities[4].Location.Y = -16200;
	TestTrue(TEXT("Direct danger to home still takes priority"), Attacks(2, 5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAICoveredRaid, "GardenOfRealms.AI.CoveredHomeRaid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAICoveredRaid::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}

	// BAY_2_012.9, step 12000. The second catapult can fire on the raider from home.
	FRealmSeatView View;
	View.Seat = 0;
	View.Civilization = TEXT("NGT");
	auto Add = [&](uint8 Owner, FName Type, FVector Position)
	{
		auto& Unit = View.Entities.AddDefaulted_GetRef();
		Unit.Id = View.Entities.Num();
		Unit.Owner = Owner;
		Unit.Definition = Type;
		Unit.Location = Position;
		Unit.Health = Unit.MaxHealth = 100;
		Unit.bBuilding = Type.ToString().Contains(TEXT("_B"));
		Unit.Targets = TEXT("地");
		Unit.bIdle = true;
		return Unit.Id;
	};
	View.Core = Add(0, TEXT("NGT_B01"), FVector(0, 18500, 0));
	const uint32 Gun = Add(0, TEXT("NGT_U08"), FVector(-48, -3533, 0));
	const uint32 Raid = Add(1, TEXT("TAI_U04"), FVector(1032, 17288, 0));
	const uint32 Reserve = Add(0, TEXT("NGT_U08"), FVector(-1492, 15436, 0));
	const TArray<FVector> Sites{{1050, -18500, 0}};
	auto Plan = [&]()
	{
		return FRealmTacticsPlanner().Choose(View, 12000, 2, 0, &Data->GetCatalog(), Sites);
	};
	auto Attacks = [](const TArray<FRealmOrder>& Orders, uint32 Source, uint32 Target)
	{
		return Orders.ContainsByPredicate([&](const auto& Order)
		{
			return Order.UnitIds.Contains(Source) && Order.Kind == ERealmOrderKind::Attack && Order.TargetEntityId == Target;
		});
	};
	const auto Orders = Plan();
	TestTrue(TEXT("Home gun defends the core"), Attacks(Orders, Reserve, Raid));
	TestTrue(TEXT("Forward gun keeps the public approach without an unseen target"), Orders.ContainsByPredicate([&](const auto& Order)
	{
		return Order.UnitIds.Contains(Gun) && Order.Kind == ERealmOrderKind::AttackMove
			&& Order.Destination == Sites[0] && !Order.TargetEntityId;
	}));

	auto& Guard = View.Entities.Last();
	Guard.Health = 29;
	TestTrue(TEXT("A withdrawing defender needs help"), Attacks(Plan(), Gun, Raid));
	Guard.Health = 100;
	Guard.StunSteps = 5;
	TestTrue(TEXT("A stunned defender cannot cover the raid"), Attacks(Plan(), Gun, Raid));
	Guard.StunSteps = 0;
	Guard.Location.X -= 200.;
	TestTrue(TEXT("An out-of-range defender needs help"), Attacks(Plan(), Gun, Raid));

	// BAY_2_012.7 has a skeleton in range instead of a second gun.
	Guard.Location = FVector(659, 16919, 0);
	Guard.Definition = TEXT("NGT_U03");
	View.Entities[2].Location = FVector(1723, 16373, 0);
	const uint32 Core = Add(1, TEXT("TAI_B01"), FVector(0, -18500, 0));
	TestTrue(TEXT("Infantry covers a gun attacking a visible core"), Attacks(Plan(), Gun, Core));
	View.Entities[1].Health = 29;
	TestTrue(TEXT("The wounded gun still retreats"), Plan().ContainsByPredicate([&](const auto& Order)
	{
		return Order.UnitIds.Contains(Gun) && Order.Kind == ERealmOrderKind::Move && Order.Destination.Y > 0.;
	}));

	View.Entities[1].Health = 100;
	View.Entities[2].Location = FVector(0, 17300, 0);
	View.Entities[3].Location = FVector(0, 18100, 0);
	View.Entities[3].Definition = TEXT("NGT_U15");
	View.Entities[3].Targets = TEXT("地空");
	View.Entities[3].bAir = true;
	const uint32 Flyer = Add(1, TEXT("TAI_U10"), FVector(0, 17700, 0));
	View.Entities.Last().bAir = true;
	const auto Mixed = Plan();
	TestTrue(TEXT("The dragon engages the closer aircraft"), Attacks(Mixed, Reserve, Flyer));
	TestTrue(TEXT("A defender targeting air cannot cover the ground raid"), Attacks(Mixed, Gun, Raid));
	View.Entities.Pop();
	const auto Ground = Plan();
	TestTrue(TEXT("The dragon switches to the raider when air is clear"), Attacks(Ground, Reserve, Raid));
	TestTrue(TEXT("Ground coverage releases the forward gun"), Attacks(Ground, Gun, Core));
	View.Entities.RemoveAt(3);
	TestTrue(TEXT("An undefended core calls the gun back"), Attacks(Plan(), Gun, Raid));
	return true;
}

#endif
