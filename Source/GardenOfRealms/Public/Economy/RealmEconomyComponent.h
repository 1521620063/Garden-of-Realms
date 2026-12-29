#pragma once

#include "Components/ActorComponent.h"
#include "RealmEconomyComponent.generated.h"

// One authoritative ledger per seat. It survives player controller replacement.
UCLASS()
class GARDENOFREALMS_API URealmEconomyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	bool Deliver(uint32 TripId, int32 Amount);
	bool Spend(int32 Amount);
	void Refund(int32 Amount);
	void AdvanceOneStep(bool bCoreAlive, const struct FRealmResearch* Research = nullptr);
	UFUNCTION(BlueprintPure, Category = Economy)
	int32 GetBalance() const { return Balance; }
	int64 GetIncome() const { return Income; }

private:
	friend struct FRealmProductionSnapshot;
	friend class URealmHarvestComponent;
	bool DeliverCargo(uint32 TripId, int32 Amount, const FRealmResearch& Research);
	int32 Balance = 2000;
	int64 Income = 0;
	int32 IncomeSteps = 0;
	TSet<uint32> Delivered;
};
