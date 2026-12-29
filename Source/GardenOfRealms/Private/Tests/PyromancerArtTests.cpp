#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmPyromancerVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPyromancerArt, "GardenOfRealms.Art.ArcanePyromancer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmPyromancerArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	auto* Mage = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Mage->Initialize(0, TEXT("ARC_U08"));
	Mage->SetMaxHealth(266);
	FRealmBlockout::Dress(Mage, Data);
	auto Parts = [Mage](FName Tag) { return Mage->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Split stone dais, sleeves, trailing hem and fire focus"),
		Parts(TEXT("PyreDais")).Num() == 2 && Parts(TEXT("PyreSleeve")).Num() == 2
		&& Parts(TEXT("PyreHem")).Num() == 1 && Parts(TEXT("PyreCore")).Num() == 1
		&& Parts(TEXT("PyreBody")).Num() == 1))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Mage))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U08_Mesh.ARC_U08_Mesh"));
	const auto* Focus = Hull ? Hull->FindSocket(TEXT("Focus")) : nullptr;
	TestTrue(TEXT("Focus above the hood"), Focus && Focus->RelativeLocation.Equals(FVector(99.,0.,392.), .1));
	auto* Rig = Mage->FindComponentByClass<URealmPyromancerVisual>();
	if (!TestNotNull(TEXT("Mage rig"), Rig))
	{
		return false;
	}
	auto Piece = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Ember = Piece(TEXT("PyreCore"));
	const auto* Sleeve = Piece(TEXT("PyreSleeve"));
	Rig->Present(.1f, 344, 0, 266);
	Rig->Present(.3f, 338, 0, 266);
	TestTrue(TEXT("Saved cooldown does not replay cast"), Ember->GetRelativeLocation().Z < 410.);
	Rig->Present(.1f, 0, 0, 266);
	Rig->Present(.05f, 520, 0, 266);
	Rig->Present(.2f, 516, 0, 266);
	TestTrue(TEXT("Hands lift focus"), Sleeve->GetRelativeRotation().Pitch > 18. && Ember->GetRelativeLocation().Z > 416.);
	Rig->Present(.24f, 511, 0, 266);
	TestTrue(TEXT("Hands press as ember rises"), Sleeve->GetRelativeRotation().Pitch < -25. && Ember->GetRelativeLocation().Z > 600.);
	Rig->Present(.8f, 495, 0, 266);
	TestTrue(TEXT("Focus restored at the hands"), FMath::IsNearlyEqual(Ember->GetRelativeLocation().X, 99., .1)
		&& Ember->GetRelativeLocation().Z < 410. && Ember->GetRelativeScale3D().X > .99);
	return true;
}

#endif
