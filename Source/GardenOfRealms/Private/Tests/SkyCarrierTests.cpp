#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyCarrierTest, "GardenOfRealms.Art.SkyCarrier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSkyCarrierTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 795))))
	{
		return false;
	}
	auto* Ship = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,1200), FRotator::ZeroRotator);
	Ship->Initialize(0, TEXT("FED_U15"));
	FRealmBlockout::Dress(Ship, Data);
	auto Parts = [Ship](FName Tag) { return Ship->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	auto Part = [&](FName Tag)
	{
		const auto Pieces = Parts(Tag);
		return TestEqual(*Tag.ToString(), Pieces.Num(), 1) ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Deck = Part(TEXT("CarrierDeck"));
	auto* Top = Part(TEXT("CarrierTop"));
	auto* Bottom = Part(TEXT("CarrierBottom"));
	TestEqual(TEXT("Paired side bays"), Parts(TEXT("CarrierDoor")).Num(), 2);
	TestEqual(TEXT("Differential engines"), Parts(TEXT("CarrierEngine")).Num(), 2);
	TestEqual(TEXT("Two groups of three escort lights"), Parts(TEXT("CarrierLight")).Num(), 6);
	if (!Deck || !Top || !Bottom)
	{
		return false;
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U15_Mesh.FED_U15_Mesh"));
	if (!TestTrue(TEXT("Production deck has three LODs"), Mesh && Mesh->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Size = Mesh->GetBounds().BoxExtent * 2.;
	TestTrue(TEXT("Long carrier deck"), Size.X > Size.Y * 1.85 && Size.X > 900.);
	for (const TCHAR* Name : {TEXT("GunTop"), TEXT("GunBottom"), TEXT("Hangar")})
	{
		const FName Socket(Name);
		const auto* Piece = Socket == TEXT("Hangar") ? Deck : Socket == TEXT("GunTop") ? Top : Bottom;
		const auto* Anchor = Mesh->FindSocket(Socket);
		const FVector Point = Piece->GetSocketLocation(Socket) - Ship->GetActorLocation();
		TestTrue(Name, Anchor && Piece->DoesSocketExist(Socket) && Anchor->RelativeLocation.Equals(Point, .5));
	}
	TestTrue(TEXT("Independent upper and lower mounts"), Top->GetComponentLocation().Z > Bottom->GetComponentLocation().Z + 110.);
	const int32 Band = Deck->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat marking on deck"), Band != INDEX_NONE && Deck->GetMaterial(Band)
		&& Deck->GetMaterial(Band) != Deck->GetStaticMesh()->GetMaterial(Band));
	for (auto* Light : Parts(TEXT("CarrierLight")))
	{
		TestTrue(TEXT("Stowed escorts belong to the ship"), Light->GetOwner() == Ship && !CastChecked<UStaticMeshComponent>(Light)->IsVisible());
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Ship))
	{
		TestTrue(TEXT("No extra pick or navigation targets"), Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
	}
	return true;
}

#endif
