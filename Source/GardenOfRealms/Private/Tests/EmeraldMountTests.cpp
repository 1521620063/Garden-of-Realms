#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldMountAssets, "GardenOfRealms.Art.EmeraldMountAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldMountAssets::RunTest(const FString& Parameters)
{
	double NarrowSpan = 0.;
	for (int32 Kind : {7, 10, 11})
	{
		const bool bOrc = Kind == 7;
		const bool bGiant = Kind == 11;
		const FString Folder = bOrc ? TEXT("OrcRider") : bGiant ? TEXT("ThunderEagle") : TEXT("EagleKnight");
		const FString Prefix = FString::Printf(TEXT("EMR_U%02d_"), Kind);
		auto Load = [&](FString Piece)
		{
			const FString Key = Prefix + Piece;
			const FString Base = Piece == TEXT("Mesh") ? FString() : Folder + TEXT("/");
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
		const FBox Bounds = Hull->GetBoundingBox();
		TestTrue(Prefix + TEXT(" ground contact"), FMath::Abs(Bounds.Min.Z) < 1.);
		const auto* Body = Load(TEXT("Body"));
		TestTrue(Prefix + TEXT(" seat trim"), Body && Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		Load(TEXT("Head"));
		Load(TEXT("Tail"));
		auto Socket = [&](const UStaticMesh* Mesh, FName Name, FVector Pivot, FVector Point)
		{
			const auto* Whole = Hull->FindSocket(Name);
			const auto* Local = Mesh ? Mesh->FindSocket(Name) : nullptr;
			TestTrue(Prefix + Name.ToString(), Whole && Local && Whole->RelativeLocation.Equals(Point, .2)
				&& (Local->RelativeLocation + Pivot).Equals(Point, .2));
		};
		if (!bGiant)
		{
			Load(TEXT("Rider"));
			Load(TEXT("ReinArm"));
			const auto* Arm = Load(TEXT("ThrowArm"));
			const auto* Spear = Load(TEXT("Spear"));
			TestTrue(Prefix + TEXT(" spear projects beyond mount"), Spear && Spear->GetBoundingBox().GetSize().X > 335.
				&& Bounds.Max.X > 295.);
			Socket(Arm, TEXT("Hand_R"), bOrc ? FVector(23., 34., 239.) : FVector(1., 31., 224.),
				bOrc ? FVector(48., 69., 215.) : FVector(36., 68., 227.));
			if (!bOrc)
			{
				Socket(Body, TEXT("Shield"), {0., 0., 96.}, {0., 0., 163.});
			}
		}
		if (bOrc)
		{
			TestTrue(TEXT("Low mounted stance"), Bounds.Max.Z < 330. && Bounds.GetSize().Y < 210.);
			for (FString Leg : {TEXT("ForeL"), TEXT("ForeR"), TEXT("HindL"), TEXT("HindR")})
			{
				Load(Leg);
				Load(Leg + TEXT("Shin"));
				Load(Leg + TEXT("Hoof"));
			}
			continue;
		}
		const auto* Claws = Load(TEXT("Claws"));
		for (FString Side : {TEXT("L"), TEXT("R")})
		{
			const auto* Wing = Load(TEXT("Wing") + Side);
			const auto* Fan = Load(TEXT("Fan") + Side);
			TestTrue(Prefix + TEXT(" articulated primary feathers"), Wing && Fan
				&& Wing->GetBoundingBox().GetSize().Y > 110. && Fan->GetBoundingBox().GetSize().Y > 150.);
		}
		if (bGiant)
		{
			Socket(Claws, TEXT("Claw"), {31., 0., 83.}, {84., 0., 7.});
			TestTrue(TEXT("Broad lightning wings distinct at distance"), NarrowSpan > 600. && Bounds.GetSize().Y > NarrowSpan * 1.25
				&& Bounds.GetSize().X > 450.);
		}
		else
		{
			NarrowSpan = Bounds.GetSize().Y;
			TestTrue(TEXT("Narrow interception wings"), NarrowSpan > 600. && NarrowSpan < 820.);
		}
	}
	return true;
}

#endif
