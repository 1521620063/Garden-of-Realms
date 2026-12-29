#pragma once

#include "Civilizations/RealmPowerGrid.h"
#include "Civilizations/RealmCultivation.h"
#include "Civilizations/RealmElementField.h"
#include "Civilizations/RealmMobileWorkshop.h"
#include "Civilizations/RealmSoulLedger.h"
#include "Civilizations/RealmFieldSupport.h"
#include "Combat/RealmAbilityResolver.h"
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
	void AddWoodland(FVector Center, FVector Direction);
	bool InWoodland(FVector Point, uint8 Layer) const;
	double MovementRate(const class ARealmEntity& Unit) const;
	void OnFire(uint32 Id);
	int32 RootSteps(uint32 Id) const;
	int32 RootCooldown(uint32 Id) const;
	int32 AbilityCooldown(const ARealmEntity& Source) const;
	bool HasAbilityOrder(FName Skill) const;
	void AdvanceRoots(const TSet<uint32>& Dead);
	bool CaptureWoodland(int64 Step, TArray<uint8>& Out) const;
	bool RestoreWoodland(int64 ExpectedStep, const TArray<uint8>& Bytes);
	TWeakObjectPtr<class URealmCombatComponent> Combat;
	FRealmAbilityResolver Abilities;
	FRealmFieldSupport Support;
	FRealmSoulLedger Souls;
	FRealmPowerGrid Power;
	FRealmCultivation Cultivation;
	FRealmElementField Elements;
	FRealmMobileWorkshop Workshops;

private:
	UPROPERTY()
	TObjectPtr<URealmFactionProfile> Federation;
	UPROPERTY()
	TObjectPtr<URealmFactionProfile> Emerald;
	UPROPERTY()
	TObjectPtr<URealmFactionProfile> Arcane;
	UPROPERTY()
	TObjectPtr<URealmFactionProfile> Taixu;
	UPROPERTY()
	TObjectPtr<URealmFactionProfile> EternalNight;
	struct FWoodland
	{
		FVector Center;
		FVector Direction;
	};
	struct FAmbush
	{
		FVector Previous;
		int32 Still = 0;
		int32 Cooldown = 0;
	};
	struct FRoot
	{
		int32 Remaining = 120;
		int32 Cooldown = 0;
	};
	TMap<uint32, FRoot> Roots;
	TArray<FWoodland> Woods;
	TMap<uint32, FAmbush> Hunters;
	TWeakObjectPtr<URealmHarvestComponent> Harvest;
	TWeakObjectPtr<URealmProductionComponent> Production;
	void WatchHunter(class ARealmUnit* Unit);
	void UpdateAmbushes();
	bool TransferWoodland(FArchive& Ar, int64 Step, TMap<uint32, FAmbush>& Ambushes, TMap<uint32, FRoot>& Timers) const;
	bool bConfigured = false;
};
