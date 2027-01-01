#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commands/RealmOrderRouter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Tests/RealmOfflineWorld.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBaySaltAssets, "GardenOfRealms.Art.BaySaltAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBaySaltAssets::RunTest(const FString& Parameters)
{
	for (const TCHAR* Part : {TEXT("Mesh"), TEXT("NearPond"), TEXT("NearAqua"), TEXT("NearRoad"),
		TEXT("OuterPond"), TEXT("OuterAqua"), TEXT("OuterRoad")})
	{
		const FString Key = FString(TEXT("BAY_Salt_")) + Part;
		const bool bReference = Key == TEXT("BAY_Salt_Mesh");
		const FString Path = (bReference ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BaySalt/")) + Key;
		if (!TestTrue(Key, FPackageName::DoesPackageExist(Path)))
		{
			continue;
		}
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Key));
		if (!TestNotNull(Key, Mesh))
		{
			continue;
		}
		TestEqual(Key + TEXT(" three levels of detail"), Mesh->GetNumLODs(), 3);
		TestFalse(Key + TEXT(" palette"), Mesh->GetStaticMaterials().IsEmpty());
		for (const auto& Slot : Mesh->GetStaticMaterials())
		{
			TestNotNull(Key + TEXT(" material"), Slot.MaterialInterface.Get());
		}
		if (!bReference)
		{
			const bool bNear = Key.Contains(TEXT("_Near"));
			const FBox Bounds = Mesh->GetBoundingBox();
			TestTrue(Key + TEXT(" covers the original bed"), FMath::IsNearlyEqual(Bounds.GetSize().X, bNear ? 2000. : 1200., 1.)
				&& FMath::IsNearlyEqual(Bounds.GetSize().Y, bNear ? 1500. : 1100., 1.)
				&& Bounds.GetCenter().Size2D() < 1.);
			TestTrue(Key + TEXT(" stays below the wheels"), Bounds.Min.Z >= -.1 && Bounds.Max.Z <= 16.1);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBaySaltSurface, "GardenOfRealms.Art.BaySaltSurface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBaySaltSurface::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	auto* World = Battle.World;
	auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Pond = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Pond.MI_Pond"));
	auto* Aqua = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Aqua.MI_Aqua"));
	auto* Road = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Road.MI_Road"));
	if (!TestTrue(TEXT("Original surface assets available"), Cube && Pond && Aqua && Road))
	{
		return false;
	}
	auto Surface = [&](FVector P, FVector Scale, UMaterialInterface* Material)
	{
		auto* Actor = World->SpawnActor<AStaticMeshActor>(P, FRotator::ZeroRotator);
		auto* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Cube);
		Mesh->SetWorldScale3D(Scale);
		Mesh->SetMaterial(0, Material);
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		return Actor;
	};
	const FVector Large(18., 13., .06);
	const FVector Small(10., 9., .06);
	TMap<FName, AStaticMeshActor*> Tiles;
	Tiles.Add(TEXT("NearPond"), Surface({14800.,-5000.,11.}, Large, Pond));
	Tiles.Add(TEXT("NearAqua"), Surface({16900.,6600.,11.}, Large, Aqua));
	Tiles.Add(TEXT("NearRoad"), Surface({19000.,-8200.,11.}, Large, Road));
	Tiles.Add(TEXT("OuterPond"), Surface({30600.,9500.,16.}, Small, Pond));
	Tiles.Add(TEXT("OuterAqua"), Surface({31900.,-3500.,16.}, Small, Aqua));
	Tiles.Add(TEXT("OuterRoad"), Surface({31900.,11900.,16.}, Small, Road));
	auto* Unrelated = Surface({14800.,-5250.,11.}, Large, Pond);
	auto* Bed = Surface({14800.,-5000.,4.}, {20.,15.,.08}, Road);
	auto* WrongSize = Surface({14800.,-6600.,11.}, Small, Pond);
	auto* WrongMaterial = Surface({16900.,-9800.,11.}, Large, nullptr);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 793))))
	{
		return false;
	}
	Battle.Nav->ConfigureBay(2);
	AActor* Salt = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BaySalt")))
		{
			TestNull(TEXT("Single salt field after repeated configuration"), Salt);
			Salt = *It;
		}
	}
	if (!TestNotNull(TEXT("Salt field installed"), Salt))
	{
		return false;
	}
	for (auto* Other : {Unrelated, Bed, WrongSize, WrongMaterial})
	{
		TestTrue(TEXT("Unrelated geometry unchanged"), !Other->IsHidden() && Other->GetStaticMeshComponent()->IsVisible());
	}
	TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Salt);
	TestEqual(TEXT("One batch per variant"), Parts.Num(), 6);
	for (const auto& Pair : Tiles)
	{
		const auto* Old = Pair.Value->GetStaticMeshComponent();
		TestTrue(TEXT("Only the original render surface is hidden"), !Old->IsVisible()
			&& Pair.Value->GetActorEnableCollision() && Old->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics);
		const auto Found = Salt->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(), Pair.Key);
		if (!TestEqual(*Pair.Key.ToString(), Found.Num(), 1))
		{
			return false;
		}
		const auto* Part = CastChecked<UInstancedStaticMeshComponent>(Found[0]);
		FTransform Transform;
		TestTrue(TEXT("Instance on top of original bed"), Part->GetInstanceCount() == 1 && Part->GetInstanceTransform(0, Transform, true)
			&& Transform.GetLocation().Equals(Pair.Value->GetActorLocation() - FVector(0.,0.,3.), .1));
		TestTrue(TEXT("Art does not change queries or navigation"), !Part->GetGenerateOverlapEvents()
			&& !Part->CanEverAffectNavigation() && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		for (bool bOpen : {false, true})
		{
			Battle.Nav->Bay()->SetOldRoad(bOpen);
			const FVector P = Pair.Value->GetActorLocation();
			if (FMath::Abs(P.X) < Battle.Nav->Bay()->MapHalfExtent())
			{
				const auto Hit = Battle.Nav->Bay()->ProjectSurface(P, 0);
				TestTrue(TEXT("Tide does not change flat ground"), Hit.IsSet() && Hit->Equals({P.X,P.Y,0.}, .1));
			}
			TestTrue(TEXT("Surface remains visible"), Part->IsVisible());
		}
	}
	auto* Orders = World->GetSubsystem<URealmOrderRouter>();
	auto* Carrier = World->SpawnActor<ARealmUnit>(FVector(19000.,-5800.,0.), FRotator::ZeroRotator);
	const uint32 Id = Carrier->Initialize(0, TEXT("FED_U06"));
	Carrier->SetMaxHealth(620);
	for (bool bOpen : {false, true})
	{
		Battle.Nav->Bay()->SetOldRoad(bOpen);
		FRealmOrder Move;
		Move.Kind = ERealmOrderKind::Move;
		Move.Sequence = Orders->LastConsumed(0) + 1;
		Move.UnitIds = {Id};
		Move.Destination = FVector(19000., bOpen ? -5800. : -10600., 0.);
		if (!TestTrue(TEXT("Tank may cross the pans"), Orders->Submit(0, Move) == ERealmOrderResult::Accepted))
		{
			return false;
		}
		bool bOnSheet = false;
		for (int32 Step = 0; Step < 300 && !Carrier->GetActorLocation().Equals(Move.Destination, .5); ++Step)
		{
			Battle.Nav->Step();
			bOnSheet |= FVector::Dist2D(Carrier->GetActorLocation(), Tiles[TEXT("NearRoad")]->GetActorLocation()) < 50.
				&& Battle.Nav->GetLayer(Id) == 0;
		}
		TestTrue(TEXT("Tank crossed the light salt surface and arrived"), bOnSheet && Carrier->GetActorLocation().Equals(Move.Destination, .5));
	}
	return true;
}

#endif
