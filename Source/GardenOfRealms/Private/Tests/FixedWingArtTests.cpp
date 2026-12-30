#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFixedWingArt, "GardenOfRealms.Art.FederationFixedWing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmFixedWingArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	for (bool bBomber : {false, true})
	{
		const FString Key = bBomber ? TEXT("FED_U11") : TEXT("FED_U10");
		auto* Plane = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,bBomber ? 6100 : 5200,1200), FRotator::ZeroRotator);
		Plane->Initialize(0, FName(*Key));
		FRealmBlockout::Dress(Plane, Data);
		const auto Parts = Plane->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("FixedWingHull"));
		if (!TestEqual(*Key, Parts.Num(), 1))
		{
			continue;
		}
		auto* Hull = CastChecked<UStaticMeshComponent>(Parts[0]);
		const UStaticMesh* Mesh = Hull->GetStaticMesh();
		const FString Base = TEXT("/Game/Civilizations/Federation/");
		if (!TestTrue(TEXT("Production mesh"), Mesh && Mesh->GetPathName() == Base + Key + TEXT("_Mesh.") + Key + TEXT("_Mesh")))
		{
			continue;
		}
		const FVector Size = Mesh->GetBounds().BoxExtent * 2.;
		TestTrue(TEXT("Distinct planforms"), bBomber ? Size.Y > Size.X * 1.3 : Size.X > Size.Y);
		TestTrue(TEXT("Three LODs and clear selection"), Mesh->GetNumLODs() == 3
			&& !Hull->CanEverAffectNavigation() && Hull->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		const int32 Stripe = Hull->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Team bands"), Stripe != INDEX_NONE && Hull->GetMaterial(Stripe)
			&& Hull->GetMaterial(Stripe) != Mesh->GetMaterial(Stripe));
		const FString Folder = bBomber ? TEXT("Bomber") : TEXT("Falcon");
		for (const TCHAR* Name : {TEXT("Body"), TEXT("WingL"), TEXT("WingR"), TEXT("FlapL"), TEXT("FlapR"),
			bBomber ? TEXT("DoorL") : TEXT("MissileL"), bBomber ? TEXT("DoorR") : TEXT("MissileR"),
			bBomber ? TEXT("Bomb") : TEXT("Nozzle")})
		{
			const FString Part = Key + TEXT("_") + Name;
			const FString Path = Base + Folder + TEXT("/") + Part + TEXT(".") + Part;
			const auto* Piece = LoadObject<UStaticMesh>(nullptr, *Path);
			TestTrue(*Part, Piece && Piece->GetNumLODs() == 3);
			if (!bBomber && (FName(Name) == TEXT("WingL") || FName(Name) == TEXT("WingR")))
			{
				const bool bLeft = FName(Name) == TEXT("WingL");
				const FName Socket = bLeft ? TEXT("Rail_L") : TEXT("Rail_R");
				const auto* Anchor = Mesh->FindSocket(Socket);
				const auto* Rail = Piece ? Piece->FindSocket(Socket) : nullptr;
				TestTrue(TEXT("Wing rail matches tip position"), Anchor && Rail
					&& Anchor->RelativeLocation.Equals(Rail->RelativeLocation + FVector(25.,bLeft ? -42. : 42.,70.), .5)
					&& Anchor->RelativeLocation.Y * (bLeft ? -1. : 1.) > 100.);
			}
			if (bBomber && FName(Name) == TEXT("Body"))
			{
				const auto* Bay = Mesh->FindSocket(TEXT("BombBay"));
				const auto* Pivot = Piece ? Piece->FindSocket(TEXT("BombBay")) : nullptr;
				TestTrue(TEXT("Bomb bay below centreline"), Bay && Pivot && Bay->RelativeLocation.Equals(FVector(0.,0.,15.), .5)
					&& Bay->RelativeLocation.Equals(Pivot->RelativeLocation, .5));
			}
		}
	}
	return true;
}

#endif
