#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneGateAssets, "GardenOfRealms.Art.ArcaneGateAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneGateAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bBeacon : {true, false})
	{
		const FString Code = bBeacon ? TEXT("ARC_B10") : TEXT("ARC_B11");
		const FString Folder = bBeacon ? TEXT("SpatialBeacon") : TEXT("HighCollege");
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
		if (bBeacon)
		{
			const auto* Lens = LoadPart(TEXT("Lens"));
			const auto* Sensor = Hull->FindSocket(TEXT("Sensor"));
			const auto* Moving = Lens ? Lens->FindSocket(TEXT("Sensor")) : nullptr;
			TestTrue(TEXT("Sensor sits on the front glass of the moving lens"), Sensor && Moving
				&& Moving->RelativeLocation.Equals(FVector(0.,46.,0.), .1)
				&& Sensor->RelativeLocation.Equals(Moving->RelativeLocation + FVector(212.,48.,362.), .1)
				&& Lens->GetMaterialIndex(TEXT("crystal")) != INDEX_NONE);
			for (const TCHAR* Side : {TEXT("ArcL"), TEXT("ArcR")})
			{
				const auto* Arc = LoadPart(Side);
				if (Arc)
				{
					const auto Box = Arc->GetBoundingBox();
					const bool bRight = FString(Side) == TEXT("ArcR");
					TestTrue(TEXT("Upright arcs keep the crown open and share a center"),
						Box.GetSize().Z > 390. && Box.GetSize().Y < 110.
						&& (bRight ? Box.Min.X : -Box.Max.X) > 22.
						&& (bRight ? Box.Max.X : -Box.Min.X) > 220.);
				}
			}
		}
		else
		{
			const auto* Exit = Hull->FindSocket(TEXT("Exit"));
			const auto* Fixed = Base ? Base->FindSocket(TEXT("Exit")) : nullptr;
			TestTrue(TEXT("Heavy units leave through the ground lane"), Exit && Fixed
				&& Exit->RelativeLocation.Equals(FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, false), .1)
				&& Exit->RelativeLocation.Equals(Fixed->RelativeLocation, .1));
			const auto* Inner = LoadPart(TEXT("Inner"));
			const auto* Outer = LoadPart(TEXT("Outer"));
			TestTrue(TEXT("Lower outer court surrounds raised inner court"), Inner && Outer
				&& Outer->GetBoundingBox().GetSize().X > Inner->GetBoundingBox().GetSize().X + 150.
				&& Outer->GetBoundingBox().GetSize().Z + 80. < Inner->GetBoundingBox().GetSize().Z);
			for (const TCHAR* Name : {TEXT("GateL"), TEXT("GateR")})
			{
				const auto* Gate = LoadPart(Name);
				TestTrue(TEXT("Sliding gate leaves meet on the center line"), Gate
					&& FMath::IsNearlyEqual(Gate->GetBoundingBox().GetSize().X, 160., 4.)
					&& Gate->GetBoundingBox().GetSize().Z > 250.);
			}
			for (int32 I = 0; I < 4; ++I)
			{
				const auto* Shard = LoadPart(FString::Printf(TEXT("Stone%d"), I));
				TestTrue(TEXT("Four facets pivot around a common airborne center"), Shard
					&& Shard->GetMaterialIndex(TEXT("crystal")) != INDEX_NONE
					&& Shard->GetBoundingBox().Min.Z < -160. && Shard->GetBoundingBox().Max.Z > 160.);
			}
		}
	}
	return true;
}

#endif
