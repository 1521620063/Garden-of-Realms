#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "Navigation/RealmRoadGraph.h"
#include "RealmNavigationSubsystem.generated.h"

class URealmCatalogAsset;
class ARealmBayForestVisual;

struct FRealmPathPoint
{
	FVector Location;
	uint8 Layer;
};

struct FRealmPath
{
	TArray<FRealmPathPoint> Points;
	bool bUsedAlternate = false;
	bool bAir = false;
};

struct FRealmMarch
{
	FRealmPath Path;
	// Temporary ground corners in reverse order, separate from bridge waypoints.
	TArray<FVector> Detour;
	int32 Next = 0;
	uint32 Sequence = 0;
	double Speed = 0.;
	int8 Direction = 0;
	bool bEvacuating = false;
};

UCLASS()
class GARDENOFREALMS_API URealmNavigationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	void Configure(const URealmCatalogAsset* Data, bool bUseBridge);
	void ConfigureBay(int32 SeatCount);
	void ConfigureOpenField(const FRealmLayoutData& Layout);
	int64 SimulationStep() const { return CurrentStep; }
	FRealmRoadGraph* Bay() { return bBay || Graph.IsOpenField() ? &Graph : nullptr; }
	const FRealmRoadGraph* Bay() const { return bBay || Graph.IsOpenField() ? &Graph : nullptr; }
	double BayGroundDetailHeight(const FVector& Point) const;
	bool HasBayTrack() const { return bBay && bBayTrack; }
	bool HasBayPlazas() const { return bBay && bBayPlazas; }
	bool IsAir(uint32 Id) const;
	bool Blink(uint32 Id, FVector Goal, uint8 Layer, double DashRange = 0., FRealmPath* OutPath = nullptr);
	FVector FormationSlot(uint32 Id, FVector Goal, uint8 Layer, int32 Index, int32 Count, double HalfMap) const;
	void AppendRoute(uint32 Id, uint32 Sequence, TArray<FVector>& Points) const;
	FRealmPath Plan(uint32 UnitId, FVector Goal, uint8 RoadLayer) const;
	DECLARE_MULTICAST_DELEGATE(FAfterMovement);
	FAfterMovement AfterMovement;
	FAfterMovement BeforeProduction;
	FAfterMovement ProductionPhase;
	DECLARE_MULTICAST_DELEGATE_OneParam(FCombatPhase, int64);
	FCombatPhase CombatPhase;
	FCombatPhase AfterVision;
	void Freeze() { bFrozen = true; }
	void Step();
	const TMap<uint32, uint8>& RoadLayers() const { return Layers; }
	uint8 PreferredLayer() const { return bBridge ? 1 : 0; }
	uint8 GetLayer(uint32 Id) const;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Catalog != nullptr; }

private:
	friend struct FRealmEntitySnapshot;
	friend struct FRealmMovementSnapshot;
	friend struct FRealmSoulLedger;
	friend class URealmTideSubsystem;
	void AdvanceTide();
	void CollectShoreObstacles(TArray<FVector>& Obstacles, int8 Direction, double Depth) const;
	FVector FormationCenter(uint32 Id, FVector Goal, int32 Count) const;
	const struct FRealmUnitDefinition* UnitSpec(uint32 Id) const;
	UPROPERTY(Transient)
	TObjectPtr<const URealmCatalogAsset> Catalog;
	bool bBridge = false;
	bool bBay = false;
	bool bBayPlazas = false;
	bool bBayTrack = false;
	TWeakObjectPtr<ARealmBayForestVisual> BayForest;
	FRealmRoadGraph Graph;
	TMap<uint32, uint8> Corridors;
	TMap<uint32, int8> OldRoadDirections;
	bool bFrozen = false;
	int64 CurrentStep = 0;
	double Elapsed = 0.;
	TMap<uint32, FRealmMarch> Marches;
	TMap<uint32, uint8> Layers;
};
