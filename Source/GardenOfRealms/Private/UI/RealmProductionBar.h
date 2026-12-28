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
	void Open(const URealmCatalogAsset* Data, URealmProductionComponent* Lines);
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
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
