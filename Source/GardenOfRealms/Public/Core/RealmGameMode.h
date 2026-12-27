#pragma once

#include "GameFramework/GameModeBase.h"
#include "Core/RealmTypes.h"
#include "RealmGameMode.generated.h"

class URealmCatalogAsset;

UCLASS()
class GARDENOFREALMS_API ARealmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<const URealmCatalogAsset> Catalog;

	bool bEntry = false;
	TOptional<FRealmMatchConfig> Match;
};
