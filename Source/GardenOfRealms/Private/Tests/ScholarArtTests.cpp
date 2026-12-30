#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScholarsArt, "GardenOfRealms.Art.ArcaneScholars",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmScholarsArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Battle(Data, TEXT("ARC"));
	for (int32 Kind = 3; Kind <= 5; ++Kind)
	{
		const auto Code = FString::Printf(TEXT("ARC_U0%d"), Kind);
		const FVector Start(4200., Kind * 430., 0.);
		auto* Unit = Battle.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
		Unit->Initialize(0, FName(*Code));
		FRealmBlockout::Dress(Unit, Data);
		auto Part = [Unit](FName Tag)
		{
			const auto Found = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
		};
		auto* Head = Part(TEXT("ScholarHead"));
		auto* Staff = Part(TEXT("ScholarStaff"));
		auto* Body = Part(TEXT("ScholarBody"));
		if (!TestTrue(Code + TEXT(" articulated scholar"), Body && Head && Staff
			&& Part(TEXT("ScholarBootR")) && Part(TEXT("ScholarBootL"))))
		{
			continue;
		}
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s_Mesh.%s_Mesh"), *Code, *Code);
		const auto* Hull = LoadObject<UStaticMesh>(nullptr,*Path);
		const auto* Tip = Hull ? Hull->FindSocket(TEXT("StaffTip")) : nullptr;
		TestTrue(Code + TEXT(" grounded hull with matching staff socket"), Tip && Hull->GetNumLODs() == 3
			&& FMath::Abs(Hull->GetBoundingBox().Min.Z) < .2 && Staff->DoesSocketExist(TEXT("StaffTip"))
			&& Staff->GetSocketLocation(TEXT("StaffTip")).Equals(Start + Tip->RelativeLocation, .5));
		const int32 Stripe = Body->GetMaterialIndex(TEXT("lamp"));
		TestTrue(Code + TEXT(" seat mantle"), Stripe != INDEX_NONE && Body->GetMaterial(Stripe)
			&& Body->GetMaterial(Stripe) != Body->GetStaticMesh()->GetMaterial(Stripe));
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Unit))
		{
			TestTrue(Code + TEXT(" three LODs and no extra click or path obstacles"), Mesh->GetStaticMesh()
				&& Mesh->GetStaticMesh()->GetNumLODs() == 3 && !Mesh->CanEverAffectNavigation()
				&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
		const FVector Point = Staff->GetSocketLocation(TEXT("StaffTip")) - Start;
		if (Kind == 3)
		{
			TestTrue(TEXT("Round brim and short wand"), Head->Bounds.BoxExtent.Y > 50. && Point.Z < 220.
				&& Part(TEXT("ScholarDrop")));
		}
		else if (Kind == 4)
		{
			TestTrue(TEXT("Forward diamond"), Point.X > 140. && Point.Z > 195. && !Part(TEXT("ScholarForkR")));
		}
		else
		{
			auto* Left = Part(TEXT("ScholarForkL"));
			auto* Right = Part(TEXT("ScholarForkR"));
			TestTrue(TEXT("High open fork"), Left && Right && Point.Z > 295.
				&& Right->Bounds.Origin.Y - Left->Bounds.Origin.Y > 30.);
		}
	}
	return true;
}

#endif
