#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmLayout.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshResources.h"
#include "Materials/Material.h"
#include "Navigation/RealmRoadGraph.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenRidgeVisuals, "GardenOfRealms.OpenMap.RidgeVisuals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOpenRidgeVisuals::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRealmLayoutData Layout;
	const auto* Field = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_OPEN_5.DA_OPEN_5"));
	if (!TestTrue(TEXT("Five-seat field"), Field && Field->Resolve(TEXT("OPEN"), 5, Layout)))
	{
		return false;
	}
	FRealmBlockout::OpenField(World, Layout);
	int32 Actors = 0, Trees = 0;
	TSet<FName> Variants;
	TSet<int32> Covered;
	for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
	{
		if (!Actor->ActorHasTag(TEXT("OpenFieldRocks")))
		{
			continue;
		}
		++Actors;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(*Actor);
		for (const auto* Part : Parts)
		{
			const UStaticMesh* Mesh = Part->GetStaticMesh();
			if (!TestNotNull(TEXT("Loaded scenery"), Mesh))
			{
				continue;
			}
			const FString Name = Mesh->GetName();
			const bool bTree = Name == TEXT("BAY_Forest_Pine") || Name == TEXT("BAY_Forest_Fir");
			const bool bStone = Name.StartsWith(TEXT("SM_OpenTor_"));
			TestTrue(TEXT("Authored crags and conifers only"), bTree || bStone);
			TestTrue(TEXT("Visuals have no gameplay collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& !Part->CanEverAffectNavigation() && !Part->GetGenerateOverlapEvents());
			if (!bTree && !bStone)
			{
				continue;
			}
			if (bStone)
			{
				Variants.Add(Mesh->GetFName());
				const auto* Surface = Part->GetMaterial(0);
				TestTrue(TEXT("Outcrop material is ready for instancing"), Surface && Surface->GetName() == TEXT("M_OpenTor")
					&& Surface->GetMaterial()->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
				const auto* Render = Mesh->GetRenderData();
				if (!TestTrue(TEXT("Outcrop has rendering data"), Render && Render->LODResources.Num() > 0))
				{
					continue;
				}
				const auto& Buffers = Render->LODResources[0].VertexBuffers;
				const auto& Positions = Buffers.PositionVertexBuffer;
				double MaxRadius = 0.;
				for (uint32 Vertex = 0; Vertex < Positions.GetNumVertices(); ++Vertex)
				{
					const FVector Position(Positions.VertexPosition(Vertex));
					MaxRadius = FMath::Max(MaxRadius, Position.Size2D());
				}
				TestTrue(TEXT("Rotated footprint fits the obstruction"), MaxRadius <= FRealmRoadGraph::RockRadius);
				const auto& Colors = Buffers.ColorVertexBuffer;
				TSet<FColor> Palette;
				for (uint32 Vertex = 0; Vertex < Colors.GetNumVertices() && Colors.GetVertexData(); ++Vertex)
				{
					Palette.Add(Colors.VertexColor(Vertex));
				}
				AddInfo(FString::Printf(TEXT("%s colours=%d radius=%.2f cm"), *Name, Palette.Num(), MaxRadius));
				TestTrue(TEXT("Outcrop has distinct scree, grass and stone colours"), Palette.Num() > 50);
				const auto Box = Mesh->GetBoundingBox();
				TestTrue(TEXT("Outcrop covers the terrain obstruction"), Box.GetSize().X >= 3900. && Box.GetSize().Y >= 3900.
					&& Box.GetSize().X <= 4401. && Box.GetSize().Y <= 4401. && Box.Max.Z > 600. && Box.Max.Z < 1800.);
			}
			for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
			{
				FTransform Pose;
				if (!TestTrue(TEXT("Read instance"), Part->GetInstanceTransform(Index, Pose, true)))
				{
					continue;
				}
				const FVector Point = Pose.GetLocation();
				const int32 Rock = Layout.Rocks.IndexOfByPredicate([&](const FVector& Center)
				{
					return FVector::Dist2D(Center, Point) <= FRealmRoadGraph::RockRadius;
				});
				if (!TestTrue(TEXT("Instance rooted in an impassable patch"), Rock != INDEX_NONE))
				{
					continue;
				}
				if (bStone)
				{
					TestTrue(TEXT("One centred outcrop per rock"), !Covered.Contains(Rock) && Point.Equals(Layout.Rocks[Rock], 1.)
						&& Pose.GetScale3D().Equals(FVector::OneVector));
					Covered.Add(Rock);
				}
				else
				{
					++Trees;
					TestTrue(TEXT("Trees remain at the foot of the crag"), Point.Z >= -10. && Point.Z < 350.);
				}
			}
		}
	}
	TestEqual(TEXT("One visual actor"), Actors, 1);
	TestEqual(TEXT("Every rock has a visible outcrop"), Covered.Num(), Layout.Rocks.Num());
	TestTrue(TEXT("Distinct silhouettes"), Variants.Num() >= 3);
	TestTrue(TEXT("Clustered conifers"), Trees >= 5 * Layout.Rocks.Num());
	AddInfo(FString::Printf(TEXT("OPEN ridge patches=%d variants=%d trees=%d"), Covered.Num(), Variants.Num(), Trees));
	return true;
}
#endif
