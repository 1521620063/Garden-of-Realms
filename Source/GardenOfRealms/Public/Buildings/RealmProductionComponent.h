#pragma once

#include "Components/ActorComponent.h"
#include "Technology/RealmResearch.h"
#include "RealmProductionComponent.generated.h"

class URealmCatalogAsset;
class URealmHarvestComponent;

class ARealmUnit;
class ARealmBuilding;

struct FRealmProductionJob
{
	uint32 Id = 0;
	uint8 Seat = 0;
	FName Definition;
	int32 Cost = 0;
	int32 Duration = 0;
	int32 Steps = 0;
	int32 Fraction = 0;
	int32 Paid = 0;
	int32 Population = 0;
	bool bReserved = false;
	bool bNeedsFunds = false;
	bool bPaused = false;
};

UCLASS()
class GARDENOFREALMS_API URealmProductionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<class URealmCivilizationComponent> Civilization;
	void Configure(const URealmCatalogAsset* Data, URealmHarvestComponent* Seats);
	uint32 Queue(uint8 Seat, uint32 Facility, FName Definition);
	bool Cancel(uint32 JobId);
	bool SetPaused(uint8 Seat, uint32 Facility, bool bPause);
	void LoseFacility(uint32 Id) { Lines.Remove(Id); }
	void EndMatch() { Lines.Reset(); bClosed = true; }
	void AdvanceOneStep();
	int32 Capacity(uint8 Seat) const;
	int32 Population(uint8 Seat) const;
	int32 Reserved(uint8 Seat) const;
	bool HasTechnology(uint8 Seat, FName Id) const;
	int32 Age(uint8 Seat) const;
	int32 Studies(uint8 Seat) const;
	const TArray<FRealmProductionJob>& GetJobs(uint32 Facility) const;
	DECLARE_MULTICAST_DELEGATE_OneParam(FProduced, ARealmUnit*);
	FProduced OnProduced;

private:
	UPROPERTY()
	TObjectPtr<const URealmCatalogAsset> Catalog;
	UPROPERTY()
	TObjectPtr<URealmHarvestComponent> Harvest;
	TMap<uint8, FRealmResearch> Research;
	TMap<uint32, TArray<FRealmProductionJob>> Lines;
	bool bClosed = false;
	uint32 NextId = 1;
	bool HasFacility(uint8 Seat, FName Definition) const;
	ARealmUnit* Deploy(ARealmBuilding* Facility, const FRealmProductionJob& Job);
	void AdvanceLine(uint32 FacilityId);
};
