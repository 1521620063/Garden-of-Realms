#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchRules.h"
#include "Core/RealmMatchTravel.h"
#include "Commands/RealmOrderRouter.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmRoadGraph.h"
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

#endif
