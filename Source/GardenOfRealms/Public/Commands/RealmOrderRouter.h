#pragma once

#include "Commands/RealmOrder.h"
#include "Subsystems/WorldSubsystem.h"
#include "RealmOrderRouter.generated.h"

UCLASS()
class GARDENOFREALMS_API URealmOrderRouter : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Start(uint8 SeatCount, double MapHalfExtent);
	TArray<uint32> ActiveIds() const;
	void Complete(uint32 Id);
	void FollowRally(uint32 Building, uint32 Unit);
	void Retire(uint32 Id) { Queues.Remove(Id); Approaches.Remove(Id); }
	void SetApproach(uint32 Id, FVector Location);
	void ClearApproach(uint32 Id) { Approaches.Remove(Id); }
	const FVector* GetApproach(uint32 Id) const { return Approaches.Find(Id); }
	ERealmOrderResult Submit(uint8 SeatId, const FRealmOrder& Order);
	const TArray<FRealmOrder>& GetQueue(uint32 Id) const;

private:
	TMap<uint32, TArray<FRealmOrder>> Queues;
	TMap<uint32, FVector> Approaches;
	TArray<uint32> LastSequence;
	double HalfMap = 0.;
};
