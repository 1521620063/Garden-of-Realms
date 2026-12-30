#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArchmageRig, "GardenOfRealms.Art.ArchmageRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArchmageRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"),Data))
	{
		return false;
	}
	FResearchMatch Battle(Data,TEXT("ARC"));
	for (bool bSpace : {true,false})
	{
		const FString Key = bSpace ? TEXT("ARC_U12") : TEXT("ARC_U13");
		const FVector At(4200.,bSpace ? 3100. : 4000.,0.);
		auto* Unit = Battle.World->SpawnActor<ARealmUnit>(At,FRotator::ZeroRotator);
		Unit->Initialize(0,FName(*Key));
		FRealmBlockout::Dress(Unit,Data);
		auto Part = [Unit](FName Tag)
		{
			const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
			return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
		};
		auto* Body = Part(TEXT("ScholarBody"));
		if (!TestTrue(Key + TEXT(" has a rig with both hands"),Body && Part(TEXT("ScholarPalmL")) && Part(TEXT("ScholarPalmR"))))
		{
			continue;
		}
		const FString HullPath = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s_Mesh.%s_Mesh"),*Key,*Key);
		auto* Hull = LoadObject<UStaticMesh>(nullptr,*HullPath);
		TestTrue(Key + TEXT(" complete hull"), Hull && Hull->GetNumLODs() == 3 && FMath::Abs(Hull->GetBoundingBox().Min.Z) < .2
			&& Hull->FindSocket(bSpace ? TEXT("Focus") : TEXT("StaffTip")));
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Unit))
		{
			TestTrue(Key + TEXT(" decorative meshes stay non-blocking"),Mesh->GetStaticMesh()
				&& Mesh->GetStaticMesh()->GetNumLODs() == 3 && !Mesh->CanEverAffectNavigation()
				&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
		const int32 Stripe = Body->GetMaterialIndex(TEXT("lamp"));
		TestTrue(Key + TEXT(" seat color applied"), Stripe != INDEX_NONE && Body->GetMaterial(Stripe)
			&& Body->GetMaterial(Stripe) != Body->GetStaticMesh()->GetMaterial(Stripe));
		if (bSpace)
		{
			const auto* Ring = Part(TEXT("ScholarOrbit"));
			const auto* Inner = Part(TEXT("ScholarMeridian"));
			const auto* Focus = Part(TEXT("ScholarFocus"));
			const auto* Exit = Part(TEXT("ScholarExit"));
			TestTrue(TEXT("Two open rings surrounding a spear, no idle gate"),Ring && Inner && Focus && Exit
				&& Ring->Bounds.SphereRadius > 70. && Inner->Bounds.SphereRadius > 60.
				&& Focus->GetComponentLocation().X > At.X + 50. && !Exit->IsVisible());
		}
		else
		{
			auto* Staff = Part(TEXT("ScholarStaff"));
			auto* Crown = Part(TEXT("ScholarCrown"));
			TestTrue(TEXT("Intact staff, upper joint seated and gripped with two hands"),Staff && Crown
				&& Staff->GetSocketLocation(TEXT("Break")).Equals(Crown->GetComponentLocation(),.2)
				&& Staff->GetSocketLocation(TEXT("Grip")).Equals(Part(TEXT("ScholarPalmR"))->GetComponentLocation(),.2)
				&& Staff->GetSocketLocation(TEXT("Support")).Equals(Part(TEXT("ScholarPalmL"))->GetComponentLocation(),.2));
			const auto Stones = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(),TEXT("ScholarShard"));
			TestEqual(TEXT("Three shoulder crystals"),Stones.Num(),3);
			for (int32 I = 0; I < Stones.Num(); ++I)
			{
				const auto* Gem = CastChecked<UStaticMeshComponent>(Stones[I]);
				for (int32 J = 0; J < I; ++J)
				{
					TestTrue(TEXT("Crystals separate in projection"),FVector::Dist2D(Gem->GetComponentLocation(),
						CastChecked<UStaticMeshComponent>(Stones[J])->GetComponentLocation()) > 80.);
				}
			}
		}
	}
	return true;
}

#endif
