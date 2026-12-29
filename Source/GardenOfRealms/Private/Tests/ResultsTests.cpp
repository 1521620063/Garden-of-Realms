#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmMatchTravel.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"
#include "SaveGame/RealmProductionSnapshot.h"
#include "Core/RealmMatchSummary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmResultsTest, "GardenOfRealms.Results.ResetAndExplain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmResultsTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 5, TEXT("FED"), 0, 791);
	FOfflineWorld Live(*Data);
	if (!TestTrue(TEXT("Open five-seat match"), Live.Start(Config)))
	{
		return false;
	}
	const auto Interrupted = BuildSummary(*Live.State);
	TestFalse(TEXT("Interrupted host has no winner"), Interrupted.Outcome.Contains(TEXT("获胜")));
	auto& Harvest = Live.Match.Harvest;
	auto& Combat = Live.Match.Combat;
	auto* Registry = Live.World->GetSubsystem<URealmEntityRegistry>();
	auto* Wallet = Harvest.GetEconomy(0);
	const auto Home = Registry->Find(Harvest.GetCore(0))->GetActorLocation();
	const uint32 Mine = Harvest.AddDeposit(Home + FVector(3000,1200,0), 73, 0);
	const uint32 Worker = Harvest.GetWorkers(0)[0];
	Registry->Find(Worker)->SetActorLocation(Home + FVector(2700,650,0));
	Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	FRealmOrder Gather;
	Gather.Kind = ERealmOrderKind::Interact;
	Gather.Sequence = 1;
	Gather.UnitIds = {Worker};
	Gather.TargetEntityId = Mine;
	const uint32 Job = Live.Match.Production.Queue(0, Harvest.GetCore(0), TEXT("FED_U02"));
	if (!TestTrue(TEXT("Start one order and a tail load"), Job
		&& Live.World->GetSubsystem<URealmOrderRouter>()->Submit(0, Gather) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	for (int32 I = 0; I < 20; ++I)
	{
		Live.Nav->Step();
	}
	const int32 Paid = 2000 + 2 - Wallet->GetBalance();
	if (!TestTrue(TEXT("Cancel paid order once"), Paid > 0 && Live.Match.Production.Cancel(Job)
		&& !Live.Match.Production.Cancel(Job) && Wallet->GetBalance() == 2002))
	{
		return false;
	}
	while (Live.Nav->SimulationStep() < 300)
	{
		Live.Nav->Step();
	}
	if (!TestTrue(TEXT("One delivery and 15 seconds of core income"), Wallet->GetIncome() == 103
		&& Harvest.Stock(Mine) == 0 && !Harvest.Cargo(Worker)))
	{
		return false;
	}
	for (uint8 Seat = 1; Seat < 5; ++Seat)
	{
		TestTrue(TEXT("Schedule separate eliminations"), Combat.ScheduleImpact(0, Harvest.GetCore(Seat), 100000, 300 + Seat));
	}
	Live.Nav->Step();
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	FRealmOfflineSnapshot Saved, Read;
	FText Error;
	FOfflineWorld Loaded(*Data);
	if (!TestTrue(TEXT("Restore after the first elimination"), !Combat.Report(0) && Live.Match.Capture(Config, Saved)
		&& FRealmSaveGame::Write(Slot, Saved, Error) && FRealmSaveGame::Read(Slot, Read, Error)
		&& Loaded.Match.RestoreFresh(Read)))
	{
		return false;
	}
	for (auto* Battle : {&Live, &Loaded})
	{
		for (int32 Step = 302; Step <= 304; ++Step)
		{
			Battle->Nav->Step();
		}
		const auto* Report = Battle->Match.Combat.Report(0);
		const auto Summary = BuildSummary(*Battle->State);
		if (!TestTrue(TEXT("Winner with four kills"), Battle->State->Winner() == 0 && Report
			&& Report->BuildingsDestroyed == 4 && Report->Income == 103 && Report->Produced == 0
			&& Summary.LossOrder == TEXT("2 → 3 → 4 → 5")))
		{
			return false;
		}
		for (uint8 Id = 1; Id < 5; ++Id)
		{
			const auto* Loss = Battle->Match.Combat.Report(Id);
			TestTrue(TEXT("Each seat has its own report"), Loss && Loss->BuildingsLost == 1
				&& Summary.SurvivalSteps.FindRef(Id) == 300 + Id);
		}
		TestTrue(TEXT("Complete history"), Report->bFullHistory);
		TestEqual(TEXT("Collected"), Report->Collected, int64(73));
		TestEqual(TEXT("Core income"), Report->CoreIncome, int64(30));
		TestEqual(TEXT("Refund separate from income"), Report->Refunded, int64(Paid));
		Battle->Match.Combat.ResolveStep(305);
		TestTrue(TEXT("Finalized once"), Battle->State->Step() == 304 && Report->BuildingsDestroyed == 4);
	}
	FOfflineWorld Fresh(*Data);
	if (!TestTrue(TEXT("No stale stats after restart"), Fresh.Start(Config) && !Fresh.Match.Combat.Report(0)
		&& Fresh.Match.Harvest.GetEconomy(0)->GetIncome() == 0 && Fresh.State->AliveCount() == 5))
	{
		return false;
	}
	FOfflineWorld Duel(*Data);
	if (!TestTrue(TEXT("Start mutual destruction"), Duel.Start(URealmMatchTravel::Duel(false, 0, 791))
		&& Duel.Match.Combat.ScheduleImpact(0, Duel.Match.Harvest.GetCore(1), 100000, 1)
		&& Duel.Match.Combat.ScheduleImpact(1, Duel.Match.Harvest.GetCore(0), 100000, 1)))
	{
		return false;
	}
	// A v2 fixture with two three-letter faction IDs, no completed trips and no studies.
	// Its seat records have no source counters, even if total income is nonzero.
	const auto Two = URealmMatchTravel::Duel(false, 0, 791);
	auto* Account = Duel.Match.Harvest.GetEconomy(0);
	for (int32 I = 0; I < 20; ++I)
	{
		Account->AdvanceOneStep(true);
	}
	TArray<uint8> Legacy;
	constexpr int32 FirstDetail = 12 + 4 + 24;
	constexpr int32 DetailSize = 3 * sizeof(int64) + 1;
	constexpr int32 SecondDetail = FirstDetail + DetailSize + 8 + 4 + 24;
	if (!TestTrue(TEXT("Ledger fixture"), FRealmProductionSnapshot::Capture(Duel.Match.Production, Two, Legacy)
		&& Legacy.Num() > SecondDetail + DetailSize && Legacy[0] == 3))
	{
		return false;
	}
	auto Bad = Legacy;
	Bad[FirstDetail] = 3;
	TestFalse(TEXT("Reject breakdown greater than total"), FRealmProductionSnapshot::Restore(Duel.Match.Production, Two, Bad));
	Legacy.RemoveAt(SecondDetail, DetailSize);
	Legacy.RemoveAt(FirstDetail, DetailSize);
	Legacy[0] = 2;
	if (!TestTrue(TEXT("Keep old total with unknown sources"), FRealmProductionSnapshot::Restore(Duel.Match.Production, Two, Legacy)
		&& !Account->HasFullHistory() && Account->GetIncome() == 2 && !Account->GetCollected() && !Account->GetCoreIncome()))
	{
		return false;
	}
	Account->Refund(7);
	TArray<uint8> Migrated;
	TestTrue(TEXT("Keep partial history after saving again"), FRealmProductionSnapshot::Capture(Duel.Match.Production, Two, Migrated)
		&& FRealmProductionSnapshot::Restore(Duel.Match.Production, Two, Migrated)
		&& !Account->HasFullHistory() && Account->GetRefunded() == 7 && Account->GetIncome() == 2);
	Duel.Nav->Step();
	return TestTrue(TEXT("Draw without winner"), Duel.State->IsDraw() && Duel.State->Drew(0)
		&& Duel.State->Drew(1) && Duel.State->Winner() == INDEX_NONE);
}

#endif
