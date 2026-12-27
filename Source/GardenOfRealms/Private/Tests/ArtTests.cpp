#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsAsset.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSampleTest, "GardenOfRealms.Art.FiveSamples",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSampleTest::RunTest(const FString& Parameters)
{
	struct FSample
	{
		const TCHAR* Folder;
		const TCHAR* Key;
		const TCHAR* Anchors;
		double MinLength;
		double MaxLength;
		bool bRigged;
	};
	const FSample Samples[] = {
		{TEXT("Civilizations/Federation"), TEXT("FED_U01_Mesh"), TEXT("Cargo"), 280., 520., false},
		{TEXT("Civilizations/Federation"), TEXT("FED_B07_Mesh"), TEXT("Exit AirExit Crane Relay"), 730., 1040., false},
		{TEXT("Civilizations/Emerald"), TEXT("EMR_U09_Mesh"), TEXT("Workshop Winch_L Winch_R"), 540., 990., true},
		{TEXT("Civilizations/Emerald"), TEXT("EMR_B01_Mesh"), TEXT("Exit Beacon"), 980., 1280., false},
		{TEXT("Environment/Bay"), TEXT("BAY_BridgeSpan"), TEXT("Deck Underpass"), 820., 1100., false}
	};
	int32 ValidSamples = 0;
	int32 MissingSockets = 0;
	for (const auto& Sample : Samples)
	{
		const FString Path = FString::Printf(TEXT("/Game/%s/%s.%s"), Sample.Folder, Sample.Key, Sample.Key);
		auto* Object = LoadObject<UObject>(nullptr, *Path, nullptr, LOAD_NoWarn);
		const auto* Mesh = Cast<UStaticMesh>(Object);
		const auto* Rig = Cast<USkeletalMesh>(Object);
		if (!TestTrue(*Path, Sample.bRigged ? Rig != nullptr : Mesh != nullptr))
		{
			continue;
		}
		const FBox Bounds = Rig ? Rig->GetBounds().GetBox() : Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const bool bScale = Size.X >= Sample.MinLength && Size.X <= Sample.MaxLength && Size.Z > 100.;
		const bool bGround = FMath::Abs(Bounds.Min.Z) < 5. && Bounds.IsInsideXY(FVector::ZeroVector);
		const bool bCollision = Rig ? Rig->GetSkeleton() && Rig->GetPhysicsAsset()
			&& Rig->GetPhysicsAsset()->SkeletalBodySetups.Num() > 0 :
			Mesh->GetBodySetup() && Mesh->GetBodySetup()->AggGeom.GetElementCount() > 0;
		AddInfo(FString::Printf(TEXT("%s bounds %s, base %.2f cm"), Sample.Key, *Size.ToString(), Bounds.Min.Z));
		TestTrue(TEXT("Scale, ground pivot and collision"), bScale && bGround && bCollision);
		const int32 Levels = Rig ? Rig->GetLODNum() : Mesh->GetNumLODs();
		TestEqual(TEXT("Three levels of detail"), Levels, 3);
		if (Rig)
		{
			TestEqual(TEXT("Complete quadruped rig"), Rig->GetRefSkeleton().GetNum(), 21);
			for (const auto& Leg : {TEXT("Fore_LFoot"), TEXT("Fore_RFoot"), TEXT("Hind_LFoot"), TEXT("Hind_RFoot")})
			{
				TestTrue(Leg, Rig->GetRefSkeleton().FindBoneIndex(FName(Leg)) != INDEX_NONE);
			}
		}
		else if (Mesh->GetName() == TEXT("BAY_BridgeSpan") && Mesh->GetBodySetup())
		{
			const auto& Hulls = Mesh->GetBodySetup()->AggGeom.ConvexElems;
			TestEqual(TEXT("Two piers and two surfaces"), Hulls.Num(), 4);
			int32 Roads = 0;
			for (const auto& Hull : Hulls)
			{
				const FBox Box = Hull.CalcAABB(FTransform::Identity, FVector::OneVector);
				if (Box.IsInsideXY(FVector::ZeroVector))
				{
					++Roads;
					TestTrue(TEXT("Open clearance under bridge"), Box.Max.Z < 16. || Box.Min.Z > 720.);
				}
			}
			TestEqual(TEXT("Two independent road hits"), Roads, 2);
		}
		else if (Mesh->GetName() == TEXT("FED_U01_Mesh"))
		{
			const auto* Cargo = Mesh->FindSocket(TEXT("Cargo"));
			TestTrue(TEXT("Cargo aft, +X forward"), Cargo && Cargo->RelativeLocation.Equals(FVector(-78,0,144), .5));
		}
		const int32 Slots = Rig ? Rig->GetMaterials().Num() : Mesh->GetStaticMaterials().Num();
		for (int32 I = 0; I < Slots; ++I)
		{
			const auto* Material = Rig ? Rig->GetMaterials()[I].MaterialInterface.Get() : Mesh->GetMaterial(I);
			TestTrue(TEXT("Sample palette"), Material && Material->GetName().StartsWith(TEXT("MI_Realm_")));
		}
		AddInfo(FString::Printf(TEXT("%s LODs %d slots %d"), Sample.Key, Levels, Slots));
		TArray<FString> Anchors;
		FString(Sample.Anchors).ParseIntoArrayWS(Anchors);
		for (const FString& Anchor : Anchors)
		{
			const FName Id(*Anchor);
			const bool bFound = Rig ? Rig->GetRefSkeleton().FindBoneIndex(Id) != INDEX_NONE : Mesh->FindSocket(Id) != nullptr;
			MissingSockets += !TestTrue(*FString::Printf(TEXT("%s / %s"), Sample.Key, *Anchor), bFound);
		}
		ValidSamples += bScale && bGround && bCollision;
	}
	TestTrue(TEXT("Samples"), ValidSamples == 5 && MissingSockets == 0);
	return true;
}

#endif
