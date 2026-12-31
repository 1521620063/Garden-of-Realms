#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyDragonAssets, "GardenOfRealms.Art.SkyDragonAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSkyDragonAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_U15_") + Part;
		const FString Folder = Part == TEXT("Mesh") ? TEXT("") : TEXT("SkyDragon/");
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
	const auto* Head = Load(TEXT("Head"));
	const auto* Horn = Load(TEXT("Horn"));
	const auto* Jaw = Load(TEXT("Jaw"));
	const auto* Whisker = Load(TEXT("Whisker"));
	const auto* Cloud = Load(TEXT("Cloud"));
	if (!Head || !Horn || !Jaw || !Whisker || !Cloud)
	{
		return false;
	}
	const auto* Mouth = Whole->FindSocket(TEXT("Mouth"));
	const auto* Local = Head->FindSocket(TEXT("Mouth"));
	if (!TestTrue(TEXT("Breath anchors"), Mouth && Local))
	{
		return false;
	}
	const FVector Neck = Mouth->RelativeLocation - Local->RelativeLocation;
	TestTrue(TEXT("Head root"), Neck.Equals(FVector(340.,0.,210.), .25));
	TestTrue(TEXT("Muzzle exits in front of fangs"), Local->RelativeLocation.X > Head->GetBoundingBox().Max.X + 4.);
	TestTrue(TEXT("Readable forked antlers"), Horn->GetBoundingBox().Max.Z > 83. && Horn->GetBoundingBox().Min.X < -74.);
	TestTrue(TEXT("Swept whiskers"), Whisker->GetBoundingBox().GetSize().Y > 100.);
	TestTrue(TEXT("Mane team inlay"), Head->GetMaterialIndex(TEXT("lamp")) >= 0);
	TestTrue(TEXT("Long wingless profile"), Whole->GetBoundingBox().GetSize().X > 1080.
		&& Whole->GetBoundingBox().GetSize().Y < 555. && FMath::Abs(Whole->GetBoundingBox().Min.Z) < 4.);
	FVector Point = Neck;
	double Lowest = 0.;
	double Highest = 0.;
	for (int32 I = 0; I < 9; ++I)
	{
		const auto* Link = Load(FString::Printf(TEXT("Spine%d"), I));
		const FName Next(*FString::Printf(TEXT("Next%d"), I));
		const auto* Joint = Link ? Link->FindSocket(Next) : nullptr;
		if (!TestNotNull(Next.ToString(), Joint))
		{
			return false;
		}
		const FVector Delta = Joint->RelativeLocation;
		TestTrue(TEXT("Tapered spine runs aft"), Delta.X < -65. && Delta.Size() < 155.);
		TestTrue(TEXT("Joint inside the segment"), Link->GetBoundingBox().ExpandBy(.5).IsInsideOrOn(Delta));
		Point += Delta;
		Lowest = FMath::Min(Lowest, Point.Y);
		Highest = FMath::Max(Highest, Point.Y);
	}
	TestTrue(TEXT("Spine curves both ways"), Lowest < -80. && Highest > 70.);
	TestTrue(TEXT("End of tail"), Point.Equals(FVector(-550.,74.,187.), .5));
	return true;
}

#endif
