#pragma once

#include "Components/ActorComponent.h"
#include "RealmCombatComponent.generated.h"

class URealmCatalogAsset;
class URealmHarvestComponent;
class URealmProductionComponent;
class ARealmGameState;
class ARealmEntity;
class URealmEntityRegistry;

struct FRealmImpact
{
	uint8 Seat;
	uint32 Target;
	int32 Damage;
	int64 Due;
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
	void Configure(const URealmCatalogAsset* Data, URealmHarvestComponent* Seats, URealmProductionComponent* Lines, ARealmGameState* PublicState);
	// Only already confirmed damage from the authoritative simulation can be scheduled.
	bool ScheduleImpact(uint8 Seat, uint32 Target, int32 Damage, int64 Due);
	bool Surrender(uint8 Seat);
	void ResolveStep(int64 Step);
	const TArray<FRealmShot>& RecentShots() const { return Shots; }

private:
	UPROPERTY()
	TObjectPtr<const URealmCatalogAsset> Catalog;
	UPROPERTY()
	TObjectPtr<URealmHarvestComponent> Harvest;
	UPROPERTY()
	TObjectPtr<URealmProductionComponent> Production;
	UPROPERTY()
	TObjectPtr<ARealmGameState> State;

	TMap<uint32, int64> ReadyAt;
	TArray<FRealmImpact> Impacts;
	TArray<FRealmShot> Shots;
	TSet<uint8> Surrenders;
	void Arm(ARealmEntity* Entity);
	void Aim(ARealmEntity* Source, int64 Step, const TArray<ARealmEntity*>& Seen);
	void RemoveEntity(ARealmEntity* Entity);
};
