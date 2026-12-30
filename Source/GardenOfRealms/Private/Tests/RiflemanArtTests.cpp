#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Materials/MaterialInterface.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "Core/RealmMatchTravel.h"
#include "Tests/RealmOfflineWorld.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshSocket.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRiflemanArt, "GardenOfRealms.Art.FederationRifleman",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmRiflemanArt::RunTest(const FString& Parameters)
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
	auto* Rifleman = Battle.World->SpawnActor<ARealmUnit>(FVector(4200, 5200, 0), FRotator::ZeroRotator);
	Rifleman->Initialize(0, TEXT("FED_U03"));
	FRealmBlockout::Dress(Rifleman, Data);
	TInlineComponentArray<UStaticMeshComponent*> Parts(Rifleman);
	if (!TestEqual(TEXT("One authored rifleman mesh"), Parts.Num(), 1))
	{
		return false;
	}
	auto* MeshComponent = Parts[0];
	const UStaticMesh* Mesh = MeshComponent->GetStaticMesh();
	TestTrue(TEXT("Federation mesh path"), Mesh && Mesh->GetPathName()
		== TEXT("/Game/Civilizations/Federation/FED_U03_Mesh.FED_U03_Mesh"));
	TestTrue(TEXT("Three LODs and no collision"), Mesh && Mesh->GetNumLODs() == 3
		&& MeshComponent->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	const int32 Lamp = MeshComponent->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Team lamp"), Mesh && Lamp != INDEX_NONE && MeshComponent->GetMaterial(Lamp)
		&& MeshComponent->GetMaterial(Lamp) != Mesh->GetMaterial(Lamp));
	const UStaticMeshSocket* Muzzle = Mesh ? Mesh->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Short rifle muzzle anchor"), Muzzle && Muzzle->RelativeLocation.Equals(FVector(151, 42, 116), .5));
	TestTrue(TEXT("Readable infantry scale"), Mesh && Mesh->GetBounds().BoxExtent.X > 25.
		&& Mesh->GetBounds().BoxExtent.Z > 80.);
	return true;
}

#endif
