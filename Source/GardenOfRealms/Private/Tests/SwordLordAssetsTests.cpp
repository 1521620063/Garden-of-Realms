#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordLordAssets, "GardenOfRealms.Art.SwordLordAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordLordAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_U14_") + Part;
		const FString Folder = Part == TEXT("Mesh") ? TEXT("") : TEXT("SwordLord/");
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
	const auto* Mantle = Load(TEXT("Mantle"));
	const auto* Sword = Load(TEXT("GreatBlade"));
	const auto* Wing = Load(TEXT("Wing"));
	if (!Body || !Mantle || !Sword || !Wing)
	{
		return false;
	}
	TestTrue(TEXT("Grounded armored boots"), FMath::Abs(Whole->GetBoundingBox().Min.Z) < .5);
	TestTrue(TEXT("Seat-color shoulder plates"), Body->GetMaterialIndex(TEXT("lamp")) >= 0);
	TestTrue(TEXT("Two long trailing panels"), Mantle->GetBoundingBox().Min.Z < -108.
		&& Mantle->GetBoundingBox().GetSize().Y > 90.);
	const auto* Root = Whole->FindSocket(TEXT("SwordRoot"));
	const auto* Tip = Sword->FindSocket(TEXT("SwordTip"));
	const auto* Hinge = Sword->FindSocket(TEXT("Wing_R"));
	const auto* End = Wing->FindSocket(TEXT("WingTip"));
	if (!TestTrue(TEXT("Sword anchors"), Root && Tip && Hinge && End))
	{
		return false;
	}
	const FVector Origin = Root->RelativeLocation;
	const FVector Point = Origin + Tip->RelativeLocation;
	TestTrue(TEXT("Vertical blade hovers above ground"), Point.Z > 24. && Point.Z < 50.
		&& Tip->RelativeLocation.Size2D() < .2 && Origin.Z > 320.);
	TestTrue(TEXT("Tall silhouette"), Whole->GetBoundingBox().Max.Z > 415.);
	TestTrue(TEXT("Blade clears rear hem"), Origin.X + Sword->GetBoundingBox().Max.X
		< Mantle->GetBoundingBox().Min.X - 24.);
	const FVector Folded = Hinge->RelativeLocation + End->RelativeLocation;
	const FVector Spread = Hinge->RelativeLocation
		+ FQuat(FVector::ForwardVector, FMath::DegreesToRadians(119.)).RotateVector(End->RelativeLocation);
	TestTrue(TEXT("Folded blade by the central spine"), Folded.Y > 35. && Folded.Y < 87.
		&& Folded.Z < -165. && Origin.Z + Folded.Z > 52.);
	TestTrue(TEXT("Spread wing above the guard"), Spread.Y > 200. && Spread.Z > 80.);
	for (const bool bRight : {true, false})
	{
		const auto* Palm = Load(bRight ? TEXT("Palm") : TEXT("PalmFar"));
		const FName Name = bRight ? TEXT("Hand_R") : TEXT("Hand_L");
		const auto* Socket = Palm ? Palm->FindSocket(Name) : nullptr;
		const auto* Grip = Whole->FindSocket(Name);
		TestTrue(TEXT("Open palms match push sockets"), Socket && Grip &&
			(Socket->RelativeLocation + FVector(13., bRight ? 63. : -63., 147.)).Equals(Grip->RelativeLocation, .2));
	}
	return true;
}

#endif
