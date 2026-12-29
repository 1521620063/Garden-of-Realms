#include "Combat/RealmCombatComponent.h"

#include "Core/RealmEntity.h"
#include "Core/RealmGameState.h"
#include "Core/RealmTypes.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 CombatVersion = 1;

struct FCombatFrame
{
	TMap<uint8, FRealmBattleReport> Reports;
	TMap<uint8, int64> OutAt;
	TMap<uint32, int64> Ready;
	TMap<uint32, uint32> Targets;
	TArray<FRealmImpact> Impacts;
	TArray<FRealmShot> Shots;
	TSet<uint8> Surrenders;

	bool Transfer(FArchive& Ar, const URealmHarvestComponent& Harvest, const ARealmGameState& State, int64 Expected)
	{
		const auto* Registry = State.GetWorld()->GetSubsystem<URealmEntityRegistry>();
		uint32 Version = CombatVersion;
		int64 Step = Expected;
		int32 Seats = Reports.Num();
		Ar << Version << Step << Seats;
		if (Ar.IsError() || Version != CombatVersion || Step != Expected || Step < 0 || Step > MAX_int64 - MAX_int32
			|| Seats < 2 || Seats > MaxRealmSeats || State.AliveCount() < 2 || Harvest.GetCore(Seats))
		{
			return false;
		}
		for (uint8 Seat = 0; Seat < Seats; ++Seat)
		{
			const uint32 Core = Harvest.GetCore(Seat);
			int64 Out = OutAt.FindRef(Seat);
			uint8 Pending = Surrenders.Contains(Seat);
			// Income, age and studies are derived from the economy and research at match end.
			auto& R = Reports.FindOrAdd(Seat);
			Ar << Out << Pending << R.Produced << R.UnitsLost << R.BuildingsLost << R.UnitsDestroyed << R.BuildingsDestroyed;
			if (Ar.IsError() || !Core || State.IsAlive(Seat) != (Out == 0) || (Registry->Find(Core) != nullptr) != (Out == 0)
				|| Out < 0 || Out > Step || Pending > 1 || (Pending && Out) || R.Produced < 0 || R.UnitsLost < 0
				|| R.BuildingsLost < 0 || R.UnitsDestroyed < 0 || R.BuildingsDestroyed < 0
				|| R.Produced == MAX_int32 || R.UnitsLost == MAX_int32 || R.BuildingsLost == MAX_int32
				|| R.UnitsDestroyed == MAX_int32 || R.BuildingsDestroyed == MAX_int32)
			{
				return false;
			}
			if (Out)
			{
				OutAt.Add(Seat, Out);
			}
			if (Pending)
			{
				Surrenders.Add(Seat);
			}
		}

		auto ValidCount = [&Ar](int32& Count, int32 Width)
		{
			Ar << Count;
			return !Ar.IsError() && Count >= 0 && Count <= 65536
				&& (Ar.IsSaving() || Count <= (Ar.TotalSize() - Ar.Tell()) / Width);
		};
		// A continuous-fire bonus can outlast its cooldown, but cannot follow a dead target.
		TArray<uint32> Ids;
		Ready.GetKeys(Ids);
		Ids.Sort();
		int32 Count = Ids.Num();
		if (!ValidCount(Count, 16))
		{
			return false;
		}
		uint32 Last = 0;
		for (int32 I = 0; I < Count; ++I)
		{
			uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
			int64 Next = Ready.FindRef(Id);
			uint32 Target = Targets.FindRef(Id);
			if (Ar.IsSaving() && !Registry->Find(Target))
			{
				Target = 0;
			}
			Ar << Id << Next << Target;
			const auto* Source = Registry->Find(Id);
			const auto* Victim = Registry->Find(Target);
			if (Ar.IsError() || Id <= Last || !Source || !State.IsAlive(Source->GetOwnerSeat())
				|| Next <= 0 || Next > Step + MAX_int32 || (Target && (!Victim
					|| !State.IsAlive(Victim->GetOwnerSeat()) || Victim->GetOwnerSeat() == Source->GetOwnerSeat()
					|| (Source->GetDefinitionId() != TEXT("FED_U03") && Source->GetDefinitionId() != TEXT("EMR_U05")))))
			{
				return false;
			}
			Last = Id;
			if (Ar.IsLoading())
			{
				Ready.Add(Id, Next);
				if (Target)
				{
					Targets.Add(Id, Target);
				}
			}
		}

		// Weapon-table hits resolve inside ResolveStep. Only confirmed fixed damage
		// crosses a step boundary. Keep insertion order for lethal-hit credit.
		Count = Impacts.Num();
		if (!ValidCount(Count, 21))
		{
			return false;
		}
		for (int32 I = 0; I < Count; ++I)
		{
			auto& Impact = Ar.IsSaving() ? Impacts[I] : Impacts.Add_GetRef(FRealmImpact{});
			auto& Hit = Impact.Hit;
			Ar << Impact.Seat << Impact.Source << Impact.Target << Hit.Base << Impact.Due;
			const auto* Victim = Registry->Find(Impact.Target);
			const auto* Source = Registry->Find(Impact.Source);
			if (Ar.IsError() || !State.IsAlive(Impact.Seat) || !Victim || !State.IsAlive(Victim->GetOwnerSeat())
				|| Victim->GetOwnerSeat() == Impact.Seat || Hit.Base <= 0 || Impact.Due <= Step
				|| (Impact.Source && (!Source || Source->GetOwnerSeat() != Impact.Seat))
				|| (Ar.IsSaving() && (!Hit.bFixed || Impact.bStarSlow || Hit.Bonus != 1. || Hit.Reduction != 0.
					|| Hit.ExtraDamage || !Hit.Weapon.IsNone() || !Hit.Armor.IsNone())))
			{
				return false;
			}
			Hit.bFixed = true;
		}
		// Recent visual traces may refer to a casualty and must never schedule another hit.
		Count = Shots.Num();
		if (!ValidCount(Count, 16))
		{
			return false;
		}
		for (int32 I = 0; I < Count; ++I)
		{
			auto& Shot = Ar.IsSaving() ? Shots[I] : Shots.Add_GetRef(FRealmShot{});
			Ar << Shot.Source << Shot.Target << Shot.Step;
			if (Ar.IsError() || !Shot.Source || !Shot.Target || Shot.Source == Shot.Target
				|| Shot.Step <= 0 || Shot.Step <= Step - 4 || Shot.Step > Step + 1)
			{
				return false;
			}
		}
		return !Ar.IsError();
	}
};
}

bool URealmCombatComponent::CaptureCombat(TArray<uint8>& Out) const
{
	if (!State || State->IsFinished() || GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FCombatFrame Frame{Reports, State->OutAt, ReadyAt, PulseTargets, Impacts, Shots, Surrenders};
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Frame.Transfer(Writer, *Harvest, *State, State->Step()))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool URealmCombatComponent::RestoreCombat(int64 ExpectedStep, const TArray<uint8>& Bytes)
{
	if (!State || State->IsFinished() || GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FCombatFrame Frame;
	FMemoryReader Reader(Bytes, true);
	if (!Frame.Transfer(Reader, *Harvest, *State, ExpectedStep) || !Reader.AtEnd())
	{
		return false;
	}
	State->CurrentStep = ExpectedStep;
	State->OutAt = MoveTemp(Frame.OutAt);
	Reports = MoveTemp(Frame.Reports);
	ReadyAt = MoveTemp(Frame.Ready);
	PulseTargets = MoveTemp(Frame.Targets);
	Impacts = MoveTemp(Frame.Impacts);
	Shots = MoveTemp(Frame.Shots);
	Surrenders = MoveTemp(Frame.Surrenders);
	return true;
}
