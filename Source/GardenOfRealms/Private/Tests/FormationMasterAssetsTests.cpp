#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFormationMasterAssets, "GardenOfRealms.Art.FormationMasterAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmFormationMasterAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_U13_") + Part;
		const FString Folder = Part == TEXT("Mesh") ? TEXT("") : TEXT("FormationMaster/");
		const FString Path = TEXT("/Game/Civilizations/Taixu/") + Folder + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" LODs"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Whole = Load(TEXT("Mesh"));
	if (!Whole)
	{
		return false;
	}
	for (const TCHAR* Part : {TEXT("Head"), TEXT("Thigh"), TEXT("Boot"), TEXT("Sleeve"), TEXT("SleeveFar"),
		TEXT("Palm"), TEXT("PalmFar")})
	{
		Load(Part);
	}
	const auto* Body = Load(TEXT("Body"));
	const auto* Plate = Load(TEXT("Petal"));
	const auto* Jewel = Load(TEXT("Jewel"));
	if (!Body || !Plate || !Jewel)
	{
		return false;
	}
	TestTrue(TEXT("Ground contact"), FMath::Abs(Whole->GetBoundingBox().Min.Z) < .5);
	TestTrue(TEXT("Visible team trim"), Body->GetMaterialIndex(TEXT("lamp")) >= 0);
	TestTrue(TEXT("Inlaid sword"), Plate->GetMaterialIndex(TEXT("white")) >= 0
		&& Plate->GetMaterialIndex(TEXT("gold")) >= 0);
	const auto* Focus = Whole->FindSocket(TEXT("Focus"));
	const auto* Local = Jewel->FindSocket(TEXT("Focus"));
	if (!TestTrue(TEXT("Whole and jewel focus"), Focus && Local))
	{
		return false;
	}
	const FVector Center = Focus->RelativeLocation - Local->RelativeLocation;
	TestTrue(TEXT("Jewel centered over the disk"), Center.Equals(FVector(121.,0.,158.), .2)
		&& FMath::Abs(Jewel->GetBoundingBox().Max.Z - Local->RelativeLocation.Z) < .2);
	const auto Sector = Plate->GetBoundingBox();
	TestTrue(TEXT("One eighth of a flat octagon"), FMath::IsNearlyEqual(Sector.Max.X, 72., .2)
		&& FMath::IsNearlyEqual(Sector.Max.Y, 72. * FMath::Tan(UE_DOUBLE_PI / 8.), .2)
		&& FMath::IsNearlyEqual(Sector.Max.Y, -Sector.Min.Y, .2) && Sector.GetSize().Z < 17.);
	const double Radius = FVector2D(Sector.Max.X, Sector.Max.Y).Size();
	TestTrue(TEXT("Rotating plate clears robe"), Center.X - Radius > Body->GetBoundingBox().Max.X + 2.);
	for (const double Side : {1., -1.})
	{
		const auto* Palm = Load(Side > 0. ? TEXT("Palm") : TEXT("PalmFar"));
		const auto* Cuff = Load(Side > 0. ? TEXT("Cuff") : TEXT("CuffFar"));
		if (!Palm || !Cuff)
		{
			return false;
		}
		TestTrue(TEXT("Long hanging sleeve"), Cuff->GetBoundingBox().Min.Z < -68.);
		const FName Name = Side > 0. ? TEXT("Hand_R") : TEXT("Hand_L");
		const auto* Socket = Palm->FindSocket(Name);
		if (TestNotNull(Name.ToString(), Socket))
		{
			const FVector Hand = FVector(20., Side * 53., 134.) + Socket->RelativeLocation;
			TestTrue(TEXT("Both palms below flat plate"), FVector::Dist2D(Hand, Center) < 71.
				&& Center.Z + Sector.Min.Z - Hand.Z > 6.);
		}
	}
	return true;
}

#endif
