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
		Health = MaxHealth = BaseHealth = Amount;
	}
}

void ARealmUnit::SetCultivationRank(int32 Rank)
{
	if (HasAuthority() && MaxHealth > 0)
	{
		const int32 NewMax = FMath::RoundToInt(BaseHealth * (1. + .1 * FMath::Clamp(Rank, 0, 2)));
		Health = FMath::RoundToInt(double(Health) * NewMax / MaxHealth);
		MaxHealth = NewMax;
	}
}

void ARealmUnit::RestoreHealth(int32 Amount)
{
	if (HasAuthority() && Health > 0 && Amount > 0)
	{
		Health += FMath::Min(MaxHealth - Health, Amount);
	}
}

void ARealmUnit::ApplyDamagePoints(int32 Amount)
{
	if (HasAuthority() && Amount > 0)
	{
		Health = FMath::Max(0, Health - Amount);
	}
}
