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
	UFUNCTION(BlueprintCallable, Category = Match)
	bool LaunchBayPreview(int32 Count);
	void Prepare(const FRealmMatchConfig& Config) { Pending = Config; }
	TOptional<FRealmMatchConfig> Consume(const FString& LevelName, bool bCatalogValid);

private:
	TOptional<FRealmMatchConfig> Pending;
};
