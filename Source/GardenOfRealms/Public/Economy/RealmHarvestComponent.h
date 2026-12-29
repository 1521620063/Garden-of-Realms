#pragma once

#include "Components/ActorComponent.h"
#include "Core/RealmTypes.h"
#include "Core/RealmEntity.h"
#include "RealmHarvestComponent.generated.h"

class URealmEconomyComponent;

UCLASS()
class GARDENOFREALMS_API ARealmDeposit : public ARealmEntity
{
	GENERATED_BODY()

public:
	uint32 Open(int32 Amount);
	int32 Remaining = 0;
};

struct FRealmConvoy
{
	uint32 Core = 0;
	uint32 NextTrip = 1;
	FName Civilization;
	TArray<uint32> Stations;
	TArray<uint32> Workers;
};

struct FRealmHaul
{
	uint32 Sequence = 0;
	uint32 Trip = 0;
	uint32 Target = 0;
	uint32 LastMine = 0;
	FVector LastMinePosition = FVector::ZeroVector;
	int32 Amount = 0;
	bool bFullAtLoading = false;
	int32 Elapsed = 0;
};

UCLASS()
class GARDENOFREALMS_API URealmHarvestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	bool OpenSeat(const FRealmSeat& Seat, FVector Origin);
	UFUNCTION(BlueprintPure, Category = Economy)
	URealmEconomyComponent* GetEconomy(uint8 Seat) const;
	uint32 GetCore(uint8 Seat) const;
	uint32 GetStation(uint8 Seat) const;
	TArray<uint32> GetWorkers(uint8 Seat) const;
	uint32 AddDeposit(FVector Position, int32 Amount, uint8 KnownTo);
	void RegisterWorker(uint32 Id);
	void RegisterStation(uint32 Id);
	int32 Cargo(uint32 Worker) const;
	bool FullLoad(uint32 Worker) const;
	uint8 HaulProgress(uint32 Worker) const;
	int32 Stock(uint32 Mine) const;
	bool NeedsStation(uint8 Seat) const;
	void AdvanceOneStep();
	static bool CanHarvest(FName Definition);

private:
	friend struct FRealmEntitySnapshot;
	friend struct FRealmProductionSnapshot;
	UPROPERTY(Transient)
	TMap<uint8, TObjectPtr<URealmEconomyComponent>> Wallets;

	TMap<uint8, FRealmConvoy> Fleets;
	TMap<uint32, FRealmHaul> Jobs;
	TArray<uint32> Deposits;
	TMap<uint32, TArray<uint32>> Lines;

	void Release(uint32 Worker, FRealmHaul& Job);
	void AdvanceWorker(uint32 Worker, FRealmConvoy& Fleet);
	uint32 Nearest(uint32 Worker, const TArray<uint32>& Choices, bool bMine) const;
};
