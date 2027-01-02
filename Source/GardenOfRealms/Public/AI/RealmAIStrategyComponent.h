#pragma once

#include "Components/ActorComponent.h"
#include "Core/RealmTypes.h"
#include "AI/RealmDifficulties.h"
#include "AI/RealmScoutPlanner.h"
#include "AI/RealmTacticsPlanner.h"
#include "RealmAIStrategyComponent.generated.h"

UCLASS()
class GARDENOFREALMS_API URealmAIStrategyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void Configure(const FRealmSeat& Seat, FVector NearMine, URealmHarvestComponent* Harvest, URealmProductionComponent* Production,
		int32 MatchSeed = 0);
	void Think(const FRealmSeatView& View, int64 Step);
	bool CaptureStrategy(TArray<uint8>& Out) const;
	bool RestoreStrategy(const TArray<uint8>& Bytes);
	uint8 GetSeatId() const { return SeatId; }
	uint32 OrdersIssued() const { return Sequence; }
	uint32 RejectedOrders() const { return Rejected; }

private:
	FRealmAIProfile Profile;
	FRealmScoutPlanner Scouting;
	FRealmTacticsPlanner Tactics;
	TWeakObjectPtr<URealmHarvestComponent> Economy;
	TWeakObjectPtr<URealmProductionComponent> Lines;
	uint8 SeatId = MAX_uint8;
	uint8 SearchableStarts = 0;
	bool bUseWestExit = false;
	FVector LocalMine = FVector::ZeroVector;
	uint32 Sequence = 0;
	uint32 Rejected = 0;
	bool TransferStrategy(FArchive& Ar, FRealmScoutPlanner& Scout, FRealmTacticsPlanner& Army,
		uint32& Issued, uint32& Failed) const;
	void Update(int64 Step);
	bool Submit(struct FRealmOrder Order);
};
