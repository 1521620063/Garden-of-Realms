#pragma once

#include "Commands/RealmOrder.h"
#include "Network/RealmSeatView.h"

struct GARDENOFREALMS_API FRealmTacticsPlanner
{
	TArray<FRealmOrder> Choose(const FRealmSeatView& View, int64 Step) const;

private:
	struct FAdvance
	{
		int64 Since = 0;
		FVector Position = FVector::ZeroVector;
		bool bViaSalt = false;
	};
	mutable TMap<uint32, FAdvance> Marches;
};
