#pragma once

#include "CoreMinimal.h"

class URealmHarvestComponent;
class URealmProductionComponent;
class URealmEntityRegistry;

struct GARDENOFREALMS_API FRealmPowerGrid
{
	void Configure(URealmHarvestComponent* Economy, URealmProductionComponent* Lines);
	bool Assign(uint32 StationId, uint32 TargetId, bool bRepair = false);
	bool Switch(uint32 Factory);
	float Rate(uint32 Id) const;
	static bool CanPower(FName Facility);
	// Thousandths of base production speed while the line is running.
	static int32 RunningRate(bool bPowered, bool bMatched);
	int32 ProductionRate(uint32 Id, FName Unit) const;
	int32 ShotInterval(uint32 Id, int32 Base) const;
	bool IsHeavy(uint32 Id) const { return Heavy.Contains(Id); }
	bool IsRepairing(uint32 Id) const { return Repairs.Contains(Id); }
	int32 Switching(uint32 Id) const { return SwitchingUntil.FindRef(Id) > Clock ? int32(SwitchingUntil.FindRef(Id) - Clock) : 0; }
	int32 Cooldown(uint32 Id) const { return FMath::Max<int64>(0, ReadyAt.FindRef(Id) - Clock); }
	const TMap<uint32, uint32>& Links() const { return Targets; }
	void AdvanceOneStep();
	bool CapturePower(TArray<uint8>& Out) const;
	bool RestorePower(int64 ExpectedStep, const TArray<uint8>& Bytes);
	void Remove(uint32 Id);

private:
	bool Boosted(uint32 Target) const;
	bool TransferPower(FArchive& Ar, int64 ExpectedStep);
	int64 Clock = 0;
	TWeakObjectPtr<URealmHarvestComponent> Harvest;
	TWeakObjectPtr<URealmProductionComponent> Production;
	TWeakObjectPtr<URealmEntityRegistry> Registry;
	TMap<uint32, uint32> Targets;
	TMap<uint32, int32> Repairs;
	TMap<uint32, int64> ReadyAt;
	TMap<uint32, int64> SwitchingUntil;
	TSet<uint32> Heavy;
};
