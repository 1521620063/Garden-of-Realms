#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBarracksArt, "GardenOfRealms.Art.FederationBarracks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBarracksArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B03"));
	Site->SetMaxHealth(1100);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("BarracksBase"));
	auto* Roof = Find(TEXT("BarracksRoof"));
	auto* WallL = Find(TEXT("BarracksWallL"));
	auto* WallR = Find(TEXT("BarracksWallR"));
	auto* DoorL = Find(TEXT("BarracksDoorL"));
	auto* DoorR = Find(TEXT("BarracksDoorR"));
	auto* Target = Find(TEXT("BarracksTarget"));
	const auto Lamps = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BarracksLamp"));
	if (!TestEqual(TEXT("Four muster lights"), Lamps.Num(), 4) || !Base || !Roof || !WallL || !WallR || !DoorL || !DoorR || !Target)
	{
		return false;
	}
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("FED_B03"));
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B03_Mesh.FED_B03_Mesh"));
	if (!TestTrue(TEXT("Whole barracks and three LODs"), Spec && Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Long low canopy fits four by three cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z < 550.
		&& Bounds.GetSize().X > 720. && Bounds.GetSize().Y < 600.
		&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.);
	const FVector Exit = FRealmPlacement::ExitPoint(*Spec, Center);
	const auto* Anchor = Hull->FindSocket(TEXT("Exit"));
	TestTrue(TEXT("Both sockets coincide with the production lane"), Anchor && Base->DoesSocketExist(TEXT("Exit"))
		&& Base->GetSocketLocation(TEXT("Exit")).Equals(Exit, .1)
		&& Base->GetComponentTransform().TransformPosition(Anchor->RelativeLocation).Equals(Exit, .1));
	TestTrue(TEXT("Closed leaves straddle lane below canopy"), DoorL->Bounds.Origin.X < Center.X
		&& DoorR->Bounds.Origin.X > Center.X && DoorL->Bounds.Origin.Y > Center.Y + 150.
		&& DoorR->Bounds.Origin.Y > Center.Y + 150. && Roof->Bounds.Origin.Z > 250.);
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat stripe"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Site))
	{
		TestTrue(TEXT("Three LODs, no extra navigation or click targets"), Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
	}
	return true;
}

#endif
