#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmPackTrainVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Navigation/RealmRoadGraph.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPackTrainArt, "GardenOfRealms.Art.EmeraldPackTrain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmPackTrainArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	const auto Workers = Match.Harvest->GetWorkers(0);
	auto* Unit = Workers.IsEmpty() ? nullptr : Match.Registry->Find(Workers[0]);
	if (!TestTrue(TEXT("Starting pack train"), Unit && Unit->GetDefinitionId() == TEXT("EMR_U01")))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Four articulated legs, twin panniers and ears"),
		Parts(TEXT("PackTrainHoof")).Num() == 4 && Parts(TEXT("PackTrainThigh")).Num() == 4
		&& Parts(TEXT("PackTrainBag")).Num() == 2 && Parts(TEXT("PackTrainCargo")).Num() == 2
		&& Parts(TEXT("PackTrainBuckle")).Num() == 2 && Parts(TEXT("PackTrainEar")).Num() == 2
		&& Parts(TEXT("PackTrainBody")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs and cosmetic only"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U01_Mesh.EMR_U01_Mesh"));
	const auto* Left = Hull ? Hull->FindSocket(TEXT("Cargo_L")) : nullptr;
	const auto* Right = Hull ? Hull->FindSocket(TEXT("Cargo_R")) : nullptr;
	TestTrue(TEXT("Port and starboard loads stay outside the saddle"), Left && Right
		&& Left->RelativeLocation.Equals(FVector(-18.,-84.,181.), .1)
		&& Right->RelativeLocation.Equals(FVector(-18.,84.,181.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmPackTrainVisual>();
	if (!TestNotNull(TEXT("Pack animal rig"), Rig))
	{
		return false;
	}
	auto Piece = [&](FName Tag, int32 Index) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[Index]); };
	const auto* Port = Piece(TEXT("PackTrainCargo"), 0);
	const auto* Starboard = Piece(TEXT("PackTrainCargo"), 1);
	if (Port->GetAttachParent()->GetRelativeLocation().Y > 0.)
	{
		Swap(Port, Starboard);
	}
	for (auto* Part : Parts(TEXT("PackTrainBuckle")))
	{
		const auto* Clasp = CastChecked<UStaticMeshComponent>(Part);
		const auto* Bag = Clasp->GetAttachParent();
		const FVector At = Rig->GetComponentTransform().InverseTransformPosition(Clasp->GetComponentLocation());
		TestTrue(TEXT("Buckles face outward on both sides"), At.Y * FMath::Sign(Bag->GetRelativeLocation().Y) > 110.);
	}
	TestFalse(TEXT("No crystals before gathering"), Port->IsVisible() || Starboard->IsVisible());
	Rig->Present(340, 0, false, 35);
	TestTrue(TEXT("Left fills before right"), Port->IsVisible() && !Starboard->IsVisible());
	Rig->Present(340, 40, false, 0);
	TestTrue(TEXT("Depleted deposit only fills part of one bag"), Port->IsVisible()
		&& Port->GetRelativeScale3D().Z < 1. && !Starboard->IsVisible());
	Rig->Present(340, 100, true, 0);
	TestTrue(TEXT("Both full at return"), Port->IsVisible() && Starboard->IsVisible()
		&& Starboard->GetRelativeScale3D().Z > .99);
	Rig->Present(340, 100, true, 78);
	TestTrue(TEXT("Both buckles open, first bag emptied"), !Port->IsVisible() && Starboard->IsVisible()
		&& Piece(TEXT("PackTrainBuckle"), 0)->GetRelativeRotation().Roll > 70.
		&& Piece(TEXT("PackTrainBuckle"), 1)->GetRelativeRotation().Roll > 70.);
	Rig->Present(340, 0, false, 0);
	TestTrue(TEXT("Deposit closes both bags"), !Port->IsVisible() && !Starboard->IsVisible()
		&& Piece(TEXT("PackTrainBuckle"), 0)->GetRelativeRotation().IsNearlyZero());
	for (double Y : {-2100., 2100., 0.})
	{
		Unit->SetActorLocation({0.,Y,Y == 0. ? 0. : FRealmRoadGraph::SurfaceZ(Y)});
		Rig->Present(340, 0, false, 0);
		for (auto* PieceActor : Parts(TEXT("PackTrainHoof")))
		{
			const auto* Leg = CastChecked<UStaticMeshComponent>(PieceActor);
			const FVector Sole = Leg->GetComponentTransform().TransformPosition({0.,0.,-64.});
			const double Floor = Y == 0. ? 0. : FRealmRoadGraph::SurfaceZ(Sole.Y);
			TestTrue(TEXT("All hooves on the selected road layer"), FMath::IsNearlyEqual(Sole.Z, Floor, .5));
		}
	}
	return true;
}

#endif
