#include "Civilizations/RealmFieldSupport.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

void FRealmFieldSupport::Configure(URealmHarvestComponent* Economy)
{
	Harvest = Economy;
}

FName FRealmFieldSupport::AbilityFor(FName Unit)
{
	if (Unit == TEXT("FED_U09"))
	{
		return TEXT("FED_A09");
	}
	if (Unit == TEXT("ARC_U09"))
	{
		return TEXT("ARC_A09");
	}
	return Unit == TEXT("TAI_U09") ? FName(TEXT("TAI_A09")) : NAME_None;
}

bool FRealmFieldSupport::Eligible(const ARealmEntity& Source, const ARealmEntity* Target) const
{
	const uint8 Seat = Source.GetOwnerSeat();
	const auto* Caster = Cast<ARealmUnit>(&Source);
	if (!Caster || !Caster->GetHealth() || !Target || Target->GetOwnerSeat() != Seat
		|| !Target->IsVisibleTo(Seat) || !Source.IsVisibleTo(Seat))
	{
		return false;
	}
	const auto* Civ = Source.GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
	if (Civ && Civ->Cultivation.Retreating(Target->GetEntityId()))
	{
		return false;
	}
	const bool bDrone = Source.GetDefinitionId() == TEXT("FED_U09");
	const auto* Nav = Source.GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	if (Nav->GetLayer(Source.GetEntityId()) != Nav->GetLayer(Target->GetEntityId())
		|| FVector::DistSquared2D(Source.GetActorLocation(), Target->GetActorLocation()) > FMath::Square(bDrone ? 600. : 900.))
	{
		return false;
	}
	if (const auto* Building = Cast<ARealmBuilding>(Target))
	{
		return bDrone && Building->NeedsRepair();
	}
	const auto* Unit = Cast<ARealmUnit>(Target);
	if (!Unit || Unit->GetHealth() <= 0 || Unit->GetHealth() >= Unit->GetMaxHealth())
	{
		return false;
	}
	if (!bDrone)
	{
		return true;
	}
	const auto* Asset = Source.GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Spec = Asset ? Asset->GetCatalog().FindUnit(Unit->GetDefinitionId()) : nullptr;
	return Spec && Spec->CivilizationId == TEXT("FED") && Spec->Armor != TEXT("步兵");
}

ERealmOrderResult FRealmFieldSupport::ApplyOrder(const FRealmOrder& Order, const ARealmEntity& Source)
{
	using R = ERealmOrderResult;
	auto* World = Source.GetWorld();
	const uint32 Id = Source.GetEntityId();
	const auto* Asset = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Skill = Asset ? Asset->GetCatalog().GetAbilities().Find(Order.DefinitionId) : nullptr;
	if (!Harvest.IsValid() || !Skill || Skill->OwnerId != Source.GetDefinitionId() || Order.bRepair
		|| Order.RoadLayer != World->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Id))
	{
		return R::InvalidSource;
	}
	if (Cooldown(Id))
	{
		return R::Charging;
	}
	auto* Target = World->GetSubsystem<URealmEntityRegistry>()->Find(Order.TargetEntityId);
	if (!Eligible(Source, Target))
	{
		return R::InvalidTarget;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Retire(Id);
	if (Order.DefinitionId == TEXT("TAI_A09"))
	{
		CastChecked<ARealmUnit>(Target)->RestoreHealth(160);
		const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		FPillCue Cue;
		Cue.Target = Target->GetEntityId();
		for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
		{
			if (Fog->CanObserve(Seat, Id) && Fog->CanObserve(Seat, Cue.Target))
			{
				Cue.Witnesses |= 1u << Seat;
			}
		}
		PillCues.Add(Id, Cue);
		Cooldowns.Add(Id, FMath::RoundToInt(Skill->CooldownS * 20.f));
	}
	else
	{
		Router->Queues.FindOrAdd(Id).Add(Order);
		Progress.Add(Id, 0);
	}
	return R::Accepted;
}

uint32 FRealmFieldSupport::VisiblePillTarget(uint32 Id, uint8 Seat) const
{
	const auto* Cue = PillCues.Find(Id);
	if (!Cue || Seat >= MaxRealmSeats || !(Cue->Witnesses & (1u << Seat)) || !Harvest.IsValid())
	{
		return 0;
	}
	const auto* Fog = Harvest->GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	return Fog->CanObserve(Seat, Id) && Fog->CanObserve(Seat, Cue->Target) ? Cue->Target : 0;
}

ERealmSupportState FRealmFieldSupport::State(uint32 Id) const
{
	if (!Harvest.IsValid() || !Progress.Contains(Id))
	{
		return ERealmSupportState::Idle;
	}
	const auto* World = Harvest->GetWorld();
	const auto& Queue = World->GetSubsystem<URealmOrderRouter>()->GetQueue(Id);
	if (Queue.IsEmpty() || Queue[0].Kind != ERealmOrderKind::Ability)
	{
		return ERealmSupportState::Idle;
	}
	if (Queue[0].DefinitionId == TEXT("FED_A09"))
	{
		const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Queue[0].TargetEntityId));
		if (Site && Site->RepairLocked())
		{
			return ERealmSupportState::RepairLocked;
		}
		const auto* Source = Registry->Find(Id);
		const auto* Wallet = Source ? Harvest->GetEconomy(Source->GetOwnerSeat()) : nullptr;
		if (Progress.FindRef(Id) == 20 && Wallet && Wallet->GetBalance() < 2)
		{
			return ERealmSupportState::NeedsFunds;
		}
	}
	return ERealmSupportState::Working;
}

