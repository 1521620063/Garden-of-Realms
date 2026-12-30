#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneFlightRig, "GardenOfRealms.Art.ArcaneFlightRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneFlightRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Battle(Data, TEXT("ARC"));
	for (bool bDragon : {false, true})
	{
		const FString Code = bDragon ? TEXT("ARC_U11") : TEXT("ARC_U10");
		auto* Unit = Battle.World->SpawnActor<ARealmUnit>(FVector(4200., bDragon ? 4500. : 3500., 1200.), FRotator::ZeroRotator);
		Unit->Initialize(0, FName(*Code));
		FRealmBlockout::Dress(Unit, Data);
		auto Part = [Unit](FName Tag)
		{
			const auto Matches = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Matches.Num() == 1 ? Cast<UStaticMeshComponent>(Matches[0]) : nullptr;
		};
		auto* Body = Part(TEXT("AerieBody"));
		if (!TestTrue(Code + TEXT(" articulated body and tail"), Body && Part(TEXT("AerieTail"))))
		{
			continue;
		}
		const int32 Stripe = Body->GetMaterialIndex(TEXT("lamp"));
		TestTrue(Code + TEXT(" seat color applied"), Stripe != INDEX_NONE && Body->GetMaterial(Stripe)
			&& Body->GetMaterial(Stripe) != Body->GetStaticMesh()->GetMaterial(Stripe));
		for (const bool bRight : {false, true})
		{
			const auto* Wing = Part(bRight ? TEXT("AerieWingR") : TEXT("AerieWingL"));
			const auto* Tip = Part(bRight ? TEXT("AerieTipR") : TEXT("AerieTipL"));
			TestTrue(Code + TEXT(" tip follows moving wrist"), Wing && Tip && Tip->GetAttachParent() == Wing
				&& Tip->GetComponentLocation().Equals(Wing->GetSocketLocation(TEXT("Wrist")), .2)
				&& (Tip->Bounds.Origin.Y - Body->Bounds.Origin.Y) * (bRight ? 1. : -1.) > 160.);
		}
		const auto* Source = Part(bDragon ? TEXT("AerieHead") : TEXT("AerieTalons"));
		const auto* Joint = bDragon ? Part(TEXT("AerieNeck")) : Body;
		const FVector Offset = bDragon ? FVector(261.,0.,108.) : FVector(100.,0.,14.);
		TestTrue(Code + TEXT(" weapon follows joint at reference pose"), Joint && Source && Source->GetAttachParent() == Joint
			&& Source->GetSocketLocation(bDragon ? TEXT("Mouth") : TEXT("Claw")).Equals(Unit->GetActorLocation() + Offset,.2));
		for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
		{
			TestTrue(Code + TEXT(" no extra click or path obstacles"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& !Piece->CanEverAffectNavigation());
		}
	}
	return true;
}

#endif
