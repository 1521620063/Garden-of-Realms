#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmArmoredBearVisual.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Navigation/RealmRoadGraph.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArmoredBearArt, "GardenOfRealms.Art.EmeraldArmoredBear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArmoredBearArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("EMR_U06"));
	Unit->SetMaxHealth(651);
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Round ears, wide pauldrons, four paws and a single ground wave"),
		Parts(TEXT("ArmoredBearEar")).Num() == 2 && Parts(TEXT("ArmoredBearPlate")).Num() == 2
		&& Parts(TEXT("ArmoredBearPaw")).Num() == 4 && Parts(TEXT("ArmoredBearLeg")).Num() == 4
		&& Parts(TEXT("ArmoredBearWave")).Num() == 1 && Parts(TEXT("ArmoredBearHead")).Num() == 1
		&& Parts(TEXT("ArmoredBearJaw")).Num() == 1))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U06_Mesh.EMR_U06_Mesh"));
	const auto* Paw = Hull ? Hull->FindSocket(TEXT("Paw")) : nullptr;
	const auto* Mouth = Hull ? Hull->FindSocket(TEXT("Mouth")) : nullptr;
	TestTrue(TEXT("Wave starts on the ground and roar starts at muzzle"), Paw && Mouth
		&& Paw->RelativeLocation.Equals(FVector(196.,0.,12.), .1)
		&& Mouth->RelativeLocation.Equals(FVector(283.,0.,178.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmArmoredBearVisual>();
	if (!TestNotNull(TEXT("Bear rig"), Rig))
	{
		return false;
	}
	auto Mesh = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Head = Mesh(TEXT("ArmoredBearHead"));
	const auto* Jaw = Mesh(TEXT("ArmoredBearJaw"));
	const auto* Plate = Mesh(TEXT("ArmoredBearPlate"));
	const auto* Wave = Mesh(TEXT("ArmoredBearWave"));
	auto* Enemy = Match.World->SpawnActor<ARealmUnit>(FVector(0.,1200.,0.), FRotator::ZeroRotator);
	Enemy->Initialize(1, TEXT("FED_U02"));
	Rig->Present(.3f, true, 0, 651);
	TestTrue(TEXT("Caster raises muzzle and opens jaw"), Head->GetRelativeRotation().Pitch > 25.
		&& Jaw->GetRelativeRotation().Pitch < -25.);
	Rig->Present(.01f, true, Enemy->GetEntityId(), 566);
	Rig->Present(.15f, true, Enemy->GetEntityId(), 566);
	TestTrue(TEXT("Armor recoils and paws lift before impact"), FMath::Abs(Plate->GetRelativeLocation().Y) > 100.
		&& Mesh(TEXT("ArmoredBearPaw"))->GetRelativeLocation().Z > 120. && !Wave->IsVisible());
	Rig->Present(.15f, false, 0, 566);
	TestTrue(TEXT("Paws land and wave travels toward target"), Wave->IsVisible()
		&& Wave->GetComponentLocation().Y > 196. && FMath::Abs(Wave->GetComponentLocation().X) < .1);
	Rig->Present(.5f, false, 0, 566);
	TestTrue(TEXT("Wave, shoulder and jaw recover"), !Wave->IsVisible() && Jaw->GetRelativeRotation().IsNearlyZero()
		&& FMath::IsNearlyEqual(FMath::Abs(Plate->GetRelativeLocation().Y), 93.));
	for (const double Y : {2050., 0.})
	{
		Unit->SetActorLocation(FVector(0., Y, Y ? FRealmRoadGraph::SurfaceZ(Y) : 0.));
		Rig->Present(.4f, false, 0, 566);
		for (auto* Foot : Parts(TEXT("ArmoredBearPaw")))
		{
			const FVector Ankle = CastChecked<UStaticMeshComponent>(Foot)->GetComponentLocation();
			TestTrue(TEXT("Feet follow ramp or stay below bridge"),
				FMath::IsNearlyEqual(Ankle.Z - 66., Y ? FRealmRoadGraph::SurfaceZ(Ankle.Y) : 0., .1));
		}
	}
	return true;
}

#endif
