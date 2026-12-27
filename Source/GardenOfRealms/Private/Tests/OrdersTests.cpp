#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmOrderRouter.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Units/RealmUnit.h"
#include "Core/RealmCatalogAsset.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOrdersTest, "GardenOfRealms.Orders.RejectReplay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmOrdersTest::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	using K = ERealmOrderKind;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const uint32 Rifle = World->SpawnActor<ARealmUnit>()->Initialize(0, TEXT("FED_U03"));
	auto* ScoutActor = World->SpawnActor<ARealmUnit>();
	const uint32 Scout = ScoutActor->Initialize(0, TEXT("FED_U02"));
	auto* Enemy = World->SpawnActor<ARealmUnit>();
	const uint32 Bow = Enemy->Initialize(1, TEXT("EMR_U03"));
	const uint32 Base = World->SpawnActor<ARealmBuilding>()->Initialize(0, TEXT("FED_B03"));
	FRealmOrder Order;
	Order.Sequence = 17;
	Order.Destination = {1500., 500., 0.};
	Order.UnitIds = {Rifle};
	auto Expect = [&](const TCHAR* Label, uint8 Seat, R Expected)
	{
		TestTrue(Label, Router->Submit(Seat, Order) == Expected);
	};
	Expect(TEXT("No active simulation"), 0, R::Inactive);
	Router->Start(2, 26000.);
	Expect(TEXT("Missing seat"), 2, R::Inactive);
	Expect(TEXT("Move"), 0, R::Accepted);
	Order.bAppend = true;
	Expect(TEXT("Repeated sequence 17"), 0, R::Replay);
	TestEqual(TEXT("AcceptedOnce"), Router->GetQueue(Rifle).Num(), 1);
	Order.Sequence = 16;
	Expect(TEXT("Older sequence"), 0, R::Replay);
	Order.Sequence = 17;
	Order.UnitIds = {Bow};
	Expect(TEXT("AI uses its own counter"), 1, R::Accepted);
	Order.UnitIds = {Rifle, Scout, Bow};
	++Order.Sequence;
	Expect(TEXT("Foreign source"), 0, R::InvalidSource);
	TestTrue(TEXT("Atomic reject"), Router->GetQueue(Scout).IsEmpty());
	Order.UnitIds = {Scout, Rifle, Rifle};
	Order.Destination.Y = 700.;
	++Order.Sequence;
	Expect(TEXT("Append waypoint"), 0, R::Accepted);
	TestEqual(TEXT("Deduplicate"), Router->GetQueue(Rifle).Num(), 2);
	TestEqual(TEXT("Shared destination"), Router->GetQueue(Scout).Num(), 1);
	Order.bAppend = false;
	Order.Kind = K::AttackMove;
	++Order.Sequence;
	Expect(TEXT("Replace"), 0, R::Accepted);
	TestEqual(TEXT("Replaced"), Router->GetQueue(Rifle).Num(), 1);
	Order.Kind = K::Attack;
	Order.TargetEntityId = Bow;
	++Order.Sequence;
	Expect(TEXT("Hidden enemy"), 0, R::InvalidTarget);
	Enemy->SetVisibleTo(0, true);
	Expect(TEXT("Denied order cannot become valid on replay"), 0, R::Replay);
	Order.TargetEntityId = Base;
	++Order.Sequence;
	Expect(TEXT("No friendly fire"), 0, R::InvalidTarget);
	Order.TargetEntityId = Bow;
	++Order.Sequence;
	Expect(TEXT("Visible target"), 0, R::Accepted);
	Order.Kind = K::Interact;
	++Order.Sequence;
	Expect(TEXT("Enemy facility interaction"), 0, R::InvalidTarget);
	Order.TargetEntityId = Base;
	++Order.Sequence;
	Expect(TEXT("Barracks has no interaction"), 0, R::InvalidTarget);
	const uint32 Depot = World->SpawnActor<ARealmBuilding>()->Initialize(0, TEXT("FED_B02"));
	Order.TargetEntityId = Depot;
	++Order.Sequence;
	Expect(TEXT("Only harvesters can unload"), 0, R::InvalidSource);
	TestTrue(TEXT("Prior attack retained"), Router->GetQueue(Scout).Num() == 1
		&& Router->GetQueue(Scout)[0].Kind == K::Attack);
	Order.TargetEntityId = 0;
	Order.Kind = K::Rally;
	Order.UnitIds = {Base};
	++Order.Sequence;
	Expect(TEXT("Rally production"), 0, R::Accepted);
	Order.Kind = K::Move;
	++Order.Sequence;
	Expect(TEXT("Immobile building"), 0, R::InvalidSource);
	Order.UnitIds = {Rifle};
	Order.Destination.X = 26001.;
	++Order.Sequence;
	Expect(TEXT("Outside map"), 0, R::InvalidDestination);
	Order.Destination.X = std::numeric_limits<double>::infinity();
	++Order.Sequence;
	Expect(TEXT("Infinite destination"), 0, R::InvalidDestination);
	Order.Destination = FVector::ZeroVector;
	Order.Kind = static_cast<K>(255);
	++Order.Sequence;
	Expect(TEXT("Unrecognized"), 0, R::InvalidKind);
	Order.Kind = K::Guard;
	++Order.Sequence;
	Expect(TEXT("Guard"), 0, R::Accepted);
	ScoutActor->Destroy();
	Order.UnitIds = {Rifle, Scout};
	Order.Kind = K::Stop;
	++Order.Sequence;
	Expect(TEXT("Stale actor"), 0, R::InvalidSource);
	TestTrue(TEXT("Dead queue inaccessible"), Router->GetQueue(Scout).IsEmpty());
	TestEqual(TEXT("Earlier queue unchanged"), Router->GetQueue(Rifle).Num(), 1);
	Order.UnitIds = {Rifle};
	Order.bAppend = true;
	++Order.Sequence;
	Expect(TEXT("Stop"), 0, R::Accepted);
	TestTrue(TEXT("Stop clears immediately"), Router->GetQueue(Rifle).IsEmpty());
	TestEqual(TEXT("AI queue unchanged"), Router->GetQueue(Bow).Num(), 1);
	Order.UnitIds = {Rifle};
	Order.Destination = {0., 0., 999999.};
	Order.Kind = K::Move;
	++Order.Sequence;
	Expect(TEXT("Reject arbitrary elevation"), 0, R::InvalidDestination);
	Order.Destination = FVector::ZeroVector;
	Order.RoadLayer = 2;
	++Order.Sequence;
	Expect(TEXT("Unknown layer"), 0, R::InvalidDestination);
	Order.RoadLayer = 0;
	Order.Kind = K::Guard;
	Order.UnitIds.Reset();
	++Order.Sequence;
	Expect(TEXT("Empty group"), 0, R::InvalidSource);
	TestTrue(TEXT("Invalid commands leave queue empty"), Router->GetQueue(Rifle).IsEmpty());
	TArray<FString> Errors;
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(URealmCatalogAsset::LoadValidated(Errors), false);
	Order.UnitIds = {Rifle};
	Order.Kind = K::Interact;
	Order.TargetEntityId = Base;
	++Order.Sequence;
	Expect(TEXT("No unhandled interaction"), 0, R::InvalidTarget);
	Order.TargetEntityId = 0;
	Order.Kind = K::Move;
	Order.Destination = FVector(300,0,0);
	++Order.Sequence;
	Expect(TEXT("Shift move"), 0, R::Accepted);
	for (int32 I = 0; I < 20; ++I)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Shift move finishes"), Router->GetQueue(Rifle).IsEmpty()
		&& World->GetSubsystem<URealmEntityRegistry>()->Find(Rifle)->GetActorLocation().Equals(Order.Destination));
	World->DestroyWorld(false);
	return true;
}

#endif
