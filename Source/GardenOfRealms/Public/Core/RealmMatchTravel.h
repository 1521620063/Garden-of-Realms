#pragma once

#include "Core/RealmTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RealmMatchTravel.generated.h"

// Host-only handoff across level travel. Never take a seat list from a client URL.
UCLASS()
class GARDENOFREALMS_API URealmMatchTravel : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static FName DefaultMap() { return TEXT("OPEN"); }
	static FRealmMatchConfig Skirmish(FName MapId, int32 Count, FName Civilization, int32 Spawn, int32 Seed);
	UFUNCTION(BlueprintCallable, Category = Match)
	bool LaunchSkirmish(FName MapId, int32 Count, FName Civilization, int32 Spawn);
	bool LaunchConfigured(const FRealmMatchConfig& Config);
	static FRealmMatchConfig Duel(bool bEmerald, int32 Spawn, int32 Seed);
	bool LaunchDuel(bool bEmerald, int32 Spawn);
	bool IsDuel() const { return bDuel; }
	void PrepareDuel(const FRealmMatchConfig& Config) { Prepare(Config); bDuel = true; }
	UFUNCTION(BlueprintCallable, Category = Match)
	bool LaunchBayPreview(int32 Count, bool bWorkshop = false);
	bool IsWorkshopPreview() const { return bWorkshopPreview; }
	void Prepare(const FRealmMatchConfig& Config) { Pending = Config; bWorkshopPreview = false; bDuel = false; }
	TOptional<FRealmMatchConfig> Consume(const FString& LevelName, bool bCatalogValid);

private:
	bool bDuel = false;
	bool bWorkshopPreview = false;
	TOptional<FRealmMatchConfig> Pending;
};
