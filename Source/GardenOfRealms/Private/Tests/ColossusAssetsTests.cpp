#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmColossusAssets, "GardenOfRealms.Art.ColossusAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmColossusAssets::RunTest(const FString& Parameters)
{
	for (bool bTitan : {false, true})
	{
		const FString Code = bTitan ? TEXT("ARC_U15") : TEXT("ARC_U14");
		const FString Folder = bTitan ? TEXT("Titan") : TEXT("Sentinel");
		auto LoadPart = [&](const FString& Part)
		{
			const FString Key = Code + TEXT("_") + Part;
			const FString Path = TEXT("/Game/Civilizations/Arcane/") +
				(Part == TEXT("Mesh") ? FString() : Folder + TEXT("/")) + Key + TEXT(".") + Key;
			auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" distance levels"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = LoadPart(TEXT("Mesh"));
		if (!Hull)
		{
			continue;
		}
		const auto Bounds = Hull->GetBoundingBox();
		TestTrue(Code + TEXT(" feet on ground and head height"), FMath::Abs(Bounds.Min.Z) < .2
			&& Bounds.Max.Z > (bTitan ? 600. : 450.));
		const auto* Body = LoadPart(TEXT("Body"));
		TestTrue(Code + TEXT(" seat color"), Body && Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		for (const auto* Side : {TEXT("L"), TEXT("R")})
		{
			const auto* Foot = LoadPart(FString(TEXT("Foot")) + Side);
			TestTrue(Code + TEXT(" weight-bearing foot"), Foot && Foot->GetBoundingBox().Min.Z < -140.);
			LoadPart(FString(TEXT("Arm")) + Side);
		}
		auto CheckSocket = [&](FName Name, const TCHAR* Part, const FVector& Pivot)
		{
			const auto* Piece = LoadPart(Part);
			const auto* Whole = Hull->FindSocket(Name);
			const auto* Local = Piece ? Piece->FindSocket(Name) : nullptr;
			TestTrue(Code + TEXT(" assembled ") + Name.ToString(), Whole && Local
				&& Whole->RelativeLocation.Equals(Local->RelativeLocation + Pivot, .2));
		};
		if (bTitan)
		{
			CheckSocket(TEXT("Focus"), TEXT("Core"), {0.,0.,395.});
			CheckSocket(TEXT("Emitter"), TEXT("ArmR"), {0.,183.,462.});
			for (const auto* Ring : {TEXT("CrownA"), TEXT("CrownB")})
			{
				const auto* Hoop = LoadPart(Ring);
				TestTrue(TEXT("Broad tilted crown"), Hoop && Hoop->GetBoundingBox().GetSize().Y > 360.
					&& Hoop->GetBoundingBox().GetSize().Z > 100.);
			}
			LoadPart(TEXT("Gyro"));
			LoadPart(TEXT("Waist"));
		}
		else
		{
			CheckSocket(TEXT("Shield"), TEXT("Shield"), {110.,-218.,245.});
			CheckSocket(TEXT("Fist"), TEXT("ArmR"), {0.,153.,353.});
			const auto* Disc = LoadPart(TEXT("Shield"));
			TestTrue(TEXT("Single large, thin shield"), Disc && Disc->GetBoundingBox().GetSize().Z > 335.
				&& Disc->GetBoundingBox().GetSize().X < 95.);
			LoadPart(TEXT("Spear"));
		}
	}
	return true;
}

#endif
