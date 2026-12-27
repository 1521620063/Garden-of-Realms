#include "Commands/RealmOrderRouter.h"

#include "Buildings/RealmBuilding.h"
#include "Core/RealmTypes.h"
#include "Units/RealmUnit.h"

void URealmOrderRouter::Start(uint8 SeatCount, double MapHalfExtent)
{
	Queues.Reset();
	LastSequence.Reset();
	if (SeatCount >= 2 && SeatCount <= MaxRealmSeats && FMath::IsFinite(MapHalfExtent) && MapHalfExtent > 0.)
	{
		LastSequence.Init(0, SeatCount);
		HalfMap = MapHalfExtent;
	}
}

ERealmOrderResult URealmOrderRouter::Submit(uint8 SeatId, const FRealmOrder& Order)
{
	using R = ERealmOrderResult;
	using K = ERealmOrderKind;
	if (GetWorld()->GetNetMode() == NM_Client || !LastSequence.IsValidIndex(SeatId))
	{
		return R::Inactive;
	}
	if (Order.Sequence <= LastSequence[SeatId])
	{
		return R::Replay;
	}
	// Consume a rejected sequence too. A retry must never become legal due to a visibility change.
	LastSequence[SeatId] = Order.Sequence;
	if (Order.Kind > K::Interact || !Order.DefinitionId.IsNone())
	{
		return R::InvalidKind;
	}
	if (Order.UnitIds.IsEmpty())
	{
		return R::InvalidSource;
	}
	const URealmEntityRegistry* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	TArray<uint32> Sources;
	for (uint32 Id : Order.UnitIds)
	{
		const ARealmEntity* Source = Registry->Find(Id);
		if (!Source || Source->GetOwnerSeat() != SeatId || !Source->IsVisibleTo(SeatId)
			|| (Order.Kind == K::Rally ? !Source->IsA<ARealmBuilding>() : !Source->IsA<ARealmUnit>()))
		{
			return R::InvalidSource;
		}
		Sources.AddUnique(Id);
	}
	Sources.Sort();
	FRealmOrder Validated = Order;
	if (Order.Kind == K::Attack || Order.Kind == K::Interact)
	{
		const ARealmEntity* Target = Registry->Find(Order.TargetEntityId);
		if (!Target || !Target->IsVisibleTo(SeatId))
		{
			return R::InvalidTarget;
		}
		const bool bOwned = Target->GetOwnerSeat() == SeatId;
		if (Order.Kind == K::Attack ? bOwned : (!bOwned || !Target->IsA<ARealmBuilding>()))
		{
			return R::InvalidTarget;
		}
		Validated.Destination = Target->GetActorLocation();
	}
	else if (Order.TargetEntityId != 0)
	{
		return R::InvalidTarget;
	}
	// Ground orders carry XY and a road layer. Elevation comes from the simulation.
	if (Order.TargetEntityId == 0 && !FMath::IsNearlyZero(Validated.Destination.Z, .01))
	{
		return R::InvalidDestination;
	}
	if (Validated.Destination.ContainsNaN() || FMath::Abs(Validated.Destination.X) > HalfMap
		|| FMath::Abs(Validated.Destination.Y) > HalfMap || Validated.RoadLayer > 1)
	{
		return R::InvalidDestination;
	}

	// Validate every member before mutating any queue. Each entry retains only its recipient.
	for (uint32 Id : Sources)
	{
		if (Order.Kind == K::Stop)
		{
			Queues.Remove(Id);
			continue;
		}
		auto& Queue = Queues.FindOrAdd(Id);
		if (!Order.bAppend)
		{
			Queue.Reset();
		}
		Validated.UnitIds = {Id};
		Queue.Add(Validated);
	}
	return R::Accepted;
}

const TArray<FRealmOrder>& URealmOrderRouter::GetQueue(uint32 Id) const
{
	static const TArray<FRealmOrder> Empty;
	const auto* Found = Queues.Find(Id);
	return Found && GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id) ? *Found : Empty;
}
