#include "Commands/RealmOrderRouter.h"

#include "Buildings/RealmBuilding.h"
#include "Core/RealmTypes.h"
#include "Units/RealmUnit.h"
#include "Navigation/RealmFormation.h"
#include "Navigation/RealmNavigationSubsystem.h"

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

	const auto* Navigation = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	// Validate every member before mutating any queue. Each entry retains only its recipient.
	for (int32 Index = 0; Index < Sources.Num(); ++Index)
	{
		const uint32 Id = Sources[Index];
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
		if (Order.Kind == K::Move || Order.Kind == K::AttackMove)
		{
			const FVector Center = Navigation->FormationCenter(Id, Order.Destination, Sources.Num());
			Validated.Destination = FRealmFormation::Slot(Center, Index, Sources.Num(), HalfMap);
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

TArray<uint32> URealmOrderRouter::ActiveIds() const
{
	TArray<uint32> Ids;
	Queues.GenerateKeyArray(Ids);
	Ids.Sort();
	return Ids;
}

void URealmOrderRouter::Complete(uint32 Id)
{
	if (auto* Queue = Queues.Find(Id))
	{
		Queue->RemoveAt(0);
		if (Queue->IsEmpty())
		{
			Queues.Remove(Id);
		}
	}
}
