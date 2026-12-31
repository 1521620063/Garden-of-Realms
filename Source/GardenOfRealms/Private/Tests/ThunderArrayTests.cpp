#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmThunderArrayAssets, "GardenOfRealms.Art.ThunderArrayAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmThunderArrayAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B09")) : nullptr;
	if (!TestNotNull(TEXT("Thunder array definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B09_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("ThunderArray/")) + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Hull = Load(TEXT("Mesh"));
	const auto* Base = Load(TEXT("Base"));
	if (!Hull || !Base)
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Tall lightning crown inside the two by two ground footprint"), FMath::Abs(Bounds.Min.Z) < .1
		&& Bounds.Max.Z > 700. && Bounds.Max.Z < 850.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	TestTrue(TEXT("Team inlay on stationary plinth"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Pier = Load(TEXT("Pier"));
	const auto* Ring = Load(TEXT("Ring"));
	const auto* Spindle = Load(TEXT("Spindle"));
	TestTrue(TEXT("Raised pier and separately extinguishable ring"), Pier && Ring
		&& Pier->GetBoundingBox().GetSize().Z > 240. && Ring->GetBoundingBox().GetSize().X > 300.
		&& Ring->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Muzzle = Hull->FindSocket(TEXT("Muzzle"));
	const auto* Apex = Spindle ? Spindle->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Central conductor and whole mesh share the discharge point"), Muzzle && Apex
		&& Muzzle->RelativeLocation.Equals({0.,0.,812.},.1)
		&& (Apex->RelativeLocation + FVector(0.,0.,356.)).Equals(Muzzle->RelativeLocation,.1)
		&& FMath::Abs(Spindle->GetBoundingBox().Max.Z - Apex->RelativeLocation.Z) < .2);
	for (int32 I = 0; I < 6; ++I)
	{
		const auto* Needle = Load(FString::Printf(TEXT("Needle%d"), I));
		const auto* Tip = Needle ? Needle->FindSocket(TEXT("Tip")) : nullptr;
		TestTrue(TEXT("Each movable needle pivots at its heel and ends at a physical tip"), Tip
			&& Tip->RelativeLocation.Equals({0.,0.,324.},.1)
			&& FMath::Abs(Needle->GetBoundingBox().Max.Z - Tip->RelativeLocation.Z) < .2
			&& Needle->GetBoundingBox().Min.Z >= -.1 && Needle->GetBoundingBox().GetSize().X < 85.);
	}
	return true;
}

#endif
