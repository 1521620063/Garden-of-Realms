#pragma once

#include "Commands/RealmOrder.h"

class ARealmBuilding;
class ARealmEntity;
class URealmProductionComponent;
class URealmCombatComponent;

struct FRealmSurfaceCell
{
	FVector Center;
	uint8 Layer;
	uint8 Seat;
};

struct FRealmElementZone
{
	FRealmSurfaceCell Cell;
	FName Effect;
	double Radius;
	int64 End;
	bool bFrozen = false;
	bool Contains(FVector Point, uint8 Layer) const;
};

struct FRealmReaction
{
	TOptional<FRealmElementZone> Wet;
};

struct GARDENOFREALMS_API FRealmElementField
{
	void Configure(URealmProductionComponent* Lines);
	void BindCombat(URealmCombatComponent* InCombat);
	void RegisterTower(ARealmBuilding* Site);
	void Remove(uint32 Id);
	void LoseSeat(uint8 Seat);
	void AdvanceOneStep();
	bool CaptureElements(TArray<uint8>& Out) const;
	bool RestoreElements(int64 ExpectedStep, const TArray<uint8>& Bytes);
	int32 Energy(uint8 Seat) const { return Stored.FindRef(Seat); }
	int32 Capacity(uint8 Seat) const { return Limits.FindRef(Seat); }
	static int32 CostOf(FName Id);
	int32 Cooldown(uint32 Id) const;
	FName LastElement(uint8 Seat) const { return Last.FindRef(Seat); }
	const TArray<FRealmElementZone>& Zones() const { return Active; }
	double MovementRate(const ARealmEntity& Entity) const;
	FRealmReaction React(FName AbilityId, const FRealmSurfaceCell& Cell, int64 Step);
	ERealmOrderResult CastOrder(const FRealmOrder& Order, ARealmEntity& Source);

private:
	struct FTower
	{
		uint8 Seat;
		int32 Progress;
	};
	TMap<uint32, FTower> Towers;
	TMap<uint8, int32> Stored;
	TMap<uint8, int32> Limits;
	TMap<uint8, FName> Last;
	TMap<uint32, int64> Ready;
	TArray<FRealmElementZone> Active;
	TWeakObjectPtr<URealmProductionComponent> Production;
	TWeakObjectPtr<URealmCombatComponent> Combat;
	int64 Clock = 0;
	void Burn();
	bool TransferElements(FArchive& Ar, int64 ExpectedStep);
	void Chain(const FRealmElementZone& Wet, const ARealmEntity& Target);
};
