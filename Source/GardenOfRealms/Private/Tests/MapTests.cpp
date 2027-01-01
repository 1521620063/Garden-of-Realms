#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchRules.h"
#include "Core/RealmMatchTravel.h"
#include "Commands/RealmOrderRouter.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmRoadGraph.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Tests/RealmBayRoutes.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayRosterTest, "GardenOfRealms.Map.BayRoster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayRosterTest::RunTest(const FString& Parameters)
{
	int32 ValidLayouts = 0;
	int32 StrayMines = 0;
	FRealmLayoutData Active;
	for (const TCHAR* Retired : {TEXT("VAL"), TEXT("SEA"), TEXT("SUN"), TEXT("STA")})
	{
		const auto Config = URealmMatchTravel::Skirmish(Retired, 2, TEXT("FED"), 0, 1);
		TestTrue(TEXT("Only White Heron Bay can launch"), FRealmMatchRules::Validate(Config) == ERealmConfigResult::InvalidMap);
	}
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		const FString Id = FString::Printf(TEXT("BAY_%d"), Count);
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_%s.DA_%s"), *Id, *Id);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path, nullptr, LOAD_NoWarn);
		if (!TestNotNull(*Id, Layout))
		{
			continue;
		}
		const int32 Rich = Count < 4 ? 1 : 2;
		if (!TestTrue(*Id, Layout->Resolve(TEXT("BAY"), Count, Active)))
		{
			continue;
		}
		TestTrue(TEXT("Only active sites"), Active.Starts == Layout->Starts && Active.NearMines == Layout->NearMines
			&& Active.Expansions == Layout->Expansions && Active.RichMines == Layout->RichMines
			&& Active.Woodlands.Num() == Count && Active.HalfExtent == Layout->HalfExtent);
		for (int32 I = 0; I < Active.Starts.Num() && I < Active.Woodlands.Num() && I < Active.NearMines.Num(); ++I)
		{
			TestTrue(TEXT("Near deposit separate from forest"),
				FMath::IsNearlyEqual(FVector::Dist2D(Active.Starts[I], Active.NearMines[I]), 3800., 1.)
				&& FMath::IsNearlyEqual(FVector::Dist2D(Active.Starts[I], Active.Woodlands[I].Center), 6600., 1.)
				&& Active.Woodlands[I].Direction.IsNormalized());
		}
		for (const int32 Wrong : {1, 6, Count == 2 ? 5 : 2})
		{
			TestFalse(TEXT("Capacity mismatch"), Layout->Resolve(TEXT("BAY"), Wrong, Active));
			TestTrue(TEXT("No deposits after rejection"), Active.Starts.IsEmpty() && Active.NearMines.IsEmpty()
				&& Active.Expansions.IsEmpty() && Active.RichMines.IsEmpty() && Active.Woodlands.IsEmpty());
		}
		TestFalse(TEXT("Foreign map"), Layout->Resolve(TEXT("VAL"), Count, Active));
		StrayMines += FMath::Max(Layout->NearMines.Num() - Count, 0)
			+ FMath::Max(Layout->Expansions.Num() - Count, 0) + FMath::Max(Layout->RichMines.Num() - Rich, 0);
		ValidLayouts += Layout->LayoutId == FName(*Id) && Layout->Starts.Num() == Count
			&& Layout->NearMines.Num() == Count && Layout->Expansions.Num() == Count
			&& Layout->RichMines.Num() == Rich && Layout->HalfExtent == 26000. + 6000. * (Count - 2);
	}
	const auto* Duel = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_BAY_2.DA_BAY_2"));
	if (Duel)
	{
		auto* Broken = DuplicateObject<URealmLayout>(Duel, GetTransientPackage());
		Broken->RichMines.Add(FVector(6000., 0., 0.));
		TestFalse(TEXT("Extra rich mine"), Broken->Resolve(TEXT("BAY"), 2, Active));
		Broken->RichMines.Pop();
		Broken->Expansions[0] = Broken->Starts[1];
		TestFalse(TEXT("Deposit blocks another spawn"), Broken->Resolve(TEXT("BAY"), 2, Active));
		Broken->Expansions[0] = FVector(Broken->HalfExtent + 1., 0., 0.);
		TestFalse(TEXT("Off-map expansion"), Broken->Resolve(TEXT("BAY"), 2, Active));
	}
	AddInfo(FString::Printf(TEXT("Valid layouts %d, stray mines %d"), ValidLayouts, StrayMines));
	TestTrue(TEXT("Layouts"), ValidLayouts == 4 && StrayMines == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayRoadsTest, "GardenOfRealms.Map.BayRoadLayers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayRoadsTest::RunTest(const FString& Parameters)
{
	FRealmRoadGraph Graph;
	const FRay Ray(FVector(-840,0,1600), FVector(.7,0,-1).GetSafeNormal());
	const auto Surface = Graph.TraceLayer(Ray, 0);
	TestTrue(TEXT("Permanent deck"), Surface.bHit && Surface.Route == ERealmBayRoute::Bridge);
	TestTrue(TEXT("Closed road falls back"), Graph.TraceLayer(Ray, 1).Layer == 0);
	Graph.SetOldRoad(true);
	const FRay DeckOnly(FVector(-560,0,1600), FVector(.7,0,-1).GetSafeNormal());
	TestTrue(TEXT("Off-road lower click keeps deck"), Graph.TraceLayer(DeckOnly, 1).Route == ERealmBayRoute::Bridge);
	const auto Underpass = Graph.TraceLayer(Ray, 1);
	TestTrue(TEXT("Deck height"), FMath::IsNearlyEqual(Surface.Position.Z, 800., .1));
	TestTrue(TEXT("Underpass height"), Underpass.bHit && FMath::IsNearlyZero(Underpass.Position.Z));
	// Ground effect decals must follow playable surfaces, including the sloped approach.
	const auto DeckMark = Graph.ProjectSurface({0,0,0}, 0);
	const auto LowerMark = Graph.ProjectSurface({0,0,800}, 1);
	const auto RampMark = Graph.ProjectSurface({0,2100,800}, 0);
	TestTrue(TEXT("Surface mark on deck"), DeckMark && FMath::IsNearlyEqual(DeckMark->Z, 800.));
	TestTrue(TEXT("Surface mark under deck"), LowerMark && FMath::IsNearlyZero(LowerMark->Z));
	TestTrue(TEXT("Surface mark follows ramp"), RampMark && FMath::IsNearlyEqual(RampMark->Z, 400.));
	TestFalse(TEXT("Surface mark skips water"), Graph.ProjectSurface({481,0,800}, 0).IsSet());
	TestFalse(TEXT("Lower mark cannot snap to deck"), Graph.ProjectSurface({331,0,0}, 1).IsSet());
	TestFalse(TEXT("Upper mark cannot snap below"), Graph.ProjectSurface({-920,1200,800}, 0).IsSet());
	TestTrue(TEXT("Lower mark before exit"), Graph.ProjectSurface({-920,1399,0}, 1).IsSet());
	TestFalse(TEXT("Lower mark stops at exit"), Graph.ProjectSurface({-920,1400,0}, 1).IsSet());
	TestTrue(TEXT("Open entrance is ground"), Graph.ProjectSurface({-920,1400,0}, 0).IsSet());
	TestTrue(TEXT("South hall"), Graph.TraceLayer(FRay(FVector(-10500,0,5000), -FVector::UpVector), 0).Route == ERealmBayRoute::Hall);
	TestTrue(TEXT("North salt"), Graph.TraceLayer(FRay(FVector(12500,0,5000), -FVector::UpVector), 0).Route == ERealmBayRoute::Salt);
	TestFalse(TEXT("Open water"), Graph.TraceLayer(FRay(FVector(6000,0,5000), -FVector::UpVector), 0).bHit);
	TestFalse(TEXT("No hit above"), Graph.TraceLayer(FRay(FVector(0,0,2000), FVector::UpVector), 1).bHit);
	TestFalse(TEXT("Cannot bomb underneath"), Graph.CanStrike(0, 1));
	TestFalse(TEXT("Cannot fire up through bridge"), Graph.CanStrike(1, 0));
	for (int32 Seats = 2; Seats <= 5; ++Seats)
	{
		FRealmRoadGraph Layout;
		Layout.ConfigureLayout(Seats);
		for (bool bOpen : {false, true})
		{
			Layout.SetOldRoad(bOpen);
			for (double Side : {-1., 1.})
			{
				const auto Ridge = Layout.Route({-19500., Side * 6200., 0.}, {-19500., -Side * 6200., 0.}, 0, 0, true);
				TestTrue(TEXT("Heavy can flank on southern ridge"), Ridge.Points.ContainsByPredicate([](const auto& P)
				{
					return FMath::Abs(P.Location.X + 19500.) < 500. && P.Location.Z > 200. && P.Layer == 0;
				}));
				for (const auto& P : Ridge.Points)
				{
					const auto Hit = Layout.ProjectSurface(P.Location, 0);
					TestTrue(TEXT("Ridge walking height matches targeting"), Hit && Hit->Equals(P.Location, .1));
				}
			}
		}
	}
	const FVector Start(0.,-18200.,0.);
	const FVector East(0.,18200.,0.);
	const auto Heavy = Graph.Route(Start, East, 0, 1, true);
	const auto Team = Graph.Route(Start, East, 0, 1, false);
	TestTrue(TEXT("Heavy over deck"), Heavy.bUsedAlternate && Heavy.Points.ContainsByPredicate(
		[](const auto& P) { return P.Layer == 0 && P.Location.Z == 800.; }));
	TestTrue(TEXT("Old road"), Team.Points.ContainsByPredicate([](const auto& P) { return P.Layer == 1; }));
	const auto Hall = Graph.Route(Start, {-10500,4000,0}, 0, 0, false);
	TestTrue(TEXT("Squad via waiting hall"), Hall.Points.ContainsByPredicate(
		[](const auto& P) { return P.Location.X < -9000. && FMath::Abs(P.Location.Y) < 3500.; }));
	const auto Tank = Graph.Route(Start, {-10500,4000,0}, 0, 0, true);
	TestFalse(TEXT("Heavy avoids waiting hall"), Tank.Points.ContainsByPredicate(
		[](const auto& P) { return P.Location.X < -9000. && FMath::Abs(P.Location.Y) < 3500.; }));
	const auto Salt = Graph.Route(Start, {12500,4000,0}, 0, 0, true);
	TestTrue(TEXT("Convoy via salt"), Salt.Points.ContainsByPredicate(
		[](const auto& P) { return P.Location.X > 11000. && FMath::Abs(P.Location.Y) < 3500.; }));
	Graph.SetOldRoad(false);
	TestTrue(TEXT("Existing lower effect stays on the road while occupants leave"), Graph.ProjectExistingEffect({0,0,0}, 1).IsSet());
	TestFalse(TEXT("Closed road cannot receive a new spell"), Graph.ProjectSurface({0,0,0}, 1).IsSet());
	TestFalse(TEXT("Closed road still stops at the exit"), Graph.ProjectExistingEffect({-920,1400,0}, 1).IsSet());
	TestTrue(TEXT("Closing still blocks new lower picks"), Graph.TraceLayer(Ray, 1).Layer == 0);
	const auto Exit = Graph.Route({0,0,0}, East, 1, 0, false);
	TestTrue(TEXT("No jump when closed"), Exit.Points.Num() > 1 && Exit.Points[0].Layer == 1);
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Catalog))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Catalog, 2);
	auto* Scout = World->SpawnActor<ARealmUnit>(FVector(0,0,800), FRotator::ZeroRotator);
	Scout->Initialize(0, TEXT("FED_U02"));
	auto* Hidden = World->SpawnActor<ARealmUnit>(FVector(0,0,0), FRotator::ZeroRotator);
	const uint32 Id = Hidden->Initialize(1, TEXT("EMR_U12"));
	Fog->SetConcealed(Id, true);
	Fog->Refresh(1, {{Id, Underpass.Layer}});
	const bool bVisibleAcrossDeck = Fog->CanObserve(0, Id);
	TestTrue(TEXT("Layer"), Surface.Layer != Underpass.Layer && !bVisibleAcrossDeck);
	Scout->SetActorLocation(FVector(0,3500,0));
	Hidden->SetActorLocation(FVector(-450,3500,0));
	Fog->Refresh(2, {});
	TestTrue(TEXT("Open exit"), Fog->CanObserve(0, Id));
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(Catalog, false);
	Nav->ConfigureBay(2);
	Nav->Bay()->SetOldRoad(true);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	for (bool bHeavy : {true, false})
	{
		auto* Marcher = World->SpawnActor<ARealmUnit>(FVector(0,-4500,0), FRotator::ZeroRotator);
		const uint32 Mover = Marcher->Initialize(0, bHeavy ? TEXT("FED_U06") : TEXT("FED_U03"));
		FRealmOrder Order;
		Order.UnitIds = {Mover};
		Order.Sequence = bHeavy ? 1 : 2;
		Order.RoadLayer = 1;
		Order.Destination = FVector(0,4500,0);
		Router->Submit(0, Order);
		bool bCrossed = false;
		for (int32 I = 0; I < 750 && !Router->GetQueue(Mover).IsEmpty(); ++I)
		{
			Nav->Step();
			const FVector Point = Marcher->GetActorLocation();
			if (FMath::Abs(Point.Y) < 400.)
			{
				bCrossed = true;
				TestEqual(TEXT("Transit level"), int32(Nav->GetLayer(Mover)), bHeavy ? 0 : 1);
				TestTrue(TEXT("Transit altitude"), FMath::IsNearlyEqual(Point.Z, bHeavy ? 800. : 0., .1));
			}
		}
		TestTrue(TEXT("Reached opposite bank"), bCrossed && Marcher->GetActorLocation().Equals(Order.Destination, .1));
		TestEqual(TEXT("Outdoor layer"), int32(Nav->GetLayer(Mover)), 0);
	}
	auto* TankOnRidge = World->SpawnActor<ARealmUnit>(FVector(-19500., -6000., 0.), FRotator::ZeroRotator);
	FRealmOrder Flank;
	Flank.UnitIds = {TankOnRidge->Initialize(0, TEXT("FED_U06"))};
	Flank.Sequence = 3;
	Flank.Destination = FVector(-19500., 6000., 0.);
	TestTrue(TEXT("Ridge order"), Router->Submit(0, Flank) == ERealmOrderResult::Accepted);
	bool bOnSurface = true;
	bool bAtCrest = false;
	for (int32 I = 0; I < 650 && !Router->GetQueue(Flank.UnitIds[0]).IsEmpty(); ++I)
	{
		Nav->Step();
		const FVector Point = TankOnRidge->GetActorLocation();
		const auto Hit = Graph.ProjectSurface(Point, 0);
		bOnSurface &= Hit && Hit->Equals(Point, .1);
		bAtCrest |= Point.Z > 399. && Point.X < -19000.;
	}
	TestTrue(TEXT("Tank climbs and descends the pass"), bOnSurface && bAtCrest
		&& TankOnRidge->GetActorLocation().Equals(Flank.Destination, .1));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayLayoutTest, "GardenOfRealms.Map.BayLayouts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayLayoutTest::RunTest(const FString& Parameters)
{
	for (int32 Count : {2, 3, 4, 5})
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_BAY_%d.DA_BAY_%d"), Count, Count);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path);
		if (!TestNotNull(TEXT("Load layout"), Layout))
		{
			return false;
		}
		TestEqual(TEXT("Starts"), Layout->Starts.Num(), Count);
		TestEqual(TEXT("Near"), Layout->NearMines.Num(), Count);
		TestEqual(TEXT("Expansion"), Layout->Expansions.Num(), Count);
		TestEqual(TEXT("Center"), Layout->RichMines.Num(), Count <= 3 ? 1 : 2);
		TestEqual(TEXT("Width"), Layout->HalfExtent, 26000. + 6000. * (Count - 2));
		for (int32 I = 0; I < Count && Layout->Starts.IsValidIndex(I) && Layout->NearMines.IsValidIndex(I); ++I)
		{
			FRealmRoadGraph Graph;
			Graph.ConfigureLayout(Count);
			if (Count > 2)
			{
				const double Crossing = Count == 3 ? 27000. : 34000.;
				TestTrue(TEXT("Outer ring between shores"), Graph.TraceLayer(
					FRay(FVector(Crossing,0,2500), -FVector::UpVector), 0).Route == ERealmBayRoute::Outer);
			}
			TestFalse(TEXT("Reject outside layout"), Graph.TraceLayer(
				FRay(FVector(Layout->HalfExtent + 1.,6000.,2500), -FVector::UpVector), 0).bHit);
			const FVector ScoutStart = Layout->Starts[I] + FVector(1050,0,0);
			TestTrue(TEXT("All opening scouts start on land"), Graph.TraceLayer(
				FRay(ScoutStart + FVector(0,0,2500), -FVector::UpVector), 0).bHit);
			TestTrue(TEXT("Opening base has room for construction"), FMath::Abs(Layout->Starts[I].Y) >= 6500.);
			TestTrue(TEXT("Near mine distance"), FMath::IsNearlyEqual(FVector::Dist(Layout->Starts[I], Layout->NearMines[I]), 3800., 1.));
		}
	}
	return true;
}

