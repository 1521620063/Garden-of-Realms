#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace NightGraveyardTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("WallL"), TEXT("WallR"), TEXT("Front"), TEXT("Back"), TEXT("DoorL"),
		TEXT("DoorR"), TEXT("RowA"), TEXT("RowB"), TEXT("RowC"), TEXT("FlameL"), TEXT("FlameR"), TEXT("Sigil")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B03_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NightGraveyard/");
		const FString Path = TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key;
		return LoadObject<UStaticMesh>(nullptr, *Path);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightGraveyardAssets, "GardenOfRealms.Art.NightGraveyardAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightGraveyardAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B03")) : nullptr;
	const auto* Hull = NightGraveyardTest::Load(TEXT("Mesh"));
	if (!TestNotNull(TEXT("Graveyard definition"), Spec) || !TestNotNull(TEXT("Graveyard mesh"), Hull))
	{
		return false;
	}
	const FVector Exit = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector);
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Four by three foundation"), Spec->Grid == FIntPoint(4, 3) && Bounds.Min.Z >= -.1
		&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.
		&& Bounds.GetSize().X > 740. && Bounds.GetSize().Y > 540.);
	const auto* Base = NightGraveyardTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Foundation"), Base))
	{
		return false;
	}
	TestEqual(TEXT("Whole mesh has three detail levels"), Hull->GetNumLODs(), 3);
	for (FName Name : NightGraveyardTest::Names)
	{
		const auto* Mesh = NightGraveyardTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Mesh))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		if (Name != TEXT("Base"))
		{
			TestNotNull(Name.ToString() + TEXT(" pivot"), Base->FindSocket(Name));
		}
		if (Name == TEXT("RowA") || Name == TEXT("RowB") || Name == TEXT("RowC"))
		{
			const FVector Size = Mesh->GetBoundingBox().GetSize();
			TestTrue(TEXT("A rank of low stones spans the aisle"), Size.X > 500. && Size.Z < 220.);
		}
		if (Name == TEXT("FlameL") || Name == TEXT("FlameR") || Name == TEXT("Sigil"))
		{
			TestTrue(TEXT("Cold light for candles and recruitment"), Mesh->GetMaterialIndex(TEXT("coldwick")) >= 0);
		}
	}
	for (auto* Source : {Hull, Base})
	{
		const auto* Gate = Source->FindSocket(TEXT("Exit"));
		const auto* L = Source->FindSocket(TEXT("DoorL"));
		const auto* R = Source->FindSocket(TEXT("DoorR"));
		TestTrue(TEXT("Production exit clear of iron gates"), Gate && L && R
			&& Gate->RelativeLocation.Equals(Exit, .1) && Exit.Equals(FVector(0., 550., 0.), .1)
			&& L->RelativeLocation.Equals(FVector(-106., 253., 24.), .1)
			&& R->RelativeLocation.Equals(FVector(106., 253., 24.), .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightGraveyardRig, "GardenOfRealms.Art.NightGraveyardRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightGraveyardRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B03"));
	Site->SetMaxHealth(1100);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	for (FName Name : NightGraveyardTest::Names)
	{
		const FName Tag(*(TEXT("Graveyard") + Name.ToString()));
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Parts.Num(), 1))
		{
			return false;
		}
		const auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() == NightGraveyardTest::Load(Name));
		if (Name == TEXT("Sigil"))
		{
			TestFalse(TEXT("No recruitment mark at rest"), Part->IsVisible());
		}
		if (Name == TEXT("Base"))
		{
			const int32 Band = Part->GetMaterialIndex(TEXT("lamp"));
			TestTrue(TEXT("Player stripe"), Band != INDEX_NONE && Part->GetMaterial(Band)
				&& Part->GetMaterial(Band) != Part->GetStaticMesh()->GetMaterial(Band));
			TestTrue(TEXT("Exit in world space"),
				Part->GetSocketLocation(TEXT("Exit")).Equals(Center + FVector(0., 550., 0.), .1));
		}
	}
	return true;
}

#endif
