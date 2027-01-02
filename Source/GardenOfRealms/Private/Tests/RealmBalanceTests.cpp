#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmMatchRules.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Tests/RealmMatrix.h"
#include "Tests/RealmOfflineWorld.h"

namespace RealmBalance
{
	using RealmMatrix::FRealmMatrixCase;

	struct FRealmRunCase
	{
		FString CaseId;
		FRealmMatchConfig Config;
	};

	static FRealmRunCase MakeRun(const FRealmMatrixCase& Row, int32 Seed)
	{
		// Match the game's seeded controller shuffle, then bind the matrix's civilization at each spawn.
		auto Config = URealmMatchTravel::Skirmish(Row.Config.MapId, Row.Config.Seats.Num(), Row.Config.Seats[0].CivilizationId,
			INDEX_NONE, Seed);
		for (auto& Seat : Config.Seats)
		{
			Seat.ControllerKind = ERealmControllerKind::AI;
			Seat.Difficulty = ERealmAIDifficulty::Normal;
			Seat.CivilizationId = FName(*Row.Spawns[Seat.SpawnIndex]);
		}
		return {Row.Id, MoveTemp(Config)};
	}

	static TArray<FRealmRunCase> ExpandSeeds(const FRealmMatrixCase& Row)
	{
		TArray<FRealmRunCase> Result;
		// Q03 uses inclusive 1-10 (duels) or 1-2 (free-for-all). Reject malformed ranges before allocating runs.
		const int32 Last = Row.Config.Seats.Num() == 2 ? 10 : 2;
		if (Row.PlannedMatches != FString::FromInt(Last) || Row.SeedRange != FString::Printf(TEXT("1-%d"), Last))
		{
			return Result;
		}
		for (int32 Seed = 1; Seed <= Last; ++Seed)
		{
			Result.Add(MakeRun(Row, Seed));
		}
		return Result;
	}

	static bool IsRotation(const FRealmMatrixCase& Row)
	{
		TArray<FString> Group;
		Row.Combination.ParseIntoArray(Group, TEXT("|"));
		const int32 Start = Group.IndexOfByKey(Row.Spawns[0]);
		if (Start == INDEX_NONE || Group.Num() != Row.Config.Seats.Num())
		{
			return false;
		}
		for (int32 I = 0; I < Group.Num(); ++I)
		{
			if (Group[(Start + I) % Group.Num()] != Row.Spawns[I])
			{
				return false;
			}
		}
		return true;
	}

	static bool Schedule(const TArray<FRealmMatrixCase>& Rows, TArray<FRealmRunCase>& Runs)
	{
		Runs.Reset();
		FString Invalid;
		if (!RealmMatrix::ValidateMatrix(Rows, Invalid))
		{
			return false;
		}
		TArray<FRealmRunCase> Validated;
		for (const auto& Row : Rows)
		{
			if (Row.Config.MapId != TEXT("OPEN"))
			{
				return false;
			}
			if (!IsRotation(Row))
			{
				if (Row.PlannedMatches != TEXT("0") || Row.SeedRange != TEXT("-"))
				{
					return false;
				}
				continue;
			}
			auto Expanded = ExpandSeeds(Row);
			if (Expanded.IsEmpty())
			{
				return false;
			}
			Validated.Append(MoveTemp(Expanded));
		}
		Runs = MoveTemp(Validated);
		return true;
	}

	static constexpr int64 MaxSteps = 60 * 60 * 20;

	enum class EOutcome { Running, Victory, Draw, Timeout };

	static EOutcome Classify(int64 Step, bool bFinished, bool bDraw)
	{
		if (Step > MaxSteps)
		{
			return EOutcome::Timeout;
		}
		if (bFinished)
		{
			return bDraw ? EOutcome::Draw : EOutcome::Victory;
		}
		return Step == MaxSteps ? EOutcome::Timeout : EOutcome::Running;
	}

	struct FSeatStats
	{
		TMap<FName, int32> Trained;
		int64 FirstHit = 0;
		FVector FirstTarget = FVector::ZeroVector;
		int64 LastHit = 0;
		int64 FirstCoreHit = 0;
		int32 Hits = 0;
		int32 CoreHits = 0;
		int32 OldRoadEntries = 0;
		int32 FirstTideEntries = 0;
	};

	static FString UnitCounts(const FSeatStats& Stats)
	{
		TArray<FName> Types;
		Stats.Trained.GetKeys(Types);
		Types.Sort(FNameLexicalLess());
		TArray<FString> Counts;
		for (FName Type : Types)
		{
			Counts.Add(Type.ToString() + TEXT("=") + FString::FromInt(Stats.Trained.FindChecked(Type)));
		}
		return Counts.IsEmpty() ? TEXT("-") : FString::Join(Counts, TEXT("|"));
	}

