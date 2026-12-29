#include "Economy/RealmEconomyComponent.h"

#include "Technology/RealmResearch.h"

bool URealmEconomyComponent::Deliver(uint32 TripId, int32 Amount)
{
	return DeliverCargo(TripId, Amount, FRealmResearch{});
}

bool URealmEconomyComponent::DeliverCargo(uint32 TripId, int32 Amount, const FRealmResearch& Research)
{
	const int32 Limit = Research.CargoLimit();
	if (TripId == 0 || Delivered.Contains(TripId) || Amount <= 0 || Amount > Limit)
	{
		return false;
	}
	const int32 Credit = Amount + (Amount == Limit && Research.HasCompleted(TEXT("ARC_T03")) ? 10 : 0);
	if (Balance > MAX_int32 - Credit)
	{
		return false;
	}
	Delivered.Add(TripId);
	Collected += Credit;
	Income += Credit;
	Balance += Credit;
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

void URealmEconomyComponent::AdvanceOneStep(bool bCoreAlive, const FRealmResearch* Research)
{
	if (bCoreAlive && ++IncomeSteps == 20)
	{
		IncomeSteps = 0;
		const int32 Rate = Research && Research->HasCompleted(TEXT("TAI_T03")) ? 3 : 2;
		const int32 Credit = FMath::Min(Rate, MAX_int32 - Balance);
		CoreIncome += Credit;
		Income += Credit;
		Balance += Credit;
	}
}

void URealmEconomyComponent::Refund(int32 Amount)
{
	if (Amount > 0)
	{
		const int32 Credit = FMath::Min(Amount, MAX_int32 - Balance);
		Refunded += Credit;
		Balance += Credit;
	}
}
