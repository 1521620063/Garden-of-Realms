#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Commands/RealmOrderRouter.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmProductionTest, "GardenOfRealms.Production.RefundOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmProductionTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Owner = World->SpawnActor<AActor>();
	auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
	FRealmSeat Seat;
	Seat.CivilizationId = TEXT("FED");
	Seat.ControllerKind = ERealmControllerKind::Human;
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	auto* Wallet = Harvest->GetEconomy(0);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto Add = [&](FName Id, FVector Location)
	{
		return World->SpawnActor<ARealmBuilding>(Location, FRotator::ZeroRotator)->Initialize(0, Id);
	};
	const uint32 A = Add(TEXT("FED_B03"), {2000,0,0});
	const uint32 B = Add(TEXT("FED_B03"), {-2000,0,0});
	const uint32 Lab = Add(TEXT("FED_B06"), {0,-2000,0});
	const FName Rifle(TEXT("FED_U03"));
	auto* Production = NewObject<URealmProductionComponent>(Owner);
	Production->Configure(Catalog, Harvest);
	auto Advance = [&](int32 Steps)
	{
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Production->AdvanceOneStep();
		}
	};
	TestEqual(TEXT("Starting capacity"), Production->Capacity(0), 50);
	TestEqual(TEXT("Starting population"), Production->Population(0), 3);
	TestEqual(TEXT("Wrong seat"), Production->Queue(1, A, Rifle), uint32(0));
	TestEqual(TEXT("Wrong producer"), Production->Queue(0, A, TEXT("FED_U06")), uint32(0));
	const uint32 Job = Production->Queue(0, A, Rifle);
	TestTrue(TEXT("Queued"), Job != 0);
	Advance(48);
	const int32 Before = Wallet->GetBalance();
	TestEqual(TEXT("Forty paid"), Before, 1960);
	TestTrue(TEXT("Cancel"), Production->Cancel(Job));
	TestFalse(TEXT("Cannot replay"), Production->Cancel(Job));
	TestEqual(TEXT("Refund"), Wallet->GetBalance() - Before, 40);
	TestEqual(TEXT("Released"), Production->Reserved(0), 0);
	for (int32 I = 0; I < 46; ++I)
	{
		World->SpawnActor<ARealmUnit>(FVector(9000., I * 300., 0.), FRotator::ZeroRotator)->Initialize(0, Rifle);
	}
	TestEqual(TEXT("One free"), Production->Population(0), 49);
	auto* Gate = World->SpawnActor<ARealmUnit>(FVector(2000., 550., 0.), FRotator::ZeroRotator);
	Gate->Initialize(1, TEXT("EMR_U03"));
	Production->Queue(0, A, Rifle);
	const uint32 Waiting = Production->Queue(0, B, Rifle);
	Advance(300);
	TestEqual(TEXT("Reserved once"), Production->Reserved(0), 1);
	TestEqual(TEXT("Blocked"), Production->Population(0), 49);
	TestEqual(TEXT("One payment"), Wallet->GetBalance(), 1900);
	Gate->Destroy();
	Advance(200);
	TestEqual(TEXT("Exactly one exit"), Production->Population(0), 50);
	// Clear the released soldier before exercising the next production cycle.
	for (uint32 Id : Registry->VisibleIds(0))
	{
		auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
		if (Unit && Unit->GetActorLocation().Equals(FVector(2000.,550.,0.), 1.))
		{
			Unit->SetActorLocation(FVector(3200., 1500., 0.));
		}
	}
	TestEqual(TEXT("No extra charge"), Wallet->GetBalance(), 1900);
	TestTrue(TEXT("Unstarted cancellation"), Production->Cancel(Waiting));
	TestEqual(TEXT("No unearned refund"), Wallet->GetBalance(), 1900);
	TestTrue(TEXT("Upgrade"), Production->Queue(0, Lab, TEXT("Age2")) != 0);
	Advance(1200);
	TestEqual(TEXT("Second age"), Production->Capacity(0), 65);
	TestEqual(TEXT("Second age price"), Wallet->GetBalance(), 1000);
	TestEqual(TEXT("Third age requires factory"), Production->Queue(0, Lab, TEXT("Age3")), uint32(0));
	const uint32 Lost = Production->Queue(0, B, Rifle);
	Advance(48);
	Registry->Find(B)->Destroy();
	TestFalse(TEXT("Destruction beats cancellation"), Production->Cancel(Lost));
	Advance(1);
	TestEqual(TEXT("Loss"), Wallet->GetBalance(), 960);
	TestEqual(TEXT("Release after loss"), Production->Reserved(0), 0);
	TestEqual(TEXT("Research chain"), Production->Queue(0, Lab, TEXT("FED_T02")), uint32(0));
	Production->Queue(0, Lab, TEXT("FED_T01"));
	Advance(400);
	TestTrue(TEXT("Research completed"), Production->HasTechnology(0, TEXT("FED_T01")));
	TestEqual(TEXT("No duplicate"), Production->Queue(0, Lab, TEXT("FED_T01")), uint32(0));
	Wallet->Spend(Wallet->GetBalance());
	Production->Queue(0, A, Rifle);
	Advance(200);
	TestEqual(TEXT("Paused"), Production->Population(0), 50);
	TestEqual(TEXT("Zero balance"), Wallet->GetBalance(), 0);
	Wallet->Deliver(35, 100);
	Advance(120);
	TestEqual(TEXT("Resumed"), Production->Population(0), 51);
	TestEqual(TEXT("No debt"), Wallet->GetBalance(), 0);
	for (uint32 Trip = 36; Trip < 58; ++Trip)
	{
		Wallet->Deliver(Trip, 100);
	}
	Add(TEXT("FED_B07"), {3500,0,0});
	TestTrue(TEXT("Final age"), Production->Queue(0, Lab, TEXT("Age3")) != 0);
	Advance(1800);
	TestEqual(TEXT("Third age capacity"), Production->Capacity(0), 80);
	TestEqual(TEXT("Final age price"), Wallet->GetBalance(), 400);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	FRealmOrder Rally;
	Rally.Kind = ERealmOrderKind::Rally;
	Rally.UnitIds = {Harvest->GetCore(0)};
	Rally.Destination = FVector(0,-1500,0);
	Rally.Sequence = 1;
	Router->Submit(0, Rally);
	uint32 Scout = 0;
	Production->OnProduced.AddLambda([&](ARealmUnit* Recruit)
	{
		if (Recruit->GetDefinitionId() == TEXT("FED_U02"))
		{
			Scout = Recruit->GetEntityId();
			TestTrue(TEXT("Job retired before notification"), Production->GetJobs(Harvest->GetCore(0)).IsEmpty());
		}
	});
	Production->Queue(0, Harvest->GetCore(0), TEXT("FED_U02"));
	Production->Queue(0, Harvest->GetStation(0), TEXT("FED_U01"));
	Advance(160);
	TestTrue(TEXT("Core exit unobstructed by starting refinery"), Scout != 0);
	TestEqual(TEXT("Inherited rally"), Router->GetQueue(Scout).Num(), 1);
	Advance(120);
	TestEqual(TEXT("Worker registered"), Harvest->GetWorkers(0).Num(), 3);
	TestEqual(TEXT("Parallel lines"), Wallet->GetBalance(), 10);
	World->DestroyWorld(false);
	return true;
}

#endif
