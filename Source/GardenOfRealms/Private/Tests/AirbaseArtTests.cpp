#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAirbaseArt, "GardenOfRealms.Art.FederationAirbase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAirbaseArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B08"));
	Site->SetMaxHealth(1700);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("AirbaseBase"));
	auto* Deck = Find(TEXT("AirbaseDeck"));
	auto* Left = Find(TEXT("AirbaseRoofL"));
	auto* Right = Find(TEXT("AirbaseRoofR"));
	auto* Shield = Find(TEXT("AirbaseDeflector"));
	auto* Lights = Find(TEXT("AirbaseLights"));
	if (!Base || !Deck || !Left || !Right || !Shield || !Lights)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B08_Mesh.FED_B08_Mesh"));
	if (!TestTrue(TEXT("Whole airbase with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grounded inside five by five cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 200.
		&& Bounds.Min.X >= -500. && Bounds.Max.X <= 500. && Bounds.Min.Y >= -500. && Bounds.Max.Y <= 500.);
	const auto* Launch = Hull->FindSocket(TEXT("AirExit"));
	TestTrue(TEXT("Takeoff point matches the assembled deck"), Launch && Deck->DoesSocketExist(TEXT("AirExit"))
		&& Deck->GetSocketLocation(TEXT("AirExit")).Equals(Center + Launch->RelativeLocation, .1)
		&& Launch->RelativeLocation.Equals(FVector(0.,0.,95.), .1));
	TestTrue(TEXT("Closed roof halves align above the runway"), Left->Bounds.GetBox().Max.X <= Center.X
		&& Right->Bounds.GetBox().Min.X >= Center.X && Left->Bounds.GetBox().Min.Z > 200.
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
