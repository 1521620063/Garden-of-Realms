#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWorkshopOrdersTest, "GardenOfRealms.AI.WorkshopOrders",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmWorkshopOrdersTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	auto* AI = NewObject<URealmAIStrategyComponent>(M.State);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::AI;
	Seat.CivilizationId = TEXT("EMR");
	Seat.Difficulty = ERealmAIDifficulty::Normal;
	AI->Configure(Seat, FVector(0,3800,0), M.Harvest, M.Lines);
	M.Nav->AfterVision.RemoveAll(AI);
	const uint32 Workshop = M.Building(TEXT("_B03"), FVector(1700,1000,0));
	auto* Site = CastChecked<ARealmBuilding>(M.Registry->Find(Workshop));
	Site->SetMaxHealth(1100);
	M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
	auto Add = [&](FName Definition, FVector Point)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(0, Definition);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Definition).Health);
		return Unit;
	};
	auto* Beast = Add(TEXT("EMR_U09"), FVector(2400,1000,0));
	auto* Siege = Add(TEXT("EMR_U08"), FVector(6500,1000,0));
	const uint32 Carrier = Beast->GetEntityId();
	auto& Camps = M.Civ->Workshops;
	auto Decide = [&](int64 Step)
	{
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		AI->Think(FRealmSeatView::Build(0, *M.Harvest, *M.Lines), Step);
	};
	auto AdvanceCamp = [&]()
	{
		for (int32 I = 0; I < 120; ++I)
		{
			Camps.AdvanceOneStep();
		}
	};

	// Packing and training are both possible in the initial seat view.
	Decide(120);
	if (!TestTrue(TEXT("Pack the idle workshop"), Camps.Busy(Carrier) && Camps.Paused(Workshop)))
	{
		return false;
	}
	TestEqual(TEXT("No recruit order on the packing step"), AI->RejectedOrders(), 0u);
	const auto& Workers = M.Lines->GetJobs(M.Harvest->GetStation(0));
	TestTrue(TEXT("The refinery still trains the third worker"), Workers.Num() == 1 && Workers[0].Definition == TEXT("EMR_U01"));
	TestTrue(TEXT("No pending recruitment in transit"), M.Lines->GetJobs(Workshop).IsEmpty());
	AdvanceCamp();
	Beast->SetActorLocation(FVector(1200,-2000,0));
	if (!TestTrue(TEXT("Deploy within packing range near home"), Camps.Deploy(Carrier, {10,-10})))
	{
		return false;
	}
	AdvanceCamp();
	if (!TestTrue(TEXT("Visible but paused until the next step"), M.Registry->Find(Workshop) == Site
		&& Camps.Paused(Workshop) && !Camps.Find(Carrier)))
	{
		return false;
	}
	const auto Before = AI->RejectedOrders();
	Decide(360);
	TestEqual(TEXT("No immediate repack or training on the landing step"), AI->RejectedOrders(), Before);
	TestTrue(TEXT("Leave the deployed workshop idle"), !Camps.Find(Carrier) && M.Lines->GetJobs(Workshop).IsEmpty());

	Camps.AdvanceOneStep();
	Siege->SetActorLocation(FVector(3300,1000,0));
	Decide(480);
	const auto& Recruits = M.Lines->GetJobs(Workshop);
	TestTrue(TEXT("Recruit from the same workshop once available"), Recruits.Num() == 1
		&& Recruits[0].Definition == TEXT("EMR_U03"));
	TestEqual(TEXT("All orders accepted"), AI->RejectedOrders(), 0u);
	return true;
}

#endif
