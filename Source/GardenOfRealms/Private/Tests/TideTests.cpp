#if WITH_DEV_AUTOMATION_TESTS

#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTideExitTest, "GardenOfRealms.Tide.ExitAfterClose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTideExitTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Tide = World->GetSubsystem<URealmTideSubsystem>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Nav->Configure(Catalog, false);
	Nav->ConfigureBay(2);
	Router->Start(2, 26000.);
	auto Check = [&](int64 Step, bool bWarn, bool bOpen, int32 Left)
	{
		const auto State = Tide->Evaluate(Step);
		TestTrue(*FString::Printf(TEXT("Tide at step %lld"), Step),
			State.bWarning == bWarn && State.bOpen == bOpen && State.StepsLeft == Left);
	};
	Check(149 * 20, false, false, 20);
	Check(150 * 20, true, false, 600);
	Check(179 * 20, true, false, 20);
	Check(3599, true, false, 1);
	Check(180 * 20, false, true, 900);
	Check(224 * 20, false, true, 20);
	Check(4499, false, true, 1);
	Check(225 * 20, false, false, 2100);
	Check(360 * 20, false, true, 900);
	TestTrue(TEXT("Alternate cycles"), Tide->Evaluate(3600).Cycle == 1 && Tide->Evaluate(7200).Cycle == 2);

	uint32 Sequence = 0;
	auto Move = [&](ARealmUnit* Unit, double Y)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Move;
		Order.Sequence = ++Sequence;
		Order.UnitIds = {Unit->GetEntityId()};
		Order.RoadLayer = 1;
		Order.Destination = FVector(0,Y,0);
		TestTrue(TEXT("Move accepted"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
	};
	auto Spawn = [&](double Y, FName Type)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(FVector(-920,Y,0), FRotator::ZeroRotator);
		Unit->Initialize(0, Type);
		return Unit;
	};
	for (int32 I = 0; I < 3600; ++I)
	{
		Nav->Step();
	}
	TestTrue(TEXT("First opening before movement"), Nav->Bay()->IsOldRoadOpen());

	auto* Positive = Spawn(-3300, TEXT("FED_U01"));
	auto* Negative = Spawn(3300, TEXT("FED_U01"));
	auto* Heavy = Spawn(-4500, TEXT("FED_U06"));
	TestTrue(TEXT("Light only"), Tide->CanEnter(Positive->GetEntityId(), URealmTideSubsystem::BayOldRoad)
		&& !Tide->CanEnter(Heavy->GetEntityId(), URealmTideSubsystem::BayOldRoad));
	Move(Positive, -350);
	Move(Negative, 350);
	for (int32 I = 3601; I < 4499; ++I)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Two units stationed below"), Nav->GetLayer(Positive->GetEntityId()) == 1
		&& Nav->GetLayer(Negative->GetEntityId()) == 1);
	auto* Outside = Spawn(-3100, TEXT("FED_U01"));
	Move(Outside, 4200);
	Nav->Step();
	TestTrue(TEXT("Last open step"), Nav->Bay()->IsOldRoadOpen());
	Nav->Step();
	TestFalse(TEXT("Closed on step 4500"), Nav->Bay()->IsOldRoadOpen());
	Move(Negative, 4200);
	bool bCleared = false;
	bool bReturnedViaDeck = false;
	bool bNewEntry = false;
	bool bRerouted = false;
	bool bForward = true;
	for (int32 I = 0; I < 550; ++I)
	{
		const double Before = Negative->GetActorLocation().Y;
		Nav->Step();
		const FVector Position = Negative->GetActorLocation();
		if (!bCleared)
		{
			bForward &= Position.Y < Before && FMath::IsNearlyZero(Position.Z);
			bCleared = Position.Y <= -3150.;
		}
		else
		{
			bReturnedViaDeck |= Position.Z > 790.;
		}
		bNewEntry |= Nav->GetLayer(Outside->GetEntityId()) == 1;
		bRerouted |= Outside->GetActorLocation().Z > 790.;
	}
	const bool bMayExit = Positive->GetActorLocation().Y >= 3150. && bCleared;
	TestTrue(TEXT("Queued reversal uses the deck after leaving"), bReturnedViaDeck && Negative->GetActorLocation().Y >= 4199.);
	TestTrue(TEXT("Outside switches to deck"), bRerouted && !bNewEntry && Outside->GetActorLocation().Y >= 4199.);
	TestTrue(TEXT("Stationary units exit in original directions"), bMayExit && bForward);
	World->DestroyWorld(false);
	return true;
}
#endif
