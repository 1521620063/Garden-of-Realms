#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneCampusAssets, "GardenOfRealms.Art.ArcaneCampusAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneCampusAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bTower : {true, false})
	{
		const FString Code = bTower ? TEXT("ARC_B02") : TEXT("ARC_B03");
		const FString Folder = bTower ? TEXT("Purifier") : TEXT("Academy");
		const auto* Spec = Data->GetCatalog().FindBuilding(FName(*Code));
		auto LoadPart = [&](const FString& Part)
		{
			const FString Key = Code + TEXT("_") + Part;
			const FString Path = TEXT("/Game/Civilizations/Arcane/") +
				(Part == TEXT("Mesh") ? FString() : Folder + TEXT("/")) + Key + TEXT(".") + Key;
			auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" distance levels"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = LoadPart(TEXT("Mesh"));
		if (!TestNotNull(Code + TEXT(" definition"), Spec) || !Hull)
		{
			continue;
		}
		const auto Bounds = Hull->GetBoundingBox();
		TestTrue(Code + TEXT(" fits lot around ground pivot"), FMath::Abs(Bounds.Min.Z) < .2
			&& FMath::Max(FMath::Abs(Bounds.Min.X), Bounds.Max.X) <= Spec->Grid.X * 100.
			&& FMath::Max(FMath::Abs(Bounds.Min.Y), Bounds.Max.Y) <= Spec->Grid.Y * 100.);
		const auto* Base = LoadPart(TEXT("Base"));
		if (!Base)
		{
			continue;
		}
		TestTrue(Code + TEXT(" seat inlay"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		for (const auto* Mesh : {Hull, Base})
		{
			const auto* Exit = Mesh->FindSocket(TEXT("Exit"));
			TestTrue(Code + TEXT(" production exit"), Exit && Exit->RelativeLocation.Equals(
				FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector), .1));
			if (bTower)
			{
				const auto* Dock = Mesh->FindSocket(TEXT("Dock"));
				TestTrue(TEXT("Collector lane before exit"), Dock && Dock->RelativeLocation.Equals({0.,550.,0.}, .1));
			}
		}
		if (bTower)
		{
			const auto* Gem = LoadPart(TEXT("Spindle"));
			const auto* Tray = LoadPart(TEXT("Tray"));
			TestTrue(TEXT("Tall upright crystal"), Gem && Gem->GetBoundingBox().GetSize().Z > 320. && Bounds.Max.Z > 720.);
			TestTrue(TEXT("Low receiving trough"), Tray && Tray->GetBoundingBox().GetSize().Z < 120.);
			LoadPart(TEXT("Collar"));
			LoadPart(TEXT("Basin"));
			LoadPart(TEXT("ClaspL"));
			LoadPart(TEXT("ClaspR"));
		}
		else
		{
			TestTrue(TEXT("Low portico"), Bounds.Max.Z < 520.);
			for (int32 I = 0; I < 3; ++I)
			{
				LoadPart(FString::Printf(TEXT("Door%d"), I));
				LoadPart(FString::Printf(TEXT("Arch%d"), I));
				const auto* Seats = LoadPart(FString::Printf(TEXT("Tier%d"), I));
				TestTrue(TEXT("Paired seating around the aisle"), Seats && Seats->GetBoundingBox().Min.X < -120.
					&& Seats->GetBoundingBox().Max.X > 120.);
			}
		}
	}
	return true;
}

#endif
