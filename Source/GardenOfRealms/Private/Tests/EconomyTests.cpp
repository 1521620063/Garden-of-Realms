#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/RealmEconomyComponent.h"
#include "Misc/AutomationTest.h"
#include "Buildings/RealmBuilding.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDeliveryTest, "GardenOfRealms.Economy.DeliverOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDeliveryTest::RunTest(const FString& Parameters)
{
	auto* First = NewObject<URealmEconomyComponent>();
	auto* Other = NewObject<URealmEconomyComponent>();
	TestEqual(TEXT("Initial"), First->GetBalance(), 2000);
	TestTrue(TEXT("Full load"), First->Deliver(7, 100));
	TestFalse(TEXT("Reject repeat"), First->Deliver(7, 100));
	TestEqual(TEXT("OneTrip"), First->GetBalance(), 2100);
	TestFalse(TEXT("Reject changed cargo"), First->Deliver(7, 25));
	TestTrue(TEXT("Seat-local trip"), Other->Deliver(7, 75));
	TestFalse(TEXT("Invalid trip"), First->Deliver(0, 100));
	TestFalse(TEXT("Overloaded"), First->Deliver(8, 101));
	TestFalse(TEXT("Empty"), First->Deliver(8, 0));
	TestFalse(TEXT("Negative"), First->Deliver(8, -1));
	TestTrue(TEXT("Partial"), First->Deliver(8, 45));
	TestEqual(TEXT("Partial balance"), First->GetBalance(), 2145);
	TestEqual(TEXT("Independent seat"), Other->GetBalance(), 2075);

	TestFalse(TEXT("Cannot overspend"), First->Spend(2146));
	TestFalse(TEXT("No negative cost"), First->Spend(-10));
	TestTrue(TEXT("Exhaust balance"), First->Spend(2145));
	for (int32 Step = 0; Step < 19; ++Step)
	{
		First->AdvanceOneStep(true);
	}
	TestEqual(TEXT("No early income"), First->GetBalance(), 0);
	for (int32 Step = 19; Step < 1200; ++Step)
	{
		First->AdvanceOneStep(true);
	}
	TestEqual(TEXT("One minute"), First->GetBalance(), 120);
	for (int32 Step = 1200; Step < 4000; ++Step)
	{
		First->AdvanceOneStep(true);
	}
	TestEqual(TEXT("Recovery"), First->GetBalance(), 400);
	TestTrue(TEXT("Rebuild cost"), First->Spend(400));
	for (int32 Step = 0; Step < 40; ++Step)
	{
		First->AdvanceOneStep(false);
	}
	TestEqual(TEXT("Core lost"), First->GetBalance(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHarvestTest, "GardenOfRealms.Economy.HarvestLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmHarvestTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Definitions"), Catalog))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Owner = World->SpawnActor<AActor>();
	auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	Nav->Configure(Catalog, false);
	Router->Start(2, 26000.);
	FRealmSeat Seat;
	Seat.CivilizationId = TEXT("FED");
	Seat.ControllerKind = ERealmControllerKind::Human;
	if (!TestTrue(TEXT("Spawn"), Harvest->OpenSeat(Seat, FVector::ZeroVector)))
	{
		World->DestroyWorld(false);
		return false;
	}
	TestFalse(TEXT("No second core"), Harvest->OpenSeat(Seat, FVector::ZeroVector));
	TestEqual(TEXT("Starting roster"), Registry->VisibleIds(0).Num(), 5);
	auto* Wallet = Harvest->GetEconomy(0);
	const auto Core = Harvest->GetCore(0);
	const auto Station = Harvest->GetStation(0);
	auto Workers = Harvest->GetWorkers(0);
	TestEqual(TEXT("Two gatherers"), Workers.Num(), 2);
	TestEqual(TEXT("Core definition"), Registry->Find(Core)->GetDefinitionId(), FName(TEXT("FED_B01")));
	TestEqual(TEXT("Station definition"), Registry->Find(Station)->GetDefinitionId(), FName(TEXT("FED_B02")));
	const uint32 Mine = Harvest->AddDeposit(FVector(0., 3800., 0.), 145, 0);
	FRealmOrder Gather;
	Gather.Kind = ERealmOrderKind::Interact;
	Gather.Sequence = 1;
	Gather.TargetEntityId = Mine;
	Gather.UnitIds = Workers;
	TestTrue(TEXT("Mine order"), Router->Submit(0, Gather) == ERealmOrderResult::Accepted);
	auto Advance = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Nav->Step();
			Harvest->AdvanceOneStep();
		}
	};
	Advance(119);
	TestEqual(TEXT("No early load"), Harvest->Cargo(Workers[0]) + Harvest->Cargo(Workers[1]), 0);
	Advance(110);
	TestEqual(TEXT("Two loads limited to stock"), Harvest->Cargo(Workers[0]) + Harvest->Cargo(Workers[1]), 145);
	TestEqual(TEXT("Depleted"), Harvest->Stock(Mine), 0);
	Registry->Find(Station)->Destroy();
	Advance(390);
	TestEqual(TEXT("Preserved cargo"), Harvest->Cargo(Workers[0]) + Harvest->Cargo(Workers[1]), 145);
	TestEqual(TEXT("Fallback only"), Wallet->GetBalance(), 2060);
	TestTrue(TEXT("Missing station warning"), Harvest->NeedsStation(0));
	auto* Replacement = World->SpawnActor<ARealmBuilding>(FVector(0., 1300., 0.), FRotator::ZeroRotator);
	Harvest->RegisterStation(Replacement->Initialize(0, TEXT("FED_B02")));
	TArray<int32> Payments;
	for (int32 I = 0; I < 500; ++I)
	{
		const int32 Before = Wallet->GetBalance();
		Advance(1);
		if (Wallet->GetBalance() > Before + 2)
		{
			Payments.Add(I);
		}
	}
	TestTrue(TEXT("Single unloading bay"), Payments.Num() == 2 && Payments[1] - Payments[0] >= 40);
	TestEqual(TEXT("Both loads paid"), Wallet->GetBalance(), 2000 + 145 + (1119 / 20) * 2);
	FRealmSeat Other;
	Other.SeatId = 1;
	Other.SpawnIndex = 1;
	Other.CivilizationId = TEXT("EMR");
	Other.ControllerKind = ERealmControllerKind::AI;
	TestTrue(TEXT("Second outpost"), Harvest->OpenSeat(Other, FVector(0., -10000., 0.)));
	TestEqual(TEXT("Unique core"), Registry->Find(Harvest->GetCore(1))->GetDefinitionId(), FName(TEXT("EMR_B01")));
	const uint32 Hidden = Harvest->AddDeposit(FVector(0., -6200., 0.), 9000, 1);
	Gather.Sequence++;
	Gather.TargetEntityId = Hidden;
	TestTrue(TEXT("No hidden mining"), Router->Submit(0, Gather) == ERealmOrderResult::InvalidTarget);
	Gather.Sequence++;
	Gather.TargetEntityId = Mine;
	TestTrue(TEXT("Reject depleted"), Router->Submit(0, Gather) == ERealmOrderResult::InvalidTarget);
	const uint32 Small = Harvest->AddDeposit(FVector(0., 3800., 0.), 50, 0);
	const uint32 Backup = Harvest->AddDeposit(FVector(1500., 3800., 0.), 100, 0);
	Gather.Sequence++;
	Gather.TargetEntityId = Small;
	Gather.UnitIds = {Workers[0]};
	TestTrue(TEXT("Resume harvesting"), Router->Submit(0, Gather) == ERealmOrderResult::Accepted);
	const int32 Prior = Wallet->GetBalance();
	Advance(1000);
	TestEqual(TEXT("Automatic switch"), Harvest->Stock(Backup), 0);
	TestEqual(TEXT("No hidden fallback"), Harvest->Stock(Hidden), 9000);
	TestEqual(TEXT("Switched and delivered"), Wallet->GetBalance(), Prior + 150 + 100);
	TestEqual(TEXT("Other seat income only"), Harvest->GetEconomy(1)->GetBalance(), 2100);
	const int32 Final = Wallet->GetBalance();
	Registry->Find(Core)->Destroy();
	Advance(100);
	TestEqual(TEXT("No core income"), Wallet->GetBalance(), Final);
	World->DestroyWorld(false);
	return true;
}

#endif
