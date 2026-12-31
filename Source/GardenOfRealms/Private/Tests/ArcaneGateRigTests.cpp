#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneGateRig, "GardenOfRealms.Art.ArcaneGateRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneGateRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	for (bool bBeacon : {true, false})
	{
		const FVector Center(4700., bBeacon ? -6600. : -8000., 0.);
		auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Site->Initialize(0, bBeacon ? TEXT("ARC_B10") : TEXT("ARC_B11"));
		Site->SetMaxHealth(bBeacon ? 1450 : 2300);
		FRealmBlockout::Dress(Site, Data);
		FRealmBlockout::Dress(Site, Data);
		auto Part = [Site](FName Tag)
		{
			const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
		};
		auto* Base = Part(bBeacon ? TEXT("SpatialBeaconBase") : TEXT("HighCollegeBase"));
		if (!TestNotNull(bBeacon ? TEXT("Unique spatial beacon") : TEXT("Unique high college"), Base))
		{
			continue;
		}
		const int32 Slot = Base->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Team light on pedestal"), Slot != INDEX_NONE && Base->GetMaterial(Slot)
			&& Base->GetMaterial(Slot) != Base->GetStaticMesh()->GetMaterial(Slot));
		for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Site))
		{
			TestTrue(TEXT("Visuals never obstruct flight or ground paths"), Piece->GetStaticMesh()
				&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
		}
		if (bBeacon)
		{
			auto* Left = Part(TEXT("SpatialBeaconArcL"));
			auto* Right = Part(TEXT("SpatialBeaconArcR"));
			auto* Lens = Part(TEXT("SpatialBeaconLens"));
			const FVector Hub = Center + FVector(0.,0.,362.);
			if (!TestTrue(TEXT("Both tracks rotate around a common pivot"), Left && Right
				&& Left->GetComponentLocation().Equals(Hub, .1) && Right->GetComponentLocation().Equals(Hub, .1)))
			{
				continue;
			}
			TestTrue(TEXT("Survey lens rides the right track and marks the outer glass"), Lens
				&& Lens->GetAttachParent() == Right
				&& Lens->GetSocketLocation(TEXT("Sensor")).Equals(Hub + FVector(212.,94.,0.), .1));
			Right->SetRelativeRotation(FRotator(40.,0.,0.));
			TestTrue(TEXT("Moving sensor follows the measured arc"), Lens
				&& Lens->GetSocketLocation(TEXT("Sensor")).Equals(Hub + FRotator(40.,0.,0.).RotateVector(FVector(212.,94.,0.)), .1));
		}
		else
		{
			for (const TCHAR* Name : {TEXT("HighCollegeInner"), TEXT("HighCollegeOuter")})
			{
				auto* Court = Part(FName(Name));
				TestTrue(TEXT("Court built on foundation"), Court
					&& Court->GetComponentLocation().Equals(Center + FVector(0.,0.,41.), .1));
			}
			for (int32 I = 0; I < 4; ++I)
			{
				auto* Shard = Part(FName(*FString::Printf(TEXT("HighCollegeStone%d"), I)));
				TestTrue(TEXT("Airborne stone pieces share the spin axis"), Shard
					&& Shard->GetComponentLocation().Equals(Center + FVector(0.,0.,663.), .1));
			}
			for (int32 Sign : {-1,1})
			{
				auto* Gate = Part(Sign < 0 ? TEXT("HighCollegeGateL") : TEXT("HighCollegeGateR"));
				if (TestTrue(TEXT("Leaves close at the central threshold"), Gate
					&& Gate->GetComponentLocation().Equals(Center + FVector(Sign * 80.,100.,42.), .1)))
				{
					Gate->AddRelativeLocation({Sign * 165.,0.,0.});
				}
			}
			TestTrue(TEXT("Sliding leaves never move the exit"), Base->GetSocketLocation(TEXT("Exit")).Equals(
				Center + FVector(0.,750.,0.), .1));
		}
	}
	return true;
}

#endif
