#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmGolemVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmGolemArt, "GardenOfRealms.Art.ArcaneGolem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmGolemArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("ARC_U06"));
	Unit->SetMaxHealth(558);
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Stone shoulders, paired seals, wedge and feet"),
		Parts(TEXT("GolemShoulder")).Num() == 2 && Parts(TEXT("GolemFist")).Num() == 2
		&& Parts(TEXT("GolemRing")).Num() == 2 && Parts(TEXT("GolemFoot")).Num() == 2
		&& Parts(TEXT("GolemWedge")).Num() == 1 && Parts(TEXT("GolemSeal")).Num() == 1
		&& Parts(TEXT("GolemPlate")).Num() == 2))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U06_Mesh.ARC_U06_Mesh"));
	const auto* Fist = Hull ? Hull->FindSocket(TEXT("Fist")) : nullptr;
	TestTrue(TEXT("Firing plane beyond the chest"), Fist && Fist->RelativeLocation.Equals(FVector(160.,0.,250.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmGolemVisual>();
	if (!TestNotNull(TEXT("Golem rig"), Rig))
	{
		return false;
	}
	auto Piece = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Plate = Piece(TEXT("GolemPlate"));
	const auto* Seal = Piece(TEXT("GolemSeal"));
	TestFalse(TEXT("Idle seal dark"), Seal->IsVisible());
	Rig->Present(.1f, true, false, 0, 558);
	TestTrue(TEXT("Armed without blocking"), Seal->IsVisible() && FMath::Abs(Plate->GetRelativeLocation().Y) > 75.);
	Rig->Present(.1f, false, true, 0, 508);
	TestTrue(TEXT("First impact seats the armor"), Seal->IsVisible() && FMath::Abs(Plate->GetRelativeLocation().Y) < 60.);
	Rig->Present(.1f, false, false, Match.Harvest->GetCore(1), 508);
	Rig->Present(.2f, false, false, 0, 508);
	TestTrue(TEXT("Both fists join and wedge passes through rings"), !Seal->IsVisible()
		&& FMath::Abs(Piece(TEXT("GolemFist"))->GetRelativeLocation().Y) < 70.
		&& Piece(TEXT("GolemWedge"))->IsVisible() && Piece(TEXT("GolemRing"))->IsVisible());
	Rig->Present(.7f, false, false, 0, 508);
	TestTrue(TEXT("Volley clears"), !Piece(TEXT("GolemWedge"))->IsVisible()
		&& !Piece(TEXT("GolemRing"))->IsVisible() && FMath::Abs(Plate->GetRelativeLocation().Y) > 75.);
	return true;
}

#endif
