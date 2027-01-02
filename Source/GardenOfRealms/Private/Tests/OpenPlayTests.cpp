#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenHarvestParity, "GardenOfRealms.OpenMap.HarvestParity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOpenHarvestParity::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	for (int32 N = 2; N <= MaxRealmSeats; ++N)
	{
		int32 First = MAX_int32, Last = 0;
		for (int32 Spawn = 0; Spawn < N; ++Spawn)
		{
			auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), N, TEXT("FED"), Spawn, 2177);
			for (auto& Seat : Config.Seats)
			{
				Seat.ControllerKind = ERealmControllerKind::Human;
			}
			FRealmLayoutData Sites;
			FOfflineWorld Game(*Catalog);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
			ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
			if (!TestTrue(TEXT("Load every starting sector"), URealmLayout::LoadForMatch(Config, Sites) && Game.Start(Config)))
			{
				return false;
			}
			auto& Harvest = Game.Match.Harvest;
			auto* Graph = Game.Nav->Bay();
			const auto& Home = Sites.Starts[Spawn];
			const FVector DropOff = Home + FVector(0., Sites.MineSide(Spawn) * 1300., 0.);
			TestTrue(TEXT("Equal station distance"), FMath::IsNearlyEqual(FVector::Dist2D(DropOff, Sites.NearMines[Spawn]), 2300., .1));
			int32 Stock = 0, Count = 0;
			uint32 Local = 0;
			for (TActorIterator<ARealmDeposit> Mine(Game.World); Mine; ++Mine)
			{
				++Count;
				Stock += Mine->Remaining;
				if (Mine->GetActorLocation().Equals(Sites.NearMines[Spawn], 1.))
				{
					Local = Mine->GetEntityId();
				}
			}
			TestEqual(TEXT("Only active resources"), Count, 3 * N);
			TestEqual(TEXT("Equal resource budget"), Stock, 39000 * N);
			for (int32 Rival = 0; Rival < N; ++Rival)
			{
				if (Rival == Spawn)
				{
					continue;
				}
				for (int32 Side : {-1, 1})
				{
					const auto Path = Graph->ProtectedRoute(Spawn, Rival, Side, ERealmMobility::Heavy, FRealmTideState{});
					TestFalse(TEXT("Two approach routes for every pair"), Path.Points.IsEmpty());
				}
			}
			for (const auto& Site : Sites.RichMines)
			{
				TestFalse(TEXT("Can reach every rich field"), Graph->Route(Home, Site, 0, 0, true).Points.IsEmpty());
			}
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Interact;
			Order.UnitIds = Harvest.GetWorkers(0);
			Order.TargetEntityId = Local;
			Order.Sequence = 1;
			auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
			if (!TestTrue(TEXT("Opening haul"), Local && Router->Submit(0, Order) == ERealmOrderResult::Accepted))
			{
				return false;
			}
			auto* Wallet = Harvest.GetEconomy(0);
			int32 Step = 0;
			while (Step < 700 && !Wallet->GetCollected())
			{
				Game.Nav->Step();
				++Step;
			}
			TestTrue(TEXT("Workers delivered"), Wallet->GetCollected() > 0);
			First = FMath::Min(First, Step);
			Last = FMath::Max(Last, Step);
			AddInfo(FString::Printf(TEXT("OPEN_%d spawn=%d stock=%d haulStep=%d credits=%lld"),
				N, Spawn, Stock, Step, int64(Wallet->GetCollected())));
		}
		TestTrue(TEXT("Same hauler finishes within five percent"), Last <= First * 1.05);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenFieldSwaps, "GardenOfRealms.OpenMap.SwapStarts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOpenFieldSwaps::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	int32 Wins[2] = {};
	for (int32 Seed : {2177, 2184, 2191, 2198})
	{
		for (int32 Spawn = 0; Spawn < 2; ++Spawn)
		{
			auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("FED"), Spawn, Seed);
			if (Seed == 2191)
			{
				Config.Seats[1].CivilizationId = TEXT("ARC");
			}
			else if (Seed == 2198)
			{
				Config.Seats[0].CivilizationId = TEXT("TAI");
				Config.Seats[1].CivilizationId = TEXT("NGT");
			}
			Config.Seats[0].ControllerKind = ERealmControllerKind::AI;
			FOfflineWorld Game(*Catalog);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
			ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
			if (!TestTrue(TEXT("Start map trial"), Game.Start(Config) && Game.State->AliveCount() == 2))
			{
				return false;
			}
			auto* Fog = Game.World->GetSubsystem<URealmFogOfWarSubsystem>();
			auto& Harvest = Game.Match.Harvest;
			int32 Contact = 0;
			double Farthest[2] = {};
			int32 SiegeCount[2] = {};
			const auto Starts = Game.Nav->Bay()->PublicStarts();
			const auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
			for (int32 Step = 1; Step <= 36000 && !Game.State->IsFinished(); ++Step)
			{
				Game.Nav->Step();
				if (Step % 100 == 0)
				{
					for (uint8 Seat : {0, 1})
					{
						const int32 Own = Config.Seats[Seat].SpawnIndex;
						int32 Guns = 0;
						double Range = 0.;
						for (uint32 Id : Registry->OwnedIds(Seat))
						{
							const auto* Entity = Registry->Find(Id);
							if (Entity && Entity->GetDefinitionId().ToString().EndsWith(TEXT("_U08")))
							{
								++Guns;
								Range = FMath::Max(Range, FVector::Dist2D(Starts[Own], Entity->GetActorLocation()) / 100.);
							}
						}
						Farthest[Seat] = FMath::Max(Farthest[Seat], Range);
						SiegeCount[Seat] = FMath::Max(SiegeCount[Seat], Guns);
						if (Step % 6000 == 0)
						{
							const auto* Core = Cast<ARealmBuilding>(Registry->Find(Harvest.GetCore(Seat)));
							UE_LOG(LogTemp, Display, TEXT("OPEN status step=%d seat=%d core=%d gathered=%lld guns=%d peak=%d current=%.1fm farthest=%.1fm"),
								Step, Seat, Core ? Core->GetHealth() : 0, int64(Harvest.GetEconomy(Seat)->GetCollected()), Guns, SiegeCount[Seat], Range, Farthest[Seat]);
						}
					}
				}
				if (!Contact && Step % 10 == 0)
				{
					for (uint8 Seat : {0, 1})
					{
						if (Registry->OwnedIds(1 - Seat).ContainsByPredicate([&](uint32 Id) { return Fog->CanObserve(Seat, Id); }))
						{
							Contact = Step;
							break;
						}
					}
				}
			}
			TestTrue(TEXT("Both economies and field contact"), Contact > 0 && Harvest.GetEconomy(0)->GetCollected() > 0
				&& Harvest.GetEconomy(1)->GetCollected() > 0);
			const int32 Winner = Game.State->Winner();
			if (Config.Seats.IsValidIndex(Winner))
			{
				++Wins[Config.Seats[Winner].SpawnIndex];
			}
			const FString Summary = FString::Printf(TEXT("OPEN trial seed=%d %sSpawn=%d opponent=%s firstSight=%d step=%lld winnerSeat=%d winnerSpawn=%d"),
				Seed, *Config.Seats[0].CivilizationId.ToString(), Spawn, *Config.Seats[1].CivilizationId.ToString(), Contact, int64(Game.State->Step()), Winner, Config.Seats.IsValidIndex(Winner) ? int32(Config.Seats[Winner].SpawnIndex) : -1);
			TestTrue(TEXT("Swap trial reaches a result within 30 simulated minutes"), Game.State->IsFinished());
			AddInfo(Summary);
			UE_LOG(LogTemp, Display, TEXT("%s"), *Summary);
		}
	}
	TestTrue(TEXT("Each position can win across swapped openings"), Wins[0] > 0 && Wins[1] > 0);
	return true;
}
#endif
