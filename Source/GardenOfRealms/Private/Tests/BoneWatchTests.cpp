#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace BoneWatchTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("RibL"), TEXT("RibR"), TEXT("Rack"),
		TEXT("JawL"), TEXT("JawR"), TEXT("Heart"), TEXT("Spike")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B05_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("BoneWatch/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBoneWatchAssets, "GardenOfRealms.Art.BoneWatchAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBoneWatchAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B05")) : nullptr;
	const auto* Hull = BoneWatchTest::Load(TEXT("Mesh"));
	const auto* Base = BoneWatchTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Bone watch specification"), Spec) || !TestNotNull(TEXT("Bone watch mesh"), Hull)
		|| !TestNotNull(TEXT("Bone watch base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Low two by two ground defense"), Spec->Grid == FIntPoint(2, 2) && Spec->Health == 820
		&& Bounds.Min.Z > -.1 && Bounds.Max.Z > 200. && Bounds.Max.Z < 300.
		&& Bounds.Min.X >= -200. && Bounds.Min.Y >= -200. && Bounds.Max.X <= 200. && Bounds.Max.Y <= 200.
		&& Bounds.GetSize().X > 365. && Bounds.GetSize().Y > 365.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : BoneWatchTest::Names)
	{
		const auto* Piece = BoneWatchTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Piece))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" LODs"), Piece->GetNumLODs(), 3);
		const auto* Pivot = Base->FindSocket(Name);
		const auto* Rest = Hull->FindSocket(Name);
		TestTrue(Name.ToString() + TEXT(" pivot"), Pivot && Rest && Pivot->RelativeLocation.Equals(Rest->RelativeLocation, .1));
		if (Name == TEXT("Heart"))
		{
			TestTrue(TEXT("Cold fire crystal"), Piece->GetMaterialIndex(TEXT("coldwick")) != INDEX_NONE);
		}
	}
	for (const auto* Source : {Base, Hull})
	{
		const auto* Muzzle = Source->FindSocket(TEXT("Muzzle"));
		TestTrue(TEXT("Level muzzle"), Muzzle && Muzzle->RelativeLocation.Equals(FVector(168., 0., 174.), .1));
	}
	const auto* Rack = BoneWatchTest::Load(TEXT("Rack"));
	const auto* Socket = Rack ? Rack->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Muzzle follows the turntable"), Socket && Socket->RelativeLocation.Equals(FVector(168., 0., 50.), .1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBoneWatchRig, "GardenOfRealms.Art.BoneWatchRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBoneWatchRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	const FVector Center(4200., -7200., 0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("NGT_B05"));
	Site->SetMaxHealth(820);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : BoneWatchTest::Names)
	{
		const FName Tag(*(TEXT("BoneWatch") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == BoneWatchTest::Load(Name));
	}
	auto* Base = Parts.FindChecked(TEXT("Base"));
	auto* Rack = Parts.FindChecked(TEXT("Rack"));
	const int32 Band = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Owner band"), Band != INDEX_NONE && Base->GetMaterial(Band)
		&& Base->GetMaterial(Band) != Base->GetStaticMesh()->GetMaterial(Band));
	for (const auto& Pair : Parts)
	{
		TestTrue(Pair.Key.ToString() + TEXT(" assembled at rest"),
			Pair.Value->GetComponentLocation().Equals(Base->GetSocketLocation(Pair.Key), .1));
	}
	Rack->SetRelativeRotation(FRotator(0., 90., 0.));
	TestTrue(TEXT("The weapon train rotates above fixed ribs"),
		Rack->GetSocketLocation(TEXT("Muzzle")).Equals(Center + FVector(0., 168., 174.), .1)
		&& Parts.FindChecked(TEXT("Spike"))->GetComponentLocation().Equals(Center + FVector(0., 55., 174.), .1)
		&& Parts.FindChecked(TEXT("JawL"))->GetComponentLocation().Equals(Center + FVector(76., 0., 174.), .1)
		&& Parts.FindChecked(TEXT("JawR"))->GetComponentLocation().Equals(Center + FVector(-76., 0., 174.), .1)
		&& Parts.FindChecked(TEXT("RibL"))->GetComponentLocation().Equals(Center + FVector(0., -110., 18.), .1)
		&& Parts.FindChecked(TEXT("RibR"))->GetComponentLocation().Equals(Center + FVector(0., 110., 18.), .1));
	return true;
}

#endif
