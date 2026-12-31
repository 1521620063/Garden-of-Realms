#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTribulationAltarAssets, "GardenOfRealms.Art.TribulationAltarAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTribulationAltarAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B11")) : nullptr;
	if (!TestNotNull(TEXT("Tribulation altar definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B11_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("TribulationAltar/")) + Key + TEXT(".") + Key;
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
	TestTrue(TEXT("Altar stays inside the footprint and below the sword peak"), FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 780. && Bounds.Max.Z < 980.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	for (bool bAir : {false, true})
	{
		const FName Socket(bAir ? TEXT("AirExit") : TEXT("Exit"));
		const FVector Expected = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, bAir);
		const auto* Exit = Hull->FindSocket(Socket);
		const auto* Fixed = Base->FindSocket(Socket);
		TestTrue(Socket.ToString(), Exit && Fixed && Exit->RelativeLocation.Equals(Expected, .1)
			&& Fixed->RelativeLocation.Equals(Expected, .1) && Expected.Equals({0., 750., bAir ? 1200. : 0.}, .1));
	}
	TestTrue(TEXT("Seat inlay"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Lower = Load(TEXT("Lower"));
	const auto* Upper = Load(TEXT("Upper"));
	const auto* Lift = Load(TEXT("Lift"));
	const auto* Ring = Load(TEXT("Ring"));
	TestTrue(TEXT("Terraces taper towards an independent lift"), Lower && Upper && Lift
		&& Lower->GetBoundingBox().GetSize().X > Upper->GetBoundingBox().GetSize().X
		&& Lift->GetBoundingBox().GetSize().X < 350.);
	TestTrue(TEXT("Jade ring with long raised blades"), Ring && Ring->GetMaterialIndex(TEXT("mint")) != INDEX_NONE
		&& Ring->GetBoundingBox().GetSize().X > 650. && Ring->GetBoundingBox().GetSize().Z > 340.);
	for (const TCHAR* Side : {TEXT("L"), TEXT("R")})
	{
		const auto* Gate = Load(FString(TEXT("Gate")) + Side);
		const auto* Steps = Load(FString(TEXT("Steps")) + Side);
		TestTrue(TEXT("Split inner gate and independent stair flights"), Gate && Steps
			&& Gate->GetBoundingBox().GetSize().Z > 144. && Steps->GetBoundingBox().GetSize().Y > 260.);
	}
	return true;
}

#endif
