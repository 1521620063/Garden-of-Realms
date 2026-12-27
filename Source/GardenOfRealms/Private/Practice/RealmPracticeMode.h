#pragma once

#include "GameFramework/GameModeBase.h"
#include "RealmPracticeMode.generated.h"

// A local input and navigation test range with no match state or seats.
UCLASS()
class ARealmPracticeMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARealmPracticeMode();
	virtual void StartPlay() override;

private:
	UPROPERTY()
	TObjectPtr<class URealmHarvestComponent> Harvest;

	UPROPERTY()
	TObjectPtr<class URealmProductionComponent> Production;

	UPROPERTY()
	TObjectPtr<class URealmCombatComponent> Combat;
	UPROPERTY()
	TObjectPtr<class URealmCivilizationComponent> Civilization;

	UPROPERTY()
	TSubclassOf<class URealmBuildPreview> PreviewClass;

	UPROPERTY()
	TSubclassOf<class URealmProductionBar> ProductionClass;

	void ReturnToMenu();
};
