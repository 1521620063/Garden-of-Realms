#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRelayArt, "GardenOfRealms.Art.FederationRelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmRelayArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B12"));
	Site->SetMaxHealth(Data->GetCatalog().FindBuilding(TEXT("FED_B12"))->Health);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("RelayBase"));
	auto* Mast = Find(TEXT("RelayMast"));
	auto* Head = Find(TEXT("RelayHead"));
	auto* Line = Find(TEXT("RelayCalibration"));
	if (!Base || !Mast || !Head || !Line)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B12_Mesh.FED_B12_Mesh"));
	if (!TestTrue(TEXT("Complete relay with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grounded in five by five cells"), FMath::Abs(Bounds.Min.Z) < .1 && Bounds.Max.Z > 900.
		&& Bounds.Min.X >= -500. && Bounds.Max.X <= 500. && Bounds.Min.Y >= -500. && Bounds.Max.Y <= 500.);
	const auto* Socket = Hull->FindSocket(TEXT("Emitter"));
	TestTrue(TEXT("Emitter stays on the centre line above the reflectors"),
		Socket && Head->DoesSocketExist(TEXT("Emitter"))
		&& Socket->RelativeLocation.Equals(FVector(0.,0.,990.),.1)
		&& Head->GetSocketLocation(TEXT("Emitter")).Equals(Center + Socket->RelativeLocation,.1));
	for (int32 I = 0; I < 6; ++I)
	{
		auto* Panel = Find(FName(*FString::Printf(TEXT("RelayPetal%d"),I)));
		if (Panel)
		{
			const FVector Axis = FRotator(0.,60. * I,0.).Vector();
			TestTrue(TEXT("Radial hinge and clear emitter"), Panel->GetComponentLocation().Equals(Center + Axis * 83. + FVector(0.,0.,760.),.2)
				&& FVector::DotProduct(Panel->Bounds.Origin - Center,Axis) > 190.
				&& Panel->Bounds.GetBox().Max.Z < Center.Z + 985.);
		}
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
