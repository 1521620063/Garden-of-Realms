#include "Buildings/RealmBuilding.h"

#include "Technology/RealmResearch.h"

ARealmBuilding::ARealmBuilding()
{
	PickHeight = 500.;
	PickRadius = 395.;
}

void ARealmBuilding::SetMaxHealth(int32 Amount)
{
	if (Amount > 0 && MaxHealth == 0)
	{
		BaseHealth = MaxHealth = Health = Amount;
	}
}

void ARealmBuilding::ApplyResearch(const FRealmResearch& Research)
{
	if (HasAuthority())
	{
		Research.ApplyHealth(GetDefinitionId(), BaseHealth, 0, Health, MaxHealth);
	}
}

void ARealmBuilding::ApplyDamagePoints(int32 Amount)
{
	if (HasAuthority() && Amount > 0 && Health > 0)
	{
		Health = FMath::Max(0, Health - Amount);
		LockSteps = 100;
	}
}

void ARealmBuilding::Repair(int32 Amount)
{
	if (HasAuthority() && Amount > 0 && NeedsRepair() && !RepairLocked())
	{
		Health += FMath::Min(MaxHealth - Health, Amount);
	}
}
