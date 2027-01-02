#pragma once

#include "Commands/RealmOrder.h"
#include "Network/RealmSeatView.h"

struct GARDENOFREALMS_API FRealmTacticsPlanner
{
	TArray<FRealmOrder> Choose(const FRealmSeatView& View, int64 Step, int32 Fronts = 1,
		int32 RoadSteps = 0, const struct FRealmCatalog* Catalog = nullptr, TConstArrayView<FVector> Approaches = {},
		const struct FRealmRoadGraph* Bay = nullptr) const;

private:
	friend class URealmAIStrategyComponent;
	uint32 InheritedThrough = 0;
	uint8 ClearedStarts = 0;
	struct FAdvance
	{
		int64 Since = 0;
		FVector Position = FVector::ZeroVector;
		bool bDetour = false;
	};
	mutable TMap<uint32, FAdvance> Marches;
};
