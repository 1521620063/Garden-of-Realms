#pragma once

#include "Commands/RealmOrder.h"
#include "Network/RealmSeatView.h"

struct GARDENOFREALMS_API FRealmEconomyPlanner
{
	static TArray<FRealmOrder> Choose(const FRealmSeatView& View, FVector NearMine, int64 Step,
		const struct FRealmAIProfile& Profile, const struct FRealmCatalog& Catalog, bool bWorkshopPaused = false,
		TOptional<FVector> Expansion = {}, TOptional<FVector> RichMine = {});
	static TArray<FIntPoint> Sites(FVector Home, FName Definition, int32 MineSide = 1,
		FIntPoint Grid = FIntPoint::ZeroValue);
};
