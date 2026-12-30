#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmBlackKnightVisual.h"
#include "Navigation/RealmRoadGraph.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBlackKnightArt, "GardenOfRealms.Art.EternalNightBlackKnight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBlackKnightArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("NGT_U06"));
	Unit->SetMaxHealth(564);
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Four armored hooves, rider, coffin shield, closing ribs and hooked spike"),
		Parts(TEXT("BlackKnightHoof")).Num() == 4 && Parts(TEXT("BlackKnightThigh")).Num() == 4
		&& Parts(TEXT("BlackKnightRider")).Num() == 1 && Parts(TEXT("BlackKnightShield")).Num() == 1
		&& Parts(TEXT("BlackKnightRib")).Num() == 6 && Parts(TEXT("BlackKnightSpike")).Num() == 1
		&& Parts(TEXT("BlackKnightCorner")).Num() == 1))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U06_Mesh.NGT_U06_Mesh"));
	const auto* Shield = Hull ? Hull->FindSocket(TEXT("Shield")) : nullptr;
	const auto* Hand = Hull ? Hull->FindSocket(TEXT("Hand_R")) : nullptr;
	TestTrue(TEXT("Shield and weapon grip match saddle"), Shield && Hand
		&& Shield->RelativeLocation.Equals(FVector(53.,-108.,247.), .1)
		&& Hand->RelativeLocation.Equals(FVector(57.,55.,251.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmBlackKnightVisual>();
	if (!TestNotNull(TEXT("Mounted rig"), Rig))
	{
		return false;
	}
	auto First = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Plate = First(TEXT("BlackKnightShield"));
	const auto* Rib = First(TEXT("BlackKnightRib"));
	const auto* Corner = First(TEXT("BlackKnightCorner"));
	const auto* Spike = First(TEXT("BlackKnightSpike"));
	const FVector Rest = Plate->GetRelativeLocation();
	Rig->Present(.4f, 225, 133, 0, 564);
	TestTrue(TEXT("Guard turns shield and wraps ribs"), Plate->GetRelativeRotation().Yaw > 30.
		&& Rib->GetRelativeRotation().Yaw < -35.);
	Rig->Present(.1f, 145, 131, 1, 564);
	TestTrue(TEXT("Impact opens corner"), Corner->GetRelativeRotation().Pitch < -25.);
	Rig->Present(.35f, 145, 2, 1, 564);
	TestTrue(TEXT("Hook travels beyond muzzle"), Spike->GetRelativeLocation().X > 300.);
	Rig->Present(.1f, 0, 0, 0, 564);
	TestTrue(TEXT("Expiry retracts without a hit"), Corner->GetRelativeRotation().IsNearlyZero()
		&& Rib->GetRelativeRotation().Yaw <= 0.);
	Rig->Present(.4f, 0, 0, 0, 564);
	TestTrue(TEXT("Shield sits back at socket"), Plate->GetRelativeLocation().Equals(Rest)
		&& Rib->GetRelativeRotation().IsNearlyZero() && Spike->GetRelativeScale3D().Equals(FVector::OneVector));
	Rig->Present(.4f, 160, 128, 0, 564);
	Rig->Present(.05f, 0, 0, 0, 564);
	TestTrue(TEXT("Exact shield depletion flares ribs"), Rib->GetRelativeRotation().Yaw > 20.);
	for (const double Y : {2050., 0.})
	{
		Unit->SetActorLocation(FVector(0., Y, Y ? FRealmRoadGraph::SurfaceZ(Y) : 0.));
		Rig->Present(.4f, 0, 0, 0, 564);
		for (auto* Foot : Parts(TEXT("BlackKnightHoof")))
		{
			const FVector Ankle = CastChecked<UStaticMeshComponent>(Foot)->GetComponentLocation();
			TestTrue(TEXT("Hooves follow ramp or stay below bridge"),
				FMath::IsNearlyEqual(Ankle.Z - 65., Y ? FRealmRoadGraph::SurfaceZ(Ankle.Y) : 0., .1));
		}
	}
	return true;
}

#endif
