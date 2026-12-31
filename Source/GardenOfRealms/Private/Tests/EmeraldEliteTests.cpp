#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldEliteAssets, "GardenOfRealms.Art.EmeraldEliteAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldEliteAssets::RunTest(const FString& Parameters)
{
	const TCHAR* Folders[] = {TEXT("LeafHunter"), TEXT("ForestPriest"), TEXT("AncientMammoth"), TEXT("WorldTree")};
	for (int32 Kind = 12; Kind <= 15; ++Kind)
	{
		const FString Prefix = FString::Printf(TEXT("EMR_U%d_"), Kind);
		const FString Folder = Folders[Kind - 12];
		auto Load = [&](FString Name)
		{
			const FString Key = Prefix + Name;
			const FString Base = Name == TEXT("Mesh") ? FString() : Folder + TEXT("/");
			const FString Path = TEXT("/Game/Civilizations/Emerald/") + Base + Key + TEXT(".") + Key;
			const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" three LODs"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = Load(TEXT("Mesh"));
		if (!Hull)
		{
			continue;
		}
		const auto Box = Hull->GetBoundingBox();
		TestTrue(Prefix + TEXT(" ground pivot"), FMath::Abs(Box.Min.Z) < 1.);
		const auto* Body = Load(TEXT("Body"));
		TestTrue(Prefix + TEXT(" seat trim"), Body && Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		const auto* Head = Load(TEXT("Head"));
		auto Socket = [&](const UStaticMesh* Part, FName Name, FVector Pivot, FVector Point)
		{
			const auto* Whole = Hull->FindSocket(Name);
			const auto* Local = Part ? Part->FindSocket(Name) : nullptr;
			TestTrue(Prefix + Name.ToString(), Whole && Local && Whole->RelativeLocation.Equals(Point, .2)
				&& (Pivot + Local->RelativeLocation).Equals(Point, .2));
		};
		if (Kind <= 13)
		{
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				Load(TEXT("Arm") + Side);
				Load(TEXT("Bracer") + Side);
				Load(TEXT("Thigh") + Side);
				Load(TEXT("Boot") + Side);
				Load((Kind == 12 ? TEXT("Cape") : TEXT("Vine")) + Side);
			}
			if (Kind == 12)
			{
				const auto* Bow = Load(TEXT("Bow"));
				Load(TEXT("Arrow"));
				Load(TEXT("StringA"));
				Load(TEXT("StringB"));
				Socket(Bow, TEXT("Arrow"), {58., -24., 149.}, {58., -24., 149.});
				TestTrue(TEXT("Compact bow below longbow span"), Bow && Bow->GetBoundingBox().GetSize().Y > 130.
					&& Bow->GetBoundingBox().GetSize().Y < 200. && Box.Max.Z < 270.);
			}
			else
			{
				const auto* Staff = Load(TEXT("Staff"));
				Load(TEXT("Pod"));
				Socket(Staff, TEXT("StaffTip"), {52., 42., 151.}, {72., 42., 334.});
				TestTrue(TEXT("Raised forked staff"), Staff && Staff->GetBoundingBox().GetSize().Y > 75. && Box.Max.Z > 340.);
			}
		}
		else if (Kind == 14)
		{
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				Load(TEXT("Ear") + Side);
				Load(TEXT("Tusk") + Side);
				Load(TEXT("Fore") + Side);
				Load(TEXT("Hind") + Side);
				Load(TEXT("HindFoot") + Side);
			}
			Load(TEXT("Trunk"));
			Load(TEXT("TrunkTip"));
			Load(TEXT("ForeFootR"));
			Socket(Head, TEXT("Tusk"), {151., 0., 282.}, {244., 0., 213.});
			Socket(Load(TEXT("ForeFootL")), TEXT("Paw"), {121., -68., 118.}, {143., -68., 0.});
			TestTrue(TEXT("Long forward tusks"), Box.Max.X > 390. && Box.Max.Z > 395.);
		}
		else
		{
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				Load(TEXT("Arm") + Side);
				Load(TEXT("Root") + Side);
				Load(TEXT("Bough") + Side);
			}
			Load(TEXT("HandL"));
			Load(TEXT("Seed"));
			Socket(Load(TEXT("HandR")), TEXT("Hand_R"), {102., 246., 186.}, {157., 246., 145.});
			Socket(Load(TEXT("Crown")), TEXT("Canopy"), {0., 0., 545.}, {0., 0., 690.});
			TestTrue(TEXT("High canopy and broad reach"), Box.Max.Z > 740. && Box.GetSize().Y > 640.);
		}
	}
	return true;
}

#endif
