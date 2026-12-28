#include "Buildings/RealmBuilding.h"

ARealmBuilding::ARealmBuilding()
{
	PickHeight = 500.;
	PickRadius = 395.;
}

void ARealmBuilding::SetMaxHealth(int32 Amount)
{
	if (Amount > 0 && MaxHealth == 0)
	{
		MaxHealth = Health = Amount;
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
