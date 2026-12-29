#pragma once

#include "CoreMinimal.h"

class URealmEntityRegistry;
class URealmHarvestComponent;
class URealmProductionComponent;
class ARealmBuilding;

enum class ERealmCampPhase : uint8
{
	Packing, Travelling, Deploying
};

struct FRealmCamp
{
	TWeakObjectPtr<ARealmBuilding> Workshop;
	uint32 Id = 0;
	ERealmCampPhase Phase = ERealmCampPhase::Packing;
	int32 Remaining = 0;
	FIntPoint Cell = FIntPoint::ZeroValue;
};

struct GARDENOFREALMS_API FRealmMobileWorkshop
{
	static constexpr double ReachCm = 900.;
	void Configure(URealmHarvestComponent* Economy, URealmProductionComponent* Lines);
	bool Pack(uint32 BeastId, uint32 WorkshopId);
	bool Deploy(uint32 BeastId, FIntPoint Cell);
	bool Paused(uint32 WorkshopId) const;
	bool Busy(uint32 BeastId) const;
	const FRealmCamp* Find(uint32 BeastId) const { return Camps.Find(BeastId); }
	void AdvanceOneStep();
	void RefreshShield(uint32 BeastId);
	void Remove(uint32 Id);

	bool CanDeploy(uint32 BeastId, FIntPoint Cell) const;

private:
	friend struct FRealmEntitySnapshot;
	friend struct FRealmProductionSnapshot;
	int32 Duration(uint8 Seat) const;
	TWeakObjectPtr<URealmEntityRegistry> Registry;
	TWeakObjectPtr<URealmHarvestComponent> Harvest;
	TWeakObjectPtr<URealmProductionComponent> Production;
	TMap<uint32, FRealmCamp> Camps;
	TSet<uint32> Resuming;
};
