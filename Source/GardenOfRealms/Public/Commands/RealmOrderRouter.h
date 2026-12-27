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
	void Retire(uint32 Id) { Queues.Remove(Id); }
	ERealmOrderResult Submit(uint8 SeatId, const FRealmOrder& Order);
	const TArray<FRealmOrder>& GetQueue(uint32 Id) const;

private:
	TMap<uint32, TArray<FRealmOrder>> Queues;
	TArray<uint32> LastSequence;
	double HalfMap = 0.;
};
