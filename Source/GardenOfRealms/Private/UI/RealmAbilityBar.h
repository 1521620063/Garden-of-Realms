#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmAbilityBar.generated.h"

class URealmCatalogAsset;
class URealmProductionComponent;
struct FRealmAbilityDefinition;

struct FRealmAbilityCard
{
	FString Title;
	FString Detail;
	FString Action;
	FName Command;
	FName Direct;
	bool bWaiting = false;

	static FRealmAbilityCard Describe(const FRealmAbilityDefinition& Skill, const URealmProductionComponent& Lines,
		uint8 Seat, int32 Remaining, int32 Elements);
};

UCLASS()
class URealmAbilityBar : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open(const URealmCatalogAsset* Data, URealmProductionComponent* Lines);
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION(BlueprintPure, Category = Commands)
	FString AbilitySummary() const;

private:
	UPROPERTY()
	TObjectPtr<const URealmCatalogAsset> Catalog;
	UPROPERTY()
	TObjectPtr<URealmProductionComponent> Production;
	TMap<FName, FName> ByOwner;
	FRealmAbilityCard SelectionCard() const;
};
