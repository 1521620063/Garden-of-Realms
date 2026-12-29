#include "Civilizations/RealmFieldSupport.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmTypes.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Units/RealmUnit.h"

bool FRealmFieldSupport::TransferSupport(FArchive& Ar)
{
	const auto* World = Harvest->GetWorld();
	const auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	int64 SavedStep = Step;
	uint32 Version = 1;
	Ar << Version << SavedStep;
	if (Ar.IsError() || Version != 1 || SavedStep != Step || !Data)
	{
		return false;
	}

	// The restored roster bounds all reads. Derive springs from buildings, and
	// channels from the live queue so that canceled orders leave no progress.
	const auto& Catalog = Data->GetCatalog();
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		auto Ids = Registry->OwnedIds(Seat);
		Ids.Sort();
		for (uint32 Id : Ids)
		{
			const auto* Actor = Registry->Find(Id);
			if (!Actor->IsA<ARealmUnit>())
			{
				if (Ar.IsLoading())
				{
					RegisterSpring(Cast<ARealmBuilding>(Actor));
				}
				continue;
			}
			const auto* Unit = Catalog.FindUnit(Actor->GetDefinitionId());
			uint32 SavedId = Id;
			uint8 Owner = Seat;
			int32 Covered = Exposure.FindRef(Id);
			int32 Remaining = Cooldown(Id);
			Ar << SavedId << Owner << Covered << Remaining;
			if (Ar.IsError() || SavedId != Id || Owner != Seat || !Unit || Covered < 0 || Covered >= 20 || Remaining < 0)
			{
				return false;
			}
			const FName Skill = AbilityFor(Unit->Id);
			if (Remaining)
			{
				const auto* Pill = Catalog.GetAbilities().Find(Skill);
				if (!Pill || Skill != TEXT("TAI_A09") || Remaining > FMath::RoundToInt(Pill->CooldownS * 20.f))
				{
					return false;
				}
			}
			const auto& Queue = Router->GetQueue(Id);
			const bool bActive = !Queue.IsEmpty() && Queue[0].Kind == ERealmOrderKind::Ability;
			uint32 Sequence = bActive ? Queue[0].Sequence : 0;
			Ar << Sequence;
			if (Ar.IsError() || (Sequence != 0) != bActive)
			{
				return false;
			}
			if (bActive)
			{
				const auto& Order = Queue[0];
				uint32 Target = Order.TargetEntityId;
				int32 Steps = Progress.Contains(Id) ? Progress.FindRef(Id) : -1;
				Ar << Target << Steps;
				const auto* Patient = Registry->Find(Target);
				const bool bDrone = Skill == TEXT("FED_A09");
				if (Ar.IsError() || Sequence != Order.Sequence || Target != Order.TargetEntityId
					|| (!bDrone && Skill != TEXT("ARC_A09")) || Order.DefinitionId != Skill
					|| !Patient || Patient->GetOwnerSeat() != Seat
					|| (!Patient->IsA<ARealmUnit>() && !(bDrone && Patient->IsA<ARealmBuilding>()))
					|| Steps < 0 || Steps > (bDrone ? 20 : 19))
				{
					return false;
				}
				if (Ar.IsLoading())
				{
					Progress.Add(Id, Steps);
				}
			}
			if (Ar.IsLoading() && Covered)
			{
				Exposure.Add(Id, Covered);
			}
			if (Ar.IsLoading() && Remaining)
			{
				Cooldowns.Add(Id, Remaining);
			}
		}
	}
	return !Ar.IsError();
}

bool FRealmFieldSupport::CaptureSupport(TArray<uint8>& Out) const
{
	if (!Harvest.IsValid() || Harvest->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	auto Frame = *this;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Frame.TransferSupport(Writer))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmFieldSupport::RestoreSupport(const TArray<uint8>& Bytes)
{
	if (!Harvest.IsValid() || Harvest->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FRealmFieldSupport Frame;
	Frame.Configure(Harvest.Get());
	FMemoryReader Reader(Bytes, true);
	if (!Frame.TransferSupport(Reader) || !Reader.AtEnd())
	{
		return false;
	}
	*this = MoveTemp(Frame);
	return true;
}
