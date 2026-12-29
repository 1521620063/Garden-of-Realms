#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmFamiliarVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFamiliarArt, "GardenOfRealms.Art.ArcaneFamiliar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmFamiliarArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	ARealmEntity* Unit = nullptr;
	for (uint32 Id : Match.Registry->OwnedIds(0))
	{
		auto* Actor = Match.Registry->Find(Id);
		if (Actor && Actor->GetDefinitionId() == TEXT("ARC_U02"))
		{
			Unit = Actor;
			break;
		}
	}
	if (!TestNotNull(TEXT("Starting familiar"), Unit))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Paired ears, four paws, balance tail and independent pupil"),
		Parts(TEXT("FamiliarEar")).Num() == 2 && Parts(TEXT("FamiliarPaw")).Num() == 4
		&& Parts(TEXT("FamiliarTail")).Num() == 1 && Parts(TEXT("FamiliarEye")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs, no picking collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U02_Mesh.ARC_U02_Mesh"));
	const auto* Sensor = Mesh ? Mesh->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Muzzle = Mesh ? Mesh->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Eye and beam originate in front of the head"), Sensor && Muzzle
		&& Sensor->RelativeLocation.Equals(FVector(123.,0.,119.), .1)
		&& Muzzle->RelativeLocation.Equals(FVector(151.,0.,119.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmFamiliarVisual>();
	if (!TestNotNull(TEXT("Animated familiar"), Rig))
	{
		return false;
	}
	const auto* Ear = CastChecked<UStaticMeshComponent>(Parts(TEXT("FamiliarEar"))[0]);
	const auto* Tail = CastChecked<UStaticMeshComponent>(Parts(TEXT("FamiliarTail"))[0]);
	const auto* Eye = CastChecked<UStaticMeshComponent>(Parts(TEXT("FamiliarEye"))[0]);
	Rig->Present(.25f, false, false, 125);
	TestTrue(TEXT("Idle sweep"), FMath::Abs(Eye->GetRelativeRotation().Yaw) > 5.);
	Unit->AddActorWorldOffset({0.,65.,0.});
	Rig->Present(.1f, false, false, 125);
	TestTrue(TEXT("Turns into the hop and balances"), Rig->GetForwardVector().Y > .99
		&& Tail->GetRelativeRotation().Pitch > 10.);
	Rig->Present(.3f, true, false, 125);
	TestTrue(TEXT("Illuminating pose"), FMath::Abs(Ear->GetRelativeRotation().Roll) > 40.
		&& Eye->GetRelativeRotation().Pitch < -20.);
	Rig->Present(.3f, false, true, 95);
	TestTrue(TEXT("Fold ears under fire"), Ear->GetRelativeRotation().Pitch > 40.);
	Rig->Present(.5f, false, false, 95);
	TestTrue(TEXT("Recover after impact"), FMath::Abs(Ear->GetRelativeRotation().Pitch) < 1.
		&& FMath::Abs(Ear->GetRelativeRotation().Roll) < 6.);
	return true;
}

#endif