	static FString Technologies(const FOfflineWorld& Game, uint8 Seat)
	{
		TArray<FString> Ids;
		for (const auto& Pair : Game.Match.Data.GetCatalog().GetTechnologies())
		{
			if (Game.Match.Production.HasTechnology(Seat, Pair.Key))
			{
				Ids.Add(Pair.Key.ToString());
			}
		}
		Ids.Sort();
		return Ids.IsEmpty() ? TEXT("-") : FString::Join(Ids, TEXT("|"));
	}

	static FString Key(const FRealmRunCase& Run)
	{
		return Run.CaseId + TEXT(".") + FString::FromInt(Run.Config.Seed);
	}

	// Resolve the entire request before any latent matches are queued.
	static bool SelectRuns(const TArray<FRealmRunCase>& Runs, const FString& Request, TArray<int32>& Chosen)
	{
		Chosen.Reset();
		const bool bAll = Request.Equals(TEXT("all"), ESearchCase::CaseSensitive);
		TArray<FString> Names;
		Request.ParseIntoArray(Names, TEXT("+"), false);
		for (int32 I = 0; I < Runs.Num(); ++I)
		{
			const FString Id = Key(Runs[I]);
			if (bAll || Names.ContainsByPredicate([&Id](const FString& Name)
			{
				return Id.Equals(Name, ESearchCase::CaseSensitive);
			}))
			{
				Chosen.Add(I);
			}
		}
		if (Chosen.IsEmpty() || Chosen.Num() != (bAll ? 310 : Names.Num()))
		{
			Chosen.Reset();
			return false;
		}
		return true;
	}

	// Only called after validating the baseline. Each new seed covers every planned rotation of the group.
	static bool ExtraRuns(const TArray<FRealmMatrixCase>& Rows, const FString& Request, TArray<FRealmRunCase>& Out)
	{
		Out.Reset();
		TArray<FString> Tokens;
		Request.ParseIntoArray(Tokens, TEXT("+"), false);
		TArray<FRealmRunCase> Batch;
		TSet<FString> Groups;
		for (const auto& Token : Tokens)
		{
			FString Id;
			FString Number;
			if (!Token.Split(TEXT("."), &Id, &Number) || Number.IsEmpty() || Number.Len() > 10)
			{
				return false;
			}
			const auto* Row = Rows.FindByPredicate([&](const auto& R) { return R.Id.Equals(Id, ESearchCase::CaseSensitive); });
			const int64 Seed = FCString::Atoi64(*Number);
			if (!Row || !IsRotation(*Row) || Seed <= (Row->Config.Seats.Num() == 2 ? 10 : 2)
				|| Seed > MAX_int32 || Number != FString::FromInt(int32(Seed)))
			{
				return false;
			}
			const FString Group = Row->Combination + TEXT(".") + Number;
			if (Groups.Contains(Group))
			{
				return false;
			}
			Groups.Add(Group);
			for (const auto& Other : Rows)
			{
				if (Other.Combination == Row->Combination && IsRotation(Other))
				{
					Batch.Add(MakeRun(Other, int32(Seed)));
				}
			}
		}
		Out = MoveTemp(Batch);
		return !Out.IsEmpty();
	}

	static void LogPosition(const FOfflineWorld& Game, const FRealmRunCase& Run)
	{
		const auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		const auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
		for (const auto& Seat : Run.Config.Seats)
		{
			TArray<FString> Units;
			for (const auto Id : Registry->OwnedIds(Seat.SeatId))
			{
				const auto* Entity = Registry->Find(Id);
				const auto* Unit = Cast<ARealmUnit>(Entity);
				const auto* Building = Cast<ARealmBuilding>(Entity);
				if (!Unit && !Building)
				{
					continue;
				}
				const FVector P = Entity->GetActorLocation();
				const auto& Queue = Router->GetQueue(Id);
				FString Activity = TEXT("-");
				if (!Queue.IsEmpty())
				{
					const auto& Order = Queue[0];
					Activity = FString::Printf(TEXT("%d:%u:%.0f:%.0f"), int32(Order.Kind), Order.TargetEntityId,
						Order.Destination.X, Order.Destination.Y);
				}
				Units.Add(FString::Printf(TEXT("%u:%s:%d:%.0f:%.0f:%s"), Id, *Entity->GetDefinitionId().ToString(),
					Unit ? Unit->GetHealth() : Building->GetHealth(), P.X, P.Y, *Activity));
			}
			Units.Sort();
			UE_LOG(LogTemp, Display, TEXT("Q03 positions %s step=%lld seat=%d %s"), *Key(Run), Game.State->Step(),
				Seat.SeatId, *FString::Join(Units, TEXT("|")));
		}
	}

	static void ObserveHits(FOfflineWorld& Game, FSeatStats (&Stats)[MaxRealmSeats])
	{
		Game.Match.Combat.OnTestHit.AddLambda([&](int64 Step, uint8 Seat, const ARealmEntity& Target, int32 /*Amount*/)
		{
			auto& S = Stats[Seat];
			if (!S.FirstHit)
			{
				S.FirstHit = Step;
				S.FirstTarget = Target.GetActorLocation();
			}
			++S.Hits;
			S.LastHit = Step;
			if (Target.GetOwnerSeat() < MaxRealmSeats && Game.Match.Harvest.GetCore(Target.GetOwnerSeat()) == Target.GetEntityId())
			{
				++S.CoreHits;
				if (!S.FirstCoreHit)
				{
					S.FirstCoreHit = Step;
				}
			}
		});
	}

