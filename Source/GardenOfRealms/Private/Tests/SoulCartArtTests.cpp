#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmSoulCartVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Navigation/RealmRoadGraph.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulCartArt, "GardenOfRealms.Art.EternalNightSoulCart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSoulCartArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	const auto Workers = Match.Harvest->GetWorkers(0);
	auto* Unit = Workers.IsEmpty() ? nullptr : Match.Registry->Find(Workers[0]);
	if (!TestTrue(TEXT("Starting soul cart"), Unit && Unit->GetDefinitionId() == TEXT("NGT_U01")))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Paired wheels, hinged casket, wick and load"),
		Parts(TEXT("SoulCartWheel")).Num() == 2 && Parts(TEXT("SoulCartChest")).Num() == 1
		&& Parts(TEXT("SoulCartLid")).Num() == 1 && Parts(TEXT("SoulCartWick")).Num() == 1
		&& Parts(TEXT("SoulCartCargo")).Num() == 1 && Parts(TEXT("SoulCartLock")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs and cosmetic only"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U01_Mesh.NGT_U01_Mesh"));
	const auto* Cargo = Hull ? Hull->FindSocket(TEXT("Cargo")) : nullptr;
	TestTrue(TEXT("Cargo socket within casket"), Cargo && Cargo->RelativeLocation.Equals(FVector(-20.,0.,131.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmSoulCartVisual>();
	if (!TestNotNull(TEXT("Cart assembly"), Rig))
	{
		return false;
	}
	auto Mesh = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	auto* Load = Mesh(TEXT("SoulCartCargo"));
	auto* Chest = Mesh(TEXT("SoulCartChest"));
	auto* Lid = Mesh(TEXT("SoulCartLid"));
	auto* Lock = Mesh(TEXT("SoulCartLock"));
	Rig->Present(340, 0, false, 40);
	TestTrue(TEXT("Load under open lid"), Load->IsVisible() && Lid->GetRelativeRotation().Pitch > 70.);
	Rig->Present(340, 40, false, 0);
	const double Height = Chest->GetComponentLocation().Z;
	TestTrue(TEXT("Partial load leaves latch open"), Lock->GetRelativeRotation().Pitch < -60.);
	Rig->Present(340, 100, true, 0);
	TestTrue(TEXT("Full suspension drops and lock engages"), Chest->GetComponentLocation().Z < Height - 5.
		&& Lid->GetRelativeRotation().IsNearlyZero() && Lock->GetRelativeRotation().IsNearlyZero());
	Rig->Present(340, 100, true, 65);
	TestTrue(TEXT("Tip into station"), Chest->GetRelativeRotation().Pitch < -45. && Lid->GetRelativeRotation().Pitch > 70.);
	Rig->Present(340, 0, false, 0);
	TestTrue(TEXT("Return upright and empty"), !Load->IsVisible() && Chest->GetRelativeRotation().IsNearlyZero());
	for (double Y : {2050., 0.})
	{
		Unit->SetActorLocation(FVector(-40.,Y,Y ? FRealmRoadGraph::SurfaceZ(Y) : 0.));
		Rig->Present(340, 0, false, 0);
		Unit->SetActorLocation(Unit->GetActorLocation() + FVector(40.,0.,0.));
		Rig->Present(340, 0, false, 0);
		for (auto* Part : Parts(TEXT("SoulCartWheel")))
		{
			const FVector Center = CastChecked<UStaticMeshComponent>(Part)->GetComponentLocation();
			TestTrue(TEXT("Wheels stay on ramp and lower path"), FMath::IsNearlyEqual(Center.Z - 81.,
				Y ? FRealmRoadGraph::SurfaceZ(Center.Y) : 0., .1));
		}
	}
	return true;
}

#endif
