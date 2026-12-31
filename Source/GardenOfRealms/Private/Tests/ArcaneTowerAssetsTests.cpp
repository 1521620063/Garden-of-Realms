#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneTowerAssets, "GardenOfRealms.Art.ArcaneTowerAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneTowerAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bReservoir : {true, false})
	{
		const FString Code = bReservoir ? TEXT("ARC_B04") : TEXT("ARC_B05");
		const FString Folder = bReservoir ? TEXT("Reservoir") : TEXT("Prism");
		const auto* Spec = Data->GetCatalog().FindBuilding(FName(*Code));
		auto LoadPart = [&](const FString& Part)
		{
			const FString Key = Code + TEXT("_") + Part;
			const FString Path = TEXT("/Game/Civilizations/Arcane/") +
				(Part == TEXT("Mesh") ? FString() : Folder + TEXT("/")) + Key + TEXT(".") + Key;
			auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = LoadPart(TEXT("Mesh"));
		if (!Hull || !TestNotNull(Code + TEXT(" definition"), Spec))
		{
			continue;
		}
		const auto Bounds = Hull->GetBoundingBox();
		TestTrue(Code + TEXT(" centered within footprint on ground"), FMath::Abs(Bounds.Min.Z) < .2
			&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
			&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
		const auto* Base = LoadPart(TEXT("Base"));
		TestTrue(Code + TEXT(" team inlay"), Base && Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		if (bReservoir)
		{
			const auto* Anchor = Hull->FindSocket(TEXT("Reservoir"));
			const auto* Fixed = Base ? Base->FindSocket(TEXT("Reservoir")) : nullptr;
			TestTrue(TEXT("Centered energy store with fixed socket"), Anchor && Fixed
				&& Anchor->RelativeLocation.Equals(Fixed->RelativeLocation,.1)
				&& Anchor->RelativeLocation.Size2D() < .1 && Anchor->RelativeLocation.Z > 300.
				&& Anchor->RelativeLocation.Z < Bounds.Max.Z && Bounds.Max.Z > 750.);
			LoadPart(TEXT("Dial"));
			LoadPart(TEXT("Gauge"));
			for (int32 I = 0; I < 3; ++I)
			{
				const auto* Ring = LoadPart(FString::Printf(TEXT("Ring%d"), I));
				const auto* Mirror = LoadPart(FString::Printf(TEXT("Mirror%d"), I));
				TestTrue(TEXT("Stacked ring and broad mirror"), Ring && Mirror
					&& Ring->GetBoundingBox().GetSize().X > 240. && Mirror->GetBoundingBox().GetSize().Z > 150.);
			}
			for (const TCHAR* Symbol : {TEXT("Drop"), TEXT("Bolt"), TEXT("Frost")})
			{
				const auto* Face = LoadPart(Symbol);
				TestTrue(TEXT("Interchangeable emblem centered on mirror"), Face
					&& Face->GetBoundingBox().GetSize().Z > 80. && Face->GetBoundingBox().GetSize().Y < 30.);
			}
		}
		else
		{
			const auto* Turntable = LoadPart(TEXT("Turntable"));
			const auto* Lens = LoadPart(TEXT("Lens"));
			const auto* Muzzle = Hull->FindSocket(TEXT("Muzzle"));
			const auto* Moving = Lens ? Lens->FindSocket(TEXT("Muzzle")) : nullptr;
			TestTrue(TEXT("Low profile with rotating muzzle on positive X"), Turntable && Muzzle && Moving
				&& Bounds.Max.Z < 480. && Muzzle->RelativeLocation.X > 90.
				&& Muzzle->RelativeLocation.Equals(Moving->RelativeLocation + FVector(0.,0.,290.), .1));
			for (int32 I = 0; I < 3; ++I)
			{
				const auto* Facet = LoadPart(FString::Printf(TEXT("Facet%d"), I));
				TestTrue(TEXT("Independent crystal fragments"), Facet && Facet->GetBoundingBox().GetSize().Z > 150.);
			}
		}
	}
	return true;
}

#endif
