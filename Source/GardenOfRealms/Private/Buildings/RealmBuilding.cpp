#include "Buildings/RealmBuilding.h"

#include "Core/RealmTypes.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"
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

void ARealmBuilding::RecordExit(bool bAir)
{
	// Late scouts must not learn about a deployment that took place in fog.
	bLastExitAir = bAir;
	ExitWitnesses = 0;
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		if (IsVisibleTo(Seat))
		{
			ExitWitnesses |= 1u << Seat;
		}
	}
	ExitUntil = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep() + ExitDuration;
}

uint8 ARealmBuilding::GetExitSteps(uint8 Seat) const
{
	if (Seat >= MaxRealmSeats || !(ExitWitnesses & (1u << Seat)) || !IsVisibleTo(Seat))
	{
		return 0;
	}
	const int64 Remaining = ExitUntil - GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	return Remaining > 0 && Remaining <= ExitDuration ? uint8(Remaining) : 0;
}

void ARealmBuilding::Repair(int32 Amount)
{
	if (HasAuthority() && Amount > 0 && NeedsRepair() && !RepairLocked())
	{
		Health += FMath::Min(MaxHealth - Health, Amount);
	}
}
