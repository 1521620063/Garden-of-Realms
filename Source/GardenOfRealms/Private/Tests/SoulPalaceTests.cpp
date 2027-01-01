#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace SoulPalaceTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Hall"), TEXT("Frame"), TEXT("PaneL"), TEXT("PaneM"), TEXT("PaneR"),
		TEXT("LeafL"), TEXT("LeafR"), TEXT("Seal1"), TEXT("Seal2"), TEXT("Seal3"), TEXT("Seal4"), TEXT("Seal5"), TEXT("Beacon")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B12_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("SoulPalace/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulPalaceAssets, "GardenOfRealms.Art.SoulPalaceAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSoulPalaceAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B12")) : nullptr;
	const auto* Hull = SoulPalaceTest::Load(TEXT("Mesh"));
	const auto* Base = SoulPalaceTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Soul palace specification"), Spec) || !TestNotNull(TEXT("Soul palace mesh"), Hull)
		|| !TestNotNull(TEXT("Soul palace base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Window and lectern fits its five by five footprint"), Spec->Grid == FIntPoint(5, 5) && Spec->Health == 2500
		&& Bounds.Min.Z > -.1 && Bounds.Max.Z > 855. && Bounds.Max.Z < 1200.
		&& Bounds.Min.X >= -500. && Bounds.Min.Y >= -500. && Bounds.Max.X <= 500. && Bounds.Max.Y <= 500.
		&& Bounds.GetSize().X > 965. && Bounds.GetSize().Y > 965.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : SoulPalaceTest::Names)
	{
		const auto* Piece = SoulPalaceTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Piece))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" LODs"), Piece->GetNumLODs(), 3);
		const auto* Pivot = Base->FindSocket(Name);
		const auto* Rest = Hull->FindSocket(Name);
		TestTrue(Name.ToString() + TEXT(" pivot"), Pivot && Rest && Pivot->RelativeLocation.Equals(Rest->RelativeLocation, .1));
		if (Name == TEXT("Beacon") || Name.ToString().StartsWith(TEXT("Pane")) || Name.ToString().StartsWith(TEXT("Seal")))
		{
			TestTrue(TEXT("Cold lamp"), Piece->GetMaterialIndex(TEXT("coldwick")) != INDEX_NONE);
		}
	}
	for (const auto* Source : {Base, Hull})
	{
		const auto* Book = Source->FindSocket(TEXT("Book"));
		const auto* Emitter = Source->FindSocket(TEXT("Emitter"));
		TestTrue(TEXT("Shared book hinge"), Book && Book->RelativeLocation.Equals(FVector(0., 128., 438.), .1));
		TestTrue(TEXT("Light above the window"), Emitter && Emitter->RelativeLocation.Equals(FVector(0., -269., 855.), .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulPalaceRig, "GardenOfRealms.Art.SoulPalaceRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSoulPalaceRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B12"));
	Site->SetMaxHealth(2500);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : SoulPalaceTest::Names)
	{
		const FName Tag(*(TEXT("SoulPalace") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == SoulPalaceTest::Load(Name));
	}
	auto* Base = Parts.FindChecked(TEXT("Base"));
	TestTrue(TEXT("The three charge windows face the battle camera"),
		Base->GetSocketLocation(TEXT("Book")).Equals(Center + FVector(-128., 0., 438.), .1)
		&& Base->GetSocketLocation(TEXT("Emitter")).Equals(Center + FVector(269., 0., 855.), .1));
	const int32 Band = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Owner band"), Band != INDEX_NONE && Base->GetMaterial(Band)
		&& Base->GetMaterial(Band) != Base->GetStaticMesh()->GetMaterial(Band));
	for (const auto& Pair : Parts)
	{
		TestTrue(Pair.Key.ToString() + TEXT(" assembled at rest"),
			Pair.Value->GetComponentLocation().Equals(Base->GetSocketLocation(Pair.Key), .1));
		const FString Name = Pair.Key.ToString();
		if (Name.StartsWith(TEXT("Leaf")) || Name.StartsWith(TEXT("Seal")))
		{
			TestTrue(Name + TEXT(" hinges on the spine"), Pair.Value->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Book")), .1));
		}
		if (Name.StartsWith(TEXT("Seal")) || Name.StartsWith(TEXT("Pane")))
		{
			TestFalse(Name + TEXT(" starts dark"), Pair.Value->IsVisible());
		}
	}
	return true;
}

#endif
