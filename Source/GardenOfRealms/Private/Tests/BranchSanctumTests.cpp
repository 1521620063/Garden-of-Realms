#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBranchSanctumAssets, "GardenOfRealms.Art.BranchSanctumAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBranchSanctumAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B10")) : nullptr;
	if (!TestNotNull(TEXT("Branch sanctum definition"),Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B10_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("BranchSanctum/")) + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr,*Path);
		if (TestNotNull(Key,Mesh))
		{
			TestEqual(Key + TEXT(" detail levels"),Mesh->GetNumLODs(),3);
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
	TestTrue(TEXT("Square plinth and tall banner inside the three-cell site"),FMath::Abs(Bounds.Min.Z) < .1
		&& Bounds.Max.Z > 725. && Bounds.Max.Z < 920.
		&& FMath::Max(-Bounds.Min.X,Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y,Bounds.Max.Y) <= Spec->Grid.Y * 100.
		&& Bounds.GetSize().X > 570. && Bounds.GetSize().Y > 570.);
	TestTrue(TEXT("Stationary seat color"),Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	auto Anchor = [&](FName Name,const UStaticMesh* Part,FVector Pivot,FVector Position)
	{
		const auto* Whole = Hull->FindSocket(Name);
		const auto* Local = Part ? Part->FindSocket(Name) : nullptr;
		TestTrue(Name.ToString() + TEXT(" aligns on the whole mesh and its independent part"),
			Whole && Local && Whole->RelativeLocation.Equals(Position,.1)
			&& (Local->RelativeLocation + Pivot).Equals(Position,.1));
	};
	Anchor(TEXT("Sensor"),Load(TEXT("Mast")),{0.,-191.,54.},{0.,-191.,787.});
	Anchor(TEXT("Retreat"),Load(TEXT("Chamber")),{151.,52.,54.},{151.,52.,72.});
	Anchor(TEXT("Formation"),Base,FVector::ZeroVector,{-94.,55.,86.});
	const auto* Flag = Load(TEXT("Banner"));
	const auto* Cord = Load(TEXT("Cord"));
	const auto* Seal = Load(TEXT("Seal"));
	TestTrue(TEXT("Separate cloth, suspension and formation seal"),Flag && Cord && Seal
		&& Flag->GetBoundingBox().GetSize().Z > 210. && Cord->GetBoundingBox().GetSize().Z > 225.
		&& Seal->GetMaterialIndex(TEXT("mint")) != INDEX_NONE);
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Post = Load(FString::Printf(TEXT("Post%d"),I));
		TestTrue(TEXT("Boundary posts lift from the plinth"),Post && Post->GetBoundingBox().GetSize().Z > 95.);
	}
	for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
	{
		const auto* Door = Load(FString(TEXT("Door")) + Side);
		const auto* Disc = Load(FString(TEXT("Disc")) + Side);
		TestTrue(TEXT("Independent sliding screens and split disc"),Door && Disc
			&& Door->GetBoundingBox().GetSize().Z > 130. && Disc->GetBoundingBox().GetSize().X > 205.);
	}
	return true;
}

#endif
