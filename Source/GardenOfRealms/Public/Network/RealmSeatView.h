#pragma once

#include "CoreMinimal.h"
#include "Commands/RealmOrder.h"

class URealmHarvestComponent;
class URealmProductionComponent;

// Plain values only. A remembered position never carries the actor's current state.
struct FRealmObservedEntity
{
	uint32 Id = 0;
	uint8 Owner = MAX_uint8;
	FName Definition;
	FVector Location = FVector::ZeroVector;
	int32 Health = 0;
	int32 MaxHealth = 0;
	int32 Stock = 0;
	uint8 Layer = 0;
	int64 ObservedAt = 0;
	bool bRemembered = false;
	bool bBuilding = false;
	bool bAir = false;
	FName Targets;
	bool bIdle = false;
	bool bEngaged = false;
	ERealmOrderKind OrderKind = ERealmOrderKind::Stop;
	uint32 Target = 0;
	FVector Goal = FVector::ZeroVector;
	bool bPaused = false;
	FName Producing;
	int32 Unpaid = 0;
};

struct GARDENOFREALMS_API FRealmSeatView
{
	uint8 Seat = MAX_uint8;
	FName Civilization;
	uint32 Core = 0;
	int32 Balance = 0;
	int32 Age = 1;
	int32 FreePopulation = 0;
	FName Construction;
	int32 ConstructionDue = 0;
	TArray<FRealmObservedEntity> Entities;

	static FRealmSeatView Build(uint8 SeatId, const URealmHarvestComponent& Economy, const URealmProductionComponent& Lines);
	const FRealmObservedEntity* Own(FName Definition) const;
	int32 Count(FName Definition) const;
	FName Type(const TCHAR* Suffix) const;
};
