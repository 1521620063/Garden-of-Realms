#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace MemoryGalleryTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Arch1"), TEXT("Arch2"), TEXT("Arch3"), TEXT("Arch4"), TEXT("Arch5"),
		TEXT("Light1"), TEXT("Light2"), TEXT("Light3"), TEXT("Light4"), TEXT("Light5"),
		TEXT("Scroll"), TEXT("Roller"), TEXT("Seal")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B06_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("MemoryGallery/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMemoryGalleryAssets, "GardenOfRealms.Art.MemoryGalleryAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmMemoryGalleryAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B06")) : nullptr;
	const auto* Hull = MemoryGalleryTest::Load(TEXT("Mesh"));
	const auto* Base = MemoryGalleryTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Memory gallery specification"), Spec) || !TestNotNull(TEXT("Memory gallery mesh"), Hull)
		|| !TestNotNull(TEXT("Memory gallery base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Four by four research gallery"), Spec->Grid == FIntPoint(4, 4) && Spec->Health == 1350
		&& Bounds.Min.Z > -.1 && Bounds.Max.Z > 350. && Bounds.Max.Z < 640.
		&& Bounds.Min.X >= -400. && Bounds.Min.Y >= -400. && Bounds.Max.X <= 400. && Bounds.Max.Y <= 400.
		&& Bounds.GetSize().X > 760. && Bounds.GetSize().Y > 760.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : MemoryGalleryTest::Names)
	{
		const auto* Piece = MemoryGalleryTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Piece))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" LODs"), Piece->GetNumLODs(), 3);
		const auto* Pivot = Base->FindSocket(Name);
		const auto* Rest = Hull->FindSocket(Name);
		TestTrue(Name.ToString() + TEXT(" pivot"), Pivot && Rest && Pivot->RelativeLocation.Equals(Rest->RelativeLocation, .1));
		if (Name.ToString().StartsWith(TEXT("Light")))
		{
			TestTrue(TEXT("Cold fire crystal"), Piece->GetMaterialIndex(TEXT("coldwick")) != INDEX_NONE);
		}
	}
	for (const auto* Source : {Base, Hull})
	{
		const auto* Lab = Source->FindSocket(TEXT("Lab"));
		TestTrue(TEXT("The archive seal rests at Lab"), Lab && Lab->RelativeLocation.Equals(FVector(-57., 176., 149.), .1));
		for (int32 I = 0; I < 5; ++I)
		{
			const auto* Arch = Source->FindSocket(*FString::Printf(TEXT("Arch%d"), I + 1));
			const auto* Light = Source->FindSocket(*FString::Printf(TEXT("Light%d"), I + 1));
			const double Y = 136. * (I - 2);
			TestTrue(TEXT("A reading lamp faces each vault"), Arch && Light
				&& Arch->RelativeLocation.Equals(FVector(128., Y, 24.), .1)
				&& Light->RelativeLocation.Equals(FVector(-207., Y, 165.), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMemoryGalleryRig, "GardenOfRealms.Art.MemoryGalleryRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmMemoryGalleryRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B06"));
	Site->SetMaxHealth(1350);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : MemoryGalleryTest::Names)
	{
		const FName Tag(*(TEXT("MemoryGallery") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == MemoryGalleryTest::Load(Name));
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
	for (const auto* Name : {TEXT("Scroll"), TEXT("Roller"), TEXT("Seal")})
	{
		TestFalse(TEXT("No private research visible at assembly"), Parts.FindChecked(Name)->IsVisible());
	}
	TestTrue(TEXT("The manuscript spans the width of the five bays"), Base->GetSocketLocation(TEXT("Scroll")).Equals(
		Center + FVector(-57., -308., 149.), .1) && Base->GetSocketLocation(TEXT("Roller")).Equals(
		Center + FVector(-57., 308., 149.), .1));
	return true;
}

#endif
