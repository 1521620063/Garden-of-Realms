#include "Units/RealmUnit.h"

#include "Technology/RealmResearch.h"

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

void ARealmUnit::ApplyResearch(const FRealmResearch& Research, int32 Rank)
{
	if (HasAuthority())
	{
		Research.ApplyHealth(GetDefinitionId(), BaseHealth, Rank, Health, MaxHealth);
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
