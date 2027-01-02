#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "AI/RealmEconomyPlanner.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmResumeWorkshopTest, "GardenOfRealms.AI.ResumeLoadedWorkshop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmResumeWorkshopTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	const uint32 Workshop = M.Building(TEXT("_B03"), FVector(1700,1000,0));
	auto& Rules = M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	auto& Camps = M.Civ->Workshops;
	auto AddBeast = [&](FVector Point)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		return Unit->Initialize(0, TEXT("EMR_U09"));
	};
	const uint32 Empty = AddBeast(FVector(-4000,0,0));
	const uint32 Loaded = AddBeast(FVector(2400,1000,0));
	const FName Tower = TEXT("EMR_B05");
	if (!TestTrue(TEXT("Start a tower before packing the workshop on the second beast"),
		Rules.Begin(0, Tower, {-7,-7}) == ERealmPlacementResult::Allowed && Camps.Pack(Loaded, Workshop)))
	{
		return false;
	}
	const int32 Duration = Data->GetCatalog().GetBuildings().FindChecked(Tower).Seconds * 20;
	for (int32 I = 0; I < Duration; ++I)
	{
		Camps.AdvanceOneStep();
		Rules.AdvanceOneStep();
	}
	M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	if (!TestTrue(TEXT("The tower waits on the loaded workshop"), View.Construction == Tower
		&& View.BuildSteps == Duration - 1 && !View.Own(TEXT("EMR_B03")) && Camps.Find(Loaded)))
	{
		return false;
	}
	// A second workshop still on the ground should be able to train while the first travels.
	auto WithSpare = View;
	auto& Spare = WithSpare.Entities.AddDefaulted_GetRef();
	Spare.Id = Loaded + 1;
	Spare.Owner = 0;
	Spare.Definition = TEXT("EMR_B03");
	Spare.bBuilding = true;
	const auto Orders = FRealmEconomyPlanner::Choose(WithSpare, FVector::ZeroVector, 360, FRealmAIProfile{}, Data->GetCatalog());
	TestTrue(TEXT("The spare workshop can recruit"), Orders.ContainsByPredicate([&](const auto& Order)
	{
		return Order.Kind == ERealmOrderKind::Produce && Order.UnitIds.Contains(Spare.Id);
	}));

	auto* AI = NewObject<URealmAIStrategyComponent>(M.State);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::AI;
	Seat.CivilizationId = TEXT("EMR");
	AI->Configure(Seat, FVector(0,3800,0), M.Harvest, M.Lines);
	AI->Think(View, 360);
	if (!TestTrue(TEXT("Takeover deploys the loaded beast without cancelling the tower"),
		!Camps.Find(Empty) && Camps.Busy(Loaded) && Rules.Current(0) && AI->RejectedOrders() == 0))
	{
		return false;
	}
	for (int32 I = 0; I < 120; ++I)
	{
		Camps.AdvanceOneStep();
		Rules.AdvanceOneStep();
	}
	M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	return TestTrue(TEXT("The original workshop returns and the waiting tower completes"),
		M.Registry->Find(Workshop) && !Rules.Current(0) && FRealmSeatView::Build(0, *M.Harvest, *M.Lines).Own(Tower));
}

#endif
