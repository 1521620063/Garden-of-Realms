#pragma once

#include "Commands/RealmOrder.h"
#include "Network/RealmSeatView.h"

struct FRealmScoutPlanner
{
	TOptional<FRealmOrder> Choose(const FRealmSeatView& View, int64 Step);

private:
	uint32 ScoutId = 0;
	int32 Waypoint = 0;
	int64 LastAdvance = 0;
	FVector LastPosition = FVector::ZeroVector;
};
