#pragma once

#include "Civilizations/RealmPowerGrid.h"
#include "Commands/RealmOrder.h"
#include "Components/ActorComponent.h"
#include "RealmCivilizationComponent.generated.h"

class URealmHarvestComponent;
class URealmProductionComponent;
class URealmFactionProfile;

UCLASS()
class GARDENOFREALMS_API URealmCivilizationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URealmCivilizationComponent();
	void Configure(URealmHarvestComponent* Economy, URealmProductionComponent* Lines);
	void AdvanceOneStep();
	ERealmOrderResult ApplyOrder(const FRealmOrder& Order);
	FRealmPowerGrid Power;

private:
	UPROPERTY()
	TObjectPtr<URealmFactionProfile> Federation;
	bool bConfigured = false;
};
