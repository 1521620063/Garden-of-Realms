#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmBayStationVisual.h"
#include "Commands/RealmOrderRouter.h"
#include "Components/StaticMeshComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Core/RealmMatchTravel.h"
#include "EngineUtils.h"
#include "Tests/RealmOfflineWorld.h"
#include "Units/RealmUnit.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayStationAssets, "GardenOfRealms.Art.BayStationAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayStationAssets::RunTest(const FString& Parameters)
{
	auto Load = [this](const TCHAR* Part) -> UStaticMesh*
	{
		const FString Key = FString(TEXT("BAY_Station_")) + Part;
		const FString Folder = Key == TEXT("BAY_Station_Mesh") ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BayStation/");
		if (!TestTrue(Key, FPackageName::DoesPackageExist(Folder + Key)))
		{
			return nullptr;
		}
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *(Folder + Key + TEXT(".") + Key));
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
			TestTrue(Key + TEXT(" palette"), !Mesh->GetStaticMaterials().IsEmpty());
			for (const auto& Slot : Mesh->GetStaticMaterials())
			{
				TestNotNull(Key + TEXT(" material"), Slot.MaterialInterface.Get());
			}
		}
		return Mesh;
	};
	auto* Whole = Load(TEXT("Mesh"));
	auto* Floor = Load(TEXT("Platform"));
	const TMap<FName, FVector> Pivots = {
		{TEXT("Platform"), FVector::ZeroVector}, {TEXT("Colonnade"), FVector::ZeroVector},
		{TEXT("NearRoof"), {-300.,0.,520.}}, {TEXT("FarRoof"), {300.,0.,520.}},
		{TEXT("Benches"), {300.,0.,0.}}, {TEXT("Case"), {300.,-300.,0.}}
	};
	FBox Bounds(ForceInit);
	for (const auto& Pair : Pivots)
	{
		auto* Mesh = Pair.Key == TEXT("Platform") ? Floor : Load(*Pair.Key.ToString());
		if (Mesh)
		{
			Bounds += Mesh->GetBoundingBox().ShiftBy(Pair.Value);
		}
	}
	if (!Whole || !Floor)
	{
		return false;
	}
	const auto Hull = Whole->GetBoundingBox();
	TestTrue(TEXT("Station footprint in centimetres"), Hull.GetSize().Equals(FVector(982.09,2105.2,556.45), .5));
	TestTrue(TEXT("Assembled bounds match the reference"), Hull.Min.Equals(Bounds.Min, .1) && Hull.Max.Equals(Bounds.Max, .1));
	for (auto* Mesh : {Whole, Floor})
	{
		auto Check = [Mesh, this](FName Key, FVector Expected)
		{
			const auto* Socket = Mesh->FindSocket(Key);
			TestTrue(Key.ToString(), Socket && Socket->RelativeLocation.Equals(Expected, .1));
		};
		for (const auto& Pair : Pivots)
		{
			Check(Pair.Key, Pair.Value);
		}
		for (int32 I = 0; I < 7; ++I)
		{
			Check(*FString::Printf(TEXT("Seedling%d"), I + 1), FVector(I % 2 ? 321. : 279., -360. + 20. * I, 80.));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayStationRoute, "GardenOfRealms.Art.BayStationRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayStationRoute::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* World = Battle.World;
	Battle.Nav->ConfigureBay(2);
	AActor* Station = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BayStation")))
		{
			TestNull(TEXT("One station after repeated setup"), Station);
			Station = *It;
		}
	}
	if (!TestNotNull(TEXT("Bay station installed"), Station))
	{
		return false;
	}
	TestTrue(TEXT("Centered on the retained surface"), Station->GetActorLocation().Equals(FVector(-10500., 0., 5.), .1));
	TInlineComponentArray<UStaticMeshComponent*> Pieces(Station);
	TestEqual(TEXT("No duplicate hull"), Pieces.Num(), 6);
	for (auto* Mesh : Pieces)
	{
		TestTrue(TEXT("Purely decorative"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& !Mesh->CanEverAffectNavigation() && !Mesh->GetGenerateOverlapEvents());
	}
	for (FName Name : {FName(TEXT("Platform")), FName(TEXT("Colonnade")), FName(TEXT("NearRoof")),
		FName(TEXT("FarRoof")), FName(TEXT("Benches")), FName(TEXT("Case"))})
	{
		const auto Parts = Station->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		if (!TestEqual(*Name.ToString(), Parts.Num(), 1))
		{
			return false;
		}
		const auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(TEXT("Visible at rest"), Part->IsVisible());
		if (Name == TEXT("Case"))
		{
			TestTrue(TEXT("Case next to the west bench"), Part->GetComponentLocation().Equals(FVector(-10200., -300., 5.), .1));
		}
	}
	auto* Visual = CastChecked<ARealmBayStationVisual>(Station);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Orders = World->GetSubsystem<URealmOrderRouter>();
	auto RoofVisible = [Station, Visual](uint8 Seat)
	{
		Visual->Refresh(Seat);
		return CastChecked<UStaticMeshComponent>(Station->GetComponentsByTag(
			UStaticMeshComponent::StaticClass(), TEXT("NearRoof"))[0])->IsVisible();
	};
	auto* Aircraft = World->SpawnActor<ARealmUnit>(FVector(-10500., 0., 0.), FRotator::ZeroRotator);
	const uint32 AirId = Aircraft->Initialize(0, TEXT("FED_U09"));
	Aircraft->SetMaxHealth(125);
	Fog->RefreshCurrent();
	TestTrue(TEXT("Aircraft over the station leaves the roof in place"),
		Battle.Nav->IsAir(AirId) && Fog->CanObserve(0, AirId) && RoofVisible(0));
	Aircraft->SetActorLocation(FVector(-10500., -5200., 0.));
	auto* Graph = Battle.Nav->Bay();
	TArray<ARealmUnit*> Scouts;
	for (double Direction : {-1., 1.})
	{
		auto* Scout = World->SpawnActor<ARealmUnit>(FVector(-10500. + 170. * Direction, -3600. * Direction, 0.), FRotator::ZeroRotator);
		Scout->Initialize(0, TEXT("FED_U02"));
		Scout->SetMaxHealth(125);
		Scouts.Add(Scout);
	}
	for (bool bOpen : {false, true})
	{
		Graph->SetOldRoad(bOpen);
		for (double Direction : {-1., 1.})
		{
			const FVector Start(-10500., -3600. * Direction, 0.);
			const FVector Goal(-10500., 3600. * Direction, 0.);
			const auto Light = Graph->Route(Start, Goal, 0, 0, false);
			const auto Heavy = Graph->Route(Start, Goal, 0, 0, true);
			auto ThroughHall = [](const FRealmPathPoint& Waypoint)
			{
				return FMath::Abs(Waypoint.Location.X + 10500.) < 450. && FMath::Abs(Waypoint.Location.Y) < 1050.;
			};
			TestTrue(TEXT("Two light lanes and a heavy bypass independent of the tide"),
				!Light.bUsedAlternate && Light.Points.ContainsByPredicate(ThroughHall)
				&& Heavy.bUsedAlternate && !Heavy.Points.IsEmpty() && !Heavy.Points.ContainsByPredicate(ThroughHall));
		}
		TArray<FVector> Goals;
		for (auto* Scout : Scouts)
		{
			const double Sign = -FMath::Sign(Scout->GetActorLocation().Y);
			FRealmOrder Move;
			Move.Kind = ERealmOrderKind::Move;
			Move.Sequence = Orders->LastConsumed(0) + 1;
			Move.UnitIds = {Scout->GetEntityId()};
			Move.Destination = FVector(-10500. + 170. * Sign, 3600. * Sign, 0.);
			Goals.Add(Move.Destination);
			if (!TestTrue(TEXT("Accept opposite orders"), Orders->Submit(0, Move) == ERealmOrderResult::Accepted))
			{
				return false;
			}
		}
		bool bPassed = false;
		bool bArrived = false;
		for (int32 Step = 0; Step < 300 && !bArrived; ++Step)
		{
			Battle.Nav->Step();
			const FVector A = Scouts[0]->GetActorLocation();
			const FVector B = Scouts[1]->GetActorLocation();
			if (!bPassed && FMath::Abs(A.Y) < 900. && FMath::Abs(B.Y) < 900.)
			{
				bPassed = true;
				TestTrue(TEXT("Both lanes used"), FMath::IsNearlyEqual(FMath::Abs(A.X - B.X), 340., .5)
					&& FMath::IsNearlyEqual((A.X + B.X) * .5, -10500., .5));
				TestFalse(TEXT("Passing vehicles clear the near canopy"), RoofVisible(0));
				TestTrue(TEXT("No roof cue for an unseen vehicle"), !Fog->CanObserve(1, Scouts[0]->GetEntityId())
					&& !Fog->CanObserve(1, Scouts[1]->GetEntityId()) && RoofVisible(1));
				TestTrue(TEXT("Unassigned spectator has no traffic cue"), RoofVisible(MAX_uint8));
			}
			bArrived = A.Equals(Goals[0], .5) && B.Equals(Goals[1], .5);
		}
		TestTrue(TEXT("Simultaneous crossing"), bPassed && bArrived);
		TestTrue(TEXT("Canopy restored on exit"), RoofVisible(0));
		TestEqual(TEXT("Crossing preserves old road state"), Graph->IsOldRoadOpen(), bOpen);
	}
	return true;
}

#endif