	// Synthetic impacts validate the recorder separately. They are never included in a balance game.
	static bool CheckRecorder(FAutomationTestBase& Test, const FRealmMatchConfig& Config)
	{
		TArray<FString> Errors;
		const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test.TestNotNull(TEXT("Recorder catalog"), Catalog))
		{
			return false;
		}
		FSeatStats Stats[MaxRealmSeats];
		FOfflineWorld Game(*Catalog);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!Test.TestTrue(TEXT("Three-seat recorder fixture"), Game.Start(Config) && Game.State->AliveCount() == 3))
		{
			return false;
		}
		const auto* Graph = Game.Nav->Bay();
		const auto* Tide = Game.World->GetSubsystem<URealmTideSubsystem>();
		if (!Test.TestTrue(TEXT("Recorder uses the OPEN three-seat battlefield"), Graph && Graph->IsOpenField()
			&& Graph->MapHalfExtent() == 60000. && Graph->PublicStarts().Num() == 3 && Graph->PublicRichMines().Num() == 3
			&& !Graph->IsOldRoadOpen() && Game.Nav->PreferredLayer() == 0 && Tide))
		{
			return false;
		}
		for (int64 Step : {0, 3000, 3600, 4500, 72000})
		{
			const auto Phase = Tide->Evaluate(Step);
			Test.TestTrue(TEXT("No tide warning or opening at historical boundaries"),
				!Phase.bWarning && !Phase.bOpen && Phase.Cycle == 0 && Phase.StepsLeft == 0);
		}
		ObserveHits(Game, Stats);
		auto& Combat = Game.Match.Combat;
		const auto& Harvest = Game.Match.Harvest;
		if (!Test.TestTrue(TEXT("Submit three confirmed core hits"),
			Combat.ScheduleImpact(0, Harvest.GetCore(2), 10000, 1)
			&& Combat.ScheduleImpact(0, Harvest.GetCore(1), 10000, 2)
			&& Combat.ScheduleImpact(1, Harvest.GetCore(0), 10000, 2)))
		{
			return false;
		}
		Game.Nav->Step();
		const auto* First = Combat.TestCounters(0);
		Test.TestTrue(TEXT("First elimination has counters but no result"), Game.State->Eliminated(2) && !Game.State->IsFinished()
			&& !Combat.Report(0) && First && First->BuildingsDestroyed == 1 && Game.State->TimePlayed(2) == 1);
		Game.Nav->Step();
		const auto* A = Combat.Report(0);
		const auto* B = Combat.Report(1);
		const auto* C = Combat.Report(2);
		Test.TestTrue(TEXT("Only the two remaining cores draw"), Game.State->IsDraw() && Game.State->Drew(0)
			&& Game.State->Drew(1) && !Game.State->Drew(2) && Game.State->Winner() == INDEX_NONE);
		Test.TestTrue(TEXT("Deaths recorded before final cleanup"), A && B && C && A->BuildingsDestroyed == 2
			&& B->BuildingsDestroyed == 1 && C->BuildingsDestroyed == 0 && A->BuildingsLost == 1
			&& B->BuildingsLost == 1 && C->BuildingsLost == 1 && !A->UnitsLost && !B->UnitsLost && !C->UnitsLost);
		return Test.TestTrue(TEXT("Hit chronology includes simultaneous final impacts"),
			Stats[0].FirstHit == 1 && Stats[0].FirstCoreHit == 1 && Stats[0].LastHit == 2 && Stats[0].Hits == 2
			&& Stats[0].CoreHits == 2 && Stats[1].FirstCoreHit == 2 && Stats[1].Hits == 1
			&& Stats[1].CoreHits == 1 && Stats[2].Hits == 0);
	}

	static bool Play(FAutomationTestBase& Test, const FRealmRunCase& Run)
	{
		const double Begin = FPlatformTime::Seconds();
		const FString Id = Key(Run);
		const int32 Count = Run.Config.Seats.Num();
		const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("RealmBalanceTrace"));
		TArray<FString> Errors;
		const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test.TestNotNull(TEXT("Catalog"), Catalog))
		{
			return false;
		}
		FSeatStats Stats[MaxRealmSeats];
		bool bLayerViolation = false;
		uint32 FirstGolem = 0;
		FOfflineWorld Game(*Catalog);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		const auto& State = *Game.State;
		if (!Test.TestTrue(Id + TEXT(" all AI seated on OPEN"), Run.Config.MapId == TEXT("OPEN") && Game.Start(Run.Config)
			&& State.AliveCount() == Count && Game.Match.Strategies.Num() == Count && Game.Nav->Bay()
			&& Game.Nav->Bay()->IsOpenField() && Game.Nav->Bay()->MapHalfExtent() == 60000.
			&& Game.Nav->Bay()->PublicStarts().Num() == Count && Game.Nav->Bay()->PublicRichMines().Num() == Count
			&& !Game.Nav->Bay()->IsOldRoadOpen() && Game.Nav->PreferredLayer() == 0))
		{
			return false;
		}
		Game.Match.Production.OnProduced.AddLambda([&](ARealmUnit* Unit)
		{
			++Stats[Unit->GetOwnerSeat()].Trained.FindOrAdd(Unit->GetDefinitionId());
			if (bTrace && !FirstGolem && Unit->GetDefinitionId() == TEXT("ARC_U06"))
			{
				FirstGolem = Unit->GetEntityId();
			}
		});
		ObserveHits(Game, Stats);
		if (bTrace)
		{
			// Each faction occupies one spawn. Keep the first impact on each type separate from the attacker's hits.
			Game.Match.Combat.OnTestHit.AddLambda([&Id, &FirstGolem, Seen = TSet<FName>()](int64 Step, uint8 Attacker,
				const ARealmEntity& Target, int32 Amount) mutable
			{
				// The impact is observed before the first hit activates the runes.
				if (FirstGolem && Target.GetEntityId() == FirstGolem && Step <= 8000)
				{
					const auto& Golem = *CastChecked<ARealmUnit>(&Target);
					UE_LOG(LogTemp, Display, TEXT("Q03 runes %s step=%lld id=%u armed=%d active=%d hit=%d"), *Id, Step,
						FirstGolem, int32(Golem.RunesArmed()), int32(Golem.RuneSteps()), Amount);
				}
				const FName Type = Target.GetDefinitionId();
				if (!Seen.Contains(Type))
				{
					Seen.Add(Type);
					const FVector P = Target.GetActorLocation();
					UE_LOG(LogTemp, Display, TEXT("Q03 contact %s step=%lld from=%d to=%d type=%s id=%u x=%.0f y=%.0f"),
						*Id, Step, Attacker, Target.GetOwnerSeat(), *Type.ToString(), Target.GetEntityId(), P.X, P.Y);
				}
			});
		}
		const auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		const auto* Tide = Game.World->GetSubsystem<URealmTideSubsystem>();
		// Retain the legacy report columns as zero invariants. Observe layers before combat can remove a unit.
		Game.Nav->AfterMovement.AddLambda([&]()
		{
			for (const auto& Layer : Game.Nav->RoadLayers())
			{
				if (Layer.Value != 0)
				{
					bLayerViolation = true;
					if (const auto* Entity = Registry->Find(Layer.Key); Entity && Entity->GetOwnerSeat() < Count)
					{
						auto& S = Stats[Entity->GetOwnerSeat()];
						++S.OldRoadEntries;
						S.FirstTideEntries += Game.Nav->SimulationStep() + 1 < 4500;
					}
				}
			}
		});
		// Track only sites observed empty by the issuing seat. A hidden elimination is not evidence.
		uint8 Cleared[MaxRealmSeats] = {};
		int32 EmptyOrders[MaxRealmSeats] = {};
		int32 EmptyVisits[MaxRealmSeats] = {};
		const auto* Fog = Game.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
		auto TraceSearch = [&]()
		{
			const auto Starts = Game.Nav->Bay()->PublicStarts();
			for (const auto& Seat : Run.Config.Seats)
			{
				const uint8 I = Seat.SeatId;
				if (!State.IsAlive(I))
				{
					continue;
				}
				for (int32 Index = 0; Index < Starts.Num(); ++Index)
				{
					const FVector P = Starts[Index];
					if (Index == Seat.SpawnIndex)
					{
						continue;
					}
					if (Fog->Visible(I, P, 0))
					{
						bool bOccupied = false;
						for (const auto& Pair : Fog->Contacts(I))
						{
							bOccupied |= Pair.Value.bBuilding && FVector::DistSquared2D(Pair.Value.Position, P) < 1.;
						}
						if (!bOccupied)
						{
							Cleared[I] |= 1 << Index;
						}
					}
					if (!(Cleared[I] & (1 << Index)))
					{
						continue;
					}
					for (uint32 Unit : Registry->OwnedIds(I))
					{
						const auto* Entity = Cast<ARealmUnit>(Registry->Find(Unit));
						if (!Entity || !Entity->GetDefinitionId().ToString().EndsWith(TEXT("_U08")))
						{
							continue;
						}
						const auto& Queue = Router->GetQueue(Unit);
						if (!Queue.IsEmpty() && Queue[0].Kind == ERealmOrderKind::AttackMove
							&& FVector::DistSquared2D(Queue[0].Destination, P) < FMath::Square(1100.))
						{
							++EmptyOrders[I];
						}
						if (FVector::DistSquared2D(Entity->GetActorLocation(), P) < FMath::Square(2500.))
						{
							++EmptyVisits[I];
						}
					}
				}
			}
		};
		int32 Openings = 0;
		EOutcome Outcome = EOutcome::Running;
		for (int64 Step = 1; Outcome == EOutcome::Running; ++Step)
		{
			Game.Nav->Step();
			const auto Phase = Tide->Evaluate(Step);
			const auto* Graph = Game.Nav->Bay();
			Openings += Phase.bOpen || (Graph && Graph->IsOldRoadOpen());
			if (Game.Nav->SimulationStep() != Step || State.Step() != Step || !Graph || !Graph->IsOpenField()
				|| Openings != 0 || Phase.bWarning || Phase.Cycle != 0 || Phase.StepsLeft != 0 || bLayerViolation)
			{
				Test.AddError(FString::Printf(TEXT("%s step=%lld invalid OPEN clock, tide or bridge layer"), *Id, Step));
				return false;
			}
			Outcome = Classify(Step, State.IsFinished(), State.IsDraw());
			if (bTrace && Step == 8000 && FirstGolem)
			{
				const auto* Golem = Cast<ARealmUnit>(Registry->Find(FirstGolem));
				UE_LOG(LogTemp, Display, TEXT("Q03 golem %s step=%lld id=%u hp=%d max=%d"), *Id, Step,
					FirstGolem, Golem ? Golem->GetHealth() : 0, Golem ? Golem->GetMaxHealth() : 0);
			}
			if (bTrace && Count > 2 && Step % 120 == 0)
			{
				TraceSearch();
			}
			if (Step % 12000 == 0 && bTrace)
			{
				LogPosition(Game, Run);
			}
		}
		const bool bTimeout = Outcome == EOutcome::Timeout;
		if (bTimeout && !bTrace)
		{
			LogPosition(Game, Run);
		}
		const int32 Winner = State.Winner();
		if (!Test.TestTrue(Id + TEXT(" authoritative outcome"), (Outcome == EOutcome::Victory && Winner >= 0 && Winner < Count
			&& State.IsAlive(Winner) && State.AliveCount() == 1) || (Outcome == EOutcome::Draw && State.AliveCount() == 0)
			|| (bTimeout && !State.IsFinished() && Winner == INDEX_NONE && State.AliveCount() > 1)))
		{
			return false;
		}
		const TCHAR* Result = bTimeout ? TEXT("Timeout") : State.IsDraw() ? TEXT("Draw") : TEXT("Victory");
		const double Elapsed = FPlatformTime::Seconds() - Begin;
		for (const auto& Seat : Run.Config.Seats)
		{
			const uint8 I = Seat.SeatId;
			const auto* AI = Game.Match.Strategies[I];
			if (bTrace && Count > 2)
			{
				UE_LOG(LogTemp, Display, TEXT("Q03 search %s seat=%d cleared=%d emptyOrderSamples=%d nearbySiegeSamples=%d"),
					*Id, I, Cleared[I], EmptyOrders[I], EmptyVisits[I]);
			}
			const auto* Wallet = Game.Match.Harvest.GetEconomy(I);
			const auto* Report = bTimeout ? Game.Match.Combat.TestCounters(I) : Game.Match.Combat.Report(I);
			const auto& S = Stats[I];
			if (!Test.TestTrue(Id + TEXT(" no old-road or tide entries"), S.OldRoadEntries == 0 && S.FirstTideEntries == 0))
			{
				return false;
			}
			int32 Total = 0;
			for (const auto& Pair : S.Trained)
			{
				Total += Pair.Value;
			}
			if (!Test.TestTrue(Id + TEXT(" active AI and matching accounts"), AI && AI->GetSeatId() == I
				&& AI->OrdersIssued() > AI->RejectedOrders() && Wallet && Report && Report->Produced == Total
				&& Wallet->GetIncome() == Wallet->GetCoreIncome() + Wallet->GetCollected()
				&& (bTimeout || (Report->Income == Wallet->GetIncome() && Report->Age == Game.Match.Production.Age(I)
					&& Report->Studies == Game.Match.Production.Studies(I)))))
			{
				return false;
			}
			const auto* Core = Cast<ARealmBuilding>(Registry->Find(Game.Match.Harvest.GetCore(I)));
			const TCHAR* Status = State.Drew(I) ? TEXT("Draw") : State.Eliminated(I) ? TEXT("Out")
				: bTimeout ? TEXT("Alive") : TEXT("Winner");
			Test.AddInfo(FString::Printf(TEXT("Q03 seat,%s,%d,%d,%s,%s,%lld,%d,%lld,%lld,%lld,%lld,%d,%d,%d,%s,%d,%s,%d,%d,%d,%d,%lld,%.1f,%.1f,%lld,%d,%lld,%d,%d,%d,%u,%u"),
				*Id, I, Seat.SpawnIndex, *Seat.CivilizationId.ToString(), Status, State.TimePlayed(I), Core ? Core->GetHealth() : 0,
				Wallet->GetIncome(), Wallet->GetCollected(), Wallet->GetCoreIncome(), Wallet->GetRefunded(), Wallet->GetBalance(),
				Game.Match.Production.Age(I), Game.Match.Production.Studies(I), *Technologies(Game, I), Total, *UnitCounts(S),
				Report->UnitsLost, Report->BuildingsLost, Report->UnitsDestroyed, Report->BuildingsDestroyed, S.FirstHit,
				S.FirstTarget.X, S.FirstTarget.Y, S.LastHit, S.Hits, S.FirstCoreHit, S.CoreHits, S.OldRoadEntries, S.FirstTideEntries,
				AI->OrdersIssued(), AI->RejectedOrders()));
		}
		const FString Summary = FString::Printf(TEXT("Q03 game,%s,%d,%d,%d,%d,%lld,%s,%d,%d,%.3f"), *Id, Run.Config.RulesVersion,
			Run.Config.ContentRevision, Count, Openings, State.Step(), Result, Winner, State.AliveCount(), Elapsed);
		Test.AddInfo(Summary);
		UE_LOG(LogTemp, Display, TEXT("Balance progress %s"), *Summary);
		if (bTimeout)
		{
			Test.AddWarning(Id + TEXT(" reached 72000 steps without a result. Review required."));
		}
		return true;
	}

	DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FPlayBalanceRun, FAutomationTestBase*, Test, FRealmRunCase, Run);
	bool FPlayBalanceRun::Update()
	{
		if (!Play(*Test, Run))
		{
			Test->AddError(Key(Run) + TEXT(" failed to produce a report"));
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBalanceSchedule, "GardenOfRealms.RealmBalance.Schedule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBalanceSchedule::RunTest(const FString& Parameters)
{
	using namespace RealmBalance;
	TArray<FRealmMatrixCase> Rows;
	TArray<FRealmRunCase> Runs;
	if (!TestTrue(TEXT("Load matrix"), RealmMatrix::Load(Rows)) || !TestTrue(TEXT("Build schedule"), Schedule(Rows, Runs)))
	{
		return false;
	}
	// The CSV is keyed by ID. Negative controls must target the same rows after a file reorder.
	Rows.Sort([](const FRealmMatrixCase& A, const FRealmMatrixCase& B) { return A.Id < B.Id; });
	TSet<FString> ControllerLayouts;
	TSet<FString> Selected;
	TSet<FString> Keys;
	int32 Counts[6] = {};
	bool bNormalAI = true;
	bool bInRange = true;
	for (const auto& Run : Runs)
	{
		const auto& Config = Run.Config;
		if (!TestTrue(Run.CaseId, Config.MapId == TEXT("OPEN") && FRealmMatchRules::Validate(Config) == ERealmConfigResult::Valid))
		{
			return false;
		}
		FString ControllerLayout = Run.CaseId;
		const auto* Row = Rows.FindByPredicate([&](const auto& R) { return R.Id == Run.CaseId; });
		for (const auto& Seat : Config.Seats)
		{
			ControllerLayout += FString::FromInt(Seat.SpawnIndex);
			TestTrue(TEXT("Civilization locked to spawn"), Row && Seat.CivilizationId == FName(*Row->Spawns[Seat.SpawnIndex]));
		}
		const int32 Count = Config.Seats.Num();
		++Counts[Count];
		ControllerLayouts.Add(ControllerLayout);
		Selected.Add(Run.CaseId);
		Keys.Add(Run.CaseId + TEXT("/") + FString::FromInt(Config.Seed));
		bInRange &= Config.Seed >= 1 && Config.Seed <= (Count == 2 ? 10 : 2);
		for (const auto& Seat : Config.Seats)
		{
			bNormalAI &= Seat.ControllerKind == ERealmControllerKind::AI && Seat.Difficulty == ERealmAIDifficulty::Normal;
		}
	}
	TArray<FRealmRunCase> Extra;
	TestTrue(TEXT("Extra seeds cover the whole rotation without changing the scheduled keys"),
		ExtraRuns(Rows, TEXT("OPEN_2_005.11+OPEN_3_016.3+OPEN_4_001.3+OPEN_5_097.2147483647+OPEN_2_001.12"), Extra)
		&& Extra.Num() == 16 && Runs.Num() == 310);
	TSet<FString> ExtraKeys;
	for (const auto& Run : Extra)
	{
		ExtraKeys.Add(Key(Run));
		const auto* Row = Rows.FindByPredicate([&](const auto& R) { return R.Id == Run.CaseId; });
		TestTrue(TEXT("Valid additional OPEN match"), Run.Config.MapId == TEXT("OPEN")
			&& FRealmMatchRules::Validate(Run.Config) == ERealmConfigResult::Valid);
		for (const auto& Seat : Run.Config.Seats)
		{
			TestTrue(TEXT("Extra match uses the same spawn rules and AI"), Row && Row->Spawns.IsValidIndex(Seat.SpawnIndex)
				&& Seat.CivilizationId == FName(*Row->Spawns[Seat.SpawnIndex]) && Seat.ControllerKind == ERealmControllerKind::AI
				&& Seat.Difficulty == ERealmAIDifficulty::Normal);
		}
	}
	TestTrue(TEXT("Include both duel directions and multiplayer rotations"), ExtraKeys.Num() == 16
		&& ExtraKeys.Contains(TEXT("OPEN_2_001.11")) && ExtraKeys.Contains(TEXT("OPEN_2_005.12"))
		&& ExtraKeys.Contains(TEXT("OPEN_3_025.3")) && ExtraKeys.Contains(TEXT("OPEN_4_073.3"))
		&& ExtraKeys.Contains(TEXT("OPEN_5_001.2147483647")));
	for (const TCHAR* Bad : {TEXT(""), TEXT("all"), TEXT("OPEN_2_001.10"), TEXT("OPEN_3_001.2"), TEXT("OPEN_3_004.3"),
		TEXT("OPEN_2_001.011"), TEXT("OPEN_2_001.2147483648"), TEXT("OPEN_2_001.11+"), TEXT("OPEN_2_001.11+OPEN_2_005.11"),
		TEXT("OPEN_2_001.11+OPEN_2_001.11"), TEXT("open_2_001.11"), TEXT("BAY_2_001.11"), TEXT("OPEN_2_001.11+OPEN_2_999.14")})
	{
		TestTrue(FString(TEXT("Reject entire extra batch ")) + Bad, !ExtraRuns(Rows, Bad, Extra) && Extra.IsEmpty());
	}
	TestTrue(TEXT("Only normal AI"), bNormalAI);
	TestTrue(TEXT("Seeds within the scheduled ranges"), bInRange);
	TestEqual(TEXT("Selected configurations"), Selected.Num(), 75);
	TestEqual(TEXT("Distinct case and seed pairs"), Keys.Num(), 310);
	TestTrue(TEXT("Schedule"), Counts[2] == 200 && Counts[3] == 60 && Counts[4] == 40 && Counts[5] == 10);
	auto Reject = [&](const TCHAR* Label, auto Mutate)
	{
		auto Bad = Rows;
		Mutate(Bad);
		TArray<FRealmRunCase> Invalid;
		TestFalse(Label, Schedule(Bad, Invalid));
		TestTrue(TEXT("No partial schedule"), Invalid.IsEmpty());
	};
	Reject(TEXT("Legacy layout with a current case ID"), [](auto& Bad)
	{
		Bad[0].Config.MapId = TEXT("BAY");
		Bad[0].Config.LayoutId = TEXT("BAY_2");
	});
	Reject(TEXT("Missing mirror"), [](auto& Bad) { Bad[0].PlannedMatches = TEXT("0"); Bad[0].SeedRange = TEXT("-"); });
	Reject(TEXT("Shifted seed range"), [](auto& Bad) { Bad[0].SeedRange = TEXT("2-11"); });
	Reject(TEXT("Extra match"), [](auto& Bad) { Bad[0].PlannedMatches = TEXT("11"); });
	Reject(TEXT("Wrong rotation with same total"), [](auto& Bad)
	{
		Swap(Bad[20].PlannedMatches, Bad[23].PlannedMatches);
		Swap(Bad[20].SeedRange, Bad[23].SeedRange);
	});
	AddInfo(FString::Printf(TEXT("Balance rows=%d runs=%d counts=%d/%d/%d/%d"),
		Selected.Num(), Keys.Num(), Counts[2], Counts[3], Counts[4], Counts[5]));
	TestTrue(TEXT("Never award an unfinished game"), Classify(MaxSteps - 1, false, false) == EOutcome::Running
		&& Classify(MaxSteps, false, false) == EOutcome::Timeout && Classify(MaxSteps + 1, true, false) == EOutcome::Timeout);
	TestTrue(TEXT("Final step can still settle"), Classify(MaxSteps, true, false) == EOutcome::Victory
		&& Classify(MaxSteps, true, true) == EOutcome::Draw);
	AddInfo(FString::Printf(TEXT("Balance distinct controller assignments=%d"), ControllerLayouts.Num()));
	const auto* Fixture = Runs.FindByPredicate([](const auto& Run) { return Run.Config.Seats.Num() == 3; });
	if (!Fixture || !CheckRecorder(*this, Fixture->Config))
	{
		return false;
	}
	TArray<int32> Chosen;
	TestTrue(TEXT("Exact OPEN baseline selection"), SelectRuns(Runs, TEXT("OPEN_2_001.1+OPEN_5_001.2"), Chosen)
		&& Chosen.Num() == 2 && SelectRuns(Runs, TEXT("all"), Chosen) && Chosen.Num() == 310);
	for (const TCHAR* Bad : {TEXT(""), TEXT("ALL"), TEXT("BAY_2_001.1"), TEXT("open_2_001.1"),
		TEXT("OPEN_2_001.1+"), TEXT("OPEN_2_001.1+OPEN_2_001.1"), TEXT("OPEN_2_001.1+BAY_2_001.1"),
		TEXT("OPEN_2_001.11"), TEXT("OPEN_3_004.1"), TEXT("OPEN_2_001.01")})
	{
		TestTrue(FString(TEXT("Reject entire baseline batch ")) + Bad, !SelectRuns(Runs, Bad, Chosen) && Chosen.IsEmpty());
	}
	FString Requested;
	FString Additional;
	const TCHAR* Command = FCommandLine::Get();
	const TCHAR* BaselineTail = nullptr;
	const bool bBaseline = FParse::Value(Command, TEXT("RealmBalanceRuns="), Requested, false, &BaselineTail);
	const TCHAR* Tail = nullptr;
	const bool bExtra = FParse::Value(Command, TEXT("RealmBalanceExtra="), Additional, false, &Tail);
	FString Duplicate;
	if (!TestTrue(TEXT("Supply a single baseline list with a value"), !FParse::Param(Command, TEXT("RealmBalanceRuns"))
		&& !(bBaseline && FParse::Value(BaselineTail, TEXT("RealmBalanceRuns="), Duplicate, false)))
		|| !TestTrue(TEXT("Supply a single extra seed list with a value"), !FParse::Param(Command, TEXT("RealmBalanceExtra"))
		&& !(bExtra && FParse::Value(Tail, TEXT("RealmBalanceExtra="), Duplicate, false))))
	{
		return false;
	}
	if (bExtra)
	{
		if (!TestTrue(TEXT("Additional seeds require a separate batch of unique, out-of-range rotations"),
			!bBaseline && ExtraRuns(Rows, Additional, Extra)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("Balance extra runs=%d"), Extra.Num()));
		for (const auto& Run : Extra)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FPlayBalanceRun(this, Run));
		}
	}
	else if (bBaseline)
	{
		if (!TestTrue(TEXT("Exact batch selection"), SelectRuns(Runs, Requested, Chosen)))
		{
			return false;
		}
		for (const int32 I : Chosen)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FPlayBalanceRun(this, Runs[I]));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCrowdedBankFactory, "GardenOfRealms.AI.FactoryOnCrowdedBank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCrowdedBankFactory::RunTest(const FString& Parameters)
{
	TArray<RealmMatrix::FRealmMatrixCase> Rows;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data) || !TestTrue(TEXT("Load matrix"), RealmMatrix::Load(Rows)))
	{
		return false;
	}
	for (const TCHAR* Id : {TEXT("OPEN_3_049"), TEXT("OPEN_5_097")})
	{
		const auto* Row = Rows.FindByPredicate([Id](const auto& R) { return R.Id == Id; });
		if (!TestTrue(Id, Row && !Row->Spawns.IsEmpty() && Row->Spawns[0] == TEXT("NGT")))
		{
			return false;
		}
		const auto Run = RealmBalance::MakeRun(*Row, 1);
		const auto* Seat = Run.Config.Seats.FindByPredicate([](const auto& S) { return S.SpawnIndex == 0; });
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Start OPEN at spawn zero"), Seat && Run.Config.MapId == TEXT("OPEN") && Game.Start(Run.Config)
			&& Game.Nav->Bay() && Game.Nav->Bay()->IsOpenField()))
		{
			return false;
		}
		const uint8 Index = Seat->SeatId;
		auto& Rules = Game.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		int64 Started = 0;
		int64 Built = 0;
		int64 Trained = 0;
		Rules.OnBuilt.AddLambda([&](ARealmBuilding* Building)
		{
			if (!Built && Building->GetOwnerSeat() == Index && Building->GetDefinitionId() == TEXT("NGT_B07"))
			{
				Built = Game.State->Step();
			}
		});
		Game.Match.Production.OnProduced.AddLambda([&](ARealmUnit* Unit)
		{
			if (!Trained && Unit->GetOwnerSeat() == Index && Unit->GetDefinitionId() == TEXT("NGT_U08"))
			{
				Trained = Game.State->Step();
			}
		});
		while (Game.State->Step() < 12000 && !Game.State->IsFinished() && !Game.State->Eliminated(Index))
		{
			Game.Nav->Step();
			const auto* Job = Rules.Current(Index);
			if (!Started && Job && Job->Definition == TEXT("NGT_B07"))
			{
				Started = Game.State->Step();
			}
			if (Trained && Game.Match.Production.Studies(Index) >= 2)
			{
				break;
			}
		}
		AddInfo(FString::Printf(TEXT("%s start=%lld built=%lld catapult=%lld studies=%d at step=%lld"),
			Id, Started, Built, Trained, Game.Match.Production.Studies(Index), Game.State->Step()));
		TestTrue(Row->Id + TEXT(" starts a foundry"), Started > 0);
		TestTrue(Row->Id + TEXT(" completes a foundry"), Built > Started);
		TestTrue(Row->Id + TEXT(" trains a catapult"), Trained > Built);
		TestTrue(Row->Id + TEXT(" researches both upgrades"), Game.Match.Production.Studies(Index) >= 2);
	}
	return true;
}

#endif
