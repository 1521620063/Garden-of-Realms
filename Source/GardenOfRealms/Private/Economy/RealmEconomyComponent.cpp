#include "Economy/RealmEconomyComponent.h"

bool URealmEconomyComponent::Deliver(uint32 TripId, int32 Amount)
{
	if (TripId == 0 || Delivered.Contains(TripId) || Amount <= 0 || Amount > 100 || Balance > MAX_int32 - Amount)
	{
		return false;
	}
	Delivered.Add(TripId);
	Income += Amount;
	Balance += Amount;
	return true;
}

bool URealmEconomyComponent::Spend(int32 Amount)
{
	if (Amount < 0 || Amount > Balance)
	{
		return false;
	}
	Balance -= Amount;
	return true;
}

void URealmEconomyComponent::AdvanceOneStep(bool bCoreAlive)
{
	if (bCoreAlive && ++IncomeSteps == 20)
	{
		IncomeSteps = 0;
		Income += FMath::Min(2, MAX_int32 - Balance);
		Balance = FMath::Min(Balance, MAX_int32 - 2) + 2;
	}
}

void URealmEconomyComponent::Refund(int32 Amount)
{
	if (Amount > 0)
	{
		Balance = FMath::Min(MAX_int32 - Amount, Balance) + Amount;
	}
}
