#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmSwordCannonVisual.h"
#include "Art/RealmWheelContact.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordCannonArt, "GardenOfRealms.Art.TaixuSwordCannon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordCannonArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("TAI_U08"));
	Unit->SetMaxHealth(339);
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Four wheels and three separately loaded sword cases"),
		Parts(TEXT("SwordCannonWheel")).Num() == 4 && Parts(TEXT("SwordCannonCase")).Num() == 3
		&& Parts(TEXT("SwordCannonVolley")).Num() == 3 && Parts(TEXT("SwordCannonBody")).Num() == 1))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U08_Mesh.TAI_U08_Mesh"));
	const auto* Muzzle = Hull ? Hull->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Muzzle on middle case"), Muzzle && Muzzle->RelativeLocation.Equals(FVector(302.,0.,189.), .1));
	auto* Rig = Unit->FindComponentByClass<URealmSwordCannonVisual>();
	if (!TestNotNull(TEXT("Sword cannon rig"), Rig))
	{
		return false;
	}
	const auto* Rack = CastChecked<UStaticMeshComponent>(Parts(TEXT("SwordCannonCase"))[0]);
	auto Loaded = [&]()
	{
		int32 Count = 0;
		for (const auto* Bundle : Parts(TEXT("SwordCannonVolley")))
		{
			Count += CastChecked<UStaticMeshComponent>(Bundle)->IsVisible();
		}
		return Count;
	};
	Rig->Present(.2f, 594, 0, 339);
	TestTrue(TEXT("Restored cooldown does not fire"), Loaded() == 3 && Rack->GetRelativeRotation().Pitch < 8.);
	Rig->Present(.2f, 0, 0, 339);
	Rig->Present(.05f, 600, 0, 339);
	for (int32 Wave = 0; Wave < 3; ++Wave)
	{
		Rig->Present(.02f, 592 - Wave * 10, 0, 339);
		TestEqual(TEXT("One magazine discharged per simulation pulse"), Loaded(), 2 - Wave);
	}
	Rig->Present(.1f, 567, 0, 339);
	TestTrue(TEXT("Cases close and reload"), Loaded() == 3 && Rack->GetRelativeRotation().Pitch < 8.);
	for (double Y : {-2250.,2250.,0.})
	{
		Unit->SetActorLocation({0.,Y - 65.,Y == 0. ? 0. : FRealmRoadGraph::SurfaceZ(Y - 65.)});
		Rig->Present(.1f, 0, 0, 339);
		Unit->SetActorLocation({0.,Y,Y == 0. ? 0. : FRealmRoadGraph::SurfaceZ(Y)});
		Rig->Present(.1f, 0, 0, 339);
		for (const auto* Part : Parts(TEXT("SwordCannonWheel")))
		{
			const FVector Hub = CastChecked<UStaticMeshComponent>(Part)->GetComponentLocation();
			TestTrue(TEXT("Slope and underpass hub contact"), FMath::IsNearlyEqual(Hub.Z,
				RealmHubHeight(Hub.Y, Y == 0. ? 0. : 1., 64.), .2));
		}
	}
	return true;
}

#endif
