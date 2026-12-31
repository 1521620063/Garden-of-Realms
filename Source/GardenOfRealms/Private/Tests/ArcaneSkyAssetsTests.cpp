#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneSkyAssets, "GardenOfRealms.Art.ArcaneSkyAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneSkyAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bAltar : {true, false})
	{
		const FString Code = bAltar ? TEXT("ARC_B08") : TEXT("ARC_B09");
		const FString Folder = bAltar ? TEXT("SkyAltar") : TEXT("StormSpire");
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
		if (bAltar)
		{
			const auto* Exit = Hull->FindSocket(TEXT("AirExit"));
			const auto* Fixed = Base ? Base->FindSocket(TEXT("AirExit")) : nullptr;
			TestTrue(TEXT("Flight lane ends at the actual air spawn"), Exit && Fixed
				&& Exit->RelativeLocation.Equals(FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, true), .1)
				&& Exit->RelativeLocation.Equals(Fixed->RelativeLocation, .1));
			double Previous = 0.;
			for (int32 I = 0; I < 3; ++I)
			{
				const auto* Deck = LoadPart(FString::Printf(TEXT("Deck%d"), I));
				if (Deck)
				{
					const auto Size = Deck->GetBoundingBox().GetSize();
					TestTrue(TEXT("Distinct ascending deck diameters"), Size.X > 410. && Size.X > Previous + 50.
						&& FMath::IsNearlyEqual(Size.X, Size.Y, 2.) && Size.Z < 110.);
					Previous = Size.X;
				}
			}
			for (const TCHAR* Side : {TEXT("RimL"), TEXT("RimR")})
			{
				const auto* Arc = LoadPart(Side);
				TestTrue(TEXT("Split rim clears an open central lane"), Arc && Arc->GetBoundingBox().GetSize().Y > 550.
					&& Arc->GetBoundingBox().GetSize().X < 380.);
			}
			for (int32 I = 0; I < 4; ++I)
			{
				const auto* Flag = LoadPart(FString::Printf(TEXT("Flag%d"), I));
				TestTrue(TEXT("Individual wind pennants"), Flag && Flag->GetBoundingBox().GetSize().Z > 95.);
			}
			TestTrue(TEXT("Low open flight platform"), Bounds.Max.Z < 690. && Bounds.Max.Z > 420.);
		}
		else
		{
			const auto* Shaft = LoadPart(TEXT("Shaft"));
			const auto* Fork = LoadPart(TEXT("Fork"));
			const auto* Muzzle = Hull->FindSocket(TEXT("Muzzle"));
			const auto* Moving = Fork ? Fork->FindSocket(TEXT("Muzzle")) : nullptr;
			TestTrue(TEXT("High articulated fork with socket above the hinge"), Shaft && Fork && Muzzle && Moving
				&& Shaft->GetBoundingBox().GetSize().Z > 360. && Bounds.Max.Z > 760.
				&& Moving->RelativeLocation.Z > 190. && FMath::Abs(Moving->RelativeLocation.Y) < .1
				&& Muzzle->RelativeLocation.Equals(Moving->RelativeLocation + FVector(0.,0.,533.), .1));
			for (const TCHAR* Side : {TEXT("L"), TEXT("R")})
			{
				const auto* Arm = LoadPart(FString(TEXT("Arm")) + Side);
				const auto* Tip = LoadPart(FString(TEXT("Tip")) + Side);
				TestTrue(TEXT("Separate breakaway tines and live conductors"), Arm && Tip
					&& Arm->GetBoundingBox().GetSize().Z > 140. && Tip->GetBoundingBox().GetSize().Z > 90.
					&& Tip->GetMaterialIndex(TEXT("crystal")) != INDEX_NONE);
			}
		}
	}
	return true;
}

#endif
