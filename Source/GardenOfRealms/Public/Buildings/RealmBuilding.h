#pragma once

#include "Core/RealmEntity.h"
#include "RealmBuilding.generated.h"

UCLASS()
class GARDENOFREALMS_API ARealmBuilding : public ARealmEntity
{
	GENERATED_BODY()

public:
	ARealmBuilding();
	void SetMaxHealth(int32 Amount);
	int32 GetMaxHealth() const { return MaxHealth; }
	void ApplyResearch(const struct FRealmResearch& Research);
	void ApplyDamagePoints(int32 Amount);
	int32 GetHealth() const { return Health; }
	bool NeedsRepair() const { return Health > 0 && Health < MaxHealth; }
	bool RepairLocked() const { return LockSteps > 0; }
	void AdvanceRepairLock() { LockSteps = FMath::Max(LockSteps - 1, 0); }
	void Repair(int32 Amount = 10);
	static constexpr uint8 ExitDuration = 24;
	void RecordExit(bool bAir);
	uint8 GetExitSteps(uint8 Seat) const;
	bool HasAirExit(uint8 Seat) const { return bLastExitAir && GetExitSteps(Seat) > 0; }
	uint8 GetCanopySteps() const { return CanopySteps; }
	void RefreshCanopy() { CanopySteps = 100; }
	void AdvanceCanopy() { CanopySteps = FMath::Max(int32(CanopySteps) - 1, 0); }

private:
	friend struct FRealmEntitySnapshot;
	int32 BaseHealth = 0;
	int32 MaxHealth = 0;
	int32 Health = 0;
	int32 LockSteps = 0;
	uint8 CanopySteps = 0;
	uint8 ExitWitnesses = 0;
	bool bLastExitAir = false;
	int64 ExitUntil = 0;
};
