#include "Units/RealmUnit.h"

ARealmUnit::ARealmUnit()
{
	PickHeight = 215.;
	PickRadius = 105.;
}

void ARealmUnit::SetMaxHealth(int32 Amount)
{
	if (HasAuthority() && Amount > 0 && !MaxHealth)
	{
		Health = MaxHealth = Amount;
	}
}

void ARealmUnit::ApplyDamagePoints(int32 Amount)
{
	if (HasAuthority() && Amount > 0)
	{
		Health = FMath::Max(0, Health - Amount);
	}
}
