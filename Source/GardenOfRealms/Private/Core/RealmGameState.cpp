#include "Core/RealmGameState.h"

void ARealmGameState::FinalizeStep(int64 StepNumber, const TSet<uint8>& Lost)
{
	CurrentStep = StepNumber;
	for (uint8 Seat : Lost)
	{
		if (Alive.Remove(Seat))
		{
			OutAt.Add(Seat, StepNumber);
		}
	}
	bFinished = Alive.Num() <= 1;
}

int32 ARealmGameState::Winner() const
{
	if (bFinished && Alive.Num() == 1)
	{
		return *Alive.CreateConstIterator();
	}
	return INDEX_NONE;
}
