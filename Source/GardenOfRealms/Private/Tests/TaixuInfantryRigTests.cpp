#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmTaixuInfantryVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuInfantryRig, "GardenOfRealms.Art.TaixuInfantryRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuInfantryRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	for (FName Id : {FName("TAI_U03"), FName("TAI_U04"), FName("TAI_U05")})
	{
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
		Unit->Initialize(0, Id);
		Unit->SetMaxHealth(Data->GetCatalog().FindUnit(Id)->Health);
		FRealmBlockout::Dress(Unit, Data);
		auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
		const bool bThunder = Id == TEXT("TAI_U05");
		const bool bLight = Id == TEXT("TAI_U03");
		if (!TestTrue(Id.ToString() + TEXT(" articulated rig"), Parts(TEXT("TaixuBody")).Num() == 1
			&& Parts(TEXT("TaixuPalm")).Num() == 1 && Parts(TEXT("TaixuPalmFar")).Num() == 1
			&& Parts(TEXT("TaixuBoot")).Num() == 2 && Parts(TEXT("TaixuBlade")).Num() == (bThunder ? 0 : 1)
			&& Parts(TEXT("TaixuSeal")).Num() == (bThunder ? 2 : 0)
			&& Parts(TEXT("TaixuSheath")).Num() == (bLight ? 1 : 0)))
		{
			continue;
		}
		const auto* Body = CastChecked<UStaticMeshComponent>(Parts(TEXT("TaixuBody"))[0]);
		const int32 Slot = Body->GetStaticMesh()->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Team color on shoulders"), Slot >= 0 && Body->GetMaterial(Slot)
			&& Body->GetMaterial(Slot) != Body->GetStaticMesh()->GetMaterial(Slot));
		auto* Rig = Unit->FindComponentByClass<URealmTaixuInfantryVisual>();
		if (!TestNotNull(TEXT("Motion controller"), Rig))
		{
			continue;
		}
		auto Part = [&](FName Tag, int32 Index = 0)
		{
			return CastChecked<UStaticMeshComponent>(Parts(Tag)[Index]);
		};
		auto* Weapon = Part(bThunder ? TEXT("TaixuSeal") : TEXT("TaixuBlade"));
		Rig->Present(.1f, 0, 0, 120);
		Unit->AddActorWorldOffset({0.,80.,0.});
		Rig->Present(.21f, 0, 0, 120);
		TestTrue(TEXT("Turns into the stride"), Rig->GetForwardVector().Y > .99
			&& FMath::Abs(Part(TEXT("TaixuThigh"))->GetRelativeRotation().Pitch) > 18.);
		if (bLight)
		{
			TestTrue(TEXT("Tip travels inside scabbard"), FVector::Dist(Weapon->GetSocketLocation(TEXT("SwordTip")),
				Part(TEXT("TaixuSheath"))->GetComponentTransform().TransformPosition({-151.,0.,-48.32})) < 8.);
		}
		Rig->Present(.35f, 0, 0, 120);
		const uint32 Enemy = Match.Harvest->GetCore(1);
		Rig->Present(.01f, Enemy, 0, 120);
		Rig->Present(.3f, Enemy, 0, 120);
		if (bThunder)
		{
			const double Span = FVector::Dist(Weapon->GetComponentLocation(), Part(TEXT("TaixuSeal"),1)->GetComponentLocation());
			TestTrue(TEXT("Raised pair closes on attack"), Span < 110. && Span > 45. && Weapon->GetRelativeLocation().Z > 145.);
		}
		else
		{
			const FVector Tip = Rig->GetComponentTransform().InverseTransformPosition(Weapon->GetSocketLocation(TEXT("SwordTip")));
			TestTrue(TEXT("Drawn blade reaches forward"), Tip.X > 180. && Tip.Z > 70.);
			auto Palm = [&](FName Tag, FVector Hold) { return Part(Tag)->GetComponentTransform().TransformPosition(Hold); };
			TestTrue(TEXT("Sword stays in hand"), Weapon->GetComponentLocation().Equals(
				Palm(TEXT("TaixuPalm"), bLight ? FVector(36.,1.,-14.) : FVector(29.,-37.,18.)), .2));
			if (!bLight)
			{
				TestTrue(TEXT("Two handed thrust"), Weapon->GetComponentTransform().TransformPosition({-10.,-20.,-25.})
					.Equals(Palm(TEXT("TaixuPalmFar"), {26.,40.,3.}), .2));
			}
		}
		Rig->Present(.9f, 0, 0, 90);
		TestTrue(TEXT("Shoulder hit"), FMath::Abs(Body->GetRelativeRotation().Roll) > 10.);
		Rig->Present(.5f, 0, 0, 90);
		TestTrue(TEXT("Recovers"), FMath::Abs(Body->GetRelativeRotation().Roll) < 1.);
		Rig->Present(.01f, 0, 9001, 90);
		Rig->Present(.3f, 0, 9001, 90);
		TestTrue(TEXT("Cast direction from visible cue"), Rig->GetForwardVector().Y > .99);
		Rig->Wreck();
		TestFalse(TEXT("Disabled after visible loss"), Rig->IsVisible());
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Unit))
		{
			TestTrue(TEXT("Three detail levels and no collision"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
		}
	}
	return true;
}

#endif
