#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmTimberBeastVisual.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTimberBeastArt, "GardenOfRealms.Art.EmeraldTimberBeast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTimberBeastArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("EMR_U08"));
	Unit->SetMaxHealth(310);
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Four planted hooves, twin ropes, pivoting arm, weight and payload"),
		Parts(TEXT("TimberBeastHoof")).Num() == 4 && Parts(TEXT("TimberBeastRope")).Num() == 2
		&& Parts(TEXT("TimberBeastArm")).Num() == 1 && Parts(TEXT("TimberBeastWeight")).Num() == 1
		&& Parts(TEXT("TimberBeastRock")).Num() == 1 && Parts(TEXT("TimberBeastFrame")).Num() == 1))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U08_Mesh.EMR_U08_Mesh"));
	const auto* Sling = Hull ? Hull->FindSocket(TEXT("Sling")) : nullptr;
	TestTrue(TEXT("Sling socket matches loaded stone"), Sling && Sling->RelativeLocation.Equals(FVector(-287.,0.,421.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmTimberBeastVisual>();
	if (!TestNotNull(TEXT("Throwing assembly"), Rig))
	{
		return false;
	}
	auto Mesh = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	auto* Rock = Mesh(TEXT("TimberBeastRock"));
	auto* Arm = Mesh(TEXT("TimberBeastArm"));
	auto* Weight = Mesh(TEXT("TimberBeastWeight"));
	auto* Frame = Mesh(TEXT("TimberBeastFrame"));
	auto* Enemy = Match.World->SpawnActor<ARealmUnit>(FVector(0.,1500.,0.), FRotator::ZeroRotator);
	Enemy->Initialize(1, TEXT("FED_U02"));
	Unit->SetActorLocation(FVector(18.,0.,0.));
	Rig->Present(.05f, 0, 310);
	for (int32 I = 0; I < 10; ++I)
	{
		Rig->Present(.01f, 0, 310);
		TestTrue(TEXT("Latch holds between movement snapshots"), Arm->GetRelativeRotation().IsNearlyZero());
	}
	Unit->SetActorLocation(FVector::ZeroVector);
	Rig->Present(.4f, 0, 310);
	Rig->Present(.05f, Enemy->GetEntityId(), 310);
	Rig->Present(.4f, 0, 310);
	const FVector ArmAxis = Arm->GetRelativeTransform().GetUnitAxis(EAxis::X);
	AddInfo(FString::Printf(TEXT("Throw axis %s, pitch %.1f, weight up %.3f, stone height %.1f"),
		*ArmAxis.ToString(), Arm->GetRelativeRotation().Pitch, Weight->GetUpVector().Z, Rock->GetComponentLocation().Z));
	TestTrue(TEXT("Arm passes vertical"), ArmAxis.X < 0. && ArmAxis.Z < -.95);
	TestTrue(TEXT("Weight hangs plumb"), Weight->GetUpVector().Z > .999);
	TestTrue(TEXT("Stone clears the frame"), Rock->GetComponentLocation().Z > 500.);
	Rig->Present(.36f, 0, 310);
	TestTrue(TEXT("Stone arcs toward target"), Rock->IsVisible() && Rock->GetComponentLocation().Y > 660.
		&& Rock->GetComponentLocation().Z > 570.);
	Rig->Present(.4f, 0, 210);
	TestTrue(TEXT("Impact removes stone and damage shifts frame"), !Rock->IsVisible() && Frame->GetRelativeLocation().X < -10.);
	Rig->Present(.55f, 0, 210);
	TestTrue(TEXT("Reload and recover"), Rock->IsVisible() && FMath::Abs(Arm->GetRelativeRotation().Pitch) < 2.
		&& Frame->GetRelativeRotation().IsNearlyZero() && Rock->GetComponentLocation().Y < -270.);
	return true;
}

#endif
