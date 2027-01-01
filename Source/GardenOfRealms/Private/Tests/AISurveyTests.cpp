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

#endif
