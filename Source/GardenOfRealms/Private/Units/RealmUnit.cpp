#include "Units/RealmUnit.h"

#include "Navigation/RealmFormation.h"
#include "Navigation/RealmNavigationSubsystem.h"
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

void ARealmUnit::UpdateShieldWall(const TArray<ARealmUnit*>& Soldiers, const URealmNavigationSubsystem& Nav)
{
	bInShieldWall = false;
	int32 Neighbors = 0;
	const uint8 Layer = Nav.GetLayer(GetEntityId());
	for (const auto* Other : Soldiers)
	{
		if (Other != this && Other->GetHealth() > 0
			&& FVector::DistSquared2D(GetActorLocation(), Other->GetActorLocation()) <= FMath::Square(FRealmFormation::Pitch)
			&& Nav.GetLayer(Other->GetEntityId()) == Layer && ++Neighbors == 2)
		{
			bInShieldWall = true;
			break;
		}
	}
}

void ARealmUnit::StartBlackGuard(bool bUpgraded, int32 Cooldown)
{
	Shield = ShieldCapacity = bUpgraded ? 225 : 160;
	BlackGuardSteps = 140;
	BlackGuardCooldown = Cooldown;
}

void ARealmUnit::AdvanceBlackGuard()
{
	if (BlackGuardCooldown > 0)
	{
		--BlackGuardCooldown;
	}
	// The last protected step still absorbs incoming hits.
	if (BlackGuardSteps > 0 && (--BlackGuardSteps == 0 || Shield == 0))
	{
		BlackGuardSteps = Shield = ShieldCapacity = 0;
	}
}

void ARealmUnit::TriggerRunes(bool bUpgraded)
{
	bRunesArmed = false;
	// The triggering hit is unmodified. Include the rest of this volley and the full duration after it.
	RuneRemaining = (bUpgraded ? 140 : 100) + 1;
}

void ARealmUnit::StartBeastSkill(int32 Cooldown, bool bRush)
{
	BeastRemaining = Cooldown;
	if (bRush)
	{
		RushRemaining = 120;
		bRushArmed = true;
	}
}

void ARealmUnit::StartMobileSkill(uint8 Duration, int32 Cooldown, int32 ShieldPoints)
{
	MobileRemaining = Duration;
	MobileReadyIn = Cooldown;
	if (ShieldPoints)
	{
		Shield = ShieldCapacity = ShieldPoints;
	}
}

void ARealmUnit::FinishEffectStep()
{
	if (MobileReadyIn)
	{
		--MobileReadyIn;
	}
	if (MobileRemaining)
	{
		--MobileRemaining;
		if (ShieldCapacity && (!Shield || !MobileRemaining))
		{
			Shield = ShieldCapacity = MobileRemaining = 0;
		}
	}
	if (StunRemaining)
	{
		--StunRemaining;
	}
	if (RushRemaining)
	{
		--RushRemaining;
	}
	if (BeastRemaining)
	{
		--BeastRemaining;
	}
	if (ShatterRemaining)
	{
		--ShatterRemaining;
	}
	if (ArmorBreakRemaining)
	{
		--ArmorBreakRemaining;
	}
	if (RuneRemaining)
	{
		--RuneRemaining;
	}
	if (BindRemaining)
	{
		--BindRemaining;
	}
}

void ARealmUnit::SlowFlight(bool bThunder)
{
	if (bThunder)
	{
		ThunderSteps = 80;
	}
	else
	{
		WingLockSteps = 100;
	}
}

void ARealmUnit::ToggleSiege()
{
	bSiegeLocked = !bSiegeLocked;
	DeployRemaining = bSiegeLocked ? 60 : 0;
}

void ARealmUnit::AdvanceDefenses()
{
	if (!HasAuthority() || Health <= 0)
	{
		return;
	}
	if (DeployRemaining)
	{
		--DeployRemaining;
	}
	if (CombatSkillReadyIn)
	{
		--CombatSkillReadyIn;
	}
	if (GetDefinitionId() == TEXT("FED_U06"))
	{
		const FVector Position = GetActorLocation();
		if (!bTrackingCharge || !Position.Equals(LastChargePosition, .01))
		{
			StationarySteps = 0;
			bTrackingCharge = true;
		}
		else if (StationarySteps < 60)
		{
			++StationarySteps;
		}
		LastChargePosition = Position;
	}
	if (ThunderSteps)
	{
		--ThunderSteps;
	}
	if (WingLockSteps)
	{
		--WingLockSteps;
	}
	if (CloudRemaining)
	{
		--CloudRemaining;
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
	if (HasAuthority() && ShieldCapacity > 0 && !BlackGuardSteps && !MobileRemaining && GetDefinitionId() != TEXT("EMR_U09"))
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
