#if WITH_DEV_AUTOMATION_TESTS

#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmValley.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmValleyFordTest, "GardenOfRealms.Map.ValleyFord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmValleyFordTest::RunTest(const FString& Parameters)
{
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
	Nav->ConfigureValley();
	Router->Start(2, 26000.);
	auto Spawn = [&](double X, double Y, FName Type)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(FVector(X, Y, 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Type);
		return Unit;
	};
	uint32 Sequence = 0;
	auto Issue = [&](ARealmUnit* Unit, ERealmOrderKind Kind, FVector Point)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence;
		Order.Kind = Kind;
		Order.UnitIds = {Unit->GetEntityId()};
		Order.Destination = Point;
		return Router->Submit(0, Order);
	};
	auto Until = [&](int64 Step)
	{
		while (Nav->SimulationStep() < Step)
		{
			Nav->Step();
		}
	};
	auto* Heavy = Spawn(0., -5000., TEXT("FED_U06"));
	auto* Air = Spawn(0., -5000., TEXT("FED_U09"));
	const FVector Goal(0., 5000., 0.);
	const FVector Water(8400., -2100., 0.);
	TestTrue(TEXT("Reject water order"), Issue(Heavy, ERealmOrderKind::Move, Water) == ERealmOrderResult::InvalidDestination);
	TestTrue(TEXT("Air ignores river"), Issue(Air, ERealmOrderKind::Move, Water) == ERealmOrderResult::Accepted);
	Until(3599);
	TestTrue(TEXT("Closed until step 3600"), !Nav->FordOpen() && Nav->Plan(Heavy->GetEntityId(), Goal, 0).Points.Num() > 1);
	TestTrue(TEXT("Air arrived"), Air->GetActorLocation().Equals(Water, 1.));
	Until(3600);
	TestTrue(TEXT("Heavy can cross directly"), Nav->FordOpen() && Nav->Plan(Heavy->GetEntityId(), Goal, 0).Points.Num() == 1);
	TestTrue(TEXT("No stopping on temporary ground"), Nav->Plan(Heavy->GetEntityId(), FVector(0., -2200., 0.), 0).Points.IsEmpty());
	TestTrue(TEXT("Send heavy across"), Issue(Heavy, ERealmOrderKind::Move, Goal) == ERealmOrderResult::Accepted);
	Until(4050);
	TestTrue(TEXT("Heavy cleared both strips"), Heavy->GetActorLocation().Equals(Goal, 1.));
	Until(4479);
	auto* Inbound = Spawn(-400., -3000., TEXT("FED_U01"));
	auto* Outbound = Spawn(400., 1650., TEXT("FED_U01"));
	auto* Waiting = Spawn(0., -3500., TEXT("FED_U01"));
	for (auto* Unit : {Inbound, Outbound, Waiting})
	{
		TestTrue(TEXT("Order before closure"), Issue(Unit, ERealmOrderKind::Move, FVector(Unit->GetActorLocation().X, 5200., 0.))
			== ERealmOrderResult::Accepted);
	}
	Until(4499);
	TestTrue(TEXT("Two occupied strips, one approach"), RealmValley::InFord(Inbound->GetActorLocation())
		&& RealmValley::InFord(Outbound->GetActorLocation()) && !RealmValley::InFord(Waiting->GetActorLocation()));
	TestTrue(TEXT("Halt in water"), Issue(Inbound, ERealmOrderKind::Stop, FVector::ZeroVector) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Reverse at closure"), Issue(Outbound, ERealmOrderKind::Move, FVector(400., -5000., 0.)) == ERealmOrderResult::Accepted);
	Until(4500);
	TestFalse(TEXT("Entry closed"), Nav->FordOpen());
	bool bLegal = true;
	bool bBridge = false;
	for (int32 I = 0; I < 2100; ++I)
	{
		const double Y = Outbound->GetActorLocation().Y;
		Nav->Step();
		if (Y < 2800. && Y > 1900. && FMath::Abs(Outbound->GetActorLocation().X) <= 800.)
		{
			bLegal &= Outbound->GetActorLocation().Y >= Y;
		}
		const auto Position = Waiting->GetActorLocation();
		bLegal &= !RealmValley::Water(Position);
		bBridge |= FMath::Abs(Position.Y) < 100. && FMath::Abs(FMath::Abs(Position.X) - 16500.) <= 900.;
	}
	TestTrue(TEXT("Waiting group took bridge without entering water"), bLegal && bBridge
		&& Waiting->GetActorLocation().Equals(FVector(0., 5200., 0.), 1.));
	TestTrue(TEXT("Stopped unit evacuated to dry island"), Inbound->GetActorLocation().Equals(FVector(-400., -1350., 0.), 1.));
	TestTrue(TEXT("Reverse order resumed via bridge"), Outbound->GetActorLocation().Equals(FVector(400., -5000., 0.), 1.));
	int32 Pairs = 0;
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		const FString Id = FString::Printf(TEXT("VAL_%d"), Count);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, *FString::Printf(TEXT("/Game/Data/Maps/DA_%s.DA_%s"), *Id, *Id));
		if (!TestNotNull(*Id, Layout))
		{
			continue;
		}
		for (const auto& Start : Layout->Starts)
		{
			for (const auto& End : Layout->Starts)
			{
				if (Start == End)
				{
					continue;
				}
				for (bool bOpen : {false, true})
				{
					const auto Path = RealmValley::Route(Start, End, bOpen);
					bool bValid = !Path.Points.IsEmpty() && Path.Points.Last().Location == End;
					FVector From = Start;
					for (const auto& Target : Path.Points)
					{
						const int32 Samples = FMath::CeilToInt(FVector::Dist2D(From, Target.Location) / 25.);
						for (int32 I = 1; I <= Samples; ++I)
						{
							const auto Point = FMath::Lerp(From, Target.Location, double(I) / Samples);
							bValid &= !RealmValley::Water(Point) || (bOpen && RealmValley::InFord(Point));
						}
						From = Target.Location;
					}
					Pairs += bValid;
				}
			}
		}
	}
	TestEqual(TEXT("Ordered VAL routes, closed and open"), Pairs, 80);
	World->DestroyWorld(false);
	return true;
}

#endif
