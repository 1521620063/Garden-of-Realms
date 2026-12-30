#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpecialistsArt, "GardenOfRealms.Art.ArcaneSpecialists",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpecialistsArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Battle(Data, TEXT("ARC"));
	for (int32 Kind = 7; Kind <= 9; Kind += 2)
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
		auto* Head = Part(TEXT("SpecialistHead"));
		auto* Body = Part(TEXT("SpecialistBody"));
		if (!TestTrue(Code + TEXT(" independent limbs and head"), Body && Head && Part(TEXT("SpecialistBootR"))
			&& Part(TEXT("SpecialistBootL")) && Part(TEXT("SpecialistPalmL")) && Part(TEXT("SpecialistPalmR"))))
		{
			continue;
		}
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s_Mesh.%s_Mesh"), *Code, *Code);
		const auto* Hull = LoadObject<UStaticMesh>(nullptr,*Path);
		if (!TestTrue(Code + TEXT(" grounded hull with LODs"), Hull && Hull->GetNumLODs() == 3
			&& FMath::Abs(Hull->GetBoundingBox().Min.Z) < .2))
		{
			continue;
		}
		const int32 Stripe = Body->GetMaterialIndex(TEXT("lamp"));
		TestTrue(Code + TEXT(" seat mantle"), Stripe != INDEX_NONE && Body->GetMaterial(Stripe)
			&& Body->GetMaterial(Stripe) != Body->GetStaticMesh()->GetMaterial(Stripe));
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Unit))
		{
			TestTrue(Code + TEXT(" three LODs and no extra click or path obstacles"), Mesh->GetStaticMesh()
				&& Mesh->GetStaticMesh()->GetNumLODs() == 3 && !Mesh->CanEverAffectNavigation()
				&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
		if (Kind == 7)
		{
			for (bool bRight : {false, true})
			{
				const auto* Anchor = Hull->FindSocket(bRight ? TEXT("Hand_R") : TEXT("Hand_L"));
				auto* Edge = Part(bRight ? TEXT("SpecialistBladeR") : TEXT("SpecialistBladeL"));
				TestTrue(TEXT("Wrist blades extend outwards"), Anchor && Edge
					&& Edge->GetComponentLocation().Equals(Start + Anchor->RelativeLocation,.2)
					&& (Edge->Bounds.Origin.Y - Start.Y) * (bRight ? 1. : -1.) > 60.);
			}
		}
		else
		{
			const auto* Anchor = Hull->FindSocket(TEXT("Book"));
			auto* Spine = Part(TEXT("SpecialistSpine"));
			auto* Left = Part(TEXT("SpecialistLeafL"));
			auto* Right = Part(TEXT("SpecialistLeafR"));
			auto* Link = Part(TEXT("SpecialistLink"));
			TestTrue(TEXT("Bound white leaves and inactive link"), Anchor && Spine && Left && Right && Link
				&& Spine->GetComponentLocation().Equals(Start + Anchor->RelativeLocation,.2)
				&& Right->Bounds.Origin.Y - Left->Bounds.Origin.Y > 40. && !Link->IsVisible());
		}
	}
	return true;
}

#endif
