#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmCorrosionCartVisual.h"
#include "Navigation/RealmRoadGraph.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCorrosionCartArt, "GardenOfRealms.Art.EternalNightCorrosionCart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCorrosionCartArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("NGT_U08"));
	Unit->SetMaxHealth(268);
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Four wheels, long throwing arm, winch, latch, sealed jar and lid"),
		Parts(TEXT("CorrosionCartWheel")).Num() == 4 && Parts(TEXT("CorrosionCartLatch")).Num() == 1
		&& Parts(TEXT("CorrosionCartArm")).Num() == 1 && Parts(TEXT("CorrosionCartWinch")).Num() == 1
		&& Parts(TEXT("CorrosionCartJar")).Num() == 1 && Parts(TEXT("CorrosionCartLid")).Num() == 1))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U08_Mesh.NGT_U08_Mesh"));
	const auto* Sling = Hull ? Hull->FindSocket(TEXT("Sling")) : nullptr;
	TestTrue(TEXT("Sling socket matches loaded jar"), Sling && Sling->RelativeLocation.Equals(FVector(-246.,0.,310.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmCorrosionCartVisual>();
	if (!TestNotNull(TEXT("Cart rig"), Rig))
	{
		return false;
	}
	auto Mesh = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	auto* Arm = Mesh(TEXT("CorrosionCartArm"));
	auto* Winch = Mesh(TEXT("CorrosionCartWinch"));
	auto* Wheel = Mesh(TEXT("CorrosionCartWheel"));
	auto* Latch = Mesh(TEXT("CorrosionCartLatch"));
	auto* Jar = Mesh(TEXT("CorrosionCartJar"));
	auto* Lid = Mesh(TEXT("CorrosionCartLid"));
	auto* Enemy = Match.World->SpawnActor<ARealmUnit>(FVector(0.,1500.,0.), FRotator::ZeroRotator);
	Enemy->Initialize(1, TEXT("FED_U02"));
	Unit->SetActorLocation(FVector(78.,0.,0.));
	Rig->Present(.05f, 0, 268);
	TestTrue(TEXT("Wheel rolls one radian and arm stays locked"), Arm->GetRelativeRotation().IsNearlyZero()
		&& FMath::IsNearlyEqual(Wheel->GetRelativeRotation().Pitch, -FMath::RadiansToDegrees(1.), .1));
	Unit->SetActorLocation(FVector::ZeroVector);
	Rig->Present(.1f, Enemy->GetEntityId(), 268);
	Rig->Present(.12f, Enemy->GetEntityId(), 268);
	TestTrue(TEXT("Unlatch before throwing"), Latch->GetRelativeRotation().Pitch < -60.
		&& Lid->GetRelativeRotation().Pitch > 18. && Arm->GetRelativeRotation().IsNearlyZero(.1));
	Rig->Present(.28f, 0, 268);
	TestTrue(TEXT("Winch pays out, jar clears frame"), !Winch->GetRelativeRotation().IsNearlyZero()
		&& Arm->GetRelativeTransform().GetUnitAxis(EAxis::X).Z < -.95 && Jar->GetComponentLocation().Z > 495.);
	Enemy->SetActorLocation(FVector(2000.,0.,0.));
	Rig->Present(.37f, 0, 268);
	TestTrue(TEXT("Ballistic path retains observed aim"), Jar->IsVisible() && Jar->GetComponentLocation().Y > 720.
		&& Jar->GetComponentLocation().Z > 600. && FMath::Abs(Jar->GetComponentLocation().X) < .1);
	Rig->Present(.42f, 0, 168);
	TestTrue(TEXT("Impact hides jar and lid, axle knocked loose"), !Jar->IsVisible() && !Lid->IsVisible()
		&& FMath::Abs(Wheel->GetRelativeLocation().Y) > 155.);
	Rig->Present(.6f, 0, 168);
	TestTrue(TEXT("Rewind, reload and lock"), Jar->IsVisible() && Lid->IsVisible()
		&& Arm->GetRelativeRotation().IsNearlyZero() && Winch->GetRelativeRotation().IsNearlyZero()
		&& Latch->GetRelativeRotation().IsNearlyZero() && Jar->GetComponentLocation().Y < -240.);
	for (double Y : {2050., 0.})
	{
		Unit->SetActorLocation(FVector(0.,Y,Y ? FRealmRoadGraph::SurfaceZ(Y) : 0.));
		Rig->Present(.4f, 0, 168);
		for (auto* Piece : Parts(TEXT("CorrosionCartWheel")))
		{
			const FVector Hub = CastChecked<UStaticMeshComponent>(Piece)->GetComponentLocation();
			TestTrue(TEXT("All rims follow ramp or stay under bridge"),
				FMath::IsNearlyEqual(Hub.Z - 78., Y ? FRealmRoadGraph::SurfaceZ(Hub.Y) : 0., .1));
		}
	}
	return true;
}

#endif
