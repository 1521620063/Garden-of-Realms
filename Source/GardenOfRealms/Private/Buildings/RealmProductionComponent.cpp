#include "Buildings/RealmProductionComponent.h"

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Buildings/RealmPlacement.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"
#include "Network/RealmSeatView.h"

void URealmProductionComponent::ApplyView(const FRealmSeatView& View)
{
	if (GetWorld()->GetNetMode() != NM_Client)
	{
		return;
	}
	const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	FRealmResearch Local;
	if (View.Core && (!Data || !Local.Restore(Data->GetCatalog(), View.Civilization, View.Age, View.Technologies)))
	{
		return;
	}
	Research.Reset();
	Lines.Reset();
	if (!View.Core)
	{
		return;
	}
	Research.Add(View.Seat, MoveTemp(Local));
	for (const auto& Item : View.Entities)
	{
		if (Item.Owner == View.Seat && !Item.Jobs.IsEmpty())
		{
			Lines.Add(Item.Id, Item.Jobs);
		}
	}
}

void URealmProductionComponent::Configure(const URealmCatalogAsset* Data, URealmHarvestComponent* Seats)
{
	if (Catalog || !Data || !Seats || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	GetWorld()->GetSubsystem<URealmOrderRouter>()->Production = this;
	Catalog = Data;
	Harvest = Seats;
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		if (Seats->GetEconomy(Seat))
		{
			Research.Add(Seat);
		}
	}
	GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.AddWeakLambda(this, [this](ARealmBuilding* Site)
	{
		if (const auto* State = ResearchFor(Site->GetOwnerSeat()))
		{
			Site->ApplyResearch(*State);
		}
	});
	GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->ProductionPhase.AddUObject(this, &URealmProductionComponent::AdvanceOneStep);
}

int32 URealmProductionComponent::Capacity(uint8 Seat) const
{
	const auto* State = Research.Find(Seat);
	return State ? State->Capacity() : 0;
}

int32 URealmProductionComponent::Age(uint8 Seat) const
{
	const auto* State = Research.Find(Seat);
	return State ? State->CurrentAge() : 0;
}

int32 URealmProductionComponent::Studies(uint8 Seat) const
{
	const auto* State = Research.Find(Seat);
	return State ? State->Studies() : 0;
}

bool URealmProductionComponent::HasTechnology(uint8 Seat, FName Id) const
{
	const auto* State = Research.Find(Seat);
	return State && State->HasCompleted(Id);
}

int32 URealmProductionComponent::Population(uint8 Seat) const
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	int32 Count = 0;
	for (const auto& Pair : Registry->Entities)
	{
		const auto* Unit = Cast<ARealmUnit>(Registry->Find(Pair.Key));
		Count += Unit && Unit->GetOwnerSeat() == Seat;
	}
	return Count;
}

int32 URealmProductionComponent::Reserved(uint8 Seat) const
{
	int32 Count = 0;
	for (const auto& Pair : Lines)
	{
		const auto& Line = Pair.Value;
		if (!Line.IsEmpty() && Line[0].Seat == Seat && Line[0].bReserved)
		{
			Count += Line[0].Population;
		}
	}
	return Count;
}

const TArray<FRealmProductionJob>& URealmProductionComponent::GetJobs(uint32 Facility) const
{
	static const TArray<FRealmProductionJob> Empty;
	const auto* Line = Lines.Find(Facility);
	return Line ? *Line : Empty;
}

bool URealmProductionComponent::HasFacility(uint8 Seat, FName Definition) const
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->VisibleIds(Seat))
	{
		const auto* Building = Cast<ARealmBuilding>(Registry->Find(Id));
		if (Building && Building->GetOwnerSeat() == Seat && Building->GetDefinitionId() == Definition)
		{
			return true;
		}
	}
	return false;
}

