#pragma once

#include "CoreMinimal.h"
#include "RealmCatalog.generated.h"

#if WITH_EDITOR
struct FRealmCatalogSource
{
	FString Units;
	FString Buildings;
	FString Technologies;
	FString Abilities;

	bool Load(const FString& Directory, TArray<FString>& OutErrors);
};
#endif

USTRUCT()
struct FRealmDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	int32 SourceLine = 0;

	UPROPERTY()
	FName Id;

	UPROPERTY()
	FName CivilizationId;

	UPROPERTY()
	FString NameZh;
};

USTRUCT()
struct FRealmPurchaseDefinition : public FRealmDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Tier = 0;

	UPROPERTY()
	int32 Cost = 0;

	UPROPERTY()
	int32 Seconds = 0;

	UPROPERTY()
	FName IconKey;
};

USTRUCT()
struct FRealmEntityDefinition : public FRealmPurchaseDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	FString Role;

	UPROPERTY()
	int32 Health = 0;

	UPROPERTY()
	int32 Limit = 0;

	UPROPERTY()
	FName AbilityId;

	UPROPERTY()
	FName MeshKey;
};

USTRUCT()
struct FRealmUnitDefinition : public FRealmEntityDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	FName ProducerId;

	UPROPERTY()
	FName ExtraBuildingId;

	UPROPERTY()
	int32 Population = 0;

	UPROPERTY()
	FName Armor;

	UPROPERTY()
	FName Movement;

	UPROPERTY()
	float SpeedCmPerSec = 0.f;

	UPROPERTY()
	float SightCm = 0.f;

	UPROPERTY()
	FName Weapon;

	UPROPERTY()
	int32 Damage = 0;

	UPROPERTY()
	float IntervalS = 0.f;

	UPROPERTY()
	float RangeCm = 0.f;

	UPROPERTY()
	FName Targets;

	UPROPERTY()
	FString Counter;

	bool HasWeapon() const { return Damage > 0 && IntervalS > 0.f && Targets != TEXT("无"); }
};

USTRUCT()
struct FRealmBuildingDefinition : public FRealmEntityDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FName> Prerequisites;

	UPROPERTY()
	FIntPoint Grid = FIntPoint::ZeroValue;

	UPROPERTY()
	FString FunctionZh;
};

USTRUCT()
struct FRealmTechnologyDefinition : public FRealmPurchaseDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	FName Branch;

	UPROPERTY()
	FName LabId;

	UPROPERTY()
	FName PriorId;

	UPROPERTY()
	FName EffectId;

	UPROPERTY()
	FString EffectZh;
};

USTRUCT()
struct FRealmAbilityDefinition : public FRealmDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	FName OwnerId;

	UPROPERTY()
	FName Kind;

	UPROPERTY()
	float CooldownS = 0.f;

	UPROPERTY()
	float TelegraphS = 0.f;

	UPROPERTY()
	FName EffectId;

	UPROPERTY()
	FString EffectZh;
};

USTRUCT()
struct GARDENOFREALMS_API FRealmCatalog
{
	GENERATED_BODY()

public:
	const TMap<FName, FRealmUnitDefinition>& GetUnits() const { return Units; }
	const TMap<FName, FRealmBuildingDefinition>& GetBuildings() const { return Buildings; }
	const TMap<FName, FRealmTechnologyDefinition>& GetTechnologies() const { return Technologies; }
	const TMap<FName, FRealmAbilityDefinition>& GetAbilities() const { return Abilities; }
	const FRealmUnitDefinition* FindUnit(FName Id) const { return Units.Find(Id); }
	const FRealmBuildingDefinition* FindBuilding(FName Id) const { return Buildings.Find(Id); }

	bool Validate(TArray<FString>& OutErrors) const;
#if WITH_EDITOR
	bool TryImport(const FRealmCatalogSource& Source, TArray<FString>& OutErrors);
#endif

private:
	UPROPERTY()
	TMap<FName, FRealmUnitDefinition> Units;

	UPROPERTY()
	TMap<FName, FRealmBuildingDefinition> Buildings;

	UPROPERTY()
	TMap<FName, FRealmTechnologyDefinition> Technologies;

	UPROPERTY()
	TMap<FName, FRealmAbilityDefinition> Abilities;
};
