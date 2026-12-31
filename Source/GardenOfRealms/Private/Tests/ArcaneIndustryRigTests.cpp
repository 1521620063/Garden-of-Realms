#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneIndustryRig, "GardenOfRealms.Art.ArcaneIndustryRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneIndustryRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	for (bool bLibrary : {true, false})
	{
		const FVector Center(4200., bLibrary ? -6600. : -7800., 0.);
		auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Site->Initialize(0, bLibrary ? TEXT("ARC_B06") : TEXT("ARC_B07"));
		Site->SetMaxHealth(bLibrary ? 1350 : 2100);
		FRealmBlockout::Dress(Site, Data);
		FRealmBlockout::Dress(Site, Data);
		auto Part = [&](FName Tag)
		{
			const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
		};
		const auto* Base = Part(bLibrary ? TEXT("ArchiveHallBase") : TEXT("GolemWorksBase"));
		if (!TestNotNull(bLibrary ? TEXT("Unique archive") : TEXT("Unique workshop"), Base))
		{
			continue;
		}
		const int32 Slot = Base->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Applied team inlay"), Slot != INDEX_NONE && Base->GetMaterial(Slot)
			&& Base->GetMaterial(Slot) != Base->GetStaticMesh()->GetMaterial(Slot));
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Site))
		{
			TestTrue(TEXT("Cosmetic meshes have no gameplay footprint"), Mesh->GetStaticMesh()
				&& !Mesh->CanEverAffectNavigation() && Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
		if (bLibrary)
		{
			auto* Wheel = Part(TEXT("ArchiveHallWheel"));
			auto* Left = Part(TEXT("ArchiveHallPageL"));
			auto* Right = Part(TEXT("ArchiveHallPageR"));
			auto* Ribbon = Part(TEXT("ArchiveHallBookmark"));
			if (!TestTrue(TEXT("Book attached to its axle"), Wheel && Left && Right && Ribbon
				&& Wheel->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Lab")), .1)
				&& Left->GetAttachParent() == Wheel && Right->GetAttachParent() == Wheel
				&& Ribbon->GetAttachParent() == Wheel))
			{
				continue;
			}
			TestTrue(TEXT("Both pages share the top spine"), Left->GetRelativeLocation().Equals({0.,47.,228.}, .1)
				&& Right->GetRelativeLocation().Equals(Left->GetRelativeLocation(), .1));
			TestTrue(TEXT("Book faces the default camera from above"), Wheel->GetRightVector().X < -.55
				&& Wheel->GetRightVector().Z > .28);
			Wheel->SetRelativeRotation(FRotator(90.,0.,0.));
			TestTrue(TEXT("Spine rotates with the wheel"), Left->GetComponentLocation().Equals(
				Center + FVector(-228.,47.,588.), .1));
			for (int32 I = 0; I < 8; ++I)
			{
				const auto* Shelf = Part(FName(*FString::Printf(TEXT("ArchiveHallShelf%d"), I)));
				TestTrue(TEXT("Shelf lies on gallery circumference"), Shelf
					&& FMath::IsNearlyEqual(Shelf->GetRelativeLocation().Size2D(),247.,.1));
			}
		}
		else
		{
			const auto* Hoop = Part(TEXT("GolemWorksHoop"));
			const auto* Block = Part(TEXT("GolemWorksBlock"));
			TestTrue(TEXT("Block hangs beneath the axle"), Hoop && Block
				&& Hoop->GetComponentLocation().Equals(Center + FVector(0.,0.,761.), .1)
				&& Block->GetComponentLocation().Equals(Center + FVector(0.,0.,530.), .1));
			const FVector Exit = Base->GetSocketLocation(TEXT("Exit"));
			TestTrue(TEXT("Exit clear of sliding doors"), Exit.Equals(Center + FVector(0.,650.,0.), .1));
			for (const int32 Side : {-1, 1})
			{
				const auto* Hand = Part(Side < 0 ? TEXT("GolemWorksHandL") : TEXT("GolemWorksHandR"));
				const auto* Gate = Part(Side < 0 ? TEXT("GolemWorksGateL") : TEXT("GolemWorksGateR"));
				TestTrue(TEXT("Opposing wrists read across the screen, gates stay aligned with exit"), Hand && Gate
					&& Hand->GetRelativeLocation().Equals(FVector(Side*366.,149.,530.), .1)
					&& Side * (Hand->GetComponentLocation().Y - Center.Y) > 185.
					&& Gate->GetComponentLocation().Equals(Center + FVector(Side*82.,202.,164.), .1));
			}
		}
	}
	return true;
}

#endif
