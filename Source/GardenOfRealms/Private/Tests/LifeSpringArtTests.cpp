#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpringModel, "GardenOfRealms.Art.LifeSpring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpringModel::RunTest(const FString& Parameters)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_B04_Mesh.EMR_B04_Mesh"));
	if (!TestNotNull(TEXT("Life spring model"), Hull))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Low pool inside three cells"), Bounds.Min.GetMin() >= -300.1 && Bounds.Max.GetMax() <= 300.1
		&& FMath::Abs(Bounds.Min.Z) < .2 && Bounds.Max.Z > 180. && FMath::Min(Bounds.GetSize().X, Bounds.GetSize().Y) > 540.);
	TestEqual(TEXT("Spring detail levels"), Hull->GetNumLODs(), 3);
	const auto* Socket = Hull->FindSocket(TEXT("Spring"));
	TestTrue(TEXT("Spring surface anchor"), Socket && Socket->RelativeLocation.Equals(FVector(0.,0.,79.), .1));
	TestTrue(TEXT("Carved stone, wooden root and water"), Hull->GetMaterialIndex(TEXT("slate")) != INDEX_NONE
		&& Hull->GetMaterialIndex(TEXT("bark")) != INDEX_NONE && Hull->GetMaterialIndex(TEXT("mint")) != INDEX_NONE);

	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	auto* Site = Match.Registry->Find(Match.Building(TEXT("_B04"), FVector(3000,1000,0)));
	FRealmBlockout::Dress(Site, Data);
	for (const auto* Name : {TEXT("Basin"), TEXT("Coping"), TEXT("Roots"), TEXT("Water"), TEXT("Spouts"),
		TEXT("Leaves"), TEXT("Corolla"), TEXT("Ripple")})
	{
		const FName Tag(*(FString(TEXT("Spring")) + Name));
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		const auto* Part = Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
		TestTrue(Tag.ToString(), Part && Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3
			&& Part->GetStaticMesh()->GetName() == FString(TEXT("EMR_B04_")) + Name
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
	}
	return true;
}

#endif
