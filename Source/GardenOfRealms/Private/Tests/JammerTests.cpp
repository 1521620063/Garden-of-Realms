#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmJammerTest, "GardenOfRealms.Art.Jammer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmJammerTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 793))))
	{
		return false;
	}
	auto* Car = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,0), FRotator::ZeroRotator);
	Car->Initialize(0, TEXT("FED_U13"));
	FRealmBlockout::Dress(Car, Data);
	auto Parts = [Car](FName Tag) { return Car->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	const auto Wheels = Parts(TEXT("JammerWheel"));
	TestEqual(TEXT("Three axles"), Wheels.Num(), 6);
	TestEqual(TEXT("Segmented conductors"), Parts(TEXT("JammerContact")).Num(), 3);
	if (!TestEqual(TEXT("High dish"), Parts(TEXT("JammerDish")).Num(), 1)
		|| !TestEqual(TEXT("Side tube"), Parts(TEXT("JammerGun")).Num(), 1))
	{
		return false;
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U13_Mesh.FED_U13_Mesh"));
	if (!TestTrue(TEXT("Three production LODs"), Mesh && Mesh->GetNumLODs() == 3))
	{
		return false;
	}
	for (bool bDish : {true, false})
	{
		auto* Piece = CastChecked<UStaticMeshComponent>(Parts(bDish ? TEXT("JammerDish") : TEXT("JammerGun"))[0]);
		const FName Socket = bDish ? TEXT("Emitter") : TEXT("Muzzle");
		const auto* Anchor = Mesh->FindSocket(Socket);
		const FVector Point = Piece->GetSocketLocation(Socket) - Car->GetActorLocation();
		TestTrue(*Socket.ToString(), Anchor && Piece->DoesSocketExist(Socket) && Anchor->RelativeLocation.Equals(Point, .5)
			&& (bDish ? Point.Z > 240. : Point.X > 200. && Point.Y > 60.));
	}
	for (auto* Wheel : Wheels)
	{
		auto* Tyre = CastChecked<UStaticMeshComponent>(Wheel);
		TestTrue(TEXT("Ground contact"), FMath::Abs(Tyre->Bounds.Origin.Z - Tyre->Bounds.BoxExtent.Z) < 2.);
	}
	const auto Bodies = Parts(TEXT("JammerBody"));
	if (!TestEqual(TEXT("Single chassis"), Bodies.Num(), 1))
	{
		return false;
	}
	auto* Hull = CastChecked<UStaticMeshComponent>(Bodies[0]);
	const int32 Stripe = Hull->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Team identification"), Stripe != INDEX_NONE && Hull->GetMaterial(Stripe)
		&& Hull->GetMaterial(Stripe) != Hull->GetStaticMesh()->GetMaterial(Stripe));
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Car))
	{
		TestTrue(TEXT("No pick or navigation blockers"), Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
	}
	return true;
}

#endif
