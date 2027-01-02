#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AI/RealmTacticsPlanner.h"
#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmRoadGraph.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenRetreatSlotsTest, "GardenOfRealms.AI.OpenRetreatSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenRetreatSlotsTest::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("FED"), 0, 2177);
	FRealmLayoutData Layout;
	if (!TestNotNull(TEXT("Catalog"), Data) || !TestNotNull(TEXT("OPEN duel"), URealmLayout::LoadForMatch(Config, Layout)))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	const auto* Core = Catalog.FindBuilding(TEXT("FED_B01"));
	const auto* Tower = Catalog.FindBuilding(TEXT("FED_B05"));
	if (!TestTrue(TEXT("Core and watchtower"), Core && Tower))
	{
		return false;
	}
	FRealmRoadGraph Graph;
	Graph.ConfigureLayout(Layout);
	TArray<FVector> FirstSpawn;
	for (int32 Spawn : {0, 1})
	{
		const FVector Home = Layout.Starts[Spawn];
		const FVector Exit = FRealmPlacement::ExitPoint(*Core, Home, false, &Graph);
		const FVector Preferred = Home + FVector(900. * Layout.MineSide(Spawn), Home.Y > 0. ? -600. : 600., 0.);
		const TArray<FVector> Sites{Layout.Starts[1 - Spawn]};
		FRealmSeatView View;
		View.Seat = 0;
		View.Core = 1;
		View.Civilization = TEXT("FED");
		auto Add = [&](FName Type, FVector Point, bool bBuilding = false)
		{
			auto& Item = View.Entities.AddDefaulted_GetRef();
			Item.Id = View.Entities.Num();
			Item.Owner = View.Seat;
			Item.Definition = Type;
			Item.Location = Point;
			Item.bBuilding = bBuilding;
			Item.MaxHealth = 100;
			Item.Health = bBuilding ? 100 : 29;
			Item.Targets = TEXT("地");
			Item.bIdle = true;
		};
		FRealmTacticsPlanner Planner;
		auto Decide = [&](int64 Step) { return Planner.Choose(View, Step, 2, 0, &Catalog, Sites, &Graph); };
		auto Clear = [](FVector Point, FVector Center, FIntPoint Grid)
		{
			return FMath::Abs(Point.X - Center.X) > Grid.X * 100. + FRealmPlacement::ExitRadius
				|| FMath::Abs(Point.Y - Center.Y) > Grid.Y * 100. + FRealmPlacement::ExitRadius;
		};
		Add(Core->Id, Home, true);
		Add(TEXT("FED_U03"), Home * .8);
		const auto Alone = Decide(10);
		TestTrue(TEXT("A lone casualty keeps the clear rally point"), Alone.Num() == 1 && Alone[0].Destination.Equals(Preferred, 1.));
		const auto Cell = FRealmPlacement::Snap(Preferred + FVector(100., 100., 0.));
		const FVector Blocked = FRealmPlacement::FootprintCenter(Cell, Tower->Grid);
		Add(Tower->Id, Blocked, true);
		const auto Detour = Decide(20);
		TestTrue(TEXT("Avoid a tower built on the rally point"), Detour.Num() == 1 && Detour[0].Kind == K::Move
			&& Clear(Detour[0].Destination, Blocked, Tower->Grid) && FVector::Dist2D(Detour[0].Destination, Home) < 1250.);
		View.Entities.Pop();

		auto Inbound = [&](FVector Goal)
		{
			auto& Unit = View.Entities.Last();
			Unit.bIdle = false;
			Unit.OrderKind = K::Move;
			Unit.Goal = Goal;
			Unit.OrderSequence = Unit.Id;
		};
		Inbound(Preferred);
		View.Construction = Tower->Id;
		View.BuildCell = Cell;
		const auto Reroute = Decide(21);
		TestTrue(TEXT("Construction after departure invalidates the old destination"), Reroute.Num() == 1
			&& Reroute[0].Kind == K::Move && Clear(Reroute[0].Destination, Blocked, Tower->Grid));
		View.Construction = NAME_None;
		Add(TEXT("FED_U04"), Home * .7);
		Inbound(Preferred);
		for (bool bNear : {false, true})
		{
			if (bNear)
			{
				View.Entities.Last().Location = 2. * Home - Preferred;
			}
			const auto Conflict = Decide(bNear ? 23 : 22);
			TestTrue(TEXT("Only the second arrival yields a shared goal, even inside the home radius"), Conflict.Num() == 1
				&& Conflict[0].Kind == K::Move && Conflict[0].UnitIds.Contains(View.Entities.Last().Id)
				&& FVector::Dist2D(Conflict[0].Destination, Preferred) >= 2. * FRealmPlacement::ExitRadius);
		}
		View.Entities.SetNum(1);
		Add(TEXT("FED_U03"), Home * .8);
		Add(TEXT("FED_U04"), Preferred);
		Inbound(Sites[0]);
		const auto Stopping = Decide(24);
		TestTrue(TEXT("Do not assign the position of a casualty about to stop"), Stopping.Num() == 2
			&& Stopping[0].Kind == K::Move && Stopping[1].Kind == K::Stop
			&& FVector::Dist2D(Stopping[0].Destination, Preferred) >= 2. * FRealmPlacement::ExitRadius);
		View.Entities.Last().Location = Exit;
		const auto AtExit = Decide(25);
		TestTrue(TEXT("Leave a production exit clear when breaking pursuit"), AtExit.Num() == 2
			&& AtExit[1].Kind == K::Move && FVector::Dist2D(AtExit[1].Destination, Exit) >= 2. * FRealmPlacement::ExitRadius
			&& FVector::Dist2D(AtExit[1].Destination, AtExit[0].Destination) >= 2. * FRealmPlacement::ExitRadius);
		View.Entities.Pop();
		// The first unit in the view will be the last one hurt. It must respect later units' destinations.
		View.Entities[1].Health = 100;
		for (int32 I = 0; I < 8; ++I)
		{
			Add(TEXT("FED_U04"), Home * (.79 - I * .01));
		}
		const auto Wave = Decide(30);
		TArray<FVector> Slots;
		auto Free = [&](FVector Point)
		{
			return FVector::Dist2D(Point, Home) < 1250. && Clear(Point, Home, Core->Grid)
				&& FVector::Dist2D(Point, Exit) >= 2. * FRealmPlacement::ExitRadius
				&& !Slots.ContainsByPredicate([&](FVector Other) { return FVector::Dist2D(Other, Point) < 2. * FRealmPlacement::ExitRadius; });
		};
		for (int32 I = 2; I < View.Entities.Num(); ++I)
		{
			auto& Unit = View.Entities[I];
			const auto* Move = Wave.FindByPredicate([&](const auto& Order) { return Order.UnitIds.Contains(Unit.Id); });
			if (!TestTrue(TEXT("Each casualty withdraws"), Move && Move->Kind == K::Move))
			{
				return false;
			}
			TestTrue(TEXT("Distinct destinations in treatment range clear of the core and exit"), Free(Move->Destination));
			if (Spawn == 0)
			{
				FirstSpawn.Add(Move->Destination - Home);
			}
			else
			{
				TestTrue(TEXT("Retreat slots rotate with the base"), (Home - Move->Destination).Equals(FirstSpawn[I - 2], 1.));
			}
			Slots.Add(Move->Destination);
			if (I == 2)
			{
				Unit.Location = Move->Destination;
			}
			else
			{
				Unit.bIdle = false;
				Unit.OrderKind = K::Move;
				Unit.OrderSequence = Unit.Id;
				Unit.Goal = Move->Destination;
			}
		}
		View.Entities[1].Health = 29;
		const auto Late = Decide(40);
		TestTrue(TEXT("Only the new casualty moves and respects occupied and inbound slots"), Late.Num() == 1
			&& Late[0].Kind == K::Move && Late[0].UnitIds.Contains(View.Entities[1].Id) && Free(Late[0].Destination));

		View.Entities.SetNum(1);
		for (int32 I = 0; I < 60; ++I)
		{
			Add(TEXT("FED_U03"), Home * .75);
		}
		const auto Crowded = Decide(50);
		Slots.Reset();
		bool bSpaced = Crowded.Num() == 60;
		for (const auto& Move : Crowded)
		{
			bSpaced &= Move.Kind == K::Move && Free(Move.Destination);
			Slots.Add(Move.Destination);
		}
		TestTrue(TEXT("A full wave fits without overlapping ground units"), bSpaced);

		for (int32 I = 0; I < 20; ++I)
		{
			Add(TEXT("FED_U03"), Home * .75);
		}
		const auto Overflow = Decide(60);
		Slots.Reset();
		int32 Outside = 0;
		bool bValid = Overflow.Num() == 80;
		for (const auto& Move : Overflow)
		{
			if (FVector::Dist2D(Move.Destination, Home) >= 1250.)
			{
				++Outside;
			}
			bValid &= Move.Kind == K::Move && FVector::Dist2D(Move.Destination, Home) < 1670.
				&& !Slots.ContainsByPredicate([&](FVector Point)
				{
					return FVector::Dist2D(Point, Move.Destination) < 2. * FRealmPlacement::ExitRadius;
				});
			Slots.Add(Move.Destination);
		}
		if (!TestTrue(TEXT("Overflow holds clear of full treatment rows"), bValid && Outside > 0 && Outside < 20))
		{
			return false;
		}
		for (int32 I = 1; I < View.Entities.Num(); ++I)
		{
			View.Entities[I].Location = Slots[I - 1];
		}
		TestTrue(TEXT("No repeated orders while the inner ring is occupied"), Decide(70).IsEmpty());
		View.Entities.RemoveAt(1);
		const auto Return = Decide(80);
		TestTrue(TEXT("One waiting unit fills the released slot"), Return.Num() == 1
			&& Return[0].Kind == K::Move && Return[0].Destination.Equals(Slots[0], 1.));
	}
	return true;
}

#endif
