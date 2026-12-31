#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneIndustryAssets, "GardenOfRealms.Art.ArcaneIndustryAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneIndustryAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bLibrary : {true, false})
	{
		const FString Code = bLibrary ? TEXT("ARC_B06") : TEXT("ARC_B07");
		const FString Folder = bLibrary ? TEXT("ArchiveHall") : TEXT("GolemWorks");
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
		const FName Socket = bLibrary ? TEXT("Lab") : TEXT("Exit");
		const auto* Fixed = Base ? Base->FindSocket(Socket) : nullptr;
		const auto* Whole = Hull->FindSocket(Socket);
		if (!TestTrue(Code + TEXT(" stationary attachment"), Fixed && Whole
			&& Fixed->RelativeLocation.Equals(Whole->RelativeLocation, .1)))
		{
			continue;
		}
		if (bLibrary)
		{
			const auto* Wheel = LoadPart(TEXT("Wheel"));
			const auto* Roof = LoadPart(TEXT("Roof"));
			const auto* Ribbon = LoadPart(TEXT("Bookmark"));
			TestTrue(TEXT("Upright book wheel above gallery, with hanging bookmark"), Wheel && Roof && Ribbon
				&& Wheel->GetBoundingBox().GetSize().Z > 380. && Wheel->GetBoundingBox().GetSize().Y < 180.
				&& Roof->GetBoundingBox().GetSize().X > 640. && Ribbon->GetBoundingBox().GetSize().Z > 90.
				&& Fixed->RelativeLocation.Size2D() < .1 && Fixed->RelativeLocation.Z > 400.
				&& Fixed->RelativeLocation.Z < Bounds.Max.Z);
			for (int32 I = 0; I < 8; ++I)
			{
				const auto* Shelf = LoadPart(FString::Printf(TEXT("Shelf%d"), I));
				TestTrue(TEXT("Eight independently rising bookcases"), Shelf && Shelf->GetBoundingBox().GetSize().Z > 200.);
			}
			for (const TCHAR* Leaf : {TEXT("PageL"), TEXT("PageR")})
			{
				const auto* Page = LoadPart(Leaf);
				if (Page)
				{
					const FBox LeafBounds = Page->GetBoundingBox();
					const bool bLeft = FString(Leaf) == TEXT("PageL");
					const double Hinge = bLeft ? LeafBounds.Max.X : LeafBounds.Min.X;
					const double Edge = bLeft ? -LeafBounds.Min.X : LeafBounds.Max.X;
					TestTrue(TEXT("Facing pages span opposite sides of their common spine"),
						FMath::Abs(Hinge) < 3. && Edge > 48. && Edge < 61. && LeafBounds.GetSize().Z > 78.);
				}
			}
		}
		else
		{
			TestTrue(TEXT("Gate aligned with deployment"), Fixed->RelativeLocation.Equals(
				FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, false), .1));
			const auto* Hoop = LoadPart(TEXT("Hoop"));
			const auto* Block = LoadPart(TEXT("Block"));
			TestTrue(TEXT("Suspended block fits the upright hoop"), Hoop && Block
				&& Hoop->GetBoundingBox().GetSize().Z > 410. && Block->GetBoundingBox().GetSize().X < 200.
				&& Block->GetBoundingBox().GetSize().Z > 105.);
			for (const TCHAR* Side : {TEXT("L"), TEXT("R")})
			{
				const auto* Frame = LoadPart(FString(TEXT("Frame")) + Side);
				const auto* Hand = LoadPart(FString(TEXT("Hand")) + Side);
				const auto* Gate = LoadPart(FString(TEXT("Gate")) + Side);
				TestTrue(TEXT("Paired pylons, stone hands and sliding gate halves"), Frame && Hand && Gate
					&& Frame->GetBoundingBox().GetSize().Z > 350. && Hand->GetBoundingBox().GetSize().Z > 150.
					&& Gate->GetBoundingBox().GetSize().X > 140. && Gate->GetBoundingBox().GetSize().Z > 170.);
			}
		}
	}
	return true;
}

#endif
