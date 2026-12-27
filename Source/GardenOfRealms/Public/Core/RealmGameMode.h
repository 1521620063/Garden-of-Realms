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
	ARealmGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId,
		FString& ErrorMessage) override;
	virtual void StartPlay() override;
	void ResolveStep(int64 Step);
	bool IsDuel() const { return bDuel; }
	bool RestartDuel();
	const FRealmMatchConfig* GetMatchConfig() const { return Match ? &Match.GetValue() : nullptr; }
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void StartRealmMatch(const FRealmMatchConfig& Config);
	bool bDuel = false;
	UPROPERTY()
	TObjectPtr<class URealmHarvestComponent> Harvest;

	UPROPERTY()
	TObjectPtr<class URealmProductionComponent> Production;

	UPROPERTY()
	TObjectPtr<class URealmCombatComponent> Combat;
	UPROPERTY()
	TObjectPtr<class URealmCivilizationComponent> Civilization;

	UPROPERTY(Transient)
	TObjectPtr<const URealmCatalogAsset> Catalog;

	UPROPERTY()
	TObjectPtr<class URealmLayout> BayTwo;
	UPROPERTY()
	TObjectPtr<class URealmLayout> BayFive;
	UPROPERTY()
	TSubclassOf<class URealmBuildPreview> PreviewClass;
	UPROPERTY()
	TSubclassOf<class URealmProductionBar> ProductionClass;
	bool bEntry = false;
	bool bWorkshopPreview = false;
	TOptional<FRealmMatchConfig> Match;
};
