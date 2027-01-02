#pragma once

#include "Commands/RealmOrder.h"
#include "Network/RealmSeatView.h"

struct FRealmScoutPlanner
{
	TOptional<FRealmOrder> Choose(const FRealmSeatView& View, int64 Step, TConstArrayView<FVector> Approaches = {}, TOptional<FVector> FieldExpansion = {});

private:
	friend class URealmAIStrategyComponent;
	static constexpr int32 WaypointCount = 8;
	uint32 ScoutId = 0;
	int32 Waypoint = 0;
	int64 LastAdvance = 0;
	FVector LastPosition = FVector::ZeroVector;
};
