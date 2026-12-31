#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuRiderAssets, "GardenOfRealms.Art.TaixuRiderAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuRiderAssets::RunTest(const FString& Parameters)
{
	for (const bool bFlying : {false, true})
	{
		const FString Code = bFlying ? TEXT("TAI_U10") : TEXT("TAI_U07");
		const FString Folder = bFlying ? TEXT("CloudGuard/") : TEXT("SwordRider/");
		auto Load = [&](const FString& Part)
		{
			const FString Key = Code + TEXT("_") + Part;
			const FString Path = TEXT("/Game/Civilizations/Taixu/") + (Part == TEXT("Mesh") ? FString() : Folder)
				+ Key + TEXT(".") + Key;
			auto* Mesh = LoadObject<UStaticMesh>(nullptr,*Path);
			if (TestNotNull(Key,Mesh))
			{
				TestEqual(Key + TEXT(" LOD count"),Mesh->GetNumLODs(),3);
			}
			return Mesh;
		};
		const auto* Whole = Load(TEXT("Mesh"));
		if (!Whole)
		{
			continue;
		}
		const auto Bounds = Whole->GetBoundingBox();
		TestTrue(Code + TEXT(" pivot under board"), FMath::Abs(Bounds.Min.Z) < .5);
		const auto* Board = Load(TEXT("Board"));
		const auto* Rider = Load(TEXT("Rider"));
		const auto* Root = Whole->FindSocket(TEXT("SwordRoot"));
		const auto* Local = Board ? Board->FindSocket(TEXT("SwordRoot")) : nullptr;
		if (!TestTrue(Code + TEXT(" root and moving board"), Root && Local && Rider
			&& Root->RelativeLocation.Equals({0.,0.,12.},.1) && Local->RelativeLocation.IsNearlyZero(.1)))
		{
			continue;
		}
		// Only the flat tread supports the boots. The pommel is taller.
		if (!TestNotNull(TEXT("Board vertices"),Board->GetRenderData())
			|| !TestNotNull(TEXT("Rider vertices"),Rider->GetRenderData()))
		{
			continue;
		}
		const auto& Deck = Board->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
		const auto& Boots = Rider->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
		FBox Tread(ForceInit);
		for (uint32 I = 0; I < Deck.GetNumVertices(); ++I)
		{
			const FVector P = FVector(Deck.VertexPosition(I)) + Root->RelativeLocation;
			if (FMath::Abs(P.X) < 90. && P.Z > 21.5)
			{
				Tread += P;
			}
		}
		TestTrue(Code + TEXT(" level tread"), Tread.IsValid && FMath::IsNearlyEqual(Tread.Max.Z,22.,.1));
		for (double Sign : {-1.,1.})
		{
			double Sole = TNumericLimits<double>::Max();
			for (uint32 I = 0; I < Boots.GetNumVertices(); ++I)
			{
				const FVector P = FVector(Boots.VertexPosition(I)) + FVector(0.,0.,bFlying ? 133. : 106.);
				if (P.Y * Sign > 0. && Tread.IsInsideXY(P))
				{
					Sole = FMath::Min(Sole,P.Z);
				}
			}
			TestTrue(Code + TEXT(" each boot touches the tread"), FMath::IsNearlyEqual(Tread.Max.Z,Sole,.1));
		}
		TestTrue(Code + TEXT(" team inlay"), Rider->GetMaterialIndex(TEXT("lamp")) >= 0);
		Load(TEXT("Head"));
		Load(TEXT("Sleeve"));
		Load(TEXT("SleeveFar"));
		Load(TEXT("Dagger"));
		if (bFlying)
		{
			const auto* Wing = Load(TEXT("Wing"));
			const auto* Tail = Load(TEXT("Cloud"));
			TestTrue(TEXT("Wing pair clears narrow central sword"), Wing && Tail && Bounds.GetSize().Y >= 580.
				&& Wing->GetBoundingBox().GetSize().Y >= 245. && Bounds.Max.Z > 300.
				&& Board->GetBoundingBox().GetSize().Y < 115.);
		}
		else
		{
			const auto* Sash = Load(TEXT("Ribbon"));
			TestTrue(TEXT("Crouched single board, narrow wake"), Sash && Bounds.GetSize().Y < 185.
				&& Bounds.Max.Z < 280. && Sash->GetBoundingBox().GetSize().X > 85.
				&& Board->GetBoundingBox().GetSize().X > 380.);
		}
	}
	return true;
}

#endif
