#pragma once

#include "GameFramework/GameModeBase.h"
#include "RealmGameMode.generated.h"

class URealmCatalogAsset;

UCLASS()
class GARDENOFREALMS_API ARealmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<const URealmCatalogAsset> Catalog;

	bool bEntry = false;
};
