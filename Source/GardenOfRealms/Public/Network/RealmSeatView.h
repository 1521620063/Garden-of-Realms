#pragma once

#include "CoreMinimal.h"
#include "Commands/RealmOrder.h"
#include "Civilizations/RealmSoulLedger.h"
#include "Combat/RealmAbilityResolver.h"
#include "Buildings/RealmProductionComponent.h"
#include "RealmSeatView.generated.h"

class URealmHarvestComponent;

// Plain values only. A remembered position never carries the actor's current state.
USTRUCT()
struct FRealmObservedEntity
{
	GENERATED_BODY()

	UPROPERTY()
	uint32 Id = 0;
	UPROPERTY()
	uint8 Owner = MAX_uint8;
	UPROPERTY()
	FName Definition;
	UPROPERTY()
	FVector Location = FVector::ZeroVector;
	UPROPERTY()
	int32 Health = 0;
	UPROPERTY()
	int32 MaxHealth = 0;
	UPROPERTY()
	int32 Shield = 0;
	UPROPERTY()
	int32 ShieldCapacity = 0;
	UPROPERTY()
	int32 StarSlowSteps = 0;
	UPROPERTY()
	uint8 AirSlowSteps = 0;
	UPROPERTY()
	uint8 CloudSteps = 0;
	UPROPERTY()
	bool bSiegeLocked = false;
	UPROPERTY()
	uint8 DeploySteps = 0;
	UPROPERTY()
	uint8 ExitSteps = 0;
	UPROPERTY()
	bool bAirExit = false;
	UPROPERTY()
	uint8 LockSteps = 0;
	UPROPERTY()
	uint8 AirSlowPercent = 0;
	UPROPERTY()
	bool bInWoodland = false;
	UPROPERTY()
	bool bInNightfall = false;
	UPROPERTY()
	int32 RootSteps = 0;
	UPROPERTY()
	uint8 CanopySteps = 0;
	UPROPERTY()
	bool bShieldWall = false;
	UPROPERTY()
	bool bRestorationWard = false;
	UPROPERTY()
	uint8 GuardSteps = 0;
	UPROPERTY()
	bool bRunesArmed = false;
	UPROPERTY()
	uint8 RuneSteps = 0;
	UPROPERTY()
	uint8 BindSteps = 0;
	UPROPERTY()
	uint8 ArmorBreakSteps = 0;
	UPROPERTY()
	uint8 ShatterSteps = 0;
	UPROPERTY()
	uint8 ChargeSteps = 0;
	UPROPERTY()
	uint8 FieldEffects = 0;
	UPROPERTY()
	uint8 FieldSteps = 0;
	UPROPERTY()
	bool bRoaring = false;
	UPROPERTY()
	bool bJamming = false;
	UPROPERTY()
	bool bEscorting = false;
	UPROPERTY()
	bool bFieldPose = false;
	UPROPERTY()
	uint8 CorrosionSteps = 0;
	UPROPERTY()
	uint8 StunSteps = 0;
	UPROPERTY()
	uint8 RushSteps = 0;
	UPROPERTY()
	bool bRushArmed = false;
	UPROPERTY()
	bool bSwordArmed = false;
	UPROPERTY()
	uint8 CampPhase = MAX_uint8;
	UPROPERTY()
	uint8 CampSteps = 0;
	UPROPERTY()
	uint32 CampWorkshop = 0;
	UPROPERTY()
	FIntPoint CampCell = FIntPoint::ZeroValue;
	UPROPERTY()
	bool bCampBlocked = false;
	UPROPERTY()
	int32 Stock = 0;
	UPROPERTY()
	FName TowerElement;
	UPROPERTY()
	int32 AbilityCooldown = 0;
	UPROPERTY()
	uint8 CarriedCrystals = 0;
	UPROPERTY()
	uint8 HaulProgress = 0;
	UPROPERTY()
	bool bFullAtLoading = false;
	UPROPERTY()
	uint32 PowerTarget = 0;
	UPROPERTY()
	bool bPowerRepair = false;
	UPROPERTY()
	bool bHeavyLine = false;
	UPROPERTY()
	bool bPowered = false;
	UPROPERTY()
	int32 ScanRadius = 0;
	UPROPERTY()
	bool bIlluminating = false;
	UPROPERTY()
	bool bConcealed = false;
	UPROPERTY()
	uint8 ReconSteps = 0;
	UPROPERTY()
	uint8 MobileSteps = 0;
	UPROPERTY()
	int32 Cultivation = 0;
	UPROPERTY()
	uint8 Rank = 0;
	UPROPERTY()
	uint8 Formation = 0;
	UPROPERTY()
	int32 RetreatSteps = 0;
	UPROPERTY()
	int32 LampSteps = 0;
	UPROPERTY()
	bool bCarryingSoul = false;
	UPROPERTY()
	FRealmTowerCue TowerCue;
	UPROPERTY()
	uint8 SupportState = 0;
	UPROPERTY()
	uint8 Layer = 0;
	UPROPERTY()
	int64 ObservedAt = 0;
	UPROPERTY()
	bool bRemembered = false;
	UPROPERTY()
	bool bBuilding = false;
	bool bAir = false;
	FName Targets;
	bool bIdle = false;
	bool bEngaged = false;
	ERealmOrderKind OrderKind = ERealmOrderKind::Stop;
	uint32 OrderSequence = 0;
	// Only populated for a visible target of this seat's own order.
	UPROPERTY()
	uint32 Target = 0;
	FVector Goal = FVector::ZeroVector;
	uint8 GoalLayer = 0;
	bool bPaused = false;
	FName Producing;
	int32 Unpaid = 0;
	UPROPERTY()
	TArray<FVector> Waypoints;
	UPROPERTY()
	TArray<uint32> ShotTargets;
	UPROPERTY()
	uint16 CastHeading = 0;
	UPROPERTY()
	uint32 PillTarget = 0;
	UPROPERTY()
	TArray<FRealmProductionJob> Jobs;
};

