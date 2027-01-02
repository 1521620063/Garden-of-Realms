#pragma once

#include "CoreMinimal.h"

struct FRealmCatalog;
struct FRealmTechnologyDefinition;

struct GARDENOFREALMS_API FRealmResearch
{
	int32 Capacity() const;
	int32 CurrentAge() const { return Age; }
	int32 Studies() const { return Completed.Num(); }
	bool HasCompleted(FName Id) const { return Completed.Contains(Id); }
	int32 CargoLimit() const;
	double WeaponRange(FName Definition, double BaseCm, bool bInWoodland = false) const;
	static double ResolveWeaponRange(FName Definition, double BaseCm, bool bInWoodland, TFunctionRef<bool(FName)> HasTech);
	void ApplyHealth(FName Definition, int32 Base, int32 Rank, int32& Health, int32& MaxHealth) const;
	int32 LoadSteps(bool bBySpring) const;
	int32 UnloadSteps(FName Civilization) const;
	bool Eligible(const FRealmTechnologyDefinition& Tech) const;
	bool Complete(FName Id, const FRealmCatalog& Catalog);
	bool Restore(const FRealmCatalog& Catalog, FName Civilization, int32 SavedAge, const TArray<FName>& Technologies);

private:
	friend struct FRealmProductionSnapshot;
	int32 Age = 1;
	TSet<FName> Completed;
};
