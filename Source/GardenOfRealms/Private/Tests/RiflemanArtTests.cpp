#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmRiflemanVisual.h"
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
	auto Piece = [Rifleman](FName Name)
	{
		const auto Items = Rifleman->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Items.Num() == 1 ? Cast<UStaticMeshComponent>(Items[0]) : nullptr;
	};
	auto* Helmet = Piece(TEXT("RiflemanHead"));
	auto* Gun = Piece(TEXT("RiflemanRifle"));
	if (!TestTrue(TEXT("Independent helmet, rifle and both legs"), Helmet && Gun
		&& Piece(TEXT("RiflemanBootL")) && Piece(TEXT("RiflemanBootR"))))
	{
		return false;
	}
	for (auto* Part : Parts)
	{
		TestTrue(TEXT("Three LODs and no collision"), Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U03_Mesh.FED_U03_Mesh"));
	TestTrue(TEXT("Federation mesh path"), Mesh && Mesh->GetPathName()
		== TEXT("/Game/Civilizations/Federation/FED_U03_Mesh.FED_U03_Mesh"));
	const int32 Lamp = Helmet->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Team lamp"), Lamp != INDEX_NONE && Helmet->GetMaterial(Lamp)
		&& Helmet->GetMaterial(Lamp) != Helmet->GetStaticMesh()->GetMaterial(Lamp));
	TestTrue(TEXT("Moving muzzle at barrel tip"), Gun->DoesSocketExist(TEXT("Muzzle"))
		&& Gun->GetSocketTransform(TEXT("Muzzle"), RTS_Component).GetLocation().Equals(FVector(145, 0, 0), .5));
	const UStaticMeshSocket* Muzzle = Mesh ? Mesh->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Short rifle muzzle anchor"), Muzzle && Muzzle->RelativeLocation.Equals(FVector(151, 42, 116), .5));
	TestTrue(TEXT("Readable infantry scale"), Mesh && Mesh->GetBounds().BoxExtent.X > 25.
		&& Mesh->GetBounds().BoxExtent.Z > 80.);
	auto* Rig = Rifleman->FindComponentByClass<URealmRiflemanVisual>();
	auto* Right = Piece(TEXT("RiflemanArmR"));
	auto* Grip = Piece(TEXT("RiflemanForearmR"));
	auto* Support = Piece(TEXT("RiflemanForearmL"));
	if (!TestTrue(TEXT("Both grips and shoulder"), Rig && Right && Grip && Support))
	{
		return false;
	}
	auto HoldsGun = [&]()
	{
		return Grip->GetComponentTransform().TransformPosition({21.,-2.,9.}).Equals(
			Gun->GetComponentTransform().TransformPosition({22.,0.,-10.}), .1)
			&& Support->GetComponentTransform().TransformPosition({31.,62.,9.}).Equals(
				Gun->GetComponentTransform().TransformPosition({64.,-6.,-10.}), .1);
	};
	Rig->Present(.5f, 0, 135);
	TestTrue(TEXT("Watch right"), Helmet->GetRelativeRotation().Yaw > 15. && HoldsGun());
	Rig->Present(1.5f, 0, 135);
	TestTrue(TEXT("Watch left"), Helmet->GetRelativeRotation().Yaw < -15. && HoldsGun());
	Rifleman->AddActorWorldOffset({0.,71.,0.});
	Rig->Present(.1f, 0, 135);
	TestTrue(TEXT("Low run with alternate knees"), Rig->GetForwardVector().Y > .99 && HoldsGun()
		&& Piece(TEXT("RiflemanThighR"))->GetRelativeRotation().Pitch > 30.
		&& Piece(TEXT("RiflemanThighL"))->GetRelativeRotation().Pitch < -20.);
	Rig->Present(.3f, 0, 135);
	TestTrue(TEXT("Feet settle"), Piece(TEXT("RiflemanBootR"))->GetRelativeRotation().IsNearlyZero()
		&& Piece(TEXT("RiflemanBootL"))->GetRelativeRotation().IsNearlyZero());
	const uint32 Target = Battle.Match.Harvest.GetCore(1);
	Rig->Present(.01f, Target, 135);
	TestTrue(TEXT("Stock and shoulder kick together"), HoldsGun() && Right->GetRelativeLocation().X < -5.
		&& Gun->GetRelativeLocation().X < 0. && Gun->GetRelativeLocation().Z > 35.);
	Rig->Present(.25f, Target, 135);
	TestTrue(TEXT("Both gloves stay on the stock after recoil"), HoldsGun());
	TestTrue(TEXT("Repeated snapshot cannot replay recoil"), FMath::IsNearlyZero(Right->GetRelativeLocation().X, .01)
		&& FMath::IsNearlyEqual(Gun->GetRelativeLocation().X, 6., .01));
	AddInfo(FString::Printf(TEXT("Recovered shoulder X %.6f, stock X %.6f"), Right->GetRelativeLocation().X,
		Gun->GetRelativeLocation().X));
	Rig->Present(.6f, 0, 100);
	TestTrue(TEXT("Shoulder reacts to damage"), Right->GetRelativeRotation().Roll > 15. && HoldsGun());
	Rig->Present(.5f, 0, 100);
	TestTrue(TEXT("Shoulder settles"), Right->GetRelativeRotation().IsNearlyZero() && HoldsGun());
	return true;
}

#endif
