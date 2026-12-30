#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmColossusRig, "GardenOfRealms.Art.ColossusRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmColossusRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Battle(Data, TEXT("ARC"));
	for (bool bTitan : {false, true})
	{
		const FString Key = bTitan ? TEXT("ARC_U15") : TEXT("ARC_U14");
		const FVector At(4200., bTitan ? 4400. : 3200., 0.);
		auto* Unit = Battle.World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator);
		Unit->Initialize(0, FName(*Key));
		FRealmBlockout::Dress(Unit, Data);
		FRealmBlockout::Dress(Unit, Data);
		auto Part = [Unit](FName Tag)
		{
			const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
		};
		auto* Body = Part(TEXT("ColossusBody"));
		auto* Arm = Part(TEXT("ColossusArmR"));
		if (!TestTrue(Key + TEXT(" one articulated body and two arms"), Body && Arm && Part(TEXT("ColossusArmL"))))
		{
			continue;
		}
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Unit))
		{
			TestTrue(Key + TEXT(" nonblocking decoration"), Mesh->GetStaticMesh()
				&& !Mesh->CanEverAffectNavigation() && Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
		const int32 Stripe = Body->GetMaterialIndex(TEXT("lamp"));
		TestTrue(Key + TEXT(" seat color"), Stripe != INDEX_NONE && Body->GetMaterial(Stripe)
			&& Body->GetMaterial(Stripe) != Body->GetStaticMesh()->GetMaterial(Stripe));
		for (const auto* Name : {TEXT("ColossusFootL"), TEXT("ColossusFootR")})
		{
			auto* Leg = Part(Name);
			TestTrue(Key + TEXT(" planted feet"), Leg && FMath::Abs(Leg->Bounds.Origin.Z - Leg->Bounds.BoxExtent.Z - At.Z) < .2);
		}
		if (bTitan)
		{
			auto* Core = Part(TEXT("ColossusCore"));
			auto* Gyro = Part(TEXT("ColossusGyro"));
			TestTrue(TEXT("Star inside gyro"), Core && Gyro && Core->GetSocketLocation(TEXT("Focus")).Equals(Gyro->GetComponentLocation(), .2));
			TestTrue(TEXT("Two crowns and horizontal belt"), Part(TEXT("ColossusCrownA")) && Part(TEXT("ColossusCrownB"))
				&& Part(TEXT("ColossusWaist")) && Part(TEXT("ColossusWaist"))->GetUpVector().Equals(FVector::UpVector));
			TestTrue(TEXT("Emitter on right"), Arm->GetSocketLocation(TEXT("Emitter")).Y > At.Y + 160.);
		}
		else
		{
			auto* Shield = Part(TEXT("ColossusShield"));
			auto* Spear = Part(TEXT("ColossusSpear"));
			TestTrue(TEXT("Left shield and seated right spear"), Shield && Spear
				&& Shield->GetSocketLocation(TEXT("Shield")).Y < At.Y - 120.
				&& Arm->GetSocketLocation(TEXT("Fist")).Equals(Spear->GetComponentLocation(), .2));
		}
	}
	return true;
}

#endif
