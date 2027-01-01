#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmDifficulties.h"
#include "AI/RealmEconomyPlanner.h"
#include "AI/RealmScoutPlanner.h"
#include "AI/RealmTacticsPlanner.h"
#include "Core/RealmCatalogAsset.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmReinforcementTest, "GardenOfRealms.AI.ReinforceAfterWithdrawal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmReinforcementTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	using K = ERealmOrderKind;
	FRealmSeatView View;
	View.Seat = 0;
	View.Civilization = TEXT("FED");
	View.Age = 2;
	View.FreePopulation = 10;
	View.Balance = 3000;
	auto Add = [&](const TCHAR* Suffix, int32 Health = 100)
	{
		auto& Unit = View.Entities.AddDefaulted_GetRef();
		Unit.Id = View.Entities.Num();
		Unit.Owner = View.Seat;
		Unit.Definition = View.Type(Suffix);
		Unit.bBuilding = Unit.Definition.ToString().Contains(TEXT("_B"));
		Unit.Location = FVector(0, -18500, 0);
		Unit.MaxHealth = 100;
		Unit.Health = Health;
		Unit.Targets = TEXT("地");
		Unit.bIdle = true;
		return Unit.Id;
	};
	View.Core = Add(TEXT("_B01"));
	for (const auto* Suffix : {TEXT("_B02"), TEXT("_B03"), TEXT("_B04"), TEXT("_B05"), TEXT("_B06"), TEXT("_B07")})
	{
		Add(Suffix);
	}
	for (int32 I = 0; I < 3; ++I)
	{
		Add(TEXT("_U01"));
		Add(TEXT("_U03"), 29);
	}
	const uint32 HurtScout = Add(TEXT("_U02"), 29);
	const uint32 HurtGun = Add(TEXT("_U08"), 29);
	Add(TEXT("_U08"), 29);
	auto Plan = [&]()
	{
		return FRealmEconomyPlanner::Choose(View, View.Entities[0].Location, 120, FRealmAIProfile{}, Data->GetCatalog());
	};
	auto Has = [](const TArray<FRealmOrder>& Orders, FName Unit)
	{
		return Orders.ContainsByPredicate([&](const auto& Order)
		{
			return Order.Kind == K::Produce && Order.DefinitionId == Unit;
		});
	};
	FRealmScoutPlanner Scouts;
	TestFalse(TEXT("Withdrawn scout stays at home"), Scouts.Choose(View, 110).IsSet());
	const auto Orders = Plan();
	TestTrue(TEXT("Replace withdrawn siege"), Has(Orders, TEXT("FED_U08")));
	TestTrue(TEXT("Replace withdrawn scout"), Has(Orders, TEXT("FED_U02")));
	TestTrue(TEXT("Replace withdrawn infantry"), Has(Orders, TEXT("FED_U03")));
	View.FreePopulation = 1;
	const auto LastSlot = Plan();
	TestTrue(TEXT("Only the siege can use the last slot"), LastSlot.Num() == 1 && Has(LastSlot, TEXT("FED_U08")));
	View.FreePopulation = 0;
	TestTrue(TEXT("Withdrawn units still consume population"), Plan().IsEmpty());
	View.FreePopulation = 10;
	View.ConstructionDue = View.Balance - 99;
	TestTrue(TEXT("Never spend committed construction funds"), Plan().IsEmpty());
	View.ConstructionDue = 0;
	const uint32 Replacement = Add(TEXT("_U02"), 30);
	const auto Search = Scouts.Choose(View, 120);
	TestTrue(TEXT("Select a fit replacement behind the withdrawn scout"), Search && Search->Kind == K::Move
		&& Search->UnitIds.Contains(Replacement) && !Search->UnitIds.Contains(HurtScout));
	Add(TEXT("_U08"), 30);
	Add(TEXT("_U08"), 100);
	const auto Ready = Plan();
	TestFalse(TEXT("Exactly 30 percent still counts"), Has(Ready, TEXT("FED_U08")) || Has(Ready, TEXT("FED_U02")));
	const auto March = FRealmTacticsPlanner().Choose(View, 120);
	TestFalse(TEXT("Do not send the casualties back out"), March.ContainsByPredicate([&](const auto& Order)
	{
		return Order.UnitIds.Contains(HurtGun) || Order.UnitIds.Contains(HurtScout);
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFactoryDuringRecoveryTest, "GardenOfRealms.AI.RepairEconomyAndTrain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFactoryDuringRecoveryTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	for (const TCHAR* Faction : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")})
	{
		FRealmSeatView View;
		View.Seat = 0;
		View.Civilization = Faction;
		View.Age = 2;
		View.FreePopulation = 2;
		for (const TCHAR* Suffix : {TEXT("_B01"), TEXT("_B02"), TEXT("_B03"), TEXT("_B04"), TEXT("_B05"),
			TEXT("_B06"), TEXT("_B07"), TEXT("_U01"), TEXT("_U01")})
		{
			auto& Item = View.Entities.AddDefaulted_GetRef();
			Item.Id = View.Entities.Num();
			Item.Owner = View.Seat;
			Item.Definition = View.Type(Suffix);
			Item.bBuilding = Item.Id <= 7;
			Item.Health = Item.MaxHealth = 100;
			Item.Location = FVector(0., -18500., 0.);
		}
		View.Core = View.Entities[0].Id;
		const auto Worker = View.Type(TEXT("_U01"));
		const auto Siege = View.Type(TEXT("_U08"));
		const auto* WorkerSpec = Catalog.FindUnit(Worker);
		const auto* SiegeSpec = Catalog.FindUnit(Siege);
		if (!TestTrue(TEXT("Worker and siege definitions"), WorkerSpec && SiegeSpec))
		{
			return false;
		}
		const int32 Funds = WorkerSpec->Cost + SiegeSpec->Cost;
		View.Balance = Funds;
		auto Plan = [&]() { return FRealmEconomyPlanner::Choose(View, View.Entities[0].Location, 120, FRealmAIProfile{}, Catalog); };
		auto Trains = [](const TArray<FRealmOrder>& Orders, FName Unit, uint32 Source)
		{
			return Orders.ContainsByPredicate([&](const auto& Order)
			{
				return Order.Kind == ERealmOrderKind::Produce && Order.DefinitionId == Unit && Order.UnitIds.Contains(Source);
			});
		};
		const auto Both = Plan();
		TestTrue(FString(Faction) + TEXT(" queue worker and gun on independent lines"),
			Both.Num() == 2 && Trains(Both, Worker, 2) && Trains(Both, Siege, 7));
		View.ConstructionDue = 1;
		const auto Short = Plan();
		TestTrue(TEXT("Reserve unpaid construction first"), Trains(Short, Worker, 2) && !Trains(Short, Siege, 7));
		View.ConstructionDue = 0;
		View.FreePopulation = 1;
		const auto Last = Plan();
		TestTrue(TEXT("Last population goes to the worker"), Last.Num() == 1 && Trains(Last, Worker, 2));
		auto& Station = View.Entities[1];
		Station.Producing = Worker;
		Station.Unpaid = WorkerSpec->Cost;
		auto& Job = Station.Jobs.AddDefaulted_GetRef();
		Job.Definition = Worker;
		Job.Population = WorkerSpec->Population;
		TestTrue(TEXT("An unreserved worker needs the last slot"), Plan().IsEmpty());
		Job.bReserved = true;
		const auto Pending = Plan();
		TestTrue(FString(Faction) + TEXT(" count a worker already in production exactly once"),
			Pending.Num() == 1 && Trains(Pending, Siege, 7));
		Station.Jobs.Reset();
		Station.Producing = NAME_None;
		Station.Unpaid = 0;
		View.FreePopulation = 2;
		View.Entities.Pop();
		const auto One = Plan();
		TestTrue(TEXT("A single worker must rebuild the economy first"), One.Num() == 1 && Trains(One, Worker, 2));
		View.Entities.Pop();
		const auto Recover = Plan();
		TestTrue(TEXT("No workers means recovery only"), Recover.Num() == 1 && Trains(Recover, Worker, 2));
	}
	return true;
}

#endif
