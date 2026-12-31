#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHeavenShrineAssets, "GardenOfRealms.Art.HeavenShrineAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHeavenShrineAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B12")) : nullptr;
	if (!TestNotNull(TEXT("Heaven shrine definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B12_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("HeavenShrine/")) + Key + TEXT(".") + Key;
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
	TestTrue(TEXT("Twin pillar shrine fits the site"), FMath::Abs(Bounds.Min.Z) < .2 && Bounds.Max.Z > 940.
		&& Bounds.Max.Z < 1110. && FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	TestTrue(TEXT("Team colour on the dais"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Sword = Load(TEXT("Sword"));
	const auto* Tip = Sword ? Sword->FindSocket(TEXT("Emitter")) : nullptr;
	const auto* Socket = Hull->FindSocket(TEXT("Emitter"));
	TestTrue(TEXT("Emitter follows the sword tip"), Sword && Tip && Socket
		&& Tip->RelativeLocation.Equals({0., 0., 578.}, .2)
		&& Socket->RelativeLocation.Equals(Tip->RelativeLocation + FVector(0., 0., 464.), .2)
		&& FMath::Abs(Sword->GetBoundingBox().Max.Z - Tip->RelativeLocation.Z) < 1.);
	const auto* Dais = Load(TEXT("Dais"));
	TestTrue(TEXT("Freestanding altar"), Dais && Dais->GetBoundingBox().GetSize().Z > 160.);
	for (const TCHAR* Side : {TEXT("L"), TEXT("R")})
	{
		const auto* Pillar = Load(FString(TEXT("Pillar")) + Side);
		const auto* Banner = Load(FString(TEXT("Banner")) + Side);
		TestTrue(TEXT("Separate lightning pillars and wind vanes"), Pillar && Banner
			&& Pillar->GetBoundingBox().GetSize().Z > 690. && Banner->GetBoundingBox().GetSize().X > 225.);
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Seal = Load(FString::Printf(TEXT("Seal%d"), I));
		TestTrue(TEXT("One illuminated seal per strike"), Seal && Seal->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	}
	return true;
}

#endif
