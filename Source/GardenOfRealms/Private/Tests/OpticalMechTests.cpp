#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpticalMechTest, "GardenOfRealms.Art.OpticalMech",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpticalMechTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 792))))
	{
		return false;
	}
	auto* Mech = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,0), FRotator::ZeroRotator);
	Mech->Initialize(0, TEXT("FED_U12"));
	FRealmBlockout::Dress(Mech, Data);
	auto Part = [this, Mech](FName Name)
	{
		const auto Pieces = Mech->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return TestEqual(*Name.ToString(), Pieces.Num(), 1) ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Wrist = Part(TEXT("OpticalCannon"));
	auto* Panel = Part(TEXT("OpticalShoulderL"));
	auto* Shin = Part(TEXT("OpticalShinR"));
	auto* Boot = Part(TEXT("OpticalFootR"));
	if (!Wrist || !Panel || !Shin || !Boot)
	{
		return false;
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U12_Mesh.FED_U12_Mesh"));
	const auto* Anchor = Mesh ? Mesh->FindSocket(TEXT("Muzzle")) : nullptr;
	const FVector Tip = Wrist->GetSocketLocation(TEXT("Muzzle")) - Mech->GetActorLocation();
	TestTrue(TEXT("Production muzzle matches articulated wrist"), Anchor && Wrist->DoesSocketExist(TEXT("Muzzle"))
		&& Anchor->RelativeLocation.Equals(Tip, .5) && Tip.X > 110. && Tip.Y > 40. && Mesh->GetNumLODs() == 3);
	const int32 Stripe = Panel->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Thin team shoulder"), Stripe != INDEX_NONE && Panel->GetMaterial(Stripe)
		&& Panel->GetMaterial(Stripe) != Panel->GetStaticMesh()->GetMaterial(Stripe)
		&& Panel->GetStaticMesh()->GetBounds().BoxExtent.Z < 15.);
	TestTrue(TEXT("Grounded foot"), FMath::Abs(Boot->Bounds.Origin.Z - Boot->Bounds.BoxExtent.Z) < 2.);
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Mech))
	{
		TestTrue(TEXT("Three LODs and no selection or navigation interference"), Piece->GetStaticMesh()
			&& Piece->GetStaticMesh()->GetNumLODs() == 3 && Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& !Piece->CanEverAffectNavigation());
	}
	return true;
}

#endif