uint32 URealmProductionComponent::Queue(uint8 Seat, uint32 Facility, FName Definition)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Producer = Cast<ARealmBuilding>(Registry->Find(Facility));
	const auto* State = Research.Find(Seat);
	if ((Civilization.IsValid() && Civilization->Workshops.Paused(Facility))
		|| bClosed || !State || !NextId || !Producer || Producer->GetOwnerSeat() != Seat || !Registry->Find(Harvest->GetCore(Seat)))
	{
		return 0;
	}
	const auto& Data = Catalog->GetCatalog();
	const auto* Source = Data.GetBuildings().Find(Producer->GetDefinitionId());
	const auto* Core = Data.GetBuildings().Find(Registry->Find(Harvest->GetCore(Seat))->GetDefinitionId());
	if (!Source || !Core || Core->CivilizationId != Source->CivilizationId)
	{
		return 0;
	}
	FRealmProductionJob Job;
	Job.Definition = Definition;
	Job.Seat = Seat;
	int32 Limit = 1;
	if (const auto* Unit = Data.GetUnits().Find(Definition))
	{
		if (Unit->ProducerId != Source->Id || Unit->Tier > State->CurrentAge()
			|| (!Unit->ExtraBuildingId.IsNone() && !HasFacility(Seat, Unit->ExtraBuildingId)))
		{
			return 0;
		}
		Job.Population = Unit->Population;
		Job.Cost = Unit->Cost;
		Job.Duration = Unit->Seconds * 20;
		Limit = Unit->Limit;
	}
	else if (const auto* Tech = Data.GetTechnologies().Find(Definition))
	{
		if (Tech->LabId != Source->Id || !State->Eligible(*Tech))
		{
			return 0;
		}
		Job.Cost = Tech->Cost;
		Job.Duration = Tech->Seconds * 20;
	}
	else if (Source->Id.ToString().EndsWith(TEXT("_B06")))
	{
		const bool bSecond = Definition == TEXT("Age2") && State->CurrentAge() == 1;
		const bool bThird = Definition == TEXT("Age3") && State->CurrentAge() == 2
			&& HasFacility(Seat, FName(*(Source->CivilizationId.ToString() + TEXT("_B07"))));
		if (!bSecond && !bThird)
		{
			return 0;
		}
		Job.Cost = bSecond ? 900 : 1800;
		Job.Duration = bSecond ? 1200 : 1800;
	}
	else
	{
		return 0;
	}
	if (Limit > 0)
	{
		int32 Count = 0;
		for (const auto& Pair : Registry->Entities)
		{
			const auto* Actor = Registry->Find(Pair.Key);
			Count += Actor && Actor->GetOwnerSeat() == Seat && Actor->GetDefinitionId() == Definition;
		}
		for (const auto& Pair : Lines)
		{
			for (const auto& Pending : Pair.Value)
			{
				Count += Pending.Seat == Seat && Pending.Definition == Definition;
			}
		}
		if (Count >= Limit)
		{
			return 0;
		}
	}
	Job.Id = NextId++;
	Lines.FindOrAdd(Facility).Add(Job);
	return Job.Id;
}

int32 URealmProductionComponent::ReformSlots(uint8 Seat) const
{
	int32 Free = Capacity(Seat) - Population(Seat) - Reserved(Seat);
	// Limit the batch to existing headroom. Only a working job actually reserves a slot.
	for (const auto& Pair : Lines)
	{
		for (const auto& Job : Pair.Value)
		{
			if (Job.DeathId && Job.Seat == Seat && !Job.bReserved)
			{
				Free -= Job.Population;
			}
		}
	}
	return Free;
}

bool URealmProductionComponent::QueueSoul(uint32 Tower, uint32 DeathId, uint8 Seat, FName Definition, bool bAccelerated)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Site = Cast<ARealmBuilding>(Registry->Find(Tower));
	const auto* Unit = Catalog->GetCatalog().GetUnits().Find(Definition);
	if (bClosed || !NextId || !Site || Site->GetOwnerSeat() != Seat || Site->GetDefinitionId() != TEXT("NGT_B04")
		|| !Registry->Find(Harvest->GetCore(Seat)) || !Unit || Unit->Population > ReformSlots(Seat))
	{
		return false;
	}
	auto& Job = Lines.FindOrAdd(Tower).AddDefaulted_GetRef();
	Job.Id = NextId++;
	Job.Seat = Seat;
	Job.Definition = Definition;
	Job.DeathId = DeathId;
	Job.bAccelerated = bAccelerated;
	Job.Population = Unit->Population;
	const int32 Percent = HasTechnology(Seat, TEXT("NGT_T12")) ? 55 : 60;
	Job.Cost = FMath::DivideAndRoundUp(Unit->Cost * Percent, 100);
	Job.Duration = FMath::DivideAndRoundUp(Unit->Seconds * 3, 4) * (bAccelerated ? 10 : 20);
	return true;
}

