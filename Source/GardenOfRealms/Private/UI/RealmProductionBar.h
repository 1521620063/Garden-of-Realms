#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmProductionBar.generated.h"

class URealmCatalogAsset;
class URealmProductionComponent;
class ARealmBuilding;

UCLASS()
class URealmProductionBar : public UUserWidget
{
	GENERATED_BODY()

public:
	URealmProductionBar(const FObjectInitializer& Initializer);
	void Open(const URealmCatalogAsset* Data, URealmProductionComponent* Lines);
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	const struct FRealmObservedEntity* Observed(uint32 Id) const;
	UPROPERTY()
	TSubclassOf<class URealmAbilityBar> AbilityClass;
	UPROPERTY()
	TSubclassOf<class URealmTideWarning> TideClass;
	UPROPERTY()
	TObjectPtr<const URealmCatalogAsset> Catalog;
	UPROPERTY()
	TObjectPtr<URealmProductionComponent> Production;
	const ARealmBuilding* Selected() const;
	uint32 SelectedDeath = 0;
	TArray<struct FRealmSoulEntry> Records() const;
	FString Status() const;
	bool ShowChoice(FName Source, FName Id) const;
};