void FRealmFieldSupport::RegisterSpring(const ARealmEntity* Site)
{
	if (Site && Site->GetDefinitionId() == TEXT("EMR_B04"))
	{
		Springs.Add(Site->GetEntityId());
	}
}

namespace
{
double SpringRadius(const UWorld* World, uint8 Seat)
{
	const auto* Lines = World->GetSubsystem<URealmOrderRouter>()->Production.Get();
	return Lines && Lines->HasTechnology(Seat, TEXT("EMR_T10")) ? 1200. : 1000.;
}
}

bool FRealmFieldSupport::CoversDeposit(uint8 Seat, const ARealmEntity& Deposit) const
{
	const auto* World = Deposit.GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const double RadiusSquared = FMath::Square(SpringRadius(World, Seat));
	for (uint32 Id : Springs)
	{
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Id));
		if (Site && Site->GetHealth() && Site->GetOwnerSeat() == Seat && Nav->GetLayer(Id) == Nav->GetLayer(Deposit.GetEntityId())
			&& FVector::DistSquared2D(Site->GetActorLocation(), Deposit.GetActorLocation()) <= RadiusSquared)
		{
			return true;
		}
	}
	return false;
}

void FRealmFieldSupport::UpdateSprings()
{
	if (Springs.IsEmpty())
	{
		Exposure.Reset();
		return;
	}
	const auto* World = Harvest->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	TSet<uint32> Covered;
	for (auto It = Springs.CreateIterator(); It; ++It)
	{
		const auto* Spring = Cast<ARealmBuilding>(Registry->Find(*It));
		if (!Spring || !Spring->GetHealth())
		{
			It.RemoveCurrent();
			continue;
		}
		const double RadiusSquared = FMath::Square(SpringRadius(World, Spring->GetOwnerSeat()));
		for (uint32 Id : Registry->OwnedIds(Spring->GetOwnerSeat()))
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Unit && Unit->GetHealth() > 0 && Unit->GetHealth() < Unit->GetMaxHealth() && !Covered.Contains(Id)
				&& Nav->GetLayer(Id) == Nav->GetLayer(*It)
				&& FVector::DistSquared2D(Unit->GetActorLocation(), Spring->GetActorLocation()) <= RadiusSquared)
			{
				Covered.Add(Id);
				int32& Steps = Exposure.FindOrAdd(Id);
				if (++Steps == 20)
				{
					Unit->RestoreHealth(6);
					Steps = 0;
				}
			}
		}
	}
	for (auto It = Exposure.CreateIterator(); It; ++It)
	{
		if (!Covered.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

void FRealmFieldSupport::AdvanceOneStep()
{
	if (!Harvest.IsValid())
	{
		return;
	}
	UpdateSprings();
	auto* World = Harvest->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	for (auto It = PillCues.CreateIterator(); It; ++It)
	{
		if (!--It.Value().Steps || !Registry->Find(It.Key()) || !Registry->Find(It.Value().Target))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Cooldowns.CreateIterator(); It; ++It)
	{
		if (--It.Value() <= 0 || !Registry->Find(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	// Break ties by entity ID if several drones compete for the last two crystals.
	TArray<uint32> Workers;
	Progress.GetKeys(Workers);
	Workers.Sort();
	for (uint32 Id : Workers)
	{
		const auto& Queue = Router->GetQueue(Id);
		if (Queue.IsEmpty() || Queue[0].Kind != ERealmOrderKind::Ability)
		{
			Progress.Remove(Id);
			continue;
		}
		const auto* Source = Registry->Find(Id);
		auto* Target = Registry->Find(Queue[0].TargetEntityId);
		if (!Source || !Eligible(*Source, Target))
		{
			Router->Complete(Id);
			Progress.Remove(Id);
			continue;
		}
		auto& Steps = Progress.FindChecked(Id);
		auto* Site = Cast<ARealmBuilding>(Target);
		if (Site && Site->RepairLocked())
		{
			Steps = 0;
			continue;
		}
		Steps = FMath::Min(Steps + 1, 20);
		if (Steps < 20)
		{
			continue;
		}
		const bool bDrone = Queue[0].DefinitionId == TEXT("FED_A09");
		auto* Wallet = Harvest->GetEconomy(Source->GetOwnerSeat());
		if (bDrone && (!Wallet || !Wallet->Spend(2)))
		{
			continue;
		}
		Steps = 0;
		if (Site)
		{
			Site->Repair(15);
		}
		else
		{
			CastChecked<ARealmUnit>(Target)->RestoreHealth(bDrone ? 15 : 18);
		}
		if (!Eligible(*Source, Target))
		{
			Router->Complete(Id);
			Progress.Remove(Id);
		}
	}
}

void FRealmFieldSupport::Remove(uint32 Id)
{
	Springs.Remove(Id);
	Exposure.Remove(Id);
	PillCues.Remove(Id);
	Cooldowns.Remove(Id);
	Progress.Remove(Id);
	if (!Progress.IsEmpty() && Harvest.IsValid())
	{
		auto* Router = Harvest->GetWorld()->GetSubsystem<URealmOrderRouter>();
		for (auto It = Progress.CreateIterator(); It; ++It)
		{
			const auto& Queue = Router->GetQueue(It.Key());
			if (!Queue.IsEmpty() && Queue[0].Kind == ERealmOrderKind::Ability && Queue[0].TargetEntityId == Id)
			{
				Router->Complete(It.Key());
				It.RemoveCurrent();
			}
		}
	}
}
