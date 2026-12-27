#include "Commands/RealmSelection.h"

#include "Core/RealmEntity.h"

FRealmSelection::FRealmSelection(URealmEntityRegistry* InRegistry)
	: Registry(InRegistry)
{
}

TArray<uint32> FRealmSelection::Filter(const TArray<uint32>& Candidates) const
{
	TArray<uint32> Result;
	if (const auto* Entities = Registry.Get())
	{
		for (uint32 Id : Candidates)
		{
			const ARealmEntity* Entity = Entities->Find(Id);
			if (Entity && Entity->GetOwnerSeat() == Seat && Entity->IsVisibleTo(Seat))
			{
				Result.AddUnique(Id);
			}
		}
		Result.Sort();
	}
	return Result;
}

void FRealmSelection::Replace(uint8 SeatId, const TArray<uint32>& Candidates)
{
	if (Seat != SeatId)
	{
		Groups.Reset();
		Seat = SeatId;
	}
	Selection = Filter(Candidates);
}

TArray<uint32> FRealmSelection::GetLiveIds() const
{
	return Filter(Selection);
}

void FRealmSelection::Toggle(const TArray<uint32>& Candidates)
{
	Selection = GetLiveIds();
	for (uint32 Id : Filter(Candidates))
	{
		if (!Selection.RemoveSingleSwap(Id))
		{
			Selection.Add(Id);
		}
	}
	Selection.Sort();
}

void FRealmSelection::StoreGroup(uint8 Index)
{
	if (Index < 10)
	{
		Groups.Add(Index, GetLiveIds());
	}
}

void FRealmSelection::RecallGroup(uint8 Index)
{
	Selection = Filter(Groups.FindRef(Index));
}
