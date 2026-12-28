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
		const FName Type = GetDefinitionId();
		Research.ApplyHealth(Type, BaseHealth, Rank, Health, MaxHealth);
		if (Health > 0 && !ShieldCapacity && Research.HasCompleted(TEXT("ARC_T07"))
			&& (Type == TEXT("ARC_U03") || Type == TEXT("ARC_U04") || Type == TEXT("ARC_U05")))
		{
			Shield = ShieldCapacity = 25;
		}
	}
}

void ARealmUnit::AdvanceDefenses()
{
	if (!HasAuthority() || Health <= 0)
	{
		return;
	}
	if (StarSlowSteps > 0)
	{
		--StarSlowSteps;
	}
	if (BarrierRecovery > 0 && --BarrierRecovery == 0)
	{
		Shield = ShieldCapacity;
	}
}

void ARealmUnit::SetWorkshopShield(bool bEnabled)
{
	if (HasAuthority() && GetDefinitionId() == TEXT("EMR_U09") && Health > 0 && bEnabled != (ShieldCapacity > 0))
	{
		Shield = ShieldCapacity = bEnabled ? 200 : 0;
	}
}

void ARealmUnit::RecordCombat()
{
	if (HasAuthority() && ShieldCapacity > 0 && GetDefinitionId() != TEXT("EMR_U09"))
	{
		BarrierRecovery = 200;
	}
}

void ARealmUnit::ApplyStarSlow()
{
	if (HasAuthority())
	{
		StarSlowSteps = 40;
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
		RecordCombat();
		const int32 Absorbed = FMath::Min(Shield, Amount);
		Shield -= Absorbed;
		Health = FMath::Max(0, Health - (Amount - Absorbed));
	}
}
