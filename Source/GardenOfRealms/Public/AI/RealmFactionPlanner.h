#pragma once

#include "Commands/RealmOrder.h"

struct FRealmSeatView;
struct FRealmCatalog;

struct GARDENOFREALMS_API FRealmFactionPlanner
{
	static TOptional<FRealmOrder> ChooseAbility(const FRealmSeatView& View, const FRealmCatalog& Catalog, bool bOpenField = false);
};
