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

#endif
