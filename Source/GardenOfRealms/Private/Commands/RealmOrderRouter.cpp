#include "Commands/RealmOrderRouter.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmTypes.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmHarvestComponent.h"
#include "Units/RealmUnit.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"

void URealmOrderRouter::EndMatch()
{
	Engaged.Reset();
	Queues.Reset();
	Approaches.Reset();
	LastSequence.Reset();
}

void URealmOrderRouter::Start(uint8 SeatCount, double MapHalfExtent)
{
	EndMatch();
	if (SeatCount >= 2 && SeatCount <= MaxRealmSeats && FMath::IsFinite(MapHalfExtent) && MapHalfExtent > 0.)
	{
		TArray<FString> Errors;
		Catalog = URealmCatalogAsset::LoadValidated(Errors);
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
	if (Order.JobId && Order.Kind != K::CancelProduction)
	{
		return R::InvalidKind;
	}
	if (Order.Kind >= K::Build && Order.Kind <= K::ToggleRepair)
	{
		const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
		const auto* Site = Order.UnitIds.Num() == 1 ? Cast<ARealmBuilding>(Registry->Find(Order.UnitIds[0])) : nullptr;
		if (!Site || Site->GetOwnerSeat() != SeatId || !Site->IsVisibleTo(SeatId))
		{
			return R::InvalidSource;
		}
		if (Order.bAppend || Order.TargetEntityId || Order.bRepair || Order.RoadLayer != 0)
		{
			return R::InvalidKind;
		}
		if (Order.Kind == K::ToggleRepair)
		{
			return GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.ToggleRepair(SeatId, Site->GetEntityId())
				? R::Accepted : R::InvalidTarget;
		}
		if (Order.Kind == K::Build || Order.Kind == K::CancelConstruction)
		{
			if (!Site->GetDefinitionId().ToString().EndsWith(TEXT("_B01")))
			{
				return R::InvalidSource;
			}
			auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
			if (Order.Kind == K::CancelConstruction)
			{
				return Rules.Cancel(SeatId) ? R::Accepted : R::InvalidTarget;
			}
			if (Order.Destination.ContainsNaN() || !FMath::IsNearlyZero(Order.Destination.Z, .01)
				|| FMath::Abs(Order.Destination.X) > HalfMap || FMath::Abs(Order.Destination.Y) > HalfMap)
			{
				return R::InvalidDestination;
			}
			const auto Result = Rules.Begin(SeatId, Order.DefinitionId, FRealmPlacement::Snap(Order.Destination));
			if (Result == ERealmPlacementResult::ProtectedRoad)
			{
				return R::ProtectedRoad;
			}
			if (Result == ERealmPlacementResult::ProtectedExit)
			{
				return R::ProtectedExit;
			}
			return Result == ERealmPlacementResult::Allowed ? R::Accepted : R::InvalidDestination;
		}
		if (!Production.IsValid())
		{
			return R::Inactive;
		}
		if (Order.Kind == K::CancelProduction)
		{
			const auto& Jobs = Production->GetJobs(Site->GetEntityId());
			return !Jobs.IsEmpty() && Jobs[0].Seat == SeatId && Jobs[0].Id == Order.JobId && Production->Cancel(Order.JobId)
				? R::Accepted : R::InvalidTarget;
		}
		if (Order.Kind == K::Produce)
		{
			return Production->Queue(SeatId, Site->GetEntityId(), Order.DefinitionId) ? R::Accepted : R::InvalidTarget;
		}
		return Production->SetPaused(SeatId, Site->GetEntityId(), Order.Kind == K::PauseProduction)
			? R::Accepted : R::InvalidTarget;
	}
	if (Order.Kind == K::Ability)
	{
		const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
		const auto* Source = Order.UnitIds.Num() == 1 ? Registry->Find(Order.UnitIds[0]) : nullptr;
		if (!Source || Source->GetOwnerSeat() != SeatId || !Source->IsVisibleTo(SeatId))
		{
			return R::InvalidSource;
		}
		if (Order.Destination.ContainsNaN() || FMath::Abs(Order.Destination.X) > HalfMap
			|| FMath::Abs(Order.Destination.Y) > HalfMap || Order.RoadLayer > 1)
		{
			return R::InvalidDestination;
		}
		return Civilization.IsValid() ? Civilization->ApplyOrder(Order) : R::Inactive;
	}
	if (Order.Kind > K::Interact || !Order.DefinitionId.IsNone() || Order.bRepair)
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
		if (!Source || Source->GetOwnerSeat() != SeatId || (!Source->IsVisibleTo(SeatId) && Order.Kind != K::Stop)
			|| (Order.Kind == K::Rally ? !Source->IsA<ARealmBuilding>() : !Source->IsA<ARealmUnit>()))
		{
			return R::InvalidSource;
		}
		Sources.AddUnique(Id);
	}
	if (Order.Kind == K::Move || Order.Kind == K::AttackMove)
	{
		// A deployed gun keeps its fire order while the rest of the formation moves.
		Sources.RemoveAll([Registry](uint32 Id)
		{
			const auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			return Unit && Unit->SiegeLocked();
		});
		if (Sources.IsEmpty())
		{
			return R::InvalidSource;
		}
	}
	Sources.Sort();
	FRealmOrder Validated = Order;
	if (Order.Kind == K::Attack || Order.Kind == K::Interact)
	{
		const ARealmEntity* Target = Registry->Find(Order.TargetEntityId);
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		if (!Target || !(Fog->Active() ? Fog->CanObserve(SeatId, Order.TargetEntityId) : Target->IsVisibleTo(SeatId)))
		{
			return R::InvalidTarget;
		}
		const bool bOwned = Target->GetOwnerSeat() == SeatId;
		const auto* Deposit = Cast<ARealmDeposit>(Target);
		if (Order.Kind == K::Interact)
		{
			const bool bStation = bOwned && Target->IsA<ARealmBuilding>()
				&& Target->GetDefinitionId().ToString().EndsWith(TEXT("_B02"));
			if (Deposit ? Deposit->Remaining <= 0 : !bStation)
			{
				return R::InvalidTarget;
			}
			for (uint32 Id : Sources)
			{
				if (!URealmHarvestComponent::CanHarvest(Registry->Find(Id)->GetDefinitionId()))
				{
					return R::InvalidSource;
				}
			}
		}
		else if (bOwned || Deposit)
		{
			return R::InvalidTarget;
		}
		else
		{
			if (!Catalog)
			{
				return R::Inactive;
			}
			// Validate every source and the visible target before filtering. Mixed
			// groups leave support units and incompatible weapons on their old task.
			const auto& Data = Catalog->GetCatalog();
			const auto* Victim = Data.FindUnit(Target->GetDefinitionId());
			const FName Category = Victim && Victim->Movement == TEXT("空") ? TEXT("空") : TEXT("地");
			const bool bGroup = Sources.Num() > 1;
			Sources.RemoveAll([&](uint32 Id)
			{
				const auto* Unit = Data.FindUnit(Registry->Find(Id)->GetDefinitionId());
				return !Unit || !Unit->HasWeapon() || (bGroup && Unit->Targets != TEXT("地空") && Unit->Targets != Category);
			});
			if (Sources.IsEmpty())
			{
				return R::InvalidSource;
			}
		}
		Validated.Destination = Fog->Active() ? Fog->Contacts(SeatId).FindChecked(Order.TargetEntityId).Position : Target->GetActorLocation();
	}
	else if (Order.TargetEntityId != 0)
	{
		return R::InvalidTarget;
	}
	if (Civilization.IsValid() && Sources.ContainsByPredicate([&](uint32 Id)
	{
		return (Order.Kind != K::Stop && Civilization->Cultivation.Retreating(Id)) || Civilization->Workshops.Busy(Id);
	}))
	{
		return R::InvalidSource;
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
		if (Order.Kind == K::Stop || (!Order.bAppend && (Order.Kind == K::Move || Order.Kind == K::AttackMove)))
		{
			CastChecked<ARealmUnit>(Registry->Find(Id))->CancelLock();
		}
		if (Order.Kind == K::Stop)
		{
			if (Civilization.IsValid())
			{
				Civilization->Cultivation.InterruptRetreat(Id);
			}
			Retire(Id);
			continue;
		}
		auto& Queue = Queues.FindOrAdd(Id);
		if (!Order.bAppend)
		{
			Queue.Reset();
			Engaged.Remove(Id);
			Approaches.Remove(Id);
		}
		if (Order.Kind == K::Move || Order.Kind == K::AttackMove)
		{
			Validated.Destination = Navigation->FormationSlot(Id, Order.Destination, Order.RoadLayer, Index, Sources.Num(), HalfMap);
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

void URealmOrderRouter::SetApproach(uint32 Id, FVector Location)
{
	const auto& Queue = GetQueue(Id);
	if (!Queue.IsEmpty() && Queue[0].Kind == ERealmOrderKind::Interact && !Location.ContainsNaN()
		&& FMath::Abs(Location.X) <= HalfMap && FMath::Abs(Location.Y) <= HalfMap)
	{
		Approaches.Add(Id, Location);
	}
}

void URealmOrderRouter::TrackAttack(uint32 Id, TOptional<FVector> Contact, bool bInRange)
{
	auto* Queue = Queues.Find(Id);
	if (!Queue || Queue->IsEmpty() || (*Queue)[0].Kind != ERealmOrderKind::Attack)
	{
		return;
	}
	auto& Order = (*Queue)[0];
	if (!Contact)
	{
		// Discard the target handle. Finish the trip to the last observed position only.
		Order.Kind = ERealmOrderKind::Move;
		Order.TargetEntityId = 0;
		Approaches.Remove(Id);
	}
	else
	{
		Order.Destination = *Contact;
		if (bInRange)
		{
			Approaches.Remove(Id);
		}
		else
		{
			Approaches.Add(Id, *Contact);
		}
	}
}

void URealmOrderRouter::SetEngaged(uint32 Id, bool bEngaged)
{
	if (bEngaged)
	{
		Engaged.Add(Id);
	}
	else
	{
		Engaged.Remove(Id);
	}
}

void URealmOrderRouter::Complete(uint32 Id)
{
	Engaged.Remove(Id);
	Approaches.Remove(Id);
	if (auto* Queue = Queues.Find(Id))
	{
		Queue->RemoveAt(0);
		if (Queue->IsEmpty())
		{
			Queues.Remove(Id);
		}
	}
}

void URealmOrderRouter::FollowRally(uint32 Building, uint32 Unit)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Source = Registry->Find(Building);
	const auto* Recruit = Registry->Find(Unit);
	if (!Source || !Recruit || Source->GetOwnerSeat() != Recruit->GetOwnerSeat() || Queues.Contains(Unit))
	{
		return;
	}
	TArray<FRealmOrder> Route;
	for (const auto& Order : GetQueue(Building))
	{
		if (Order.Kind == ERealmOrderKind::Rally)
		{
			FRealmOrder Move = Order;
			Move.Kind = ERealmOrderKind::Move;
			Move.UnitIds = {Unit};
			Route.Add(MoveTemp(Move));
		}
	}
	if (!Route.IsEmpty())
	{
		Queues.Add(Unit, MoveTemp(Route));
	}
}

void URealmOrderRouter::ReturnToTower(const FRealmOrder& Ability, const ARealmEntity& Tower)
{
	const uint32 Priest = Ability.UnitIds[0];
	const auto* Source = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Priest);
	const FVector Offset = Source->GetActorLocation() - Tower.GetActorLocation();
	Retire(Priest);
	// Leave the production exit clear. In an OPEN base, return along the side
	// facing away from the core so the delivery lane rotates with the tower.
	const auto* Graph = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	const bool bReverse = FRealmPlacement::FacesNegativeY(Tower.GetDefinitionId(), Tower.GetActorLocation(), Graph);
	double DockX = -450.;
	if (Graph && Graph->IsOpenField())
	{
		for (const FVector& Start : Graph->PublicStarts())
		{
			const FVector FromCore = Tower.GetActorLocation() - Start;
			if (FromCore.SizeSquared2D() <= FMath::Square(3600.))
			{
				DockX = (FromCore.X > 0. || (FromCore.X == 0. && bReverse)) ? 450. : -450.;
				break;
			}
		}
	}
	if (Offset.SizeSquared2D() > FMath::Square(450.) || (bReverse ? -Offset.Y : Offset.Y) > 300.)
	{
		FRealmOrder Move;
		Move.UnitIds = {Priest};
		Move.Sequence = Ability.Sequence;
		Move.Destination = Tower.GetActorLocation() + FVector(DockX, 0., 0.);
		Queues.FindOrAdd(Priest).Add(Move);
	}
}
