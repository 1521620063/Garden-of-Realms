#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmWraithScoutVisual.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWraithScoutArt, "GardenOfRealms.Art.EternalNightWraithScout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWraithScoutArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	ARealmEntity* Unit = nullptr;
	for (uint32 Id : Match.Registry->OwnedIds(0))
	{
		auto* Actor = Match.Registry->Find(Id);
		if (Actor && Actor->GetDefinitionId() == TEXT("NGT_U02"))
		{
			Unit = Actor;
			break;
		}
	}
	if (!TestNotNull(TEXT("Starting wraith scout"), Unit))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Hooded silhouette, raised lamp, six robe panels and hand projectile"),
		Parts(TEXT("WraithScoutHood")).Num() == 1 && Parts(TEXT("WraithScoutLantern")).Num() == 1
		&& Parts(TEXT("WraithScoutBolt")).Num() == 1 && Parts(TEXT("WraithScoutHem")).Num() == 6
		&& Parts(TEXT("WraithScoutSleeve")).Num() == 2 && Parts(TEXT("WraithScoutHand")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs, no picking collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U02_Mesh.NGT_U02_Mesh"));
	const auto* Sensor = Mesh ? Mesh->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Hand = Mesh ? Mesh->FindSocket(TEXT("Hand_R")) : nullptr;
	TestTrue(TEXT("Sensor at lamp and bolt at palm"), Sensor && Hand
		&& Sensor->RelativeLocation.Equals(FVector(65.,-79.,127.), .1)
		&& Hand->RelativeLocation.Equals(FVector(69.,63.,151.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmWraithScoutVisual>();
	if (!TestNotNull(TEXT("Wraith rig"), Rig))
	{
		return false;
	}
	auto Part = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Lamp = Part(TEXT("WraithScoutLantern"));
	const auto* Hood = Part(TEXT("WraithScoutHood"));
	const auto* Bolt = Part(TEXT("WraithScoutBolt"));
	const auto* Hem = Part(TEXT("WraithScoutHem"));
	TestTrue(TEXT("Solid hood and translucent hem"), Hood->GetMaterial(0) && Hem->GetMaterial(0)
		&& Hood->GetMaterial(0)->GetBlendMode() == BLEND_Opaque && Hem->GetMaterial(0)->GetBlendMode() == BLEND_Translucent);
	Rig->Present(.3f, false, 0, 125);
	TestTrue(TEXT("Idle hood turns while lamp stays low"), Hood->GetRelativeRotation().Yaw > 10.
		&& Lamp->GetRelativeLocation().Z < 12. && !Bolt->IsVisible());
	for (double Y : {2050.,0.})
	{
		Unit->SetActorLocation({0.,Y - 55.,Y ? FRealmRoadGraph::SurfaceZ(Y - 55.) : 0.});
		Rig->Present(.2f, false, 0, 125);
		Unit->SetActorLocation({0.,Y,Y ? FRealmRoadGraph::SurfaceZ(Y) : 0.});
		Rig->Present(.05f, false, 0, 125);
		double Trailing = 0.;
		for (auto* Piece : Parts(TEXT("WraithScoutHem")))
		{
			const auto* Panel = CastChecked<UStaticMeshComponent>(Piece);
			const FVector End = Panel->GetComponentTransform().TransformPosition({35.5,0.,-117.});
			const double Height = End.Z - (Y ? FRealmRoadGraph::SurfaceZ(End.Y) : 0.);
			TestTrue(TEXT("Tips follow ramp or stay under bridge"), Height >= 5.9 && Height <= 12.1);
			Trailing += End.Y - Y;
		}
		TestTrue(TEXT("Robe trails behind movement"), Trailing / 6. < -65.);
	}
	Rig->Present(.4f, true, 0, 125);
	TestTrue(TEXT("Raises lantern"), Lamp->GetRelativeLocation().Z > 90.);
	const uint32 Target = Match.Harvest->GetCore(1);
	Rig->Present(.01f, true, Target, 125);
	Rig->Present(.1f, true, Target, 125);
	TestTrue(TEXT("Bolt forms at palm"), Bolt->IsVisible() && Bolt->GetComponentLocation().Equals(
		Part(TEXT("WraithScoutHand"))->GetComponentLocation(), .1));
	Rig->Present(.18f, true, Target, 125);
	TestTrue(TEXT("Bolt leaves hand during scan"), Bolt->IsVisible() && Bolt->GetRelativeLocation().X > 120.
		&& Lamp->GetRelativeLocation().Z > 90.);
	Rig->Present(.5f, false, 0, 90);
	TestTrue(TEXT("Lower lantern and recoil"), !Bolt->IsVisible() && Lamp->GetRelativeLocation().Z < 12.
		&& Part(TEXT("WraithScoutBody"))->GetRelativeRotation().Roll > 15.);
	return true;
}

#endif