void URealmProductionComponent::LoseFacility(uint32 Id)
{
	if (auto* Civ = Civilization.Get())
	{
		for (const auto& Job : GetJobs(Id))
		{
			if (Job.DeathId)
			{
				Civ->Souls.Finish(Job.DeathId, false);
			}
		}
	}
	Lines.Remove(Id);
}

void URealmProductionComponent::EndMatch()
{
	TArray<uint32> Facilities;
	Lines.GenerateKeyArray(Facilities);
	for (uint32 Id : Facilities)
	{
		LoseFacility(Id);
	}
	bClosed = true;
}

bool URealmProductionComponent::SetPaused(uint8 Seat, uint32 Facility, bool bPause)
{
	auto* Line = Lines.Find(Facility);
	if (!Line || Line->IsEmpty() || (*Line)[0].Seat != Seat || (*Line)[0].bPaused == bPause)
	{
		return false;
	}
	(*Line)[0].bPaused = bPause;
	return true;
}

bool URealmProductionComponent::Cancel(uint32 JobId)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (auto It = Lines.CreateIterator(); It; ++It)
	{
		auto& Line = It.Value();
		const int32 Index = Line.IndexOfByPredicate([&](const auto& Job) { return Job.Id == JobId; });
		if (Index == INDEX_NONE)
		{
			continue;
		}
		if (Civilization.IsValid() && Civilization->Workshops.Paused(It.Key()))
		{
			return false;
		}
		const auto Job = Line[Index];
		if (!Registry->Find(It.Key()) || !Registry->Find(Harvest->GetCore(Job.Seat)))
		{
			LoseFacility(It.Key());
			return false;
		}
		if (Job.DeathId && Civilization.IsValid())
		{
			Civilization->Souls.Finish(Job.DeathId, true);
		}
		Line.RemoveAt(Index);
		if (Line.IsEmpty())
		{
			It.RemoveCurrent();
		}
		Harvest->GetEconomy(Job.Seat)->Refund(Job.Paid);
		return true;
	}
	return false;
}

ARealmUnit* URealmProductionComponent::Deploy(ARealmBuilding* Facility, const FRealmProductionJob& Job)
{
	const auto& Data = Catalog->GetCatalog();
	const auto& Building = Data.GetBuildings().FindChecked(Facility->GetDefinitionId());
	const auto& Spec = Data.GetUnits().FindChecked(Job.Definition);
	const bool bAir = Spec.Movement == TEXT("空");
	const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	const FVector Exit = FRealmPlacement::ExitPoint(Building, Facility->GetActorLocation(), bAir, Bay);
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (const auto& Pair : Registry->Entities)
	{
		const auto* Actor = Registry->Find(Pair.Key);
		if (!Actor || Actor == Facility || Actor->IsA<ARealmSoulLamp>() || (Civilization.IsValid() && Civilization->Cultivation.Retreating(Pair.Key)))
		{
			continue;
		}
		const auto* Unit = Data.GetUnits().Find(Actor->GetDefinitionId());
		if (bAir != (Unit && Unit->Movement == TEXT("空")))
		{
			continue;
		}
		const auto* Obstacle = Data.GetBuildings().Find(Actor->GetDefinitionId());
		const FVector Offset = (Actor->GetActorLocation() - Exit).GetAbs();
		if (Obstacle ? (Offset.X < Obstacle->Grid.X * 100. + FRealmPlacement::ExitRadius && Offset.Y < Obstacle->Grid.Y * 100. + FRealmPlacement::ExitRadius)
			: Offset.SizeSquared2D() < FMath::Square(Actor->GetPickRadius() + FRealmPlacement::ExitRadius))
		{
			return nullptr;
		}
	}
	auto* Recruit = GetWorld()->SpawnActor<ARealmUnit>(Exit, FRotator::ZeroRotator);
	if (!Recruit || !Recruit->Initialize(Job.Seat, Job.Definition))
	{
		if (Recruit)
		{
			Recruit->Destroy();
		}
		return nullptr;
	}
	Recruit->SetMaxHealth(Spec.Health);
	Recruit->ApplyResearch(Research.FindChecked(Job.Seat), 0);
	if (Job.DeathId && Civilization.IsValid())
	{
		// A paid but blocked job, cancellation or loss of the facility never gets here.
		Civilization->Souls.RecordRelease(Facility->GetEntityId(), bAir);
	}
	if (Building.Id == TEXT("NGT_B07") || Building.Id == TEXT("NGT_B08") || Building.Id == TEXT("NGT_B11"))
	{
		Facility->RecordExit(bAir);
	}
	Harvest->RegisterWorker(Recruit->GetEntityId());
	GetWorld()->GetSubsystem<URealmOrderRouter>()->FollowRally(Facility->GetEntityId(), Recruit->GetEntityId());
	return Recruit;
}

