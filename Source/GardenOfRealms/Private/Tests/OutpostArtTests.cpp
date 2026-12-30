#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOutpostArt, "GardenOfRealms.Art.FederationOutpost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOutpostArt::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("FED_B10"));
	Site->SetMaxHealth(1450);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("OutpostBase"));
	auto* Mast = Find(TEXT("OutpostMast"));
	auto* Sensor = Find(TEXT("OutpostSensor"));
	if (!Base || !Mast || !Sensor)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B10_Mesh.FED_B10_Mesh"));
	if (!TestTrue(TEXT("Whole outpost with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grounded inside three by three cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 520.
		&& Bounds.Min.X >= -300. && Bounds.Max.X <= 300. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.);
	const auto* Socket = Hull->FindSocket(TEXT("Sensor"));
	TestTrue(TEXT("Ring socket on assembled mast"), Socket && Sensor->DoesSocketExist(TEXT("Sensor"))
		&& Sensor->GetSocketLocation(TEXT("Sensor")).Equals(Center + Socket->RelativeLocation,.1)
		&& Socket->RelativeLocation.Equals(FVector(0.,0.,475.),.1));
	for (int32 I = 0; I < 4; ++I)
	{
		auto* Foot = Find(FName(*FString::Printf(TEXT("OutpostFoot%d"),I)));
		if (Foot)
		{
			const auto Box = Foot->Bounds.GetBox().ShiftBy(-Center);
			TestTrue(TEXT("Each foot grounded within its own corner"), FMath::Abs(Box.Min.Z) < .2
				&& (I & 1 ? Box.Max.X > 260. : Box.Min.X < -260.)
				&& (I & 2 ? Box.Max.Y > 260. : Box.Min.Y < -260.));
		}
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	const auto* Boundary = Find(TEXT("OutpostBoundary"));
	TestTrue(TEXT("Owner build ring starts hidden at 24 m"), Boundary && !Boundary->IsVisible()
		&& FMath::IsNearlyEqual(Boundary->Bounds.BoxExtent.X,2400.,8.));
	auto* Fog = Match.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Target = Match.World->SpawnActor<ARealmUnit>(Center + FVector(1200.,0.,0.), FRotator::ZeroRotator);
	const uint32 Id = Target->Initialize(1, TEXT("ARC_U12"));
	Fog->SetConcealed(Id,true);
	Fog->RefreshCurrent();
	TestTrue(TEXT("Detect at the inclusive 12 m boundary"), Fog->CanObserve(0,Id));
	Target->SetActorLocation(Center + FVector(1201.,0.,0.));
	Fog->RefreshCurrent();
	TestTrue(TEXT("Beyond detection, still inside sight"), !Fog->CanObserve(0,Id) && Fog->Visible(0,Target->GetActorLocation(),0));
	TestTrue(TEXT("Sight ends at 24 m"), Fog->Visible(0,Center + FVector(2400.,0.,0.),0)
		&& !Fog->Visible(0,Center + FVector(2401.,0.,0.),0));
	// Keep both trial footprints visible independently of the outpost.
	auto* Observer = Match.World->SpawnActor<ARealmUnit>(Center + FVector(2900.,900.,0.), FRotator::ZeroRotator);
	Observer->Initialize(0, TEXT("FED_U02"));
	Fog->RefreshCurrent();
	const auto& Build = Match.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const FIntPoint Origin = FRealmPlacement::Snap(Center);
	TestTrue(TEXT("Supply building entirely within the 24 m circle"),
		Build.Check(0,TEXT("FED_B04"),Origin + FIntPoint(10,0)) == ERealmPlacementResult::Allowed);
	TestTrue(TEXT("Reject a footprint crossing the 24 m circle"),
		Build.Check(0,TEXT("FED_B04"),Origin + FIntPoint(11,0)) == ERealmPlacementResult::OutOfRange);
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
