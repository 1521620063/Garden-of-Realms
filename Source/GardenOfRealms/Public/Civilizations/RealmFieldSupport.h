#pragma once

#include "Commands/RealmOrder.h"

class URealmHarvestComponent;
class ARealmEntity;

enum class ERealmSupportState : uint8
{
	Idle, Working, RepairLocked, NeedsFunds
};

struct GARDENOFREALMS_API FRealmFieldSupport
{
	static FName AbilityFor(FName Unit);
	void Configure(URealmHarvestComponent* Economy);
	ERealmOrderResult ApplyOrder(const FRealmOrder& Order, const ARealmEntity& Source);
	void AdvanceOneStep();
	bool CaptureSupport(TArray<uint8>& Out) const;
	bool RestoreSupport(const TArray<uint8>& Bytes);
	void Remove(uint32 Id);
	void RegisterSpring(const ARealmEntity* Site);
	bool CoversDeposit(uint8 Seat, const ARealmEntity& Deposit) const;
	ERealmSupportState State(uint32 Id) const;
	uint32 VisiblePillTarget(uint32 Id, uint8 Seat) const;
	int32 Cooldown(uint32 Id) const { return Cooldowns.FindRef(Id); }

private:
	TWeakObjectPtr<URealmHarvestComponent> Harvest;
	// Transient presentation only. Never replay a dose from a saved cooldown.
	struct FPillCue
	{
		uint32 Target = 0;
		uint8 Witnesses = 0;
		uint8 Steps = 6;
	};
	TMap<uint32, FPillCue> PillCues;
	TMap<uint32, int32> Cooldowns;
	TMap<uint32, int32> Progress;
	TSet<uint32> Springs;
	TMap<uint32, int32> Exposure;
	bool TransferSupport(FArchive& Ar);
	void UpdateSprings();
	bool Eligible(const ARealmEntity& Source, const ARealmEntity* Target) const;
};
