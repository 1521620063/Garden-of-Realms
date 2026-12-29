#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmPuppetVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Navigation/RealmRoadGraph.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPuppetArt, "GardenOfRealms.Art.TaixuPuppet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmPuppetArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	const auto Workers = Match.Harvest->GetWorkers(0);
	auto* Unit = Workers.IsEmpty() ? nullptr : Match.Registry->Find(Workers[0]);
	if (!TestTrue(TEXT("Starting puppet"), Unit && Unit->GetDefinitionId() == TEXT("TAI_U01")))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Bamboo arms, jointed legs, square basket, latch and cargo"),
		Parts(TEXT("PuppetArm")).Num() == 2 && Parts(TEXT("PuppetFoot")).Num() == 2 && Parts(TEXT("PuppetLatch")).Num() == 1
		&& Parts(TEXT("PuppetBasket")).Num() == 1 && Parts(TEXT("PuppetCargo")).Num() == 1
		&& Parts(TEXT("PuppetBody")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs and cosmetic only"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U01_Mesh.TAI_U01_Mesh"));
	const auto* Socket = Hull ? Hull->FindSocket(TEXT("Cargo")) : nullptr;
	const auto* Cargo = CastChecked<UStaticMeshComponent>(Parts(TEXT("PuppetCargo"))[0]);
	if (!TestTrue(TEXT("Cargo socket above empty basket"), Socket && !Cargo->IsVisible()
		&& Socket->RelativeLocation.Equals(FVector(-86.,0.,232.), .1)))
	{
		return false;
	}
	auto* Rig = Unit->FindComponentByClass<URealmPuppetVisual>();
	if (!TestNotNull(TEXT("Puppet rig"), Rig))
	{
		return false;
	}
	auto Part = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Arm = Part(TEXT("PuppetArm"));
	const auto* Basket = Part(TEXT("PuppetBasket"));
	const auto* Body = Part(TEXT("PuppetBody"));
	const auto* Latch = Part(TEXT("PuppetLatch"));
	Rig->Present(340, 0, false, 52);
	TestTrue(TEXT("Arms raise crystal before filling basket"), Arm->GetRelativeRotation().Pitch > 60.
		&& Cargo->IsVisible() && Cargo->GetComponentLocation().Z > Basket->GetComponentLocation().Z);
	Rig->Present(340, 40, false, 0);
	TestTrue(TEXT("Partial load is smaller"), Cargo->GetRelativeScale3D().Z < .6 && Body->GetRelativeRotation().Pitch > -10.);
	Rig->Present(340, 100, true, 0);
	TestTrue(TEXT("Full load leans forward"), Body->GetRelativeRotation().Pitch < -12.
		&& Cargo->GetRelativeScale3D().Z > .99 && Cargo->IsVisible());
	Rig->Present(340, 100, true, 75);
	TestTrue(TEXT("Unlock, tip and empty"), Latch->GetRelativeRotation().Pitch < -55.
		&& Basket->GetRelativeRotation().Pitch > 65. && Cargo->GetRelativeScale3D().Z < .4);
	Rig->Present(340, 0, false, 0);
	TestTrue(TEXT("Empty basket resets"), !Cargo->IsVisible() && Basket->GetRelativeRotation().IsNearlyZero());
	for (double Y : {-2100., 2100., 0.})
	{
		Unit->SetActorLocation({0.,Y,Y == 0. ? 0. : FRealmRoadGraph::SurfaceZ(Y)});
		Rig->Present(340, 0, false, 0);
		for (auto* Piece : Parts(TEXT("PuppetFoot")))
		{
			const FVector P = CastChecked<UStaticMeshComponent>(Piece)->GetComponentLocation();
			const double Floor = Y == 0. ? 0. : FRealmRoadGraph::SurfaceZ(P.Y);
			TestTrue(TEXT("Feet stay on the selected road layer"), FMath::IsNearlyEqual(P.Z, Floor + 68., .5));
		}
	}
	return true;
}

#endif
