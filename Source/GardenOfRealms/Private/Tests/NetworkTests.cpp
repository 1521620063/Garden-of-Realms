#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "Core/RealmGameState.h"
#include "Combat/RealmCombatComponent.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Network/RealmSeatView.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSeatVisibilityTest, "GardenOfRealms.Network.SeatVisibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSeatVisibilityTest::RunTest(const FString& Parameters)
{
	const auto* Submit = ARealmPlayerController::StaticClass()->FindFunctionByName(TEXT("ServerSubmitOrder"));
	TestTrue(TEXT("Orders enter through the owning controller"), Submit && Submit->HasAllFunctionFlags(FUNC_NetServer | FUNC_NetReliable));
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
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	Router->Start(2, 26000.);
	for (uint8 Seat = 0; Seat < 2; ++Seat)
	{
		FRealmSeat Player;
		Player.SeatId = Seat;
		Player.ControllerKind = ERealmControllerKind::Human;
		Player.CivilizationId = Seat ? TEXT("EMR") : TEXT("FED");
		Harvest->OpenSeat(Player, FVector(Seat * 14000., 0, 0));
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Fog->Configure(Data, 2);
	Fog->Advance();
	auto View = [&](uint8 Seat) { return FRealmSeatView::Build(Seat, *Harvest, *Lines); };
	const auto Host = View(0);
	const auto Guest = View(1);
	if (!Host.Own(TEXT("FED_U02")) || !Guest.Own(TEXT("EMR_U02")))
	{
		AddError(TEXT("Missing scouts"));
		World->DestroyWorld(false);
		return false;
	}
	const uint32 Scout = Guest.Own(TEXT("EMR_U02"))->Id;
	const uint32 Watch = Host.Own(TEXT("FED_U02"))->Id;
	Harvest->GetEconomy(1)->Spend(123);
	TestTrue(TEXT("Separate wallets"), View(1).Balance == View(0).Balance - 123);
	const auto Station = Harvest->GetStation(1);
	TestTrue(TEXT("Guest queue"), Lines->Queue(1, Station, TEXT("EMR_U01")) != 0);
	Registry->Find(Scout)->SetActorLocation({1250.,0.,0.});
	Registry->Find(Watch)->SetActorLocation({3000.,0.,0.});
	Registry->Find(Station)->SetActorLocation({4500.,0.,0.});
	Fog->Advance();
	const auto Close = View(0);
	TestTrue(TEXT("Scout enters"), Close.Entities.ContainsByPredicate([Scout](const auto& Item) { return Item.Id == Scout; }));
	TestTrue(TEXT("Enemy queue private"), Close.Entities.ContainsByPredicate([Station](const auto& Item)
	{
		return Item.Id == Station && Item.Producing.IsNone() && Item.Jobs.IsEmpty() && !Item.Unpaid;
	}));
	FRealmOrder Order;
	Order.Sequence = 1;
	Order.Kind = ERealmOrderKind::Attack;
	Order.UnitIds = {Watch};
	Order.TargetEntityId = Scout;
	TestTrue(TEXT("Visible attack"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Other seat cannot control watcher"), Router->Submit(1, Order) == ERealmOrderResult::InvalidSource);
	TestTrue(TEXT("Duplicate rejected"), Router->Submit(1, Order) == ERealmOrderResult::Replay);
	Registry->Find(Scout)->SetActorLocation({15000.,0.,0.});
	Registry->Find(Watch)->SetActorLocation({-12000.,0.,0.});
	// A guest building outside our sight leaves a dated footprint, never a live actor.
	Registry->Find(Station)->SetActorLocation({16000.,0.,0.});
	Fog->Advance();
	const auto Far = View(0);
	const auto* Busy = Far.Own(TEXT("FED_U02"));
	TestTrue(TEXT("Hidden target does not make an active unit idle"), Busy && !Busy->bIdle && Busy->Waypoints.IsEmpty());
	TestFalse(TEXT("No live scout or target preview"), Far.Entities.ContainsByPredicate([Scout](const auto& Item)
	{
		return Item.Id == Scout || Item.Target == Scout || Item.Waypoints.Contains(FVector(1250.,0.,0.)) || Item.Goal == FVector(1250.,0.,0.);
	}));
	TestTrue(TEXT("Remembered station is inert"), Far.Entities.ContainsByPredicate([Station](const auto& Item)
	{
		return Item.Id == Station && Item.bRemembered && Item.Owner == MAX_uint8 && Item.Location == FVector(4500.,0.,0.)
			&& Item.ObservedAt == 2 && Item.Definition.IsNone() && Item.Producing.IsNone() && !Item.Health && !Item.MaxHealth;
	}));
	const auto Private = View(1);
	const auto* OwnedStation = Private.Own(TEXT("EMR_B02"));
	TestTrue(TEXT("Guest still sees own orders"), OwnedStation && OwnedStation->Producing == TEXT("EMR_U01"));
	auto* Lab = World->SpawnActor<ARealmBuilding>(FVector(15000.,1500.,0.), FRotator::ZeroRotator);
	const auto LabId = Lab->Initialize(1, TEXT("EMR_B06"));
	TestTrue(TEXT("Research queued"), Lines->Queue(1, LabId, TEXT("EMR_T01")) != 0);
	for (int32 I = 0; I < 401; ++I)
	{
		Lines->AdvanceOneStep();
	}
	Fog->Advance();
	TestTrue(TEXT("Research belongs only to guest"), View(1).Technologies.Contains(TEXT("EMR_T01"))
		&& View(0).Technologies.IsEmpty());
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDisconnectTest, "GardenOfRealms.Network.DisconnectTakeover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDisconnectTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Production = NewObject<URealmProductionComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Router->Start(5, 44000.);
	FRealmMatchConfig Config;
	const FName Codes[] = {TEXT("FED"), TEXT("EMR"), TEXT("ARC"), TEXT("TAI"), TEXT("NGT")};
	for (auto& Seat : Config.Seats)
	{
		Seat.CivilizationId = Codes[Seat.SeatId];
		Seat.ControllerKind = ERealmControllerKind::Human;
		TestTrue(TEXT("Spawn"), Harvest->OpenSeat(Seat, FVector(0, Seat.SeatId * 8000., 0)));
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 44000.);
	Production->Configure(Data, Harvest);
	Combat->Configure(Data, Harvest, Production, State);
	Fog->Configure(Data, 5);
	Fog->Advance();
	const uint32 Station = Harvest->GetStation(1);
	const auto Job = Production->Queue(1, Station, TEXT("EMR_U01"));
	Production->AdvanceOneStep();
	const auto Balance = Harvest->GetEconomy(1)->GetBalance();
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Move;
	Order.Sequence = 407;
	Order.UnitIds = {Harvest->GetWorkers(1)[0]};
	Order.Destination = FVector(0,10000,0);
	TestTrue(TEXT("Human order"), Router->Submit(1, Order) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Host hit"), Combat->ScheduleImpact(1, Harvest->GetCore(0), 10000, 1));
	TestTrue(TEXT("Client surrenders"), Combat->Surrender(2));
	Combat->ResolveStep(1);
	TestTrue(TEXT("SurviveHostLoss"), State->AliveCount() == 3 && !State->IsFinished() && !State->IsAlive(0));
	TestFalse(TEXT("No replacement for host"), State->TakeOver(Config, 0));
	TestFalse(TEXT("Out stays out"), State->TakeOver(Config, 2));
	TestTrue(TEXT("One replacement"), State->TakeOver(Config, 1));
	TestFalse(TEXT("Duplicate logout"), State->TakeOver(Config, 1));
	TestTrue(TEXT("Keep seat and civilization"), Config.Seats[1].ControllerKind == ERealmControllerKind::AI
		&& Config.Seats[1].CivilizationId == TEXT("EMR") && Config.Seats.Num() == 5);
	TestTrue(TEXT("Retain resources and production"), Balance == Harvest->GetEconomy(1)->GetBalance() &&
		!Production->GetJobs(Station).IsEmpty() && Production->GetJobs(Station)[0].Id == Job);
	TestTrue(TEXT("Retain visibility and orders"), Fog->CanObserve(1, Station) && !Router->GetQueue(Order.UnitIds[0]).IsEmpty());
	auto* AI = NewObject<URealmAIStrategyComponent>(State);
	AI->Configure(Config.Seats[1], FVector(0,11800.,0), Harvest, Production);
	AI->Think(FRealmSeatView::Build(1, *Harvest, *Production), 20);
	TestTrue(TEXT("Takeover follows human sequence"), !Router->GetQueue(Harvest->GetWorkers(1)[1]).IsEmpty());
	Combat->Surrender(3);
	Combat->Surrender(4);
	Combat->ResolveStep(2);
	TestTrue(TEXT("Normal result after takeover"), State->IsFinished() && State->Winner() == 1);
	TestFalse(TEXT("No postgame replacement"), State->TakeOver(Config, 1));
	World->DestroyWorld(false);
	return true;
}

#endif
