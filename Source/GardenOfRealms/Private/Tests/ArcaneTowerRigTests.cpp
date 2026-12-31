#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneTowerRig, "GardenOfRealms.Art.ArcaneTowerRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneTowerRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	for (bool bStore : {true, false})
	{
		const FVector Center(4200., bStore ? -6600. : -7400., 0.);
		auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Site->Initialize(0, bStore ? TEXT("ARC_B04") : TEXT("ARC_B05"));
		Site->SetMaxHealth(bStore ? 950 : 820);
		FRealmBlockout::Dress(Site, Data);
		FRealmBlockout::Dress(Site, Data);
		auto Parts = [Site](FName Tag) { return Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
		auto Piece = [&](FName Tag)
		{
			const auto Found = Parts(Tag);
			return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
		};
		const auto* Base = Piece(bStore ? TEXT("ReservoirBase") : TEXT("PrismBase"));
		if (!TestNotNull(bStore ? TEXT("One reservoir rig") : TEXT("One prism rig"), Base))
		{
			continue;
		}
		const int32 Inlay = Base->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Team material applied"), Inlay != INDEX_NONE && Base->GetMaterial(Inlay)
			&& Base->GetMaterial(Inlay) != Base->GetStaticMesh()->GetMaterial(Inlay));
		for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Site))
		{
			TestTrue(TEXT("Visual only with three LODs"), Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3
				&& !Part->CanEverAffectNavigation() && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
		if (bStore)
		{
			const auto* Dial = Piece(TEXT("ReservoirDial"));
			TestTrue(TEXT("Dial on storage axis"), Dial && Dial->GetComponentLocation().Equals(
				Base->GetSocketLocation(TEXT("Reservoir")), .1));
			const auto Gauges = Parts(TEXT("ReservoirGauge"));
			TestTrue(TEXT("Thirty private divisions hidden on assembly"), Gauges.Num() == 30
				&& !Gauges.ContainsByPredicate([](const auto* Entry) { return CastChecked<UStaticMeshComponent>(Entry)->IsVisible(); }));
			for (int32 I = 0; I < 3; ++I)
			{
				const auto* Mirror = Piece(FName(*FString::Printf(TEXT("ReservoirMirror%d"), I)));
				const auto* Ring = Piece(FName(*FString::Printf(TEXT("ReservoirRing%d"), I)));
				const auto* Face = Piece(FName(*FString::Printf(TEXT("ReservoirSymbol%d"), I)));
				TestTrue(TEXT("Independent raised mirrors with outward-facing signs"), Ring && Mirror && Face
					&& Face->GetAttachParent() == Mirror && Face->GetRightVector().Z > .65
					&& FVector::DotProduct(Face->GetRightVector(), Mirror->GetRelativeLocation().GetSafeNormal2D()) > .65
					&& FMath::IsNearlyEqual(Face->GetRelativeLocation().Size(),22.,.1));
			}
		}
		else
		{
			auto* Table = Piece(TEXT("PrismTurntable"));
			const auto* Lens = Piece(TEXT("PrismLens"));
			const auto* Beam = Piece(TEXT("PrismBeam"));
			if (!TestTrue(TEXT("Rotating optics with no resting beam"), Table && Lens && Beam && !Beam->IsVisible()))
			{
				continue;
			}
			TestTrue(TEXT("Forward outlet"), Lens->GetSocketLocation(TEXT("Muzzle")).Equals(Center + FVector(156.,0.,290.),.1));
			Table->SetRelativeRotation(FRotator(0.,90.,0.));
			TestTrue(TEXT("Muzzle follows bearing"), Lens->GetSocketLocation(TEXT("Muzzle")).Equals(Center + FVector(0.,156.,290.),.1));
			for (int32 I = 0; I < 3; ++I)
			{
				const auto* Facet = Piece(FName(*FString::Printf(TEXT("PrismFacet%d"), I)));
				TestTrue(TEXT("Crystal rides turntable"), Facet && Facet->GetAttachParent() == Table);
			}
		}
	}
	return true;
}

#endif
