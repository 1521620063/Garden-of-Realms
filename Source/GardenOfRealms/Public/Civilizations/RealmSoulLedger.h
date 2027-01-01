#pragma once

#include "Commands/RealmOrder.h"
#include "Core/RealmEntity.h"
#include "RealmSoulLedger.generated.h"

class ARealmBuilding;
class ARealmUnit;
class URealmProductionComponent;

UCLASS()
class GARDENOFREALMS_API ARealmSoulLamp : public ARealmEntity
{
	GENERATED_BODY()

public:
	ARealmSoulLamp();
	uint32 DeathId = 0;
	int32 Remaining = 0;
};

USTRUCT()
struct FRealmSoulEntry
{
	GENERATED_BODY()

	UPROPERTY()
	uint32 DeathId = 0;
	UPROPERTY()
	FName Definition;
};

// Only transient, witnessed actions. No record, queue or recruit identifiers.
USTRUCT()
struct FRealmTowerCue
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Lantern = 0;
	UPROPERTY()
	uint8 Release = 0;
	UPROPERTY()
	bool bAir = false;
	UPROPERTY()
	uint8 PalaceSteps = 0;
	UPROPERTY()
	uint8 SealCount = 0;
};

struct GARDENOFREALMS_API FRealmSoulLedger
{
	static constexpr uint8 PalaceDuration = 48;
	void Configure(URealmProductionComponent* Lines);
	void RegisterSite(const ARealmBuilding* Site, bool bBuiltThisStep);
	void Drop(const ARealmUnit& Unit);
	void Remove(const ARealmEntity& Entity);
	void LoseSeat(uint8 Seat);
	void AdvanceOneStep();
	bool CaptureSouls(TArray<uint8>& Out) const;
	bool RestoreSouls(int64 ExpectedStep, const TArray<uint8>& Bytes);
	ERealmOrderResult ApplyOrder(const FRealmOrder& Order, const ARealmEntity& Source);
	bool Collect(uint32 DeathId, uint32 CollectorId);
	bool QueueReform(uint32 DeathId, uint32 TowerId);
	void Finish(uint32 DeathId, bool bCancelled);
	void RecordRelease(uint32 TowerId, bool bAir);
	FRealmTowerCue TowerCue(uint32 TowerId, uint8 Seat) const;
	TArray<FRealmSoulEntry> Stored(uint8 Seat) const;
	bool Carrying(uint32 Id) const;
	int32 Cooldown(uint32 Id) const;

private:
	enum class EPhase : uint8 { Ground, Carried, Stored, Queued };
	struct FRecord
	{
		uint8 Seat;
		FName Definition;
		EPhase Phase;
		uint32 Holder;
		uint32 Recovery = 0;
	};
	TWeakObjectPtr<URealmProductionComponent> Production;
	TWeakObjectPtr<URealmEntityRegistry> Registry;
	TMap<uint32, FRecord> Records;
	TMap<uint32, int64> ReadyAt;
	TArray<uint32> Towers;
	int64 Clock = 0;
	uint32 NextRecovery = 1;
	static bool EligibleSoul(FName Type);
	bool TransferSouls(FArchive& Ar, int64 ExpectedStep);
	struct FWitnessedAction
	{
		int64 Until = 0;
		uint8 Seats = 0;
	};
	struct FTowerActions
	{
		FWitnessedAction Lantern;
		FWitnessedAction Release;
		FWitnessedAction Palace;
		uint8 SealCount = 0;
		uint8 Owner = 0;
		bool bAir = false;
	};
	TMap<uint32, FTowerActions> Actions;
	FWitnessedAction Witnesses(uint32 SiteId, uint8 Duration = 20) const;
	void Store(FRecord& Record, uint32 TowerId);
	uint32 NearestTower(const ARealmEntity& Unit) const;
	bool Enqueue(uint32 DeathId, uint32 TowerId, bool bAccelerated);
};
