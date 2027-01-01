#pragma once

#include "Combat/RealmDamage.h"
#include "Components/ActorComponent.h"
#include "RealmCombatComponent.generated.h"

class URealmCatalogAsset;
class URealmHarvestComponent;
class URealmProductionComponent;
class ARealmGameState;
class ARealmEntity;
class ARealmUnit;
class URealmEntityRegistry;

struct FRealmImpact
{
	uint8 Seat;
	uint32 Source;
	uint32 Target;
	FRealmHit Hit;
	int64 Due;
	bool bStarSlow;
};

USTRUCT()
struct FRealmBattleReport
{
	GENERATED_BODY()

	UPROPERTY()
	int64 Income = 0;
	UPROPERTY()
	int64 Collected = 0;
	UPROPERTY()
	int64 CoreIncome = 0;
	UPROPERTY()
	int64 Refunded = 0;
	UPROPERTY()
	bool bFullHistory = true;
	UPROPERTY()
	int32 Produced = 0;
	UPROPERTY()
	int32 UnitsLost = 0;
	UPROPERTY()
	int32 BuildingsLost = 0;
	UPROPERTY()
	int32 UnitsDestroyed = 0;
	UPROPERTY()
	int32 BuildingsDestroyed = 0;
	UPROPERTY()
	int32 Age = 1;
	UPROPERTY()
	int32 Studies = 0;
};

struct FRealmShot
{
	uint32 Source;
	uint32 Target;
	int64 Step;
};

UCLASS()
class GARDENOFREALMS_API URealmCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	const FRealmBattleReport* Report(uint8 Seat) const;
#if WITH_DEV_AUTOMATION_TESTS
	// Test worlds can inspect unfinished games without publishing preliminary results to players.
	const FRealmBattleReport* TestCounters(uint8 Seat) const { return Reports.Find(Seat); }
	DECLARE_MULTICAST_DELEGATE_FourParams(FTestHit, int64, uint8, const ARealmEntity&, int32);
	FTestHit OnTestHit;
#endif
	void Configure(const URealmCatalogAsset* Data, URealmHarvestComponent* Seats, URealmProductionComponent* Lines, ARealmGameState* PublicState);
	// Only already confirmed damage from the authoritative simulation can be scheduled.
	bool ScheduleImpact(uint8 Seat, uint32 Target, int32 Damage, int64 Due);
	bool GroundBurst(const ARealmEntity& Source, const struct FRealmGroundBurst& Burst, FVector Forward = FVector::ZeroVector);
	bool StartVolley(ARealmUnit& Source, uint32 Target);
	bool Surrender(uint8 Seat);
	void ResolveStep(int64 Step);
	bool CaptureCombat(TArray<uint8>& Out) const;
	bool RestoreCombat(int64 ExpectedStep, const TArray<uint8>& Bytes);
	const TArray<FRealmShot>& RecentShots() const { return Shots; }
	// Zero is idle. A visible cast carries only its heading in hundredths of a degree plus one.
	uint16 VisibleCastHeading(uint32 Source, uint8 Seat) const;
	void RecordCastHeading(const ARealmEntity& Source, FVector Direction);

private:
	struct FCastCue
	{
		uint32 Source;
		int64 Step;
		uint16 Heading;
		uint8 Witnesses;
	};
	TArray<FCastCue> CastCues;
	UPROPERTY()
	TObjectPtr<const URealmCatalogAsset> Catalog;
	UPROPERTY()
	TObjectPtr<URealmHarvestComponent> Harvest;
	UPROPERTY()
	TObjectPtr<URealmProductionComponent> Production;
	UPROPERTY()
	TObjectPtr<ARealmGameState> State;

	TMap<uint8, FRealmBattleReport> Reports;
	TMap<uint32, int64> ReadyAt;
	TMap<uint32, uint32> PulseTargets;
	TArray<FRealmImpact> Impacts;
	TArray<FRealmShot> Shots;
	TSet<uint8> Surrenders;
	bool QueueHit(uint8 Seat, uint32 Target, const FRealmHit& Hit, int64 Due, uint32 Source = 0, bool bStarSlow = false);
	double WeaponReach(const ARealmEntity& Source, double Base) const;
	bool VolleyTarget(const ARealmUnit& Source, const ARealmEntity* Target, double Range) const;
	void AdvanceLock(ARealmUnit& Source, int64 Step);
	void Arm(ARealmEntity* Entity);
	void Aim(ARealmEntity* Source, int64 Step, const TArray<ARealmEntity*>& Seen);
	void RemoveEntity(ARealmEntity* Entity);
};
