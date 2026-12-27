#pragma once

#include "Commands/RealmOrder.h"
#include "Network/RealmSeatView.h"

struct GARDENOFREALMS_API FRealmEconomyPlanner
{
	static TArray<FRealmOrder> Choose(const FRealmSeatView& View, FVector NearMine, int64 Step);
	static TArray<FIntPoint> Sites(FVector Home, FName Definition);
};
