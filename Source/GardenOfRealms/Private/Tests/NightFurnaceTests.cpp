#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace NightFurnaceTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Frame"), TEXT("Door"), TEXT("Stack"), TEXT("Bricks"), TEXT("Vent"),
		TEXT("Lid"), TEXT("RailL"), TEXT("RailR"), TEXT("Lift"), TEXT("Tray"), TEXT("Crystals")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B02_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NightFurnace/");
		const FString Path = TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key;
		return LoadObject<UStaticMesh>(nullptr, *Path);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightFurnaceAssets, "GardenOfRealms.Art.NightFurnaceAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightFurnaceAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B02")) : nullptr;
	const auto* Hull = NightFurnaceTest::Load(TEXT("Mesh"));
	if (!TestNotNull(TEXT("Furnace definition"), Spec) || !TestNotNull(TEXT("Furnace mesh"), Hull))
	{
		return false;
	}
	const FVector Exit = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector);
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Four by four foundation"), Spec->Grid == FIntPoint(4, 4) && Bounds.Min.Z >= -.1
		&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -400. && Bounds.Max.Y <= 400.
		&& Bounds.GetSize().X > 740. && Bounds.GetSize().Y > 740.);
	const auto* Base = NightFurnaceTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Foundation"), Base))
	{
		return false;
	}
	TestEqual(TEXT("Whole mesh has three detail levels"), Hull->GetNumLODs(), 3);
	for (FName Name : NightFurnaceTest::Names)
	{
		const auto* Mesh = NightFurnaceTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Mesh))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		if (Name != TEXT("Base"))
		{
			TestNotNull(Name.ToString() + TEXT(" pivot"), Base->FindSocket(Name));
		}
		if (Name == TEXT("RailL") || Name == TEXT("RailR"))
		{
			TestTrue(TEXT("Long cross track"), Mesh->GetBoundingBox().GetSize().X > 310.);
		}
		if (Name == TEXT("Vent") || Name == TEXT("Stack"))
		{
			TestTrue(TEXT("Cold flame on vents and seams"), Mesh->GetMaterialIndex(TEXT("coldwick")) >= 0);
		}
		if (Name == TEXT("Base"))
		{
			for (auto* Source : {Hull, Mesh})
			{
				const auto* Dock = Source->FindSocket(TEXT("Dock"));
				const auto* Gate = Source->FindSocket(TEXT("Exit"));
				const auto* Mouth = Source->FindSocket(TEXT("Mouth"));
				TestTrue(TEXT("Ore drops into the deep furnace"), Mouth
					&& Mouth->RelativeLocation.Equals(FVector(-172., -91., 390.), .1));
				TestTrue(TEXT("Separate return and spawn sockets"), Dock && Gate
					&& Dock->RelativeLocation.Equals(FVector(0., 550., 0.), .1)
					&& Gate->RelativeLocation.Equals(Exit, .1) && Exit.Equals(FVector(0., 650., 0.), .1));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightFurnaceRig, "GardenOfRealms.Art.NightFurnaceRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightFurnaceRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B02"));
	Site->SetMaxHealth(1500);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	for (FName Name : NightFurnaceTest::Names)
	{
		const FName Tag(*(TEXT("Furnace") + Name.ToString()));
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Parts.Num(), 1))
		{
			return false;
		}
		const auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() == NightFurnaceTest::Load(Name));
		if (Name == TEXT("Crystals"))
		{
			TestFalse(TEXT("No phantom ore at rest"), Part->IsVisible());
		}
		if (Name == TEXT("Base"))
		{
			const int32 Band = Part->GetMaterialIndex(TEXT("lamp"));
			TestTrue(TEXT("Player stripe"), Band != INDEX_NONE && Part->GetMaterial(Band)
				&& Part->GetMaterial(Band) != Part->GetStaticMesh()->GetMaterial(Band));
			TestTrue(TEXT("Building world space"), Part->GetSocketLocation(TEXT("Dock")).Equals(Center + FVector(0., 550., 0.), .1)
				&& Part->GetSocketLocation(TEXT("Exit")).Equals(Center + FVector(0., 650., 0.), .1));
		}
	}
	return true;
}

#endif
