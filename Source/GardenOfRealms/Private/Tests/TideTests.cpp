#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmPlacement.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Network/RealmSeatView.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Sound/SoundWave.h"
#include "UI/RealmTideWarning.h"
#include "Units/RealmUnit.h"

namespace
{
TAutoConsoleVariable<int32> ConvoySample(TEXT("Realm.TestConvoySample"), -1, TEXT("Count verified convoy positions on the local peer"));

void TideConvoyPIE(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmConvoyPIE")))
	{
		return;
	}
	ConvoySample.AsVariable()->Set(-1, ECVF_SetByCode);
	const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Player || !Player->IsLocalController())
	{
		return;
	}
	// Direct test spawns bypass the production callback that dresses the host vehicle.
	auto SpawnHarvester = [World](uint8 Owner, FVector Location)
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const FName Type = Owner ? TEXT("EMR_U01") : TEXT("FED_U01");
		auto* Vehicle = World->SpawnActor<ARealmUnit>(Location, FRotator::ZeroRotator);
		Vehicle->Initialize(Owner, Type);
		Vehicle->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Vehicle, Data);
		return Vehicle;
	};
	if (Args[0] == TEXT("Start") && World->GetNetMode() == NM_ListenServer)
	{
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		for (uint8 Owner : {0, 1})
		{
			const int32 Direction = Owner == 0 ? -1 : 1;
			for (int32 I = 0; I < 6; ++I)
			{
				const FVector Start(-920. + Direction * 170., -Direction * (3200. + I * 400.), 0.);
				auto* Car = SpawnHarvester(Owner, Start);
				FRealmOrder Order;
				Order.Kind = ERealmOrderKind::Move;
				Order.Sequence = Router->LastConsumed(Owner) + 1;
				Order.UnitIds = {Car->GetEntityId()};
				Order.RoadLayer = 1;
				const double Y = Direction * (1050. - 420. * I);
				const double X = -920. * FMath::Clamp((FMath::Abs(Y) - 500.) / 900., 0., 1.);
				Order.Destination = FVector(X + Direction * 170., Y, 0.);
				if (Router->Submit(Owner, Order) != ERealmOrderResult::Accepted)
				{
					return;
				}
			}
		}
		ConvoySample.AsVariable()->Set(12, ECVF_SetByCode);
		return;
	}
	const bool bBlocked = FParse::Param(FCommandLine::Get(), TEXT("RealmBlockedExitPIE"));
	const bool bAfterLanding = FParse::Param(FCommandLine::Get(), TEXT("RealmAfterLandingPIE"));
	const double FirstStop = bAfterLanding ? 4590. : 3150.;
	if (bBlocked && Args[0] == TEXT("Park") && World->GetNetMode() == NM_ListenServer)
	{
		for (int32 Side : {-1, 1})
		{
			for (int32 I = 0; I < 2; ++I)
			{
				const FVector Location(-920. + Side * 210., Side * (FirstStop + I * 360.), 0.);
				const uint8 Owner = Side < 0 ? 0 : 1;
				if (bAfterLanding)
				{
					auto* Router = World->GetSubsystem<URealmOrderRouter>();
					auto* Vehicle = SpawnHarvester(Owner, Location + FVector(900., 0., 0.));
					FRealmOrder Order;
					Order.Kind = ERealmOrderKind::Move;
					Order.Sequence = Router->LastConsumed(Owner) + 1;
					Order.UnitIds = {Vehicle->GetEntityId()};
					Order.Destination = Location;
					if (Router->Submit(Owner, Order) != ERealmOrderResult::Accepted)
					{
						return;
					}
				}
				else
				{
					SpawnHarvester(Owner, Location);
				}
			}
		}
		ConvoySample.AsVariable()->Set(4, ECVF_SetByCode);
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const int32 Direction = Seat == 0 ? -1 : 1;
	int32 ParkedCount = 0;
	const FName Type = Seat ? TEXT("EMR_U01") : TEXT("FED_U01");
	TArray<FVector> Positions;
	for (const auto& Item : Player->BattleView().Entities)
	{
		const double Along = Item.Location.Y * Direction;
		if (Args[0] == TEXT("Landed"))
		{
			if (Item.Owner == Seat && Item.Definition == Type && !Item.bRemembered && Item.Layer == 0
				&& Along > FRealmRoadGraph::Bank && Along < 4100. && FMath::Abs(Item.Location.X + 920.) < 330.)
			{
				Positions.Add(Item.Location);
			}
			continue;
		}
		const bool bBelow = Item.Layer == 1 && FMath::Abs(Along) < 1400.;
		const bool bClear = Item.Layer == 0 && Along >= 3150. && Along < 5200.
			&& FMath::Abs(Item.Location.X + 920.) < (bBlocked ? 1800. : 330.);
		if (Item.Owner == Seat && Item.Definition == Type && !Item.bRemembered
			&& (Args[0] == TEXT("Below") ? bBelow : bClear))
		{
			for (const FVector& Prior : Positions)
			{
				if (FVector::Dist2D(Prior, Item.Location) < 269.9)
				{
					return;
				}
			}
			if (bBlocked && bClear && FMath::IsNearlyEqual(Item.Location.X, -920. + Direction * 210., 1.)
				&& (FMath::IsNearlyEqual(Along, FirstStop, 1.) || FMath::IsNearlyEqual(Along, FirstStop + 360., 1.)))
			{
				++ParkedCount;
			}
			Positions.Add(Item.Location);
		}
	}
	if (bBlocked && Args[0] == TEXT("Clear") && ParkedCount != 2)
	{
		return;
	}
	ConvoySample.AsVariable()->Set(Positions.Num() - ParkedCount, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs ConvoyProbe(TEXT("Realm.TestConvoy"), TEXT("PIE evacuation at both Bay exits"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TideConvoyPIE));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTideGatesTest, "GardenOfRealms.Tide.AlternatingGates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTideGatesTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	const auto* Clock = World->GetSubsystem<URealmTideSubsystem>();
	using Passage = ERealmTidePassage;
	using Signal = ERealmTideSignal;
	auto Check = [&](int64 Step, Signal Always, Signal Odd, Signal Even)
	{
		const auto State = Clock->Evaluate(Step);
		const auto First = State.SignalFor(Passage::SunFirstPair);
		const auto Second = State.SignalFor(Passage::SunSecondPair);
		const auto Forward = State.SignalFor(Passage::StationForward);
		const auto Reverse = State.SignalFor(Passage::StationReverse);
		TestTrue(*FString::Printf(TEXT("Gate signals at step %lld"), Step),
			State.SignalFor(Passage::BayOldRoad) == Always && State.SignalFor(Passage::ValleyFord) == Always
			&& State.SignalFor(Passage::SeaShoals) == Always && First == Odd && Second == Even
			&& Forward == Odd && Reverse == Even);
		TestTrue(TEXT("Only advertised openings permit entry"),
			State.AllowsEntry(Passage::SunFirstPair) == (Odd == Signal::Open)
			&& State.AllowsEntry(Passage::SunSecondPair) == (Even == Signal::Open)
			&& State.AllowsEntry(Passage::StationForward) == (Odd == Signal::Open)
			&& State.AllowsEntry(Passage::StationReverse) == (Even == Signal::Open));
	};
	Check(2999, Signal::Closed, Signal::Closed, Signal::Closed);
	Check(3000, Signal::Warning, Signal::Warning, Signal::Closed);
	Check(3599, Signal::Warning, Signal::Warning, Signal::Closed);
	Check(3600, Signal::Open, Signal::Open, Signal::Closed);
	Check(4499, Signal::Open, Signal::Open, Signal::Closed);
	Check(4500, Signal::Closed, Signal::Closed, Signal::Closed);
	Check(6600, Signal::Warning, Signal::Closed, Signal::Warning);
	Check(7199, Signal::Warning, Signal::Closed, Signal::Warning);
	Check(7200, Signal::Open, Signal::Closed, Signal::Open);
	Check(8099, Signal::Open, Signal::Closed, Signal::Open);
	Check(8100, Signal::Closed, Signal::Closed, Signal::Closed);
	Check(10800, Signal::Open, Signal::Open, Signal::Closed);
	TestFalse(TEXT("Unknown route stays closed"), Clock->Evaluate(3600).AllowsEntry(Passage::Invalid));

	// Count actual entry opportunities on both sides of a full two-cycle window.
	int32 ForwardSteps = 0;
	int32 ReverseSteps = 0;
	int32 Conflicts = 0;
	for (int64 Step = 0; Step < 10800; ++Step)
	{
		const auto State = Clock->Evaluate(Step);
		const bool bForward = State.AllowsEntry(Passage::StationForward);
		const bool bReverse = State.AllowsEntry(Passage::StationReverse);
		ForwardSteps += bForward;
		ReverseSteps += bReverse;
		Conflicts += bForward && bReverse;
	}
	TestEqual(TEXT("First crossing window"), ForwardSteps, 900);
	TestEqual(TEXT("Second crossing window"), ReverseSteps, 900);
	TestEqual(TEXT("Never allow head-on entry"), Conflicts, 0);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTideWarningTest, "GardenOfRealms.Tide.StationWarning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTideWarningTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Tide = World->GetSubsystem<URealmTideSubsystem>();
	auto Ring = [Tide](int64 Step, bool bOpen = false)
	{
		return Tide->ConsumeStationBell(Tide->Evaluate(Step), bOpen);
	};
	TestFalse(TEXT("Quiet before the warning"), Ring(2999));
	TestTrue(TEXT("Ring at 150 seconds"), Ring(3000));
	TestFalse(TEXT("No echo on a repeated snapshot"), Ring(3000));
	TestFalse(TEXT("No echo on the last warning step"), Ring(3599));
	TestFalse(TEXT("No alarm for an open gate"), Ring(3600, true));
	TestFalse(TEXT("Manual opening suppresses warning"), Ring(6600, true));
	TestTrue(TEXT("Catch a skipped boundary on the next snapshot"), Ring(6603));
	TestFalse(TEXT("Discard an older warning"), Ring(3001));
	World->DestroyWorld(false);

	const auto* Panel = LoadClass<URealmTideWarning>(nullptr, TEXT("/Game/UI/WBP_TideWarning.WBP_TideWarning_C"));
	const auto* Bell = LoadObject<USoundWave>(nullptr, TEXT("/Game/Audio/S_BayStationBell.S_BayStationBell"));
	if (TestNotNull(TEXT("Station bell"), Bell) && TestNotNull(TEXT("Tide warning widget"), Panel))
	{
		TestTrue(TEXT("Widget references the station cue"), Panel->GetDefaultObject<URealmTideWarning>()->StationBell == Bell);
		TestTrue(TEXT("Short non-looping warning"), Bell->Duration > 2.f && Bell->Duration < 5.f && !Bell->bLooping);
	}
	return true;
}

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

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FRealmTideConvoyTest, "GardenOfRealms.Tide.ConvoyClearance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FRealmTideConvoyTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutParameters) const
{
	OutNames = {TEXT("Harvesters"), TEXT("MixedBlocked"), TEXT("LateArrivals"), TEXT("NineLanes"),
		TEXT("AfterLanding"), TEXT("GateStop"), TEXT("LateMerge")};
	OutParameters = OutNames;
}

bool FRealmTideConvoyTest::RunTest(const FString& Parameters)
{
	const bool bMixed = Parameters != TEXT("Harvesters");
	const bool bLate = Parameters == TEXT("LateArrivals");
	const bool bWall = Parameters == TEXT("NineLanes");
	const bool bMerge = Parameters == TEXT("LateMerge");
	const bool bAfterLanding = bMerge || Parameters == TEXT("AfterLanding");
	const bool bGate = Parameters == TEXT("GateStop");
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Nav->Configure(Catalog, false);
	Nav->ConfigureBay(2);
	Router->Start(2, 26000.);
	for (int32 Step = 0; Step < 3600; ++Step)
	{
		Nav->Step();
	}
	// Both directions occupy the same physical road. Leave one car length between stops.
	TArray<ARealmUnit*> Cars;
	constexpr int32 PerSide = 6;
	for (int32 Direction : {-1, 1})
	{
		for (int32 Index = 0; Index < PerSide; ++Index)
		{
			const FVector Start(-920. + Direction * 170., -Direction * (3200. + Index * 400.), 0.);
			auto* Car = World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
			const FName Type = bMixed && !bMerge && Index % 2 ? TEXT("FED_U02") : TEXT("FED_U01");
			Car->Initialize(0, Type);
			Cars.Add(Car);
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Move;
			Order.Sequence = Cars.Num();
			Order.UnitIds = {Car->GetEntityId()};
			Order.RoadLayer = 1;
			const double Y = Direction * (1050. - 420. * Index);
			const double X = -920. * FMath::Clamp((FMath::Abs(Y) - 500.) / 900., 0., 1.);
			Order.Destination = FVector(X + Direction * 170., Y, 0.);
			TestTrue(TEXT("Convoy move"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		}
	}
	for (int32 Step = 3601; Step < 4500; ++Step)
	{
		Nav->Step();
	}
	for (auto* Car : Cars)
	{
		TestTrue(TEXT("Stationed below before closure"), Nav->GetLayer(Car->GetEntityId()) == 1
			&& Router->GetQueue(Car->GetEntityId()).IsEmpty());
	}
	TArray<ARealmUnit*> Parked;
	TArray<FVector> Stops;
	if (bMixed)
	{
		for (int32 Side : {-1, 1})
		{
			const int32 Count = bWall ? 9 : bGate ? 1 : 2;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const double Lane = bWall ? (Index - 4) * 360. : 0.;
				const double First = bAfterLanding ? 4590. : bGate ? FRealmRoadGraph::Bank : 3150.;
				const FVector Stop(-920. + Side * 210. + Lane, Side * (First + (bWall ? 0. : 360. * Index)), 0.);
				const FVector Origin = (bLate || bAfterLanding || bGate) ? Stop + FVector(900., 0., 0.) : Stop;
				auto* Blocker = World->SpawnActor<ARealmUnit>(Origin, FRotator::ZeroRotator);
				Blocker->Initialize(1, TEXT("EMR_U01"));
				Parked.Add(Blocker);
				Stops.Add(Stop);
			}
		}
	}
	double MinObstacleGap = BIG_NUMBER;
	double MinGap = BIG_NUMBER;
	double FinalGap = BIG_NUMBER;
	bool bForward = true;
	bool bGround = true;
	bool bOrdered = false;
	for (int32 Step = 0; Step < 600; ++Step)
	{
		const int32 Leader = bMerge ? 2 : 0;
		const bool bLanded = -Cars[Leader]->GetActorLocation().Y > FRealmRoadGraph::Bank
			&& Cars[PerSide + Leader]->GetActorLocation().Y > FRealmRoadGraph::Bank;
		if (!bOrdered && (((bLate || bGate) && Step == 1) || (bAfterLanding && bLanded)))
		{
			bOrdered = true;
			AddInfo(FString::Printf(TEXT("Park issued step=%d lead=%.1f"), Step, -Cars[0]->GetActorLocation().Y));
			for (int32 I = 0; I < Parked.Num(); ++I)
			{
				FRealmOrder Move;
				Move.Kind = ERealmOrderKind::Move;
				Move.Sequence = I + 1;
				Move.UnitIds = {Parked[I]->GetEntityId()};
				Move.Destination = Stops[I];
				TestTrue(TEXT("Late arrival ordered"), Router->Submit(1, Move) == ERealmOrderResult::Accepted);
			}
		}
		TArray<FVector> Previous;
		for (auto* Car : Cars)
		{
			Previous.Add(Car->GetActorLocation());
		}
		Nav->Step();
		FinalGap = BIG_NUMBER;
		for (int32 I = 0; I < Cars.Num(); ++I)
		{
			const auto Point = Cars[I]->GetActorLocation();
			const int32 Direction = I < PerSide ? -1 : 1;
			bForward &= (Point.Y - Previous[I].Y) * Direction >= -.01;
			bGround &= FMath::IsNearlyZero(Point.Z);
			for (const auto* Obstacle : Parked)
			{
				MinObstacleGap = FMath::Min(MinObstacleGap, FVector::Dist2D(Obstacle->GetActorLocation(), Point));
			}
			for (int32 J = 0; J < I; ++J)
			{
				FinalGap = FMath::Min(FinalGap, FVector::Dist2D(Point, Cars[J]->GetActorLocation()));
			}
		}
		MinGap = FMath::Min(MinGap, FinalGap);
	}
	if (bAfterLanding || bGate || bLate)
	{
		TestTrue(TEXT("Arrival orders issued"), bOrdered);
	}
	int32 Clear = 0;
	for (int32 I = 0; I < Cars.Num(); ++I)
	{
		const double Along = Cars[I]->GetActorLocation().Y * (I < PerSide ? -1 : 1);
		const double Landing = FRealmRoadGraph::Bank + 350. + (PerSide - 1 - I % PerSide) * 360.;
		Clear += Along >= FRealmRoadGraph::Bank + 350. && Nav->GetLayer(Cars[I]->GetEntityId()) == 0;
		if (bMerge)
		{
			TestTrue(TEXT("Every harvester reaches its assigned row"), FMath::IsNearlyEqual(Along, Landing, .01));
		}
	}
	AddInfo(FString::Printf(TEXT("Tide convoy clear=%d/%d closest=%.1f cm final=%.1f cm"), Clear, Cars.Num(), MinGap, FinalGap));
	TestTrue(TEXT("All cars clear the gates without turning or climbing"), Clear == Cars.Num() && bForward && bGround);
	TestTrue(TEXT("Cars stay separated throughout evacuation"), MinGap >= 269.9);
	TestTrue(TEXT("Each car has a separate landing"), FinalGap >= 269.9);
	if (bMixed)
	{
		AddInfo(FString::Printf(TEXT("Tide parked clearance %.1f cm"), MinObstacleGap));
		TestTrue(TEXT("No crossing through parked units"), MinObstacleGap >= 269.9);
		for (int32 I = 0; I < Parked.Num(); ++I)
		{
			const FVector Actual = Parked[I]->GetActorLocation();
			if (bGate)
			{
				TestTrue(TEXT("Gate stop redirects to nearby dry ground"), FMath::Abs(Actual.Y) >= FRealmRoadGraph::Bank + 270.
					&& FVector::Dist2D(Actual, Stops[I]) <= 500. && Router->GetQueue(Parked[I]->GetEntityId()).IsEmpty());
			}
			else
			{
				TestTrue(TEXT("Obstacle at intended stop"), Actual.Equals(Stops[I], .01));
			}
		}
	}
	World->DestroyWorld(false);
	return true;
}
#endif