USTRUCT()
struct FRealmSurfaceView
{
	GENERATED_BODY()

	UPROPERTY()
	FVector Center = FVector::ZeroVector;
	UPROPERTY()
	uint8 Layer = 0;
	UPROPERTY()
	int32 Radius = 0;
	UPROPERTY()
	FName Effect;
	UPROPERTY()
	bool bFrozen = false;
};

USTRUCT()
struct GARDENOFREALMS_API FRealmSeatView
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Seat = MAX_uint8;
	UPROPERTY()
	FName Civilization;
	UPROPERTY()
	uint32 Core = 0;
	UPROPERTY()
	int32 Balance = 0;
	UPROPERTY()
	int32 Elements = 0;
	UPROPERTY()
	TArray<FRealmSoulEntry> Souls;
	UPROPERTY()
	int32 ElementCapacity = 0;
	UPROPERTY()
	bool bOldRoadOpen = false;
	UPROPERTY()
	TArray<FRealmSurfaceView> Surfaces;
	UPROPERTY()
	TArray<FRealmAreaCue> Areas;
	UPROPERTY()
	int32 Age = 1;
	UPROPERTY()
	int32 FreePopulation = 0;
	UPROPERTY()
	FName Construction;
	int32 ConstructionDue = 0;
	UPROPERTY()
	TArray<FRealmObservedEntity> Entities;
	// Explicit witnessed kills. A missing actor alone may have left vision.
	UPROPERTY()
	TArray<uint32> DestroyedVehicles;
	UPROPERTY()
	TArray<FName> Technologies;
	UPROPERTY()
	int32 Cargo = 0;
	UPROPERTY()
	bool bNeedsStation = false;
	UPROPERTY()
	FIntPoint BuildCell = FIntPoint::ZeroValue;
	UPROPERTY()
	int32 BuildSteps = 0;
	UPROPERTY()
	int32 BuildPaid = 0;
	UPROPERTY()
	int64 Step = 0;

	void RefreshEffects(const class URealmCivilizationComponent* Civ, const class URealmFogOfWarSubsystem& Fog);
	static FRealmSeatView Build(uint8 SeatId, const URealmHarvestComponent& Economy, const URealmProductionComponent& Lines);
	const FRealmObservedEntity* Own(FName Definition) const;
	int32 Count(FName Definition) const;
	FName Type(const TCHAR* Suffix) const;
};
