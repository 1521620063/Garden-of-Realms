#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyShieldArt, "GardenOfRealms.Art.FederationSkyShield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSkyShieldArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B09"));
	Site->SetMaxHealth(1000);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("SkyShieldBase"));
	auto* Mount = Find(TEXT("SkyShieldMount"));
	auto* Radar = Find(TEXT("SkyShieldRadar"));
	auto* Left = Find(TEXT("SkyShieldRackL"));
	auto* Right = Find(TEXT("SkyShieldRackR"));
	auto* Bolt = Find(TEXT("SkyShieldBolt"));
	if (!Base || !Mount || !Radar || !Left || !Right || !Bolt)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B09_Mesh.FED_B09_Mesh"));
	if (!TestTrue(TEXT("Whole skyshield with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Twin racks within two by two cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 235. && Bounds.Max.Z < 370.
		&& Bounds.Min.X >= -200. && Bounds.Max.X <= 200. && Bounds.Min.Y >= -200. && Bounds.Max.Y <= 200.);
	TestFalse(TEXT("No missile visible at rest"), Bolt->IsVisible());
	for (bool bRight : {false, true})
	{
		const FName Name = bRight ? TEXT("Rail_R") : TEXT("Rail_L");
		const auto* Socket = Hull->FindSocket(Name);
		const auto* Rack = bRight ? Right : Left;
		TestTrue(TEXT("Each exit matches its raised rack and clears the radar"), Socket && Rack->DoesSocketExist(Name)
			&& Rack->GetSocketLocation(Name).Equals(Center + Socket->RelativeLocation, .1)
			&& Socket->RelativeLocation.Z > 210. && Socket->RelativeLocation.X > 65.
			&& Socket->RelativeLocation.Y * (bRight ? 1. : -1.) > Radar->Bounds.BoxExtent.Y);
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat stripe"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Site))
	{
		TestTrue(TEXT("Three LODs, no extra navigation or click targets"), Part->GetStaticMesh()
			&& Part->GetStaticMesh()->GetNumLODs() == 3 && !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	return true;
}

#endif
