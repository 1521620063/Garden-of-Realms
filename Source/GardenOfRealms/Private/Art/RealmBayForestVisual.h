#pragma once

#include "GameFramework/Actor.h"
#include "RealmBayForestVisual.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class ARealmBayForestVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBayForestVisual();
	static ARealmBayForestVisual* Install(UWorld* World);
	static bool AddWoodland(UWorld* World, FVector Center, FVector Direction);
	double SurfaceHeight(const FVector& Point) const;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FTree
	{
		UInstancedStaticMeshComponent* Batch;
		int32 Index;
		FTransform Pose;
		bool bCut = false;
	};

	bool Build();
	void Plant(FVector Base, double Height, bool bFir);
	void DressTrail(FVector Center, FVector Direction);

	UPROPERTY()
	TMap<FName, TObjectPtr<UInstancedStaticMeshComponent>> Parts;

	TArray<FTree> Trees;
	TArray<FTransform> Trails;
	int32 MapTrees = 0;
};
