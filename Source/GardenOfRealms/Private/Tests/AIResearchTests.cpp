#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmDifficulties.h"
#include "AI/RealmEconomyPlanner.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAIResearchTest, "GardenOfRealms.AI.ResearchFromSurplus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAIResearchTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		M.Building(TEXT("_B03"), FVector(-2400., -2400., 0.));
		M.Building(TEXT("_B05"), FVector(2400., -2400., 0.));
		auto Spawn = [&](const TCHAR* Suffix, FVector Point)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Unit->Initialize(0, M.Type(Suffix));
			Unit->SetMaxHealth(Catalog.GetUnits().FindChecked(M.Type(Suffix)).Health);
		};
		Spawn(TEXT("_U01"), FVector(-800., 2800., 0.));
		Spawn(TEXT("_U08"), FVector(-900., -2000., 0.));
		auto Snapshot = [&]()
		{
			M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			// Isolate the lab from training. Research itself does not consume population.
			View.FreePopulation = 0;
			return View;
		};
		auto LabOrders = [&](const FRealmSeatView& View, int64 Step = 120)
		{
			auto Orders = FRealmEconomyPlanner::Choose(View, FVector(0., 3800., 0.), Step, FRealmAIProfile{}, Catalog);
			Orders.RemoveAll([&](const FRealmOrder& O)
			{
				return O.Kind != ERealmOrderKind::Produce || !O.UnitIds.Contains(M.Lab);
			});
			return Orders;
		};
		auto Opening = Snapshot();
		const auto Upgrade = LabOrders(Opening);
		TestTrue(M.Code + TEXT(" retain the age upgrade"), Upgrade.Num() == 1 && Upgrade[0].DefinitionId == TEXT("Age2"));
		if (!TestTrue(TEXT("Start second age"), M.Queue(TEXT("Age2")) != 0))
		{
			return false;
		}
		M.Work(1200);
		auto View = Snapshot();
		if (!TestTrue(TEXT("Operational economy and battery"), View.Age == 2 && View.Count(M.Type(TEXT("_U01"))) == 3
			&& View.Own(M.Type(TEXT("_U08"))) && View.Own(M.Type(TEXT("_B06")))))
		{
			return false;
		}
		const FName First = M.Type(TEXT("_T01"));
		const FName Second = M.Type(TEXT("_T02"));
		const auto& Initial = Catalog.GetTechnologies().FindChecked(First);
		View.Balance = Initial.Cost;
		TestTrue(TEXT("Observe strategy cadence"), LabOrders(View, 100).IsEmpty());
		View.ConstructionDue = 1;
		TestTrue(TEXT("Reserve unfinished construction"), LabOrders(View).IsEmpty());
		View.ConstructionDue = 0;
		auto Short = View;
		for (auto& Item : Short.Entities)
		{
			if (Item.Definition == M.Type(TEXT("_B03")))
			{
				Item.Producing = M.Type(TEXT("_U03"));
				Item.Unpaid = 1;
			}
		}
		TestTrue(TEXT("Reserve unpaid production"), LabOrders(Short).IsEmpty());
		auto Withdrawing = View;
		for (auto& Item : Withdrawing.Entities)
		{
			if (Item.Definition == M.Type(TEXT("_U08")))
			{
				Item.Health = 1;
			}
		}
		TestTrue(TEXT("Replace the first battery before optional research"), LabOrders(Withdrawing).IsEmpty());
		auto Training = View;
		Training.FreePopulation = 1;
		Training.Balance = Initial.Cost + Catalog.GetUnits().FindChecked(M.Type(TEXT("_U03"))).Cost - 1;
		TestTrue(TEXT("Do not spend the infantry budget twice"), LabOrders(Training).IsEmpty());

		uint32 Sequence = M.Router->LastConsumed(0);
		for (const FName Tech : {First, Second})
		{
			const auto& Spec = Catalog.GetTechnologies().FindChecked(Tech);
			View = Snapshot();
			View.Balance = Spec.Cost;
			auto Orders = LabOrders(View);
			if (!TestTrue(M.Code + TEXT(" choose eligible economic study ") + Tech.ToString(),
				Orders.Num() == 1 && Orders[0].DefinitionId == Tech))
			{
				break;
			}
			Orders[0].Sequence = ++Sequence;
			const int32 Funds = M.Wallet->GetBalance();
			if (!TestTrue(TEXT("Submit through normal production"), M.Router->Submit(0, Orders[0]) == ERealmOrderResult::Accepted))
			{
				return false;
			}
			TestTrue(TEXT("One job while the lab is busy"), LabOrders(Snapshot()).IsEmpty() && M.Lines->GetJobs(M.Lab).Num() == 1);
			M.Work(Spec.Seconds * 20 - 1);
			TestFalse(TEXT("No early completion"), M.Lines->HasTechnology(0, Tech));
			M.Work(1);
			TestTrue(TEXT("Study completes and reaches the seat view"), Snapshot().Technologies.Contains(Tech));
			TestEqual(TEXT("Pay the catalog cost once"), Funds - M.Wallet->GetBalance(), Spec.Cost);
		}
		TestEqual(M.Code + TEXT(" two completed studies excluding age"), M.Lines->Studies(0), 2);
	}
	return true;
}

#endif
