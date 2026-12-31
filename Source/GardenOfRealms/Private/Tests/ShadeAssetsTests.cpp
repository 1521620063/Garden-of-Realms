#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmShadeAssets, "GardenOfRealms.Art.ShadeAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmShadeAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_U12_") + Part;
		const FString Folder = Part == TEXT("Mesh") ? TEXT("") : TEXT("Shade/");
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
	for (const TCHAR* Part : {TEXT("Head"), TEXT("Thigh"), TEXT("Boot"), TEXT("Sleeve"), TEXT("SleeveFar")})
	{
		Load(Part);
	}
	const auto* Body = Load(TEXT("Body"));
	const auto* Cape = Load(TEXT("Cape"));
	const auto* Blade = Load(TEXT("Blade"));
	if (!Body || !Cape || !Blade)
	{
		return false;
	}
	TestTrue(TEXT("Boots on the ground"), FMath::Abs(Whole->GetBoundingBox().Min.Z) < .5);
	TestTrue(TEXT("Short mantle above the knees"), Cape->GetBoundingBox().Min.Z > -93.
		&& Cape->GetBoundingBox().GetSize().Y > 110.);
	TestTrue(TEXT("Seat inlays"), Body->GetMaterialIndex(TEXT("lamp")) >= 0);
	const auto* Tip = Blade->FindSocket(TEXT("SwordTip"));
	if (!TestNotNull(TEXT("Throwing sword tip"), Tip))
	{
		return false;
	}
	TestTrue(TEXT("Reverse grip extends behind the elbow"), Tip->RelativeLocation.X < -129.
		&& Tip->RelativeLocation.Size() < 182.);
	for (const double Side : {1., -1.})
	{
		const FName Hand = Side > 0. ? TEXT("Hand_R") : TEXT("Hand_L");
		const auto* Palm = Load(Side > 0. ? TEXT("Palm") : TEXT("PalmFar"));
		const auto* Local = Palm ? Palm->FindSocket(Hand) : nullptr;
		const auto* Grip = Whole->FindSocket(Hand);
		if (!TestTrue(Hand.ToString() + TEXT(" sockets"), Local && Grip))
		{
			return false;
		}
		const FVector Elbow(6., Side * 55., 144.);
		TestTrue(Hand.ToString() + TEXT(" attached to palm"), (Local->RelativeLocation + Elbow).Equals(Grip->RelativeLocation, .1));
		const FVector Point = Grip->RelativeLocation + Tip->RelativeLocation * FVector(1., Side, 1.);
		TestTrue(TEXT("Both tips project beyond cloak"), Side * Point.Y > Cape->GetBoundingBox().Max.Y + 8.
			&& Point.X < Cape->GetBoundingBox().Min.X - 12. && Point.Z > 95.);
	}
	return true;
}

#endif
