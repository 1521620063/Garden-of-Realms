#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace AncientTombTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Lower"), TEXT("Middle"), TEXT("Upper"), TEXT("Rim"),
		TEXT("GateL"), TEXT("GateR"), TEXT("DomeL"), TEXT("DomeR"), TEXT("Light")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B11_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("AncientTomb/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAncientTombAssets, "GardenOfRealms.Art.AncientTombAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAncientTombAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B11")) : nullptr;
	const auto* Hull = AncientTombTest::Load(TEXT("Mesh"));
	const auto* Base = AncientTombTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Ancient tomb specification"), Spec) || !TestNotNull(TEXT("Ancient tomb mesh"), Hull)
		|| !TestNotNull(TEXT("Ancient tomb base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Stepped necropolis fits its five by five footprint"), Spec->Grid == FIntPoint(5, 5) && Spec->Health == 2300
		&& Bounds.Min.Z > -.1 && Bounds.Max.Z > 525. && Bounds.Max.Z < 850.
		&& Bounds.Min.X >= -500. && Bounds.Min.Y >= -500. && Bounds.Max.X <= 500. && Bounds.Max.Y <= 500.
		&& Bounds.GetSize().X > 965. && Bounds.GetSize().Y > 965.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : AncientTombTest::Names)
	{
		const auto* Piece = AncientTombTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Piece))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" LODs"), Piece->GetNumLODs(), 3);
		const auto* Pivot = Base->FindSocket(Name);
		const auto* Rest = Hull->FindSocket(Name);
		TestTrue(Name.ToString() + TEXT(" pivot"), Pivot && Rest && Pivot->RelativeLocation.Equals(Rest->RelativeLocation, .1));
		if (Name == TEXT("Light"))
		{
			TestTrue(TEXT("Cold lamp"), Piece->GetMaterialIndex(TEXT("coldwick")) != INDEX_NONE);
		}
	}
	for (const auto* Source : {Base, Hull})
	{
		for (bool bAir : {false, true})
		{
			const auto* Socket = Source->FindSocket(bAir ? TEXT("AirExit") : TEXT("Exit"));
			TestTrue(TEXT("The socket matches the deployment layer"), Socket
				&& Socket->RelativeLocation.Equals(FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, bAir), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAncientTombRig, "GardenOfRealms.Art.AncientTombRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAncientTombRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B11"));
	Site->SetMaxHealth(2300);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : AncientTombTest::Names)
	{
		const FName Tag(*(TEXT("AncientTomb") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == AncientTombTest::Load(Name));
	}
	auto* Base = Parts.FindChecked(TEXT("Base"));
	const int32 Band = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Owner band"), Band != INDEX_NONE && Base->GetMaterial(Band)
		&& Base->GetMaterial(Band) != Base->GetStaticMesh()->GetMaterial(Band));
	for (const auto& Pair : Parts)
	{
		TestTrue(Pair.Key.ToString() + TEXT(" assembled at rest"),
			Pair.Value->GetComponentLocation().Equals(Base->GetSocketLocation(Pair.Key), .1));
	}
	TestTrue(TEXT("Stone gate and dome start closed"),
		Parts.FindChecked(TEXT("GateL"))->GetRelativeLocation().Equals(FVector(-96., 360., 0.), .1)
		&& Parts.FindChecked(TEXT("GateR"))->GetRelativeLocation().Equals(FVector(96., 360., 0.), .1)
		&& Parts.FindChecked(TEXT("DomeL"))->GetRelativeLocation().Equals(FVector(-104., 0., 525.), .1)
		&& Parts.FindChecked(TEXT("DomeR"))->GetRelativeLocation().Equals(FVector(104., 0., 525.), .1));
	return true;
}

#endif
