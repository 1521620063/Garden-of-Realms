#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RealmPlacement.generated.h"

class URealmCatalogAsset;
class URealmHarvestComponent;
class ARealmBuilding;
struct FRealmBuildingDefinition;

enum class ERealmPlacementResult : uint8
{
	Allowed, Unknown, Unavailable, FixedCore, OutOfRange, Occupied, ProtectedRoad, ProtectedExit,
	ExpansionOnly, Unreachable, Busy, InvalidSurface, EnemyCore
};

struct FRealmConstruction
{
	FName Definition;
	FIntPoint Cell;
	int32 Steps = 0;
	int32 Paid = 0;
};

struct GARDENOFREALMS_API FRealmPlacement
{
	void Configure(UWorld* InWorld, const URealmCatalogAsset* Data, URealmHarvestComponent* Seats, double Boundary);
	void ApplyLayout(FName MapId, const struct FRealmLayoutData& Sites);
	void ProtectRoad(FIntPoint Cell);
	bool IsReserved(FIntPoint Cell) const { return Roads.Contains(Cell) || Exits.Contains(Cell); }
	void ProtectExit(FIntPoint Cell);
	void MarkExpansion(FIntPoint Cell, bool bReachable);
	const TMap<FIntPoint, bool>& ExpansionSites() const { return Expansions; }
	void SetTier(uint8 Seat, int32 Age);
	void ApplyView(const struct FRealmSeatView& View);
	ERealmPlacementResult Check(uint8 SeatId, FName BuildingId, FIntPoint Cell) const;
	ERealmPlacementResult Begin(uint8 Seat, FName Id, FIntPoint Cell);
	bool Cancel(uint8 Seat);
	bool ToggleRepair(uint8 Seat, uint32 Id);
	bool CaptureConstruction(TArray<uint8>& Out) const;
	bool RestoreConstruction(const TArray<uint8>& Bytes);
	void AdvanceOneStep();
	const FRealmConstruction* Current(uint8 Seat) const { return Pending.Find(Seat); }
	TWeakObjectPtr<class URealmCivilizationComponent> Civilization;
	void LoseSeat(uint8 Seat) { Pending.Remove(Seat); }
	void EndMatch() { Pending.Reset(); Repairs.Reset(); bClosed = true; }
	static bool VisibleUnitAtLanding(const class ARealmEntity& Source, FVector Point);
	bool CanLand(uint32 Id, FVector Point, uint8 Layer, const struct FRealmPath* Dash = nullptr) const;
	void BlockSurface(FIntPoint Cell) { Blocked.Add(Cell); }
	const URealmCatalogAsset* GetData() const;
	static FVector Center(FIntPoint Cell);
	static FVector FootprintCenter(FIntPoint Cell, FIntPoint Grid);
	static constexpr double ExitRadius = 105.;
	static FVector ExitPoint(const FRealmBuildingDefinition& Building, FVector Location, bool bAir = false,
		const struct FRealmRoadGraph* Bay = nullptr);
	static bool FacesNegativeY(FName Id, FVector Location, const struct FRealmRoadGraph* Bay);
	static FIntPoint Snap(FVector Point);
	static FString Message(ERealmPlacementResult Result);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnBuilt, ARealmBuilding*);
	FOnBuilt OnBuilt;

private:
	friend struct FRealmMobileWorkshop;
	ERealmPlacementResult CheckSite(uint8 Seat, FName Id, FIntPoint Cell, bool bDeploy) const;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<const URealmCatalogAsset> Catalog;
	TWeakObjectPtr<URealmHarvestComponent> Harvest;
	double HalfMap = 0.;
	uint32 LocalCore = 0;
	bool bClosed = false;
	TMap<uint8, int32> Tiers;
	TSet<FIntPoint> Roads;
	TSet<FIntPoint> Exits;
	TSet<FName> GroundProducers;
	TSet<FIntPoint> Blocked;
	TMap<FIntPoint, bool> Expansions;
	TMap<uint8, FRealmConstruction> Pending;
	TMap<uint32, int32> Repairs;
	void UpdateRepairs();
};

UCLASS()
class GARDENOFREALMS_API URealmConstructionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	FRealmPlacement Rules;
	void Start(const URealmCatalogAsset* Data, URealmHarvestComponent* Seats, double Boundary);
	void AdvanceOneStep() { Rules.AdvanceOneStep(); }
};
