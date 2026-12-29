#pragma once

#include "SaveGame/RealmSaveGame.h"

class ARealmGameState;
class URealmAIStrategyComponent;
class URealmCatalogAsset;
class URealmCivilizationComponent;
class URealmCombatComponent;
class URealmHarvestComponent;
class URealmProductionComponent;

// Non-owning bindings. Strategies follow seat order, omitting the local player.
struct FRealmMatchSnapshot
{
	const URealmCatalogAsset& Data;
	ARealmGameState& State;
	URealmHarvestComponent& Harvest;
	URealmProductionComponent& Production;
	URealmCivilizationComponent& Civ;
	URealmCombatComponent& Combat;
	TArray<URealmAIStrategyComponent*> Strategies;

	bool Capture(const FRealmMatchConfig& Config, FRealmOfflineSnapshot& Out) const;
	// Requires an empty destination. Discard that world on any failure.
	bool RestoreFresh(const FRealmOfflineSnapshot& Save);
	static bool Validate(const URealmCatalogAsset& Catalog, const FRealmOfflineSnapshot& Save);
};
