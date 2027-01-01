#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmRailTankVisual.h"
#include "Art/RealmScoutVisual.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmBlockout.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Tests/RealmOfflineWorld.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayPlazaAssets, "GardenOfRealms.Art.BayPlazaAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayPlazaAssets::RunTest(const FString& Parameters)
{
	FBox Bounds(ForceInit);
	UStaticMesh* Reference = nullptr;
	for (const TCHAR* Part : {TEXT("Mesh"), TEXT("Paving"), TEXT("Inlay")})
	{
		const FName Name(Part);
		const FString Key = FString(TEXT("BAY_Plaza_")) + Part;
		const FString Path = (Name == TEXT("Mesh") ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BayPlaza/")) + Key;
		if (!TestTrue(Key, FPackageName::DoesPackageExist(Path)))
		{
			continue;
		}
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Key));
		if (!TestNotNull(Key, Mesh))
		{
			continue;
		}
		TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		TestFalse(Key + TEXT(" palette"), Mesh->GetStaticMaterials().IsEmpty());
		for (const auto& Slot : Mesh->GetStaticMaterials())
		{
			TestNotNull(Key + TEXT(" material"), Slot.MaterialInterface.Get());
		}
		if (Name == TEXT("Mesh"))
		{
			Reference = Mesh;
		}
		else
		{
			Bounds += Mesh->GetBoundingBox();
		}
		if (Name == TEXT("Mesh") || Name == TEXT("Paving"))
		{
			for (const TCHAR* Tag : {TEXT("Paving"), TEXT("Inlay")})
			{
				const auto* Socket = Mesh->FindSocket(Tag);
				TestTrue(Tag, Socket && Socket->RelativeLocation.IsNearlyZero(.1));
			}
		}
		if (Name == TEXT("Inlay"))
		{
			for (const auto& Slot : Mesh->GetStaticMaterials())
			{
				FLinearColor Glow;
				TestTrue(TEXT("Coin stays unlit beside the entrance signals"), Slot.MaterialInterface
					&& Slot.MaterialInterface->GetVectorParameterValue(FName(TEXT("Glow")), Glow)
					&& Glow.Equals(FLinearColor::Black, .001f));
			}
		}
	}
	if (!Reference)
	{
		return false;
	}
	const auto Hull = Reference->GetBoundingBox();
	TestTrue(TEXT("Forty-metre plaza stays within its original footprint"),
		Hull.GetSize().Equals({4000.,4000.,38.}, .1) && Hull.Min.Equals({-2000.,-2000.,0.}, .1));
	TestTrue(TEXT("Assembly matches the reference"), Hull.Min.Equals(Bounds.Min, .1) && Hull.Max.Equals(Bounds.Max, .1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayPlazaRoute, "GardenOfRealms.Art.BayPlazaRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayPlazaRoute::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 795))))
	{
		return false;
	}
	auto* World = Battle.World;
	Battle.Nav->ConfigureBay(2);
	int32 Plazas = 0;
	int32 Banks = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("BayPlaza")))
		{
			continue;
		}
		++Plazas;
		const FVector Site = It->GetActorLocation();
		Banks |= Site.Y < 0. ? 1 : 2;
		TestTrue(TEXT("On the shore road"), FVector(Site.X, FMath::Abs(Site.Y), Site.Z).Equals({0.,6000.,0.}, .1));
		TInlineComponentArray<UStaticMeshComponent*> Pieces(*It);
		TestEqual(TEXT("No reference mesh duplication"), Pieces.Num(), 2);
		for (auto* Piece : Pieces)
		{
			TestTrue(TEXT("No decorative collision or navigation"), Piece->IsRegistered() && Piece->IsVisible()
				&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& !Piece->CanEverAffectNavigation() && !Piece->GetGenerateOverlapEvents());
		}
	}
	if (!TestTrue(TEXT("One plaza per shore after repeated setup"), Plazas == 2 && Banks == 3))
	{
		return false;
	}

	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto Move = [&](ARealmUnit* Unit, FVector Goal, uint8 Layer)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Move;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.UnitIds = {Unit->GetEntityId()};
		Order.Destination = Goal;
		Order.RoadLayer = Layer;
		return TestTrue(TEXT("Accept move at plaza"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
	};
	auto Advance = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Battle.Nav->Step();
		}
	};
	for (double Side : {-1., 1.})
	{
		auto* Tank = World->SpawnActor<ARealmUnit>(FVector(-2700., Side * 6000., 0.), FRotator::ZeroRotator);
		Tank->Initialize(0, TEXT("FED_U06"));
		Tank->SetMaxHealth(500);
		for (const FVector& Point : {FVector(0., Side * 6000., 0.), FVector(0., Side * 3600., 0.), FVector(2700., Side * 6000., 0.)})
		{
			if (!Move(Tank, Point, 0))
			{
				return false;
			}
			Advance(240);
			TestTrue(TEXT("Heavy unit can turn and leave the branch"), Tank->GetActorLocation().Equals(Point, .5)
				&& Battle.Nav->GetLayer(Tank->GetEntityId()) == 0);
		}
	}
	// First opening at step 3600. Park below the bridge, then wait for the gate to close.
	Advance(3600 - Battle.Nav->SimulationStep());
	TestTrue(TEXT("First tide opens the entrances"), Battle.Nav->Bay()->IsOldRoadOpen());
	TArray<ARealmUnit*> Scouts;
	for (double Side : {-1., 1.})
	{
		auto* Scout = World->SpawnActor<ARealmUnit>(FVector(0., Side * 6000., 0.), FRotator::ZeroRotator);
		Scout->Initialize(0, TEXT("FED_U02"));
		Scout->SetMaxHealth(500);
		Scouts.Add(Scout);
		if (!Move(Scout, {0., Side * 350., 0.}, 1))
		{
			return false;
		}
	}
	Advance(899);
	for (auto* Scout : Scouts)
	{
		TestEqual(TEXT("Both scouts below deck before closure"), int32(Battle.Nav->GetLayer(Scout->GetEntityId())), 1);
	}
	Advance(1);
	TestFalse(TEXT("Old road closes at step 4500"), Battle.Nav->Bay()->IsOldRoadOpen());
	Advance(300);
	for (int32 I = 0; I < Scouts.Num(); ++I)
	{
		const double Direction = I == 0 ? 1. : -1.;
		const FVector P = Scouts[I]->GetActorLocation();
		TestTrue(TEXT("Exit lane free before the plaza"), P.Y * Direction >= 3150. && P.Y * Direction < 4000.
			&& FMath::IsNearlyZero(P.Z) && Battle.Nav->GetLayer(Scouts[I]->GetEntityId()) == 0);
		if (!Move(Scouts[I], {0., Direction * 6000., 0.}, 0))
		{
			return false;
		}
	}
	Advance(300);
	TestTrue(TEXT("Both plazas accessible after closure"), Scouts[0]->GetActorLocation().Equals({0.,6000.,0.}, .5)
		&& Scouts[1]->GetActorLocation().Equals({0.,-6000.,0.}, .5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayPlazaContact, "GardenOfRealms.Art.BayPlazaContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayPlazaContact::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 796))))
	{
		return false;
	}
	auto Spawn = [&](FName Type)
	{
		auto* Unit = Battle.World->SpawnActor<ARealmUnit>();
		Unit->Initialize(0, Type);
		Unit->SetMaxHealth(500);
		FRealmBlockout::Dress(Unit, Data);
		return Unit;
	};
	auto* Scout = Spawn(TEXT("FED_U02"));
	auto* Tank = Spawn(TEXT("FED_U06"));
	auto* Wheels = Scout->FindComponentByClass<URealmScoutVisual>();
	auto* Tracks = Tank->FindComponentByClass<URealmRailTankVisual>();
	if (!TestTrue(TEXT("Both road rigs"), Wheels && Tracks))
	{
		return false;
	}
	auto Check = [&](ARealmUnit* Unit, FName Name, int32 Count, double Height)
	{
		const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		TestEqual(TEXT("Running gear present"), Parts.Num(), Count);
		for (auto* Part : Parts)
		{
			const FVector Hub = CastChecked<UStaticMeshComponent>(Part)->GetComponentLocation();
			TestTrue(Name.ToString() + TEXT(" follows paving at ") + Hub.ToString(), FMath::IsNearlyEqual(Hub.Z, Height, .5));
		}
	};
	for (double Side : {-1., 1.})
	{
		for (const FVector2D Sample : {FVector2D(0., 37.8), FVector2D(1500., 28.), FVector2D(2500., 0.)})
		{
			const FVector Ground(Sample.X, Side * 6000., 0.);
			Scout->SetActorLocation(Ground);
			Tank->SetActorLocation(Ground);
			Wheels->Present(.05f, false, false, 500);
			Tracks->Present(.05f, 0, 500, FVector::ZeroVector);
			Check(Scout, TEXT("ScoutWheel"), 4, Sample.Y + 42.);
			// The longer track samples land 246 cm from the centre, outside the square inlay.
			Check(Tank, TEXT("TankTrack"), 2, (Sample.X == 0. ? 36.2 : Sample.Y) + 50.);
			TestTrue(TEXT("Presentation leaves simulation untouched"), Scout->GetActorLocation().Equals(Ground)
				&& Tank->GetActorLocation().Equals(Ground));
		}
	}
	return true;
}

#endif