void URealmProductionComponent::AdvanceLine(uint32 FacilityId)
{
	if (Civilization.IsValid() && Civilization->Workshops.Paused(FacilityId))
	{
		return;
	}
	auto& Line = Lines.FindChecked(FacilityId);
	auto& Job = Line[0];
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	auto* Facility = Cast<ARealmBuilding>(Registry->Find(FacilityId));
	if (!Facility || !Registry->Find(Harvest->GetCore(Job.Seat)))
	{
		LoseFacility(FacilityId);
		return;
	}
	const int32 Rate = Civilization.IsValid() ? Civilization->Power.ProductionRate(FacilityId, Job.Definition) : 1000;
	if (Job.bPaused || Rate == 0)
	{
		return;
	}
	if (Job.Population && !Job.bReserved)
	{
		if (Population(Job.Seat) + Reserved(Job.Seat) + Job.Population > Capacity(Job.Seat))
		{
			return;
		}
		Job.bReserved = true;
	}
	if (Job.Steps < Job.Duration)
	{
		const int32 Work = Job.Fraction + Rate;
		const int32 Next = FMath::Min(Job.Duration, Job.Steps + Work / 1000);
		const int32 Due = int64(Job.Cost) * Next / Job.Duration;
		Job.bNeedsFunds = !Harvest->GetEconomy(Job.Seat)->Spend(Due - Job.Paid);
		if (Job.bNeedsFunds)
		{
			return;
		}
		Job.Paid = Due;
		Job.Fraction = Work % 1000;
		Job.Steps = Next;
	}
	if (Job.Steps < Job.Duration)
	{
		return;
	}
	ARealmUnit* Recruit = nullptr;
	if (Job.Population > 0)
	{
		Recruit = Deploy(Facility, Job);
		if (!Recruit)
		{
			return;
		}
	}
	else
	{
		auto& State = Research.FindChecked(Job.Seat);
		if (ensure(State.Complete(Job.Definition, Catalog->GetCatalog())))
		{
			GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.SetTier(Job.Seat, State.CurrentAge());
			// Include hidden disciples. Recalculate from the original stats, never the previous upgrade.
			for (uint32 Id : Registry->OwnedIds(Job.Seat))
			{
				auto* Entity = Registry->Find(Id);
				if (auto* Unit = Cast<ARealmUnit>(Entity))
				{
					Unit->ApplyResearch(State, Civilization.IsValid() ? Civilization->Cultivation.Rank(Id) : 0);
					if (Job.Definition == TEXT("EMR_T08") && Civilization.IsValid() && Unit->GetDefinitionId() == TEXT("EMR_U09"))
					{
						Civilization->Workshops.RefreshShield(Id);
					}
				}
				else if (auto* Site = Cast<ARealmBuilding>(Entity))
				{
					Site->ApplyResearch(State);
				}
			}
		}
	}
	if (Civilization.IsValid())
	{
		Civilization->Cultivation.OnProductionCompleted(Job.Definition);
	}
	if (Job.DeathId && Civilization.IsValid())
	{
		Civilization->Souls.Finish(Job.DeathId, false);
		if (HasTechnology(Job.Seat, TEXT("NGT_T03")))
		{
			Harvest->GetEconomy(Job.Seat)->Refund(20);
		}
	}
	Line.RemoveAt(0);
	if (Line.IsEmpty())
	{
		Lines.Remove(FacilityId);
	}
	if (Recruit)
	{
		OnProduced.Broadcast(Recruit);
	}
}

void URealmProductionComponent::AdvanceOneStep()
{
	TArray<uint32> Facilities;
	Lines.GenerateKeyArray(Facilities);
	Facilities.Sort();
	for (uint32 Id : Facilities)
	{
		if (Lines.Contains(Id))
		{
			AdvanceLine(Id);
		}
	}
	OnLinesAdvanced.Broadcast();
}
