#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmDiscipleVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDiscipleArt, "GardenOfRealms.Art.TaixuDisciple",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmDiscipleArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	ARealmEntity* Unit = nullptr;
	for (uint32 Id : Match.Registry->OwnedIds(0))
	{
		auto* Actor = Match.Registry->Find(Id);
		if (Actor && Actor->GetDefinitionId() == TEXT("TAI_U02"))
		{
			Unit = Actor;
			break;
		}
	}
	if (!TestNotNull(TEXT("Starting disciple"), Unit))
	{
		return false;
	}
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Short cape, hair knot, throwing hand and two independent boots"),
		Parts(TEXT("DiscipleCape")).Num() == 1 && Parts(TEXT("DiscipleHead")).Num() == 1
		&& Parts(TEXT("DiscipleLeaf")).Num() == 1 && Parts(TEXT("DiscipleBoot")).Num() == 2))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs, no picking collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U02_Mesh.TAI_U02_Mesh"));
	const auto* Sensor = Mesh ? Mesh->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Hand = Mesh ? Mesh->FindSocket(TEXT("Hand_R")) : nullptr;
	TestTrue(TEXT("Sensor above throwing hand on the right"), Sensor && Hand
		&& Sensor->RelativeLocation.Equals(FVector(23.,0.,212.), .1)
		&& Hand->RelativeLocation.Equals(FVector(67.,34.,172.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmDiscipleVisual>();
	if (!TestNotNull(TEXT("Animated disciple"), Rig))
	{
		return false;
	}
	const auto* Leaf = CastChecked<UStaticMeshComponent>(Parts(TEXT("DiscipleLeaf"))[0]);
	const auto* Head = CastChecked<UStaticMeshComponent>(Parts(TEXT("DiscipleHead"))[0]);
	const auto* Cape = CastChecked<UStaticMeshComponent>(Parts(TEXT("DiscipleCape"))[0]);
	Rig->Present(.25f, false, 0, 125);
	TestTrue(TEXT("Observes the wind with leaf in hand"), Leaf->IsVisible() && Head->GetRelativeRotation().Yaw > 10.);
	Unit->AddActorWorldOffset({0.,75.,0.});
	Rig->Present(.1f, false, 0, 125);
	TestTrue(TEXT("Turns into the run and lifts cape"), Rig->GetForwardVector().Y > .99
		&& Cape->GetRelativeRotation().Pitch < -15.);
	Rig->Present(.3f, true, 0, 125);
	const auto* Body = CastChecked<UStaticMeshComponent>(Parts(TEXT("DiscipleBody"))[0]);
	const FVector Brow = Body->GetComponentTransform().TransformPosition(FVector(23.,0.,101.));
	TestTrue(TEXT("Right fingertips shade the eyes"), !Leaf->IsVisible()
		&& FVector::Dist(Leaf->GetComponentLocation(), Brow) < 20.);
	Rig->Present(.3f, false, 0, 90);
	TestTrue(TEXT("Shoulder recoils and leaf returns"), Leaf->IsVisible() && Body->GetRelativeRotation().Roll > 20.);
	Rig->Present(.5f, false, 0, 90);
	TestTrue(TEXT("Recovers from hit"), FMath::Abs(Body->GetRelativeRotation().Roll) < 1.);
	return true;
}

#endif
