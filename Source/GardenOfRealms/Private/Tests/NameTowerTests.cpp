#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace NameTowerTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Tower"), TEXT("Spire"), TEXT("Lantern"), TEXT("Wick"), TEXT("Desk"), TEXT("Book"), TEXT("Cover"),
		TEXT("Page"), TEXT("Ink"), TEXT("ArmorL"), TEXT("ArmorR"), TEXT("Gate"), TEXT("AirGate")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B04_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NameTower/");
		const FString Path = TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key;
		return LoadObject<UStaticMesh>(nullptr, *Path);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNameTowerAssets, "GardenOfRealms.Art.NameTowerAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNameTowerAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B04")) : nullptr;
	const auto* Hull = NameTowerTest::Load(TEXT("Mesh"));
	if (!TestNotNull(TEXT("NameTower definition"), Spec) || !TestNotNull(TEXT("NameTower mesh"), Hull))
	{
		return false;
	}
	const FVector Exit = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector);
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Three by three foundation"), Spec->Grid == FIntPoint(3, 3) && Bounds.Min.Z >= -.1
		&& Bounds.Min.X >= -300. && Bounds.Max.X <= 300. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.
		&& Bounds.GetSize().X > 540. && Bounds.GetSize().Y > 540. && Bounds.GetSize().Z > 780.);
	const auto* Base = NameTowerTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Foundation"), Base))
	{
		return false;
	}
	TestEqual(TEXT("Whole mesh has three detail levels"), Hull->GetNumLODs(), 3);
	for (FName Name : NameTowerTest::Names)
	{
		const auto* Mesh = NameTowerTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Mesh))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		if (Name != TEXT("Base"))
		{
			TestNotNull(Name.ToString() + TEXT(" pivot"), Base->FindSocket(Name));
		}
		if (Name == TEXT("Wick") || Name == TEXT("Ink"))
		{
			TestTrue(TEXT("Cold lantern flame and lettering"), Mesh->GetMaterialIndex(TEXT("coldwick")) >= 0);
		}
	}
	const auto AirExit = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, true);
	for (auto* Source : {Hull, Base})
	{
		const auto* Ground = Source->FindSocket(TEXT("Exit"));
		const auto* Air = Source->FindSocket(TEXT("AirExit"));
		const auto* Light = Source->FindSocket(TEXT("Lantern"));
		const auto* Spine = Source->FindSocket(TEXT("Book"));
		TestTrue(TEXT("Fixed ground and air lanes"), Ground && Air
			&& Ground->RelativeLocation.Equals(Exit, .1) && Exit.Equals(FVector(0., 550., 0.), .1)
			&& Air->RelativeLocation.Equals(AirExit, .1) && AirExit.Equals(Exit + FVector(0., 0., 1200.), .1));
		TestTrue(TEXT("The book faces the player ahead of the suspended lamp"), Light && Spine
			&& Spine->RelativeLocation.X < Light->RelativeLocation.X
			&& Light->RelativeLocation.Equals(FVector(-10., -115., 438.), .1)
			&& Spine->RelativeLocation.Equals(FVector(-137., -78., 171.), .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNameTowerRig, "GardenOfRealms.Art.NameTowerRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNameTowerRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	const FVector Center(4200., -7200., 0.);
	auto* Site = M.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("NGT_B04"));
	Site->SetMaxHealth(950);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	for (FName Name : NameTowerTest::Names)
	{
		const FName Tag(*(TEXT("NameTower") + Name.ToString()));
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Parts.Num(), 1))
		{
			return false;
		}
		const auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() == NameTowerTest::Load(Name));
		if (Name == TEXT("Ink"))
		{
			TestFalse(TEXT("No inscription at rest"), Part->IsVisible());
		}
		if (Name == TEXT("Base"))
		{
			const int32 Band = Part->GetMaterialIndex(TEXT("lamp"));
			TestTrue(TEXT("Player stripe"), Band != INDEX_NONE && Part->GetMaterial(Band)
				&& Part->GetMaterial(Band) != Part->GetStaticMesh()->GetMaterial(Band));
			TestTrue(TEXT("Both exits in world space"),
				Part->GetSocketLocation(TEXT("Exit")).Equals(Center + FVector(0., 550., 0.), .1)
				&& Part->GetSocketLocation(TEXT("AirExit")).Equals(Center + FVector(0., 550., 1200.), .1));
		}
	}
	return true;
}

#endif
