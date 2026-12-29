#include "Civilizations/RealmPowerGrid.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"

void FRealmPowerGrid::Configure(URealmHarvestComponent* Economy, URealmProductionComponent* Lines)
{
	Harvest = Economy;
	Production = Lines;
	Registry = Economy->GetWorld()->GetSubsystem<URealmEntityRegistry>();
}

bool FRealmPowerGrid::CanPower(FName Facility)
{
	static const TSet<FName> Powered = {TEXT("FED_B02"), TEXT("FED_B03"), TEXT("FED_B05"),
		TEXT("FED_B07"), TEXT("FED_B08"), TEXT("FED_B09"), TEXT("FED_B11")};
	return Powered.Contains(Facility);
}

bool FRealmPowerGrid::Assign(uint32 StationId, uint32 TargetId, bool bRepair)
{
	if (!Registry.IsValid() || !Production.IsValid() || !Harvest.IsValid() || Cooldown(StationId) || StationId == TargetId)
	{
		return false;
	}
	const auto* Station = Cast<ARealmBuilding>(Registry->Find(StationId));
	const auto* Target = Cast<ARealmBuilding>(Registry->Find(TargetId));
	if (!Station || !Target || Station->GetDefinitionId() != TEXT("FED_B04") || Target->GetOwnerSeat() != Station->GetOwnerSeat())
	{
		return false;
	}
	const uint8 Seat = Station->GetOwnerSeat();
	const FName Type = Target->GetDefinitionId();
	const auto* Core = Registry->Find(Harvest->GetCore(Seat));
	if (!Core || Core->GetDefinitionId() != TEXT("FED_B01") || !Type.ToString().StartsWith(TEXT("FED_")))
	{
		return false;
	}
	if (bRepair ? (Type == TEXT("FED_B01") || !Target->NeedsRepair()) : !CanPower(Type))
	{
		return false;
	}
	for (const auto& Link : Targets)
	{
		if (Link.Value == TargetId && Link.Key != StationId && Registry->Find(Link.Key))
		{
			return false;
		}
	}
	if (Targets.FindRef(StationId) == TargetId && Repairs.Contains(TargetId) == bRepair)
	{
		return false;
	}
	Repairs.Remove(Targets.FindRef(StationId));
	Targets.Add(StationId, TargetId);
	if (bRepair)
	{
		Repairs.Add(TargetId, 0);
	}
	ReadyAt.Add(StationId, Clock + (Production->HasTechnology(Seat, TEXT("FED_T10")) ? 80 : 100));
	return true;
}

bool FRealmPowerGrid::Switch(uint32 Factory)
{
	const auto* Site = Registry.IsValid() ? Cast<ARealmBuilding>(Registry->Find(Factory)) : nullptr;
	if (!Site || !Production.IsValid() || Site->GetDefinitionId() != TEXT("FED_B07") || Switching(Factory) > 0)
	{
		return false;
	}
	const uint8 Seat = Site->GetOwnerSeat();
	if (!Harvest.IsValid() || !Registry->Find(Harvest->GetCore(Seat)))
	{
		return false;
	}
	SwitchingUntil.Add(Factory, Clock + (Production->HasTechnology(Seat, TEXT("FED_T11")) ? 60 : 100));
	return true;
}

bool FRealmPowerGrid::Boosted(uint32 Target) const
{
	const auto* Station = Targets.FindKey(Target);
	return Station && !Repairs.Contains(Target) && Registry.IsValid() && Registry->Find(*Station) && Registry->Find(Target);
}

float FRealmPowerGrid::Rate(uint32 Id) const
{
	return Boosted(Id) ? 1.25f : 1.f;
}

int32 FRealmPowerGrid::ShotInterval(uint32 Id, int32 Base) const
{
	return Boosted(Id) ? FMath::Max(1, FMath::RoundToInt(Base * .8)) : Base;
}

int32 FRealmPowerGrid::RunningRate(bool bPowered, bool bMatched)
{
	return (bPowered ? 125 : 100) * (bMatched ? 11 : 10);
}

int32 FRealmPowerGrid::ProductionRate(uint32 Id, FName Unit) const
{
	// Thousandths of a normal simulation step. Preserve the last stopped step on completion.
	if (SwitchingUntil.Contains(Id))
	{
		return 0;
	}
	const bool bMatch = IsHeavy(Id) ? Unit == TEXT("FED_U08") || Unit == TEXT("FED_U09")
		: Unit == TEXT("FED_U06") || Unit == TEXT("FED_U07");
	return RunningRate(Boosted(Id), bMatch);
}

void FRealmPowerGrid::Remove(uint32 Id)
{
	Heavy.Remove(Id);
	SwitchingUntil.Remove(Id);
	ReadyAt.Remove(Id);
	Repairs.Remove(Targets.FindRef(Id));
	Targets.Remove(Id);
	Repairs.Remove(Id);
	if (const uint32* Station = Targets.FindKey(Id))
	{
		const uint32 Key = *Station;
		Targets.Remove(Key);
	}
}

void FRealmPowerGrid::AdvanceOneStep()
{
	if (!Registry.IsValid() || !Harvest.IsValid())
	{
		return;
	}
	++Clock;
	for (auto It = SwitchingUntil.CreateIterator(); It; ++It)
	{
		if (!Registry->Find(It.Key()))
		{
			It.RemoveCurrent();
		}
		else if (It.Value() == Clock)
		{
			if (!Heavy.Remove(It.Key()))
			{
				Heavy.Add(It.Key());
			}
		}
		else if (It.Value() < Clock)
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Targets.CreateIterator(); It; ++It)
	{
		auto* Site = Cast<ARealmBuilding>(Registry->Find(It.Value()));
		const bool bHasPower = Registry->Find(It.Key()) && Site && Registry->Find(Harvest->GetCore(Site->GetOwnerSeat()));
		auto* Progress = Repairs.Find(It.Value());
		if (!bHasPower || (Progress && !Site->NeedsRepair()))
		{
			Repairs.Remove(It.Value());
			It.RemoveCurrent();
			continue;
		}
		if (!Progress)
		{
			continue;
		}
		if (Site->RepairLocked())
		{
			*Progress = 0;
			continue;
		}
		if (++*Progress >= 20)
		{
			auto* Wallet = Harvest->GetEconomy(Site->GetOwnerSeat());
			for (int32 I = 0; I < 2 && Site->NeedsRepair() && Wallet->Spend(1); ++I)
			{
				Site->Repair();
			}
			*Progress = 0;
			if (!Site->NeedsRepair())
			{
				Repairs.Remove(It.Value());
				It.RemoveCurrent();
			}
		}
	}
}
