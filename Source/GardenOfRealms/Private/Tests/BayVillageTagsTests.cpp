#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayVillageTags, "GardenOfRealms.Art.BayVillageTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayVillageTags::RunTest(const FString& Parameters)
{
	// Each closed stroke has two triangles on the reading face. The two meshes
	// use different planes, orders of placement, scale and line breaks.
	constexpr int32 FrontTriangles[] = {72, 56, 50, 116, 58, 54, 54};
	for (const bool bSign : {false, true})
	{
		const TCHAR* Path = bSign
			? TEXT("/Game/Environment/Bay/BayForest/BAY_Forest_Sign.BAY_Forest_Sign")
			: TEXT("/Game/Environment/Bay/BayStation/BAY_Station_Case.BAY_Station_Case");
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
		if (!TestTrue(Path, Mesh && Mesh->GetNumLODs() == 3 && Mesh->GetRenderData()))
		{
			continue;
		}
		// FBX uses centimetres with Blender Y reflected on import.
		const FName Ink(bSign ? TEXT("MI_Realm_groveEnamel") : TEXT("MI_Realm_bayIron"));
		const auto& LOD = Mesh->GetRenderData()->LODResources[0];
		const auto& Positions = LOD.VertexBuffers.PositionVertexBuffer;
		const auto Indices = LOD.IndexBuffer.GetArrayView();
		// The 57-degree sign hangs from a 19-degree board. In the exported
		// pivot frame its top attachment is at Y=44.54, Z=227.62 cm.
		const FVector Normal = bSign ? FVector(0., .838671, .544639) : FVector(-.900925, .083120, .425939);
		int32 Count[UE_ARRAY_COUNT(FrontTriangles)] = {};
		for (const auto& Section : LOD.Sections)
		{
			const auto* Material = Mesh->GetMaterial(Section.MaterialIndex);
			if (!Material || Material->GetFName() != Ink)
			{
				continue;
			}
			for (uint32 Face = 0; Face < Section.NumTriangles; ++Face)
			{
				const uint32 Start = Section.FirstIndex + 3 * Face;
				const FVector A(Positions.VertexPosition(Indices[Start]));
				const FVector B(Positions.VertexPosition(Indices[Start + 1]));
				const FVector C(Positions.VertexPosition(Indices[Start + 2]));
				const FVector P = (A + B + C) / 3.;
				const int32 Slot = FMath::RoundToInt(bSign ? P.X / 33.4 + 3. : (P.Y + 53.9) / 20.);
				if (Slot < 0 || Slot >= static_cast<int32>(UE_ARRAY_COUNT(FrontTriangles)))
				{
					continue;
				}
				const FVector Origin = bSign
					? FVector((Slot - 3) * 33.4, 44.54, 227.62)
					: FVector((Slot % 2 ? 21. : -21.) - 12.3, -53.9 + 20. * Slot, 98.3);
				const double Plane = FVector::DotProduct(P - Origin, Normal);
				const bool bOnFront = bSign
					? FMath::Abs(P.X - Origin.X) < 11. && P.Z < 231. && FMath::Abs(Plane - 4.4) < .02
					: FMath::Abs(Plane - 1.4) < .02 && FMath::Abs(P.Y - Origin.Y) < 8.4;
				if (bOnFront && FMath::Abs(FVector::DotProduct(FVector::CrossProduct(B - A, C - A).GetSafeNormal(), Normal)) > .999)
				{
					++Count[Slot];
				}
			}
		}
		for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(FrontTriangles)); ++Index)
		{
			TestEqual(FString::Printf(TEXT("%s tag %d front triangles"), Path, Index + 1), Count[Index], FrontTriangles[Index]);
		}
	}
	return true;
}

#endif
