#include "Civilizations/RealmMobileWorkshop.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Economy/RealmHarvestComponent.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

void FRealmMobileWorkshop::Configure(URealmHarvestComponent* Economy, URealmProductionComponent* Lines)
{
	Harvest = Economy;
	Production = Lines;
	Registry = Economy->GetWorld()->GetSubsystem<URealmEntityRegistry>();
}

int32 FRealmMobileWorkshop::Duration(uint8 Seat) const
{
	return Production->HasTechnology(Seat, TEXT("EMR_T11")) ? 80 : 120;
}

bool FRealmMobileWorkshop::Paused(uint32 WorkshopId) const
{
	if (Resuming.Contains(WorkshopId))
	{
		return true;
	}
	for (const auto& Pair : Camps)
	{
		if (Pair.Value.Id == WorkshopId)
		{
			return true;
		}
	}
	return false;
}

bool FRealmMobileWorkshop::Busy(uint32 BeastId) const
{
	const auto* Camp = Find(BeastId);
	return Camp && Camp->Phase != ERealmCampPhase::Travelling;
}

bool FRealmMobileWorkshop::Pack(uint32 BeastId, uint32 WorkshopId)
{
	if (!Registry.IsValid() || !Production.IsValid() || !Harvest.IsValid() || Find(BeastId) || Paused(WorkshopId))
	{
		return false;
	}
	const auto* Beast = Cast<ARealmUnit>(Registry->Find(BeastId));
	auto* Shop = Cast<ARealmBuilding>(Registry->Find(WorkshopId));
	if (!Beast || !Shop || Beast->GetDefinitionId() != TEXT("EMR_U09") || Shop->GetDefinitionId() != TEXT("EMR_B03")
		|| Shop->GetOwnerSeat() != Beast->GetOwnerSeat() || !Registry->Find(Harvest->GetCore(Beast->GetOwnerSeat()))
		|| Beast->GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(BeastId) != 0
		|| FVector::DistSquared2D(Beast->GetActorLocation(), Shop->GetActorLocation()) > FMath::Square(ReachCm))
	{
		return false;
	}
	Beast->GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(BeastId);
	FRealmCamp& Camp = Camps.Add(BeastId);
	Camp.Workshop = Shop;
	Camp.Id = WorkshopId;
	Camp.Remaining = Duration(Beast->GetOwnerSeat());
	return true;
}

bool FRealmMobileWorkshop::CanDeploy(uint32 BeastId, FIntPoint Cell) const
{
	const auto* Beast = Registry.IsValid() ? Registry->Find(BeastId) : nullptr;
	if (!Beast || Beast->GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(BeastId) != 0
		|| FVector::DistSquared2D(Beast->GetActorLocation(), FRealmPlacement::FootprintCenter(Cell, {4,3})) > FMath::Square(ReachCm))
	{
		return false;
	}
	const auto& Rules = Beast->GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	return Rules.CheckSite(Beast->GetOwnerSeat(), TEXT("EMR_B03"), Cell, true) == ERealmPlacementResult::Allowed;
}

bool FRealmMobileWorkshop::Deploy(uint32 BeastId, FIntPoint Cell)
{
	auto* Camp = Camps.Find(BeastId);
	if (!Camp || Camp->Phase != ERealmCampPhase::Travelling || !Camp->Workshop.IsValid() || !CanDeploy(BeastId, Cell))
	{
		return false;
	}
	Registry->GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(BeastId);
	Camp->Cell = Cell;
	Camp->Remaining = Duration(Camp->Workshop->GetOwnerSeat());
	Camp->Phase = ERealmCampPhase::Deploying;
	return true;
}

void FRealmMobileWorkshop::Remove(uint32 Id)
{
	FRealmCamp Lost;
	if (Camps.RemoveAndCopyValue(Id, Lost))
	{
		RefreshShield(Id);
		if (Lost.Phase != ERealmCampPhase::Packing)
		{
			Production->LoseFacility(Lost.Id);
			if (Lost.Workshop.IsValid())
			{
				Lost.Workshop->Destroy();
			}
		}
		return;
	}
	for (auto It = Camps.CreateIterator(); It; ++It)
	{
		if (It.Value().Id == Id)
		{
			const uint32 Beast = It.Key();
			It.RemoveCurrent();
			RefreshShield(Beast);
			break;
		}
	}
}

void FRealmMobileWorkshop::RefreshShield(uint32 BeastId)
{
	auto* Carrier = Registry.IsValid() ? Cast<ARealmUnit>(Registry->Find(BeastId)) : nullptr;
	if (Carrier && Production.IsValid())
	{
		const auto* Camp = Find(BeastId);
		Carrier->SetWorkshopShield(Camp && Camp->Phase != ERealmCampPhase::Packing
			&& Production->HasTechnology(Carrier->GetOwnerSeat(), TEXT("EMR_T08")));
	}
}

void FRealmMobileWorkshop::AdvanceOneStep()
{
	Resuming.Reset();
	TArray<uint32> Ids;
	Camps.GenerateKeyArray(Ids);
	Ids.Sort();
	for (uint32 Beast : Ids)
	{
		auto& Camp = Camps.FindChecked(Beast);
		auto* Shop = Camp.Workshop.Get();
		if (!Shop || !Registry->Find(Beast))
		{
			Remove(Beast);
			continue;
		}
		if (Camp.Phase == ERealmCampPhase::Travelling || --Camp.Remaining > 0)
		{
			continue;
		}
		if (Camp.Phase == ERealmCampPhase::Packing)
		{
			// Keep the actor, health and queue, but remove its footprint, sight and target ID.
			Registry->Entities.Remove(Camp.Id);
			Shop->GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(Camp.Id);
			Shop->SetActorHiddenInGame(true);
			Camp.Phase = ERealmCampPhase::Travelling;
			RefreshShield(Beast);
		}
		else if (CanDeploy(Beast, Camp.Cell))
		{
			Shop->SetActorLocation(FRealmPlacement::FootprintCenter(Camp.Cell, {4,3}));
			Registry->Entities.Add(Camp.Id, Shop);
			// Fog refresh later in this step reveals the building to current observers only.
			for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
			{
				Shop->SetVisibleTo(Seat, Seat == Shop->GetOwnerSeat());
			}
			Resuming.Add(Camp.Id);
			Camps.Remove(Beast);
			RefreshShield(Beast);
		}
		else
		{
			Camp.Phase = ERealmCampPhase::Travelling;
		}
	}
}
