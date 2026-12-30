#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmElfScoutVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmElfScoutArt, "GardenOfRealms.Art.EmeraldElfScout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmElfScoutArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	ARealmEntity* Unit = nullptr;
	for (uint32 Id : Match.Registry->OwnedIds(0))
	{
		auto* Actor = Match.Registry->Find(Id);
		if (Actor && Actor->GetDefinitionId() == TEXT("EMR_U02"))
		{
			Unit = Actor;
			break;
		}
	}
	if (!TestNotNull(TEXT("Starting elf scout"), Unit))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Short bow, arrow, high plume and two boots"),
		Parts(TEXT("ElfScoutBow")).Num() == 1 && Parts(TEXT("ElfScoutHead")).Num() == 1
		&& Parts(TEXT("ElfScoutArrow")).Num() == 1 && Parts(TEXT("ElfScoutBoot")).Num() == 2
		&& Parts(TEXT("ElfScoutPlume")).Num() == 1 && Parts(TEXT("ElfScoutString")).Num() == 2))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs, no picking collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U02_Mesh.EMR_U02_Mesh"));
	const auto* Sensor = Mesh ? Mesh->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Arrow = Mesh ? Mesh->FindSocket(TEXT("Arrow")) : nullptr;
	TestTrue(TEXT("Arrow aligned with bow grip, sensor at eye height"), Sensor && Arrow
		&& Sensor->RelativeLocation.Equals(FVector(25.,0.,207.), .1)
		&& Arrow->RelativeLocation.Equals(FVector(70.,-21.,159.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmElfScoutVisual>();
	if (!TestNotNull(TEXT("Scout rig"), Rig))
	{
		return false;
	}
	auto Part = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	const auto* Feather = Part(TEXT("ElfScoutPlume"));
	const auto* Head = Part(TEXT("ElfScoutHead"));
	const auto* Shaft = Part(TEXT("ElfScoutArrow"));
	Rig->Present(.3f, false, 0, 125);
	TestTrue(TEXT("Idle listening pose"), Head->GetRelativeRotation().Yaw > 10. && Feather->GetRelativeRotation().Pitch > 35.);
	Unit->AddActorWorldOffset({0.,75.,0.});
	Rig->Present(.1f, false, 0, 125);
	TestTrue(TEXT("Crouches and turns into movement"), Rig->GetForwardVector().Y > .99
		&& Part(TEXT("ElfScoutBody"))->GetRelativeRotation().Pitch < -15.);
	Rig->Present(.35f, true, 0, 125);
	TestTrue(TEXT("Eagle eye raises chin and crest"), Head->GetRelativeRotation().Pitch > 16.
		&& FMath::Abs(Feather->GetRelativeRotation().Pitch) < 2.);
	const uint32 Target = Match.Harvest->GetCore(1);
	Rig->Present(.01f, true, Target, 125);
	Rig->Present(.14f, true, Target, 125);
	for (auto* Segment : Parts(TEXT("ElfScoutString")))
	{
		auto* String = CastChecked<UStaticMeshComponent>(Segment);
		TestTrue(TEXT("Both strings meet the drawn arrow"), Shaft->GetRelativeLocation().X < -30.
			&& String->GetComponentLocation().Equals(Shaft->GetComponentTransform().TransformPosition({-32.,0.,0.}), .1));
	}
	Rig->Present(.18f, true, Target, 125);
	TestTrue(TEXT("Releases arrow without losing the scan"), Shaft->GetRelativeLocation().X > 130.
		&& Shaft->IsVisible() && Feather->GetRelativeRotation().Pitch < 2.);
	Rig->Present(.5f, false, 0, 90);
	TestTrue(TEXT("Recover arrow and lower crest"), Shaft->GetRelativeLocation().IsNearlyZero()
		&& Feather->GetRelativeRotation().Pitch > 35. && Part(TEXT("ElfScoutBody"))->GetRelativeRotation().Roll > 20.);
	return true;
}

#endif
