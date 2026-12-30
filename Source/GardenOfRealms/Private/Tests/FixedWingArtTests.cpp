#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Art/RealmFixedWingVisual.h"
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
		const auto Parts = Plane->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("FlightBody"));
		if (!TestEqual(*Key, Parts.Num(), 1))
		{
			continue;
		}
		auto* Hull = CastChecked<UStaticMeshComponent>(Parts[0]);
		const FString Base = TEXT("/Game/Civilizations/Federation/");
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *(Base + Key + TEXT("_Mesh.") + Key + TEXT("_Mesh")));
		if (!TestTrue(TEXT("Production mesh"), Mesh && Mesh->GetPathName() == Base + Key + TEXT("_Mesh.") + Key + TEXT("_Mesh")))
		{
			continue;
		}
		const FVector Size = Mesh->GetBounds().BoxExtent * 2.;
		TestTrue(TEXT("Distinct planforms"), bBomber ? Size.Y > Size.X * 1.3 : Size.X > Size.Y);
		TestTrue(TEXT("Three LODs and clear selection"), Mesh->GetNumLODs() == 3
			&& !Hull->CanEverAffectNavigation() && Hull->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		const auto Bands = Plane->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("FlightWingL"));
		if (!TestEqual(TEXT("Left wing"), Bands.Num(), 1))
		{
			continue;
		}
		auto* Panel = CastChecked<UStaticMeshComponent>(Bands[0]);
		const int32 Stripe = Panel->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Team bands"), Stripe != INDEX_NONE && Panel->GetMaterial(Stripe)
			&& Panel->GetMaterial(Stripe) != Panel->GetStaticMesh()->GetMaterial(Stripe));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWingMotionTest, "GardenOfRealms.Art.FixedWingMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWingMotionTest::RunTest(const FString& Parameters)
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
	for (bool bHeavy : {false,true})
	{
		auto* Plane = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,bHeavy ? 6400 : 5300,1200), FRotator::ZeroRotator);
		Plane->Initialize(0, bHeavy ? TEXT("FED_U11") : TEXT("FED_U10"));
		FRealmBlockout::Dress(Plane, Data);
		auto Part = [Plane](FName Name)
		{
			const auto Pieces = Plane->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
			return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
		};
		auto* Wing = Part(TEXT("FlightWingL"));
		auto* Body = Part(TEXT("FlightBody"));
		auto* Flap = Part(TEXT("FlightFlapL"));
		auto* Store = Part(bHeavy ? TEXT("FlightDoorL") : TEXT("FlightMissileL"));
		if (!TestTrue(bHeavy ? TEXT("Articulated bomber") : TEXT("Articulated interceptor"), Wing && Body && Flap && Store))
		{
			continue;
		}
		auto* Rig = Plane->FindComponentByClass<URealmFixedWingVisual>();
		if (!TestNotNull(TEXT("Articulated flight"), Rig))
		{
			continue;
		}
		Rig->Present(.1, false, 0, 0, 300);
		Plane->AddActorWorldOffset({0.,80.,0.});
		Rig->Present(.05, false, 0, 0, 300);
		TestTrue(TEXT("Turn banks inside"), Rig->GetRelativeRotation().Roll > (bHeavy ? 5. : 25.));
		Rig->Present(.3, true, bHeavy ? 700 : 440, 0, 300);
		if (bHeavy)
		{
			TestTrue(TEXT("Bay opens and wings level"), FMath::Abs(Store->GetRelativeRotation().Roll) > 70.
				&& FMath::Abs(Rig->GetRelativeRotation().Roll) < 1.);
			const auto Bombs = Plane->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("FlightBomb"));
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Rig->Present(.05, false, 695 - Index * 10, 0, 300);
				int32 InFlight = 0;
				for (auto* Item : Bombs)
				{
					auto* Bomb = CastChecked<UStaticMeshComponent>(Item);
					InFlight += Bomb->IsVisible() && Bomb->GetRelativeLocation().Z < -100.;
				}
				TestEqual(TEXT("One bomb at each half-second"), InFlight, 1);
			}
			Rig->Present(.4, false, 661, 0, 300);
			TestTrue(TEXT("Doors shut"), Store->GetRelativeRotation().IsNearlyZero(.1));
		}
		else
		{
			TestTrue(TEXT("Pursuit sweeps both wings"), Wing->GetRelativeRotation().Yaw < -15.
				&& Part(TEXT("FlightWingR")) && Part(TEXT("FlightWingR"))->GetRelativeRotation().Yaw > 15.);
			const auto Before = Store->GetComponentLocation();
			Rig->Present(.1, false, 0, Battle.Match.Harvest.GetCore(1), 300);
			TestTrue(TEXT("Missile leaves wing"), FVector::Dist(Before, Store->GetComponentLocation()) > 100.);
			Rig->Present(.4, false, 0, 0, 300);
			TestTrue(TEXT("Empty rail"), !Store->IsVisible());
			Rig->Present(.7, false, 0, 0, 300);
			TestTrue(TEXT("Reloaded on rail"), Store->IsVisible() && Store->GetComponentLocation().Equals(Wing->GetSocketLocation(TEXT("Rail_L")), .1));
		}
		for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Plane))
		{
			TestTrue(TEXT("No pick or navigation blockers"), Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3
				&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
		}
	}
	return true;
}

#endif
