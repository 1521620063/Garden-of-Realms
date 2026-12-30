#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmQuantumArt, "GardenOfRealms.Art.FederationQuantum",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmQuantumArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B11"));
	Site->SetMaxHealth(2300);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("QuantumBase"));
	auto* Front = Find(TEXT("QuantumFront"));
	auto* Rear = Find(TEXT("QuantumRear"));
	auto* Left = Find(TEXT("QuantumRoofL"));
	auto* Right = Find(TEXT("QuantumRoofR"));
	for (const TCHAR* Tag : {TEXT("QuantumWallL"), TEXT("QuantumWallR"), TEXT("QuantumGateL"), TEXT("QuantumGateR"),
		TEXT("QuantumClampL"), TEXT("QuantumClampR")})
	{
		Find(Tag);
	}
	if (!Base || !Front || !Rear || !Left || !Right)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B11_Mesh.FED_B11_Mesh"));
	if (!TestTrue(TEXT("Whole quantum works with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grounded inside five by five cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 200.
		&& Bounds.Min.X >= -500. && Bounds.Max.X <= 500. && Bounds.Min.Y >= -500. && Bounds.Max.Y <= 500.);
	const auto* Building = Data->GetCatalog().FindBuilding(TEXT("FED_B11"));
	if (!TestNotNull(TEXT("Factory definition"), Building))
	{
		return false;
	}
	for (const bool bAir : {false,true})
	{
		const FName Key = bAir ? TEXT("AirExit") : TEXT("Exit");
		const auto* Socket = Hull->FindSocket(Key);
		const auto Exit = FRealmPlacement::ExitPoint(*Building, Center, bAir);
		TestTrue(TEXT("Socket matches assembled base and leads to correct layer"),
			Socket && Base->DoesSocketExist(Key)
			&& Base->GetSocketLocation(Key).Equals(Center + Socket->RelativeLocation, .1)
			&& Socket->RelativeLocation.Equals(bAir ? FVector(0.,0.,690.) : FVector(0.,426.,28.), .1)
			&& Exit.Equals(Center + FVector(0.,750.,bAir ? 1200. : 0.), .1));
	}
	TestTrue(TEXT("Carrier starts above both beams and ground units fit below the roof"),
		Bounds.Max.Z < 680. && Left->Bounds.GetBox().Min.Z > 495. && Right->Bounds.GetBox().Min.Z > 495.);
	TestTrue(TEXT("Two portals straddle the central well"),
		Front->Bounds.GetBox().Min.Y > Center.Y + 190. && Rear->Bounds.GetBox().Max.Y < Center.Y - 190.);
	TestTrue(TEXT("Closed roof panels meet at the middle"),
		Left->Bounds.GetBox().Max.X <= Center.X && Right->Bounds.GetBox().Min.X >= Center.X
		&& Left->Bounds.GetBox().Max.X + 5. > Right->Bounds.GetBox().Min.X);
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
