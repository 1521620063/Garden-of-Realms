#pragma once

#include "CoreMinimal.h"
#include "Commands/RealmOrder.h"
#include "RealmAbilityResolver.generated.h"

class ARealmBuilding;
class URealmProductionComponent;
class URealmCombatComponent;

USTRUCT()
struct FRealmAreaCue
{
	GENERATED_BODY()

	UPROPERTY()
	FName Ability;
	UPROPERTY()
	FVector Center = FVector::ZeroVector;
	UPROPERTY()
	int32 Radius = 0;
	UPROPERTY()
	int32 Steps = 0;
	UPROPERTY()
	int32 Pulses = 0;
};

struct GARDENOFREALMS_API FRealmAbilityResolver
{
	static FName UltimateFor(FName Building);
	void Configure(URealmProductionComponent* Lines);
	void Register(ARealmBuilding* Site, bool bNew);
	void Remove(uint32 Id) { Started.Remove(Id); }
	int32 Remaining(uint32 Id) const;
	ERealmOrderResult Launch(const FRealmOrder& Order, const ARealmBuilding& Source);
	void Advance(URealmCombatComponent& Combat, int64 Step);
	void AppendCues(uint8 Seat, TArray<FRealmAreaCue>& Out) const;
	bool Protected(uint32 Id) const { return Wards.Contains(Id); }

private:
	struct FCast
	{
		FRealmAreaCue Area;
		uint8 Owner = 0;
		int64 Next = 0;
		// Each cast owns its own per-core budget, including after the tower is gone.
		TMap<uint32, int32> Spent;
	};
	TWeakObjectPtr<URealmProductionComponent> Production;
	TMap<uint32, int64> Started;
	TArray<FCast> Casts;
	TSet<uint32> Wards;
	int64 Clock = 0;
};
