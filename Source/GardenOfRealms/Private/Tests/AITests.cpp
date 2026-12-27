#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRecoveryTest, "GardenOfRealms.AI.RecoverHarvesters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmRecoveryTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const FName Code : {FName(TEXT("FED")), FName(TEXT("EMR"))})
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* Owner = World->SpawnActor<AActor>();
		auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
		auto* Production = NewObject<URealmProductionComponent>(Owner);
		auto* Strategy = NewObject<URealmAIStrategyComponent>(Owner);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Router->Start(2, 26000.);
		Nav->Configure(Data, false);
		Nav->AfterMovement.AddUObject(Harvest, &URealmHarvestComponent::AdvanceOneStep);
		FRealmSeat Seat;
		Seat.SeatId = 1;
		Seat.CivilizationId = Code;
		Seat.ControllerKind = ERealmControllerKind::AI;
		Harvest->OpenSeat(Seat, FVector::ZeroVector);
		const FVector NearMine(0,3800,0);
		const uint32 Deposit = Harvest->AddDeposit(NearMine, 12000, Seat.SeatId);
		for (uint32 Id : Harvest->GetWorkers(1))
		{
			Registry->Find(Id)->Destroy();
		}
		Registry->Find(Harvest->GetStation(1))->Destroy();
		auto* Wallet = Harvest->GetEconomy(1);
		Wallet->Spend(Wallet->GetBalance());
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Production->Configure(Data, Harvest);
		Fog->Configure(Data, 2);
		Fog->Advance();
		Strategy->Configure(Seat, NearMine, Harvest, Production);
		int32 ElapsedSeconds = 0;
		int32 ActiveHarvesters = 0;
		int32 Earned = 0;
		while (ElapsedSeconds < 400 && ActiveHarvesters == 0)
		{
			for (int32 Frame = 0; Frame < 20; ++Frame)
			{
				Nav->Step();
			}
			++ElapsedSeconds;
			const uint32 Station = Harvest->GetStation(1);
			int32 Spent = Station ? 400 : 0;
			if (const auto* Job = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.Current(1))
			{
				Spent += Job->Paid;
			}
			for (const auto& Job : Production->GetJobs(Station))
			{
				Spent += Job.Paid;
			}
			for (uint32 Id : Harvest->GetWorkers(1))
			{
				if (Registry->Find(Id))
				{
					Spent += 250;
					ActiveHarvesters += !Router->GetQueue(Id).IsEmpty();
				}
			}
			Earned = Wallet->GetBalance() + Spent;
			if (Earned != 2 * ElapsedSeconds)
			{
				AddError(FString::Printf(TEXT("Unexpected income for %s at %d s: %d"), *Code.ToString(), ElapsedSeconds, Earned));
				break;
			}
		}
		TestTrue(TEXT("Recovery"), Earned == 2 * ElapsedSeconds && ActiveHarvesters >= 1);
		AddInfo(FString::Printf(TEXT("%s active workers %d at %d s, core income %d"), *Code.ToString(), ActiveHarvesters, ElapsedSeconds, Earned));
		bool bDelivered = false;
		for (int32 Step = ElapsedSeconds * 20; Step < 8000; ++Step)
		{
			const int32 Before = Wallet->GetBalance();
			Nav->Step();
			bDelivered |= Wallet->GetBalance() - Before >= 90;
		}
		TestTrue(TEXT("Loaded and delivered"), Harvest->Stock(Deposit) < 12000 && bDelivered);
		const uint32 Issued = Strategy->OrdersIssued();
		Registry->Find(Harvest->GetCore(1))->Destroy();
		for (int32 Step = 0; Step < 140; ++Step)
		{
			Nav->Step();
		}
		TestEqual(TEXT("No more orders after core loss"), Strategy->OrdersIssued(), Issued);
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEconomyOrderTest, "GardenOfRealms.AI.ProtectRecoveryFunds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmEconomyOrderTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Owner = World->SpawnActor<AActor>();
	auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
	auto* Lines = NewObject<URealmProductionComponent>(Owner);
	auto* AI = NewObject<URealmAIStrategyComponent>(Owner);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Router->Start(2, 26000.);
	Nav->Configure(Data, false);
	FRealmSeat Seat;
	Seat.CivilizationId = TEXT("FED");
	Seat.ControllerKind = ERealmControllerKind::AI;
	Harvest->OpenSeat(Seat, FVector::ZeroVector);
	const uint32 Barracks = World->SpawnActor<ARealmBuilding>(FVector(-1700,0,0), FRotator::ZeroRotator)->Initialize(0, TEXT("FED_B03"));
	auto* Build = World->GetSubsystem<URealmConstructionSubsystem>();
	Build->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Fog->Configure(Data, 2);
	Fog->Advance();
	AI->Configure(Seat, {0,3800,0}, Harvest, Lines);
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Produce;
	Order.UnitIds = {Barracks};
	Order.Sequence = 1;
	Order.DefinitionId = TEXT("FED_U03");
	TestTrue(TEXT("Cross-seat production"), Router->Submit(1, Order) == ERealmOrderResult::InvalidSource);
	Order.Kind = ERealmOrderKind::Build;
	Order.UnitIds = {Harvest->GetCore(0)};
	Order.DefinitionId = TEXT("FED_B04");
	Order.Destination = {1600,-1600,0};
	++Order.Sequence;
	TestTrue(TEXT("Cross-seat construction"), Router->Submit(1, Order) == ERealmOrderResult::InvalidSource);
	Build->Rules.Begin(0, TEXT("FED_B04"), {8,-8});
	Lines->Queue(0, Barracks, TEXT("FED_U03"));
	Registry->Find(Harvest->GetStation(0))->Destroy();
	for (int32 I = 0; I < 100; ++I)
	{
		Nav->Step();
	}
	const auto& Jobs = Lines->GetJobs(Barracks);
	TestTrue(TEXT("Hold nonessential work"), Jobs.Num() == 1 && Jobs[0].bPaused && Jobs[0].Steps == 20);
	const auto* Job = Build->Rules.Current(0);
	TestTrue(TEXT("Free construction queue for station"), Job && Job->Definition == TEXT("FED_B02"));
	for (int32 I = 0; I < 490; ++I)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Resume once station ready"), Lines->GetJobs(Barracks).IsEmpty() && Lines->Population(0) == 4);
	World->DestroyWorld(false);
	return true;
}

#endif
