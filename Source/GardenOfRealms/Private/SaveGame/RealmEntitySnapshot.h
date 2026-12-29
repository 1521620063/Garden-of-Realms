#pragma once

#include "Core/RealmTypes.h"

class URealmCatalogAsset;
class URealmHarvestComponent;

struct FRealmEntitySnapshot
{
	static bool Capture(const URealmHarvestComponent& Harvest, const URealmCatalogAsset& Data,
		const FRealmMatchConfig& Config, TArray<uint8>& Out);
	// Restore into the new simulation world before configuring production or movement.
	static bool Restore(URealmHarvestComponent& Harvest, const URealmCatalogAsset& Data,
		const FRealmMatchConfig& Config, const TArray<uint8>& Bytes,
		struct FRealmMobileWorkshop* Workshops = nullptr);

private:
	static bool State(FArchive& Ar, class ARealmEntity& Entity, const URealmCatalogAsset& Data);
};
