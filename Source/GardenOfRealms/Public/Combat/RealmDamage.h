#pragma once

#include "CoreMinimal.h"

struct FRealmHit
{
	int32 Base;
	FName Weapon;
	FName Armor;
	double Bonus = 1.;
	double Reduction = 0.;
	bool bFixed = false;
	int32 ExtraDamage = 0;
};

struct GARDENOFREALMS_API FRealmDamage
{
	static int32 Resolve(const FRealmHit& Hit);
};
