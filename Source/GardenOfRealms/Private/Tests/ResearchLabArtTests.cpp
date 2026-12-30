#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmResearchLabArt, "GardenOfRealms.Art.FederationResearchLab",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmResearchLabArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B06"));
	Site->SetMaxHealth(1350);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("ResearchLabBase"));
	auto* Hall = Find(TEXT("ResearchLabHall"));
	auto* Glass = Find(TEXT("ResearchLabGlass"));
	auto* Scan = Find(TEXT("ResearchLabScanner"));
	auto* Gauge = Find(TEXT("ResearchLabGauge"));
	auto* Cracks = Find(TEXT("ResearchLabCracks"));
	if (!Base || !Hall || !Glass || !Scan || !Gauge || !Cracks)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B06_Mesh.FED_B06_Mesh"));
	if (!TestTrue(TEXT("Whole lab with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grounded inside four by four cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 380.
		&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -400. && Bounds.Max.Y <= 400.);
	const auto* Lab = Hull->FindSocket(TEXT("Lab"));
	TestTrue(TEXT("Lab socket centered over observation well"), Lab && Base->DoesSocketExist(TEXT("Lab"))
		&& Base->GetSocketLocation(TEXT("Lab")).Equals(Center + Lab->RelativeLocation, .1)
		&& Lab->RelativeLocation.Size2D() < 1. && Lab->RelativeLocation.Z > 100.);
	TestTrue(TEXT("Scanner clears the mast and spans the skylight"), Scan->Bounds.BoxExtent.Y > Glass->Bounds.BoxExtent.Y
		&& Gauge->Bounds.GetBox().Min.X > Center.X + Scan->Bounds.BoxExtent.X + 220. && !Cracks->IsVisible());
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