namespace
{
struct FRealmTravelMetrics
{
	TArray<int32> Harvest;
	TArray<int32> Expansion;
	TArray<int32> Rich;
	int32 UnderpassTrips = 0;
};

double TravelSpread(const TArray<int32>& Steps)
{
	int32 Min = MAX_int32;
	int32 Max = 0;
	double Sum = 0.;
	for (int32 Value : Steps)
	{
		Min = FMath::Min(Min, Value);
		Max = FMath::Max(Max, Value);
		Sum += Value;
	}
	return Min > 0 && Sum > 0. ? (Max - Min) * Steps.Num() / Sum : BIG_NUMBER;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTravelFairnessTest, "GardenOfRealms.Map.TravelFairness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTravelFairnessTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		const FString Key = FString::Printf(TEXT("BAY_%d"), Count);
		const auto* Asset = LoadObject<URealmLayout>(nullptr, *FString::Printf(TEXT("/Game/Data/Maps/DA_%s.DA_%s"), *Key, *Key));
		FRealmLayoutData Sites;
		if (!TestTrue(*Key, Asset && Asset->Resolve(TEXT("BAY"), Count, Sites)))
		{
			return false;
		}
		for (bool bOpen : {false, true})
		{
			constexpr int32 Seed = 20261229;
			for (FName Civilization : {FName(TEXT("FED")), FName(TEXT("ARC")), FName(TEXT("TAI")), FName(TEXT("EMR")), FName(TEXT("NGT"))})
			{
				FRealmTravelMetrics Times;
				for (int32 Spawn = 0; Spawn < Count; ++Spawn)
				{
					auto* World = UWorld::CreateWorld(EWorldType::Game, false);
					auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
					auto* Router = World->GetSubsystem<URealmOrderRouter>();
					const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
					auto* Owner = World->SpawnActor<ARealmGameState>();
					auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
					auto* Lines = NewObject<URealmProductionComponent>(Owner);
					auto* Civ = NewObject<URealmCivilizationComponent>(Owner);
					for (const auto& Forest : Sites.Woodlands)
					{
						Civ->AddWoodland(Forest.Center, Forest.Direction);
					}
					auto ResetRoute = [&]()
					{
						Nav->Configure(Catalog, false);
						Nav->ConfigureBay(Count);
						Nav->Bay()->ConfigureLayout(Sites);
						Nav->Bay()->SetOldRoad(bOpen);
						Router->Start(Count, Sites.HalfExtent);
					};
					ResetRoute();
					const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), Count, Civilization, Spawn, Seed);
					const auto& Seat = Config.Seats[0];
					const FVector Base = Sites.Starts[Spawn];
					TestTrue(TEXT("Full construction radius inside map"), FMath::Max(FMath::Abs(Base.X), FMath::Abs(Base.Y)) + 3600. <= Sites.HalfExtent);
					if (!TestTrue(TEXT("Open standard base"), Seat.SpawnIndex == Spawn && Harvest->OpenSeat(Seat, Base)
						&& Harvest->GetWorkers(0).Num() == 2 && Registry->OwnedIds(0).Num() == 5 && Harvest->GetEconomy(0)->GetBalance() == 2000))
					{
						World->DestroyWorld(false);
						return false;
					}
					Lines->Configure(Catalog, Harvest);
					Civ->Configure(Harvest, Lines);
					const uint32 Worker = Harvest->GetWorkers(0)[0];
					FRealmOrder Gather;
					Gather.UnitIds = {Worker};
					Gather.Kind = ERealmOrderKind::Interact;
					Gather.TargetEntityId = Harvest->AddDeposit(Sites.NearMines[Spawn], 12000, 0);
					Gather.Sequence = 1;
					TestTrue(TEXT("Start harvesting"), Router->Submit(0, Gather) == ERealmOrderResult::Accepted);
					// The first trip starts partway to the mine. Time the next three dock-to-dock cycles.
					TArray<int32> Trips;
					int32 LastDelivery = 0;
					auto* Economy = Harvest->GetEconomy(0);
					for (int32 Step = 1; Step <= 3000 && Trips.Num() < 3; ++Step)
					{
						const int32 Before = Economy->GetBalance();
						Nav->Step();
						Harvest->AdvanceOneStep();
						if (Economy->GetBalance() >= Before + 100)
						{
							if (LastDelivery)
							{
								Trips.Add(Step - LastDelivery);
							}
							LastDelivery = Step;
						}
					}
					if (!TestTrue(TEXT("Three complete round trips"), Trips.Num() == 3 && Harvest->Stock(Gather.TargetEntityId) == 11600))
					{
						World->DestroyWorld(false);
						return false;
					}
					Trips.Sort();
					Times.Harvest.Add(Trips[1]);

					const FName ScoutId(*(Civilization.ToString() + TEXT("_U02")));
					ARealmEntity* Scout = nullptr;
					for (uint32 Id : Registry->OwnedIds(0))
					{
						if (Registry->Find(Id)->GetDefinitionId() == ScoutId)
						{
							Scout = Registry->Find(Id);
						}
					}
					if (!TestNotNull(TEXT("Starting scout"), Scout))
					{
						World->DestroyWorld(false);
						return false;
					}
					const FVector Origin = Scout->GetActorLocation();
					auto Fastest = [&](const TArray<FVector>& Targets)
					{
						int32 Best = MAX_int32;
						for (const FVector& Goal : Targets)
						{
							// Only an opposite-bank goal can benefit from the underpass.
							const bool bAcross = Goal.Y * Origin.Y < 0.;
							for (int32 Layer = 0; Layer <= (bOpen && bAcross ? 1 : 0); ++Layer)
							{
								ResetRoute();
								Scout->SetActorLocation(Origin);
								FRealmOrder March;
								March.Kind = ERealmOrderKind::Move;
								March.Sequence = 1;
								March.UnitIds = {Scout->GetEntityId()};
								March.Destination = FVector(Goal.X, Goal.Y, 0.);
								March.RoadLayer = Layer;
								if (!TestTrue(TEXT("March accepted"), Router->Submit(0, March) == ERealmOrderResult::Accepted))
								{
									continue;
								}
								int32 Steps = 0;
								bool bBelow = false;
								while (!Router->GetQueue(Scout->GetEntityId()).IsEmpty() && Steps < 3000)
								{
									Nav->Step();
									++Steps;
									bBelow |= Nav->GetLayer(Scout->GetEntityId()) == 1;
								}
								Times.UnderpassTrips += bBelow;
								TestTrue(TEXT("Old road requires open tide"), !bBelow || (bOpen && Layer == 1));
								if (TestTrue(*FString::Printf(TEXT("%s #%d reaches %s"), *Key, Spawn, *Goal.ToString()),
									Steps < 3000 && Scout->GetActorLocation().Equals(Goal, .1) && Nav->GetLayer(Scout->GetEntityId()) == 0))
								{
									Best = FMath::Min(Best, Steps);
								}
							}
						}
						return Best == MAX_int32 ? 0 : Best;
					};
					Times.Expansion.Add(Fastest(Sites.Expansions));
					Times.Rich.Add(Fastest(Sites.RichMines));
					AddInfo(FString::Printf(TEXT("Fairness %s %s tide=%d spawn=%d trips=%d/%d/%d expansion=%d rich=%d"),
						*Key, *Civilization.ToString(), bOpen, Spawn, Trips[0], Trips[1], Trips[2], Times.Expansion.Last(), Times.Rich.Last()));
					World->DestroyWorld(false);
				}
				const double HarvestSpread = TravelSpread(Times.Harvest);
				if (Civilization == TEXT("TAI"))
				{
					TestTrue(TEXT("Returning collectors benefit from the Taixu movement bonus"), Times.Harvest[0] < 276);
				}
				const double ExpansionSpread = TravelSpread(Times.Expansion);
				const double RichSpread = TravelSpread(Times.Rich);
				const FString Case = FString::Printf(TEXT("%s %s seed=%d tide=%d"), *Key, *Civilization.ToString(), Seed, bOpen);
				AddInfo(FString::Printf(TEXT("Fairness %s harvest=%.4f expansion=%.4f rich=%.4f underpass=%d"),
					*Case, HarvestSpread, ExpansionSpread, RichSpread, Times.UnderpassTrips));
				TestTrue(*(Case + TEXT(" near mine within 5%")), HarvestSpread <= .05);
				TestTrue(*(Case + TEXT(" expansion within 10%")), ExpansionSpread <= .10);
				TestTrue(*(Case + TEXT(" rich within 10%")), RichSpread <= .10);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBuildingDetourTest, "GardenOfRealms.Map.BuildingDetour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBuildingDetourTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	const auto& Grid = Catalog->GetCatalog().GetBuildings().FindChecked(TEXT("FED_B03")).Grid;
	for (int32 Seats = 2; Seats <= 5; ++Seats)
	{
		for (FName Type : {FName(TEXT("FED_U02")), FName(TEXT("FED_U06")), FName(TEXT("FED_U09"))})
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
			auto* Router = World->GetSubsystem<URealmOrderRouter>();
			Nav->Configure(Catalog, false);
			Nav->ConfigureBay(Seats);
			Router->Start(Seats, Nav->Bay()->MapHalfExtent());
			const bool bAir = Type == TEXT("FED_U09");
			const FVector Site = FRealmPlacement::FootprintCenter({0, Seats % 2 ? -50 : 50}, Grid);
			const FVector Start = Site + FVector(-2400., 0., bAir ? 1200. : 0.);
			const FVector Goal = Start + FVector(4800., 0., 0.);
			auto* Unit = World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
			const uint32 Id = Unit->Initialize(0, Type);
			FRealmOrder Move;
			Move.UnitIds = {Id};
			Move.Sequence = 1;
			Move.Kind = Seats % 2 ? ERealmOrderKind::AttackMove : ERealmOrderKind::Move;
			Move.Destination = FVector(Goal.X, Goal.Y, 0.);
			TestTrue(TEXT("Accepted move"), Router->Submit(0, Move) == ERealmOrderResult::Accepted);
			for (int32 Step = 0; Step < 10; ++Step)
			{
				Nav->Step();
			}
			TestTrue(TEXT("Unit underway before construction"), Unit->GetActorLocation().X > Start.X);
			auto* Barracks = World->SpawnActor<ARealmBuilding>(Site, FRotator::ZeroRotator);
			Barracks->Initialize(0, TEXT("FED_B03"));
			double Clearance = BIG_NUMBER;
			double Lateral = 0.;
			bool bLevel = true;
			for (int32 Step = 0; Step < 500 && !Router->GetQueue(Id).IsEmpty(); ++Step)
			{
				Nav->Step();
				const FVector Delta = (Unit->GetActorLocation() - Site).GetAbs();
				Lateral = FMath::Max(Lateral, Delta.Y);
				Clearance = FMath::Min(Clearance, FMath::Max(Delta.X - Grid.X * 100., Delta.Y - Grid.Y * 100.));
				bLevel &= Nav->GetLayer(Id) == 0 && FMath::IsNearlyEqual(Delta.Z, Start.Z, .01);
			}
			AddInfo(FString::Printf(TEXT("Bay detour %d %s clearance=%.1f lateral=%.1f"), Seats, *Type.ToString(), Clearance, Lateral));
			TestTrue(TEXT("Clear building footprint or fly straight above"), bAir ? Lateral < .01 : Clearance >= FRealmPlacement::ExitRadius - .01);
			TestTrue(TEXT("Finish original order on same layer"), bLevel && Unit->GetActorLocation().Equals(Goal, .01)
				&& Router->GetQueue(Id).IsEmpty());
			World->DestroyWorld(false);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmReachableTest, "GardenOfRealms.Map.ReachableAllTides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmReachableTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	return RealmMapTests::CheckBayRoutes(*this, Catalog) == 600;
}

int32 RealmMapTests::CheckBayRoutes(FAutomationTestBase& Test, const URealmCatalogAsset* Catalog)
{
	int32 Routes = 0;
	int32 Reserved = 0;
	int32 Approaches = 0;
	int32 Unreachable = 0;
	int32 Passages = 0;
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		const FString Key = FString::Printf(TEXT("BAY_%d"), Count);
		const auto* Asset = LoadObject<URealmLayout>(nullptr, *FString::Printf(TEXT("/Game/Data/Maps/DA_%s.DA_%s"), *Key, *Key));
		FRealmLayoutData Sites;
		if (!Test.TestTrue(*Key, Asset && Asset->Resolve(TEXT("BAY"), Count, Sites)))
		{
			return 0;
		}
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Nav->Configure(Catalog, false);
		Nav->ConfigureBay(Count);
		Nav->Bay()->ConfigureLayout(Sites);
		auto* Owner = World->SpawnActor<AActor>();
		auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Configure(Catalog, Count);
		for (int32 I = 0; I < Count; ++I)
		{
			FRealmSeat Seat;
			Seat.SeatId = I;
			Seat.ControllerKind = ERealmControllerKind::Human;
			Seat.CivilizationId = TEXT("FED");
			Test.TestTrue(TEXT("Open test seat"), Harvest->OpenSeat(Seat, Sites.Starts[I]));
		}
		Fog->Refresh(1, {});
		auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		Rules.Configure(World, Catalog, Harvest, Sites.HalfExtent);
		Rules.ApplyLayout(TEXT("BAY"), Sites);
		Test.TestFalse(TEXT("Unknown seat"), Nav->Bay()->CanReach(0, Count, ERealmMobility::Air, {}));
		Test.TestFalse(TEXT("Unknown movement class"), Nav->Bay()->CanReach(0, 1, static_cast<ERealmMobility>(255), {}));
		for (const auto& Site : Rules.ExpansionSites())
		{
			bool bClear = true;
			for (int32 X = -1; X <= 1; ++X)
			{
				for (int32 Y = -1; Y <= 1; ++Y)
				{
					bClear &= !Rules.IsReserved(Site.Key + FIntPoint(X, Y));
				}
			}
			Test.TestTrue(*FString::Printf(TEXT("%s expansion %s retains footprint"), *Key, *Site.Key.ToString()), bClear);
		}
		for (int32 I = 0; I < Count; ++I)
		{
			const auto& Start = Sites.Starts[I];
			const auto Home = FRealmPlacement::Snap(Start);
			const int32 TowardRiver = Start.Y > 0. ? -1 : 1;
			for (int32 Side : {-1, 1})
			{
				const auto Site = Home + FIntPoint(Side > 0 ? 14 : -13, TowardRiver * 6);
				const auto Result = Rules.Check(I, TEXT("FED_B03"), Site);
				Approaches += Result == ERealmPlacementResult::ProtectedRoad;
				if (Result != ERealmPlacementResult::ProtectedRoad)
				{
					Test.AddInfo(FString::Printf(TEXT("%s seat=%d side=%d construction=%d"), *Key, I, Side, int32(Result)));
				}
			}
		}
		for (const TCHAR* Type : {TEXT("FED_U03"), TEXT("FED_U06"), TEXT("FED_U09")})
		{
			auto* Unit = World->SpawnActor<ARealmUnit>();
			const uint32 Id = Unit->Initialize(0, Type);
			const bool bAir = FName(Type) == TEXT("FED_U09");
			const bool bHeavy = FName(Type) == TEXT("FED_U06");
			for (int32 Step : {0, 3000, 3600, 7200, 4500})
			{
				const auto Tide = World->GetSubsystem<URealmTideSubsystem>()->Evaluate(Step);
				Test.TestTrue(TEXT("Warning and passage follow tide steps"),
					Tide.bWarning == (Step == 3000) && Tide.bOpen == (Step == 3600 || Step == 7200));
				Nav->Bay()->SetOldRoad(Tide.bOpen);
				for (int32 I = 0; I < Count; ++I)
				{
					const FVector From = Sites.Starts[I] + FVector(1050., 0., bAir ? 1200. : 0.);
					Unit->SetActorLocation(From);
					for (int32 J = 0; J < Count; ++J)
					{
						if (I == J)
						{
							continue;
						}
						const FVector Goal = Sites.Starts[J] + FVector(1050., 0., From.Z);
						const auto Mobility = bAir ? ERealmMobility::Air : bHeavy ? ERealmMobility::Heavy : ERealmMobility::Light;
						const bool bConnected = Nav->Bay()->CanReach(I, J, Mobility, Tide);
						if (bHeavy && Step == 0)
						{
							for (int32 Side : {-1, 1})
							{
								const auto Lane = Nav->Bay()->ProtectedRoute(I, J, Side, Mobility, Tide);
								const FVector Offset(Side * 1050., 0., 0.);
								FVector Previous = Sites.Starts[I] + Offset;
								bool bClear = !Lane.Points.IsEmpty() && Lane.Points.Last().Location.Equals(Sites.Starts[J] + Offset);
								for (const auto& Target : Lane.Points)
								{
									const auto Delta = Target.Location - Previous;
									const int32 Samples = FMath::CeilToInt(Delta.Size2D() / 25.);
									for (int32 K = 0; K <= Samples && bClear; ++K)
									{
										const auto Point = Previous + Delta * (double(K) / FMath::Max(1, Samples));
										for (int32 X : {-105, 105})
										{
											for (int32 Y : {-105, 105})
											{
												if (!Rules.IsReserved(FRealmPlacement::Snap(Point + FVector(X, Y, 0.))))
												{
													if (bClear)
													{
														Test.AddInfo(FString::Printf(TEXT("Gap %s %d->%d side=%d near %s"), *Key, I, J, Side, *Point.ToString()));
													}
													bClear = false;
												}
											}
										}
									}
									Previous = Target.Location;
								}
								Reserved += bClear;
							}
						}
						const auto Path = Nav->Plan(Id, Goal, 1);
						bool bValid = bConnected && Path.bAir == bAir && !Path.Points.IsEmpty() && Path.Points.Last().Location.Equals(Goal, .01);
						FVector Last = From;
						bool bLower = false;
						for (const auto& Point : Path.Points)
						{
							if (bAir)
							{
								bValid &= Path.Points.Num() == 1 && Point.Layer == 0;
								continue;
							}
							bLower |= Point.Layer == 1;
							const int32 Steps = FMath::CeilToInt(FVector::Dist(Last, Point.Location) / 25.);
							for (int32 K = 1; K <= Steps; ++K)
							{
								const auto P = FMath::Lerp(Last, Point.Location, double(K) / Steps);
								const auto Hit = Nav->Bay()->TraceLayer(FRay(P + FVector(0, 0, 2000), FVector::DownVector), Point.Layer);
								bValid &= Hit.bHit && Hit.Position.Equals(P, .1) && (!bHeavy || Hit.Route != ERealmBayRoute::Hall);
							}
							Last = Point.Location;
						}
						bValid &= !bLower || (Tide.bOpen && !bHeavy && !bAir);
						Passages += bLower;
						++Routes;
						if (!bValid && ++Unreachable <= 5)
						{
							Test.AddInfo(FString::Printf(TEXT("Invalid %s %d->%d %s at %d"), *Key, I, J, Type, Step));
						}
					}
				}
			}
		}
		World->DestroyWorld(false);
	}
	Test.AddInfo(FString::Printf(TEXT("Bay routes=%d invalid=%d lower=%d protected=%d reserved=%d"),
		Routes, Unreachable, Passages, Approaches, Reserved));
	Test.TestEqual(TEXT("All three movement classes across five tide states"), Routes, 600);
	Test.TestTrue(TEXT("Temporary passage exercised"), Passages > 0);
	Test.TestEqual(TEXT("Unreachable"), Unreachable, 0);
	Test.TestEqual(TEXT("Reserved routes with 105 cm clearance"), Reserved, 80);
	Test.TestEqual(TEXT("Two protected approaches per starting core"), Approaches, 28);
	return Routes - Unreachable;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayWoodlandTest, "GardenOfRealms.Map.BayWoodlands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayWoodlandTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	int32 Verified = 0;
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_BAY_%d.DA_BAY_%d"), Count, Count);
		const auto* Asset = LoadObject<URealmLayout>(nullptr, *Path);
		FRealmLayoutData Sites;
		if (!TestTrue(*Path, Asset && Asset->Resolve(TEXT("BAY"), Count, Sites)))
		{
			return false;
		}
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* Owner = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
		auto* Lines = NewObject<URealmProductionComponent>(Owner);
		auto* Civ = NewObject<URealmCivilizationComponent>(Owner);
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Nav->Configure(Catalog, false);
		Nav->ConfigureBay(Count);
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		Router->Start(Count, Sites.HalfExtent);
		FRealmSeat Seat;
		Seat.ControllerKind = ERealmControllerKind::Human;
		Seat.CivilizationId = TEXT("EMR");
		Harvest->OpenSeat(Seat, Sites.Starts[0]);
		TArray<uint32> Hunters;
		TArray<ARealmUnit*> Workers;
		for (const auto& Forest : Sites.Woodlands)
		{
			Civ->AddWoodland(Forest.Center, Forest.Direction);
			auto* Hunter = World->SpawnActor<ARealmUnit>(Forest.Center, FRotator::ZeroRotator);
			Hunters.Add(Hunter->Initialize(0, TEXT("EMR_U12")));
			auto* Worker = World->SpawnActor<ARealmUnit>(Forest.Center - Forest.Direction * 1000., FRotator::ZeroRotator);
			Worker->Initialize(0, TEXT("EMR_U01"));
			Workers.Add(Worker);
		}
		Lines->Configure(Catalog, Harvest);
		Civ->Configure(Harvest, Lines);
		Fog->Configure(Catalog, Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const auto& Forest = Sites.Woodlands[I];
			FRealmOrder Move;
			Move.Sequence = I + 1;
			Move.UnitIds = {Workers[I]->GetEntityId()};
			Move.Destination = Forest.Center + Forest.Direction * 1000.;
			TestTrue(TEXT("Move along trail"), Router->Submit(0, Move) == ERealmOrderResult::Accepted);
			TestFalse(TEXT("Near mine outside woodland"), Civ->InWoodland(Sites.NearMines[I], 0));
			TestFalse(TEXT("No concealment below bridge"), Civ->InWoodland(Forest.Center, 1));
		}
		for (int32 Step = 1; Step <= 60; ++Step)
		{
			Nav->Step();
			if (Step == 20)
			{
				for (int32 I = 0; I < Count; ++I)
				{
					const auto& Forest = Sites.Woodlands[I];
					TestTrue(TEXT("Hauler travels 5.75 metres in one second"),
						Workers[I]->GetActorLocation().Equals(Forest.Center - Forest.Direction * 425., .1));
				}
			}
			if (Step >= 59)
			{
				for (auto Id : Hunters)
				{
					const auto* Contact = Fog->Contacts(0).Find(Id);
					const bool bExpected = Contact && Contact->bConcealed == (Step == 60);
					TestTrue(TEXT("Concealment starts at three seconds"), bExpected);
					Verified += bExpected && Step == 60;
				}
			}
		}
		World->DestroyWorld(false);
	}
	TestEqual(TEXT("Active woodlands"), Verified, 14);
	return true;
}

#endif
