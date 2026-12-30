#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFusionArt, "GardenOfRealms.Art.FederationFusion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmFusionArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("FED"));
	const FVector Center(4200.,-7200.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("FED_B04"));
	Site->SetMaxHealth(950);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("FusionBase"));
	auto* Core = Find(TEXT("FusionChamber"));
	auto* Top = Find(TEXT("FusionUpper"));
	auto* Bottom = Find(TEXT("FusionLower"));
	auto* Arm = Find(TEXT("FusionArm"));
	if (!Base || !Core || !Top || !Bottom || !Arm)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B04_Mesh.FED_B04_Mesh"));
	if (!TestTrue(TEXT("Whole station with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grounded in three by three cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 420.
		&& Bounds.Min.X >= -300. && Bounds.Max.X <= 300. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.);
	TestTrue(TEXT("Distinct rings expose the chamber"), Top->Bounds.GetBox().Min.Z > Bottom->Bounds.GetBox().Max.Z + 45.
		&& Top->Bounds.BoxExtent.X > Core->Bounds.BoxExtent.X && Bottom->Bounds.BoxExtent.X > Core->Bounds.BoxExtent.X);
	const auto* Relay = Hull->FindSocket(TEXT("Relay"));
	TestTrue(TEXT("Distribution tip matches the assembled relay"), Relay && Arm->DoesSocketExist(TEXT("Relay"))
		&& Arm->GetSocketLocation(TEXT("Relay")).Equals(Center + Relay->RelativeLocation, .1)
		&& Relay->RelativeLocation.X > 220.);
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Independent team stripe"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Site))
	{
		TestTrue(TEXT("Three LODs, no navigation or click obstruction"), Part->GetStaticMesh()
			&& Part->GetStaticMesh()->GetNumLODs() == 3 && !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	return true;
}

#endif
