#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneFlightAssets, "GardenOfRealms.Art.ArcaneFlightAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneFlightAssets::RunTest(const FString& Parameters)
{
	for (const bool bDragon : {false, true})
	{
		const FString Code = bDragon ? TEXT("ARC_U11") : TEXT("ARC_U10");
		const FString Folder = bDragon ? TEXT("Wyvern") : TEXT("Griffin");
		auto LoadPart = [&](const FString& Part)
		{
			const FString Asset = Code + TEXT("_") + Part;
			const FString Path = TEXT("/Game/Civilizations/Arcane/") +
				(Part == TEXT("Mesh") ? FString() : Folder + TEXT("/")) + Asset + TEXT(".") + Asset;
			auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Asset, Mesh))
			{
				TestEqual(Asset + TEXT(" distance levels"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = LoadPart(TEXT("Mesh"));
		if (!Hull)
		{
			continue;
		}
		const auto Bounds = Hull->GetBoundingBox();
		TestTrue(Code + TEXT(" spread wings and pivot"), Bounds.Min.Y < -270. && Bounds.Max.Y > 270.
			&& FMath::Abs(Bounds.Min.Z) < .2);
		const auto* Body = LoadPart(TEXT("Body"));
		TestTrue(Code + TEXT(" team saddle"), Body && Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		const auto* Tail = LoadPart(TEXT("Tail"));
		TestTrue(Code + TEXT(" fan or whip"), Tail && (bDragon ? Tail->GetBoundingBox().GetSize().Y < 85.
			: Tail->GetBoundingBox().GetSize().Y > 145.));
		for (const bool bRight : {false, true})
		{
			const auto* Wing = LoadPart(bRight ? TEXT("WingR") : TEXT("WingL"));
			const auto* Tip = LoadPart(bRight ? TEXT("TipR") : TEXT("TipL"));
			TestTrue(Code + TEXT(" wrist and tip"), Wing && Tip && Wing->FindSocket(TEXT("Wrist"))
				&& Tip->GetBoundingBox().GetCenter().Y * (bRight ? 1. : -1.) > 25.);
		}
		const FName Socket = bDragon ? TEXT("Mouth") : TEXT("Claw");
		const auto* Origin = Hull->FindSocket(Socket);
		const auto* Emitter = LoadPart(bDragon ? TEXT("Head") : TEXT("Talons"));
		TestTrue(Code + TEXT(" strike origin"), Origin && Emitter && Emitter->FindSocket(Socket)
			&& Origin->RelativeLocation.X > (bDragon ? 205. : 75.));
		if (bDragon)
		{
			LoadPart(TEXT("Neck"));
		}
	}
	return true;
}

#endif
