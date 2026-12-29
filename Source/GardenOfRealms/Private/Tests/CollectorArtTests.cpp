#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmCollectorVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Navigation/RealmRoadGraph.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCollectorArt, "GardenOfRealms.Art.ArcaneCollector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCollectorArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	const auto Workers = Match.Harvest->GetWorkers(0);
	auto* Unit = Workers.IsEmpty() ? nullptr : Match.Registry->Find(Workers[0]);
	if (!TestTrue(TEXT("Starting collector"), Unit && Unit->GetDefinitionId() == TEXT("ARC_U01")))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Segmented stone ring, rotating dial, crystal case and cargo"),
		Parts(TEXT("CollectorArc")).Num() == 6 && Parts(TEXT("CollectorDial")).Num() == 1
		&& Parts(TEXT("CollectorCase")).Num() == 3 && Parts(TEXT("CollectorCargo")).Num() == 1
		&& Parts(TEXT("CollectorBase")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs and cosmetic only"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U01_Mesh.ARC_U01_Mesh"));
	const auto* Socket = Hull ? Hull->FindSocket(TEXT("Cargo")) : nullptr;
	const auto* Cargo = CastChecked<UStaticMeshComponent>(Parts(TEXT("CollectorCargo"))[0]);
	if (!TestTrue(TEXT("Empty case and centered cargo socket"), Socket && !Cargo->IsVisible()
		&& Socket->RelativeLocation.Equals(FVector(0.,0.,102.), .1)))
	{
		return false;
	}
	auto* Rig = Unit->FindComponentByClass<URealmCollectorVisual>();
	if (!TestNotNull(TEXT("Collector rig"), Rig))
	{
		return false;
	}
	auto Part = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Arc = Part(TEXT("CollectorArc"));
	const auto* Base = Part(TEXT("CollectorBase"));
	const auto* Leaf = Part(TEXT("CollectorCase"));
	for (double Y : {-2100., 2100.})
	{
		Unit->SetActorLocation({0., Y, FRealmRoadGraph::SurfaceZ(Y)});
		Rig->Present(340, 0, false, 0);
		TestTrue(TEXT("Base follows both slopes, stone ring level"), Base->GetComponentRotation().Roll * FMath::Sign(Y) > 25.
			&& Arc->GetUpVector().Equals(FVector::UpVector, .001));
	}
	Unit->SetActorLocation({0.,0.,0.});
	Rig->Present(340, 0, false, 0);
	TestTrue(TEXT("Underpass stays on ground"), Base->GetComponentRotation().IsNearlyZero() && Base->GetComponentLocation().Z < 70.);
	const double Rest = Arc->GetRelativeLocation().Z;
	Rig->Present(340, 0, false, 50);
	TestTrue(TEXT("Ring lifts and draws crystal"), Arc->GetRelativeLocation().Z > Rest + 40. && Cargo->IsVisible()
		&& Cargo->GetRelativeLocation().Z > 150.);
	Rig->Present(340, 100, true, 0);
	TestTrue(TEXT("Full cargo retained"), Cargo->IsVisible() && Cargo->GetRelativeLocation().Equals(Socket->RelativeLocation, .1)
		&& Leaf->GetRelativeLocation().Size2D() < .1);
	Rig->Present(340, 100, true, 85);
	TestTrue(TEXT("Case spins open"), Leaf->GetRelativeLocation().Size2D() > 28. && Cargo->GetRelativeScale3D().Z < .4);
	Rig->Present(340, 0, false, 0);
	TestTrue(TEXT("Delivered, case reset"), !Cargo->IsVisible() && Leaf->GetRelativeLocation().Size2D() < .1);
	return true;
}

#endif
