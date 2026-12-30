#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaiyueTest, "GardenOfRealms.Art.Taiyue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaiyueTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 794))))
	{
		return false;
	}
	auto* Mech = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,0), FRotator::ZeroRotator);
	Mech->Initialize(0, TEXT("FED_U14"));
	FRealmBlockout::Dress(Mech, Data);
	auto Part = [this, Mech](FName Name)
	{
		const auto Pieces = Mech->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return TestEqual(*Name.ToString(), Pieces.Num(), 1) ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Barrel = Part(TEXT("TaiyueGunR"));
	auto* Body = Part(TEXT("TaiyueBody"));
	auto* Left = Part(TEXT("TaiyueShoulderL"));
	auto* Right = Part(TEXT("TaiyueShoulderR"));
	auto* Plate = Part(TEXT("TaiyuePlateR"));
	if (!Barrel || !Body || !Left || !Right || !Plate)
	{
		return false;
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U14_Mesh.FED_U14_Mesh"));
	if (!TestTrue(TEXT("Three LODs"), Mesh && Mesh->GetNumLODs() == 3))
	{
		return false;
	}
	for (bool bShield : {false, true})
	{
		const FName Socket = bShield ? TEXT("Shield") : TEXT("Muzzle");
		const auto* Piece = bShield ? Body : Barrel;
		const auto* Anchor = Mesh->FindSocket(Socket);
		const FVector Tip = Piece->GetSocketLocation(Socket) - Mech->GetActorLocation();
		TestTrue(*Socket.ToString(), Anchor && Piece->DoesSocketExist(Socket) && Anchor->RelativeLocation.Equals(Tip, .5)
			&& (bShield ? Tip.X > 70. && Tip.Z > 250. : Tip.X > 180. && Tip.Y > 100.));
	}
	TestTrue(TEXT("Broad shoulders"), Right->GetComponentLocation().Y - Left->GetComponentLocation().Y > 200.);
	const int32 Band = Left->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Team stripe"), Band != INDEX_NONE && Left->GetMaterial(Band)
		&& Left->GetMaterial(Band) != Left->GetStaticMesh()->GetMaterial(Band));
	for (const TCHAR* Name : {TEXT("TaiyueFootL"), TEXT("TaiyueFootR")})
	{
		const auto* Foot = Part(Name);
		TestTrue(TEXT("Grounded sole"), Foot && FMath::Abs(Foot->Bounds.Origin.Z - Foot->Bounds.BoxExtent.Z) < 2.);
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Mech))
	{
		TestTrue(TEXT("No selection or navigation blockers"), Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
	}
	return true;
}

#endif
