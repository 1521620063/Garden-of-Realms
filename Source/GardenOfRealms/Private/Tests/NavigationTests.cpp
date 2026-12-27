#if WITH_DEV_AUTOMATION_TESTS

#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBridgeTest, "GardenOfRealms.Navigation.CrossLayeredBridge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBridgeTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Catalog))
	{
		return false;
	}
	for (int32 Size : {20, 60, 120})
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		Nav->Configure(Catalog, true);
		Router->Start(2, 26000.);
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.Destination = {0, 6500, 0};
		Order.RoadLayer = 1;
		for (int32 I = 0; I < Size; ++I)
		{
			const FVector Start((I % 10 - 4.5) * 380., -5500 - (I / 10) * 380., 0.);
			auto* Unit = World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
			Order.UnitIds.Add(Unit->Initialize(0, I % 2 == 0 ? TEXT("FED_U03") : TEXT("FED_U06")));
		}
		const uint32 Small = Order.UnitIds[0], Heavy = Order.UnitIds[1];
		const FRealmPath Low = Nav->Plan(Small, Order.Destination, 1);
		const FRealmPath High = Nav->Plan(Heavy, Order.Destination, 1);
		TestTrue(TEXT("Narrow underpass"), Low.Points.Num() > 2 && !Low.bUsedAlternate);
		TestTrue(TEXT("Heavy diverted to deck"), High.bUsedAlternate && High.Points.Num() > 2);
		const uint32 Air = World->SpawnActor<ARealmUnit>(FVector(0,-6000,1000), FRotator::ZeroRotator)
			->Initialize(0, TEXT("FED_U10"));
		const FRealmPath Flight = Nav->Plan(Air, Order.Destination, 1);
		TestTrue(TEXT("Independent air path"), Flight.bAir && Flight.Points.Num() == 1 && Flight.Points[0].Layer == 0);
		TestTrue(TEXT("Submit"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		double Closest = BIG_NUMBER;
		bool bWrongLayer = false;
		TSet<uint32> Crossed;
		int32 Arrived = 0;
		int32 Steps = 0;
		for (; Steps < 4800 && Arrived < Size; ++Steps)
		{
			Nav->Step();
			Arrived = 0;
			TArray<FVector> Inside;
			for (int32 I = 0; I < Size; ++I)
			{
				const uint32 Id = Order.UnitIds[I];
				const FVector Point = Registry->Find(Id)->GetActorLocation();
				if (FMath::Abs(Point.Y) < 1200.)
				{
					Crossed.Add(Id);
					const bool bLower = I % 2 == 0;
					bWrongLayer |= Nav->GetLayer(Id) != (bLower ? 1 : 0) || FMath::Abs(Point.Z - (bLower ? 0. : 800.)) > 1.;
					for (FVector Prior : Inside)
					{
						Closest = FMath::Min(Closest, FVector::Dist(Prior, Point));
					}
					Inside.Add(Point);
				}
				Arrived += Point.Y > 3500. && Router->GetQueue(Id).IsEmpty();
			}
		}
		AddInfo(FString::Printf(TEXT("Mixed %d, crossed %d, arrived %d, steps %d"), Size, Crossed.Num(), Arrived, Steps));
		TestEqual(TEXT("Arrived"), Arrived, Size);
		TestEqual(TEXT("All crossed"), Crossed.Num(), Size);
		TestFalse(TEXT("No layer jump"), bWrongLayer);
		AddInfo(FString::Printf(TEXT("Minimum clearance %.2f cm"), Closest));
		TestTrue(TEXT("No overlap in narrow passage"), Closest >= 210.);
		for (int32 I = 0; I < Size; ++I)
		{
			const FVector A = Registry->Find(Order.UnitIds[I])->GetActorLocation();
			for (int32 J = 0; J < I; ++J)
			{
				const FVector B = Registry->Find(Order.UnitIds[J])->GetActorLocation();
				if (FVector::Dist(A, B) < 300.)
				{
					AddError(TEXT("Overlapping formation slots"));
					break;
				}
			}
		}
		if (Size == 20 && Arrived == Size)
		{
			Order.UnitIds = {Small};
			Order.Destination = {0,-6000,0};
			++Order.Sequence;
			Router->Submit(0, Order);
			for (int32 I = 0; I < 600 && FMath::Abs(Registry->Find(Small)->GetActorLocation().Y) > 500.; ++I)
			{
				Nav->Step();
			}
			TestEqual(TEXT("Reverse on lower road"), Nav->GetLayer(Small), uint8(1));
			Order.Destination = {0,6000,0};
			Order.RoadLayer = 0;
			for (int32 I = 0; I < 3; ++I)
			{
				++Order.Sequence;
				Router->Submit(0, Order);
				Nav->Step();
				TestEqual(TEXT("Reorder does not teleport"), Nav->GetLayer(Small), uint8(1));
			}
			for (int32 I = 0; I < 600 && !Router->GetQueue(Small).IsEmpty(); ++I)
			{
				Nav->Step();
			}
			TestTrue(TEXT("Reverse arrives"), Registry->Find(Small)->GetActorLocation().Equals(Order.Destination, 1.));
		}
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpposingTraffic, "GardenOfRealms.Navigation.OpposingTraffic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpposingTraffic::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Data))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	Nav->Configure(Data, true);
	TArray<ARealmUnit*> Troops;
	for (int32 Side : {-1, 1})
	{
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.RoadLayer = 1;
		Order.Destination = {0., -Side * 6000., 0.};
		const uint8 Seat = Side == 1 ? 1 : 0;
		for (int32 I = 0; I < 10; ++I)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(FVector(350. * (I - 5), Side * 6000., 0.), FRotator::ZeroRotator);
			Troops.Add(Unit);
			Order.UnitIds.Add(Unit->Initialize(Seat, I % 2 ? TEXT("FED_U02") : TEXT("FED_U03")));
		}
		TestTrue(TEXT("Two simultaneous groups"), Router->Submit(Seat, Order) == ERealmOrderResult::Accepted);
	}
	double Closest = BIG_NUMBER;
	for (int32 Step = 0; Step < 2000 && !Router->ActiveIds().IsEmpty(); ++Step)
	{
		Nav->Step();
		TArray<FVector> Crossing;
		for (const auto* Unit : Troops)
		{
			const FVector Point = Unit->GetActorLocation();
			if (FMath::Abs(Point.Y) < 2600.)
			{
				for (const FVector& Prior : Crossing)
				{
					Closest = FMath::Min(Closest, FVector::Dist(Prior, Point));
				}
				Crossing.Add(Point);
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Opposing min %.2f cm"), Closest));
	TestTrue(TEXT("Two-way clearance"), Closest >= 210. && Closest < BIG_NUMBER);
	for (const auto* Unit : Troops)
	{
		TestTrue(TEXT("Opposite shore"), Unit->GetActorLocation().Y * (Unit->GetOwnerSeat() ? -1 : 1) > 5000.);
	}
	auto* Plane = World->SpawnActor<ARealmUnit>(FVector(0., -6000., 1400.), FRotator::ZeroRotator);
	FRealmOrder Flight;
	Flight.UnitIds = {Plane->Initialize(0, TEXT("FED_U10"))};
	Flight.Sequence = 2;
	Flight.Destination = {1500., 0., 0.};
	Router->Submit(0, Flight);
	for (int32 I = 0; I < 200; ++I)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Air may hover above water"), Plane->GetActorLocation().Equals(FVector(1500., 0., 1400.), 1.));
	auto* Leader = Troops[0];
	FRealmOrder Next;
	Next.Sequence = 3;
	Next.UnitIds = {Leader->GetEntityId()};
	Next.Destination = {1500, 8000, 0};
	Router->Submit(0, Next);
	Next.bAppend = true;
	Next.Sequence++;
	Next.Destination = {2500, 8000, 0};
	Router->Submit(0, Next);
	const FVector Before = Leader->GetActorLocation();
	Nav->Step();
	TestTrue(TEXT("Catalog speed per step"), FMath::IsNearlyEqual(FVector::Dist(Before, Leader->GetActorLocation()), 23., .01));
	for (int32 Step = 0; Step < 400; ++Step)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Shift arrives"), Leader->GetActorLocation().Equals(Next.Destination, 1.));
	Next.bAppend = false;
	Next.Sequence++;
	Next.Destination = {300, -4000, 0};
	Router->Submit(0, Next);
	Nav->Step();
	const FVector Stop = Leader->GetActorLocation();
	for (ERealmOrderKind Kind : {ERealmOrderKind::Stop, ERealmOrderKind::Guard})
	{
		Next.Sequence++;
		Next.Kind = Kind;
		Router->Submit(0, Next);
		Nav->Step();
		TestTrue(TEXT("Stationary"), Leader->GetActorLocation().Equals(Stop));
	}
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayFormationTest, "GardenOfRealms.Navigation.BayFormation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayFormationTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Catalog))
	{
		return false;
	}
	for (int32 Count : {16, 20})
	{
		for (uint8 Layer : {0, 1})
		{
			auto* World = UWorld::CreateWorld(EWorldType::Game, false);
			auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
			auto* Router = World->GetSubsystem<URealmOrderRouter>();
			const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
			Nav->Configure(Catalog, false);
			Nav->ConfigureBay(false);
			Nav->Bay()->SetOldRoad(true);
			Router->Start(2, 26000.);
			FRealmOrder Order;
			Order.Sequence = 1;
			Order.Destination = FVector(Count == 16 ? 200. : 0., 0, 0);
			Order.RoadLayer = Layer;
			for (int32 I = 0; I < Count; ++I)
			{
				auto* Unit = World->SpawnActor<ARealmUnit>(FVector(0, -3500. - I * 360., 0), FRotator::ZeroRotator);
				Order.UnitIds.Add(Unit->Initialize(0, TEXT("FED_U03")));
			}
			TestTrue(TEXT("Bridge order"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			for (int32 Step = 0; Step < 1200 && !Router->ActiveIds().IsEmpty(); ++Step)
			{
				Nav->Step();
			}
			TestTrue(TEXT("Arrived"), Router->ActiveIds().IsEmpty());
			double Nearest = BIG_NUMBER;
			TArray<FVector> Positions;
			for (uint32 Id : Order.UnitIds)
			{
				const FVector P = Registry->Find(Id)->GetActorLocation();
				const auto Hit = Nav->Bay()->TraceLayer(FRay(P + FVector(0,0,5000), -FVector::UpVector), Layer);
				TestTrue(TEXT("On chosen road"), Hit.bHit && Hit.Layer == Layer && Hit.Position.Equals(P, .01)
					&& FMath::Abs(P.Y) < FRealmRoadGraph::Bank);
				for (const FVector& Prior : Positions)
				{
					Nearest = FMath::Min(Nearest, FVector::Dist2D(Prior, P));
				}
				Positions.Add(P);
			}
			AddInfo(FString::Printf(TEXT("Bay %d layer %d nearest %.1f cm"), Count, Layer, Nearest));
			TestTrue(TEXT("No stacked road destinations"), Nearest >= 210.);
			World->DestroyWorld(false);
		}
	}
	return true;
}

#endif
