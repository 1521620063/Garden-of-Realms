#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRefineryArt, "GardenOfRealms.Art.FederationRefinery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmRefineryArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B02"));
	Site->SetMaxHealth(1500);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("RefineryBase"));
	auto* Hopper = Find(TEXT("RefineryHopper"));
	auto* Ramp = Find(TEXT("RefineryRamp"));
	auto* Gate = Find(TEXT("RefineryGate"));
	auto* Hook = Find(TEXT("RefineryHook"));
	auto* Garage = Find(TEXT("RefineryGarage"));
	auto* Vent = Find(TEXT("RefineryVent"));
	if (!Base || !Hopper || !Ramp || !Gate || !Hook || !Garage || !Vent)
	{
		return false;
	}
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("FED_B02"));
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B02_Mesh.FED_B02_Mesh"));
	if (!TestTrue(TEXT("Whole refinery and three LODs"), Spec && Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Within 4 x 4 grid, hopper protrudes above roof"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 580.
		&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -400. && Bounds.Max.Y <= 400.);
	const FVector Exit = FRealmPlacement::ExitPoint(*Spec, Center);
	for (FName Socket : {FName(TEXT("Dock")), FName(TEXT("Exit"))})
	{
		const FVector Point = Socket == TEXT("Exit") ? Exit : Center + FVector(0.,550.,0.);
		const auto* Anchor = Hull->FindSocket(Socket);
		TestTrue(*Socket.ToString(), Anchor && Base->DoesSocketExist(Socket)
			&& Base->GetSocketLocation(Socket).Equals(Point, .1)
			&& Base->GetComponentTransform().TransformPosition(Anchor->RelativeLocation).Equals(Point, .1));
	}
	auto Offset = [&](const UStaticMeshComponent* Piece)
	{
		const auto Point = Piece->GetComponentTransform().TransformPosition(Piece->GetStaticMesh()->GetBounds().Origin);
		AddInfo(FString::Printf(TEXT("%s center %s cached %s"), *Piece->ComponentTags[0].ToString(),
			*(Point - Center).ToString(), *(Piece->Bounds.Origin - Center).ToString()));
		return Point - Center;
	};
	TestTrue(TEXT("Ramp faces queue"), Offset(Ramp).Y > 100.);
	TestTrue(TEXT("Garage faces spawn"), Offset(Garage).Y > 200.);
	TestTrue(TEXT("Hopper above roof"), Offset(Hopper).Z > 320.);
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
