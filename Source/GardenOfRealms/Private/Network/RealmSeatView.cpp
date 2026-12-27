#include "Network/RealmSeatView.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Units/RealmUnit.h"

FRealmSeatView FRealmSeatView::Build(uint8 SeatId, const URealmHarvestComponent& Economy, const URealmProductionComponent& Lines)
{
	FRealmSeatView View;
	auto* World = Economy.GetWorld();
	const auto* Wallet = Economy.GetEconomy(SeatId);
	if (!World || !Wallet || World->GetNetMode() == NM_Client)
	{
		return View;
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Hub = Registry->Find(Economy.GetCore(SeatId));
	const auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	if (!Hub || !Rules.GetData())
	{
		return View;
	}
	const auto& Data = Rules.GetData()->GetCatalog();
	View.Seat = SeatId;
	View.Civilization = Data.GetBuildings().FindChecked(Hub->GetDefinitionId()).CivilizationId;
	View.Core = Hub->GetEntityId();
	View.Balance = Wallet->GetBalance();
	View.Age = Lines.Age(SeatId);
	View.FreePopulation = Lines.Capacity(SeatId) - Lines.Population(SeatId) - Lines.Reserved(SeatId);
	if (const auto* Job = Rules.Current(SeatId))
	{
		View.Construction = Job->Definition;
		View.ConstructionDue = Data.GetBuildings().FindChecked(Job->Definition).Cost - Job->Paid;
	}
	const auto* Router = World->GetSubsystem<URealmOrderRouter>();
	for (const auto& Pair : World->GetSubsystem<URealmFogOfWarSubsystem>()->Contacts(SeatId))
	{
		const auto& Marker = Pair.Value;
		const auto* Entity = Marker.bRemembered ? nullptr : Registry->Find(Pair.Key);
		if (!Marker.bRemembered && (!Entity || !Entity->IsVisibleTo(SeatId)))
		{
			continue;
		}
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Id = Pair.Key;
		Item.Location = Marker.Position;
		Item.Layer = Marker.Layer;
		Item.bBuilding = Marker.bBuilding;
		Item.ObservedAt = Marker.Step;
		Item.bRemembered = Marker.bRemembered;
		if (!Entity)
		{
			continue;
		}
		Item.Definition = Entity->GetDefinitionId();
		Item.Owner = Entity->GetOwnerSeat();
		if (const auto* Site = Cast<ARealmBuilding>(Entity))
		{
			Item.Health = Site->GetHealth();
			Item.MaxHealth = Data.GetBuildings().FindChecked(Item.Definition).Health;
		}
		else if (const auto* Unit = Cast<ARealmUnit>(Entity))
		{
			Item.Health = Unit->GetHealth();
			const auto& Spec = Data.GetUnits().FindChecked(Item.Definition);
			Item.MaxHealth = Spec.Health;
			Item.bAir = Spec.Movement == TEXT("空");
			Item.Targets = Spec.Targets;
		}
		else if (const auto* Mine = Cast<ARealmDeposit>(Entity))
		{
			Item.Stock = Mine->Remaining;
		}
		if (Item.Owner == SeatId)
		{
			const auto& Queue = Router->GetQueue(Item.Id);
			Item.bIdle = Queue.IsEmpty();
			if (!Item.bIdle)
			{
				Item.OrderKind = Queue[0].Kind;
				Item.Target = Queue[0].TargetEntityId;
				Item.bEngaged = Router->IsEngaged(Item.Id)
					|| (Item.OrderKind == ERealmOrderKind::Attack && !Router->GetApproach(Item.Id));
				Item.Goal = Queue[0].Destination;
			}
			const auto& Jobs = Lines.GetJobs(Item.Id);
			if (!Jobs.IsEmpty())
			{
				Item.Producing = Jobs[0].Definition;
				Item.bPaused = Jobs[0].bPaused;
				for (const auto& Job : Jobs)
				{
					Item.Unpaid += Job.Cost - Job.Paid;
				}
			}
		}
	}
	View.Entities.Sort([](const auto& A, const auto& B) { return A.Id < B.Id; });
	return View;
}

const FRealmObservedEntity* FRealmSeatView::Own(FName Definition) const
{
	return Entities.FindByPredicate([&](const auto& Item) { return Item.Owner == Seat && Item.Definition == Definition; });
}

int32 FRealmSeatView::Count(FName Definition) const
{
	int32 Total = 0;
	for (const auto& Item : Entities)
	{
		Total += Item.Owner == Seat && Item.Definition == Definition;
	}
	return Total;
}

FName FRealmSeatView::Type(const TCHAR* Suffix) const
{
	return FName(*(Civilization.ToString() + Suffix));
}
