#pragma once

#include "Commands/RealmOrder.h"
#include "Subsystems/WorldSubsystem.h"
#include "RealmOrderRouter.generated.h"

UCLASS()
class GARDENOFREALMS_API URealmOrderRouter : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<class URealmCivilizationComponent> Civilization;
	TWeakObjectPtr<class URealmProductionComponent> Production;
	void Start(uint8 SeatCount, double MapHalfExtent);
	TArray<uint32> ActiveIds() const;
	void Complete(uint32 Id);
	void FollowRally(uint32 Building, uint32 Unit);
	void Retire(uint32 Id) { Queues.Remove(Id); Approaches.Remove(Id); Engaged.Remove(Id); }
	void TrackAttack(uint32 Id, TOptional<FVector> Contact, bool bInRange);
	void SetEngaged(uint32 Id, bool bEngaged);
	bool IsEngaged(uint32 Id) const { return Engaged.Contains(Id); }
	void EndMatch();
	uint32 LastConsumed(uint8 Seat) const { return LastSequence.IsValidIndex(Seat) ? LastSequence[Seat] : 0; }
	void SetApproach(uint32 Id, FVector Location);
	void ClearApproach(uint32 Id) { Approaches.Remove(Id); }
	const FVector* GetApproach(uint32 Id) const { return Approaches.Find(Id); }
	ERealmOrderResult Submit(uint8 SeatId, const FRealmOrder& Order);
	const TArray<FRealmOrder>& GetQueue(uint32 Id) const;

private:
	friend struct FRealmMovementSnapshot;
	friend struct FRealmSoulLedger;
	friend struct FRealmFieldSupport;
	void ReturnToTower(const FRealmOrder& Ability, const class ARealmEntity& Tower);
	TMap<uint32, TArray<FRealmOrder>> Queues;
	TMap<uint32, FVector> Approaches;
	TArray<uint32> LastSequence;
	UPROPERTY(Transient)
	TObjectPtr<const class URealmCatalogAsset> Catalog;
	TSet<uint32> Engaged;
	double HalfMap = 0.;
};
