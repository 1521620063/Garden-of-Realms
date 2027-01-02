#include "Civilizations/RealmCultivation.h"

#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/World.h"
#include "SaveGame/RealmSnapshotBounds.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 CultivationVersion = 1;
}

bool FRealmCultivation::TransferCultivation(FArchive& Ar, int64 ExpectedStep)
{
	uint32 Version = CultivationVersion;
	Ar << Version << Clock;
	if (Ar.IsError() || Version != CultivationVersion || Clock != ExpectedStep || Clock < 0 || Clock > MAX_int64 - MAX_int32)
	{
		return false;
	}
	const FRealmSnapshotBounds Bounds(Production->GetWorld());
	const auto* Registry = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	// Keep the simulation's iteration order when several disciples need a free exit on the same step.
	TArray<uint32> Ids;
	Disciples.GenerateKeyArray(Ids);
	int32 Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > 80)
	{
		return false;
	}
	TSet<uint32> Occupied;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		FDisciple D = Ar.IsSaving() ? Disciples.FindChecked(Id) : FDisciple{};
		uint8 Interrupted = D.bInterrupted;
		Ar << Id << D.Points << D.Rank << D.GuardSteps << D.Fraction << D.CombatSteps << D.EngagedUntil
			<< D.RetreatSite << D.ReadyAt << D.Exit.X << D.Exit.Y << D.Exit.Z << Interrupted;
		const auto* Unit = Registry->Find(Id);
		if (Ar.IsError() || !Unit || !IsDisciple(Unit->GetDefinitionId()) || (Ar.IsLoading() && Disciples.Contains(Id))
			|| D.Points < 0 || D.Points > MAX_int32 - 3 || D.Rank < 0 || D.Rank > 2
			|| D.GuardSteps < 0 || D.GuardSteps >= 100 || D.Fraction < 0 || D.Fraction >= 100
			|| D.CombatSteps < 0 || D.CombatSteps >= 20 || D.EngagedUntil < 0 || D.EngagedUntil > Clock + 20
			|| D.ReadyAt < 0 || D.ReadyAt > Clock + 400 || D.Exit.ContainsNaN() || D.Exit.GetAbsMax() > Bounds.PointLimit
			|| Interrupted > 1)
		{
			return false;
		}
		D.bInterrupted = Interrupted != 0;
		if (D.RetreatSite)
		{
			// A destroyed anchor may leave an interrupted disciple waiting for a clear exit.
			const auto* Site = Registry->Find(D.RetreatSite);
			if (D.Points < 100 || D.Rank >= 2 || !D.ReadyAt || Occupied.Contains(D.RetreatSite)
				|| (!Site && !D.bInterrupted) || (Site && (!IsAnchor(Site->GetDefinitionId())
					|| Site->GetOwnerSeat() != Unit->GetOwnerSeat())))
			{
				return false;
			}
			Occupied.Add(D.RetreatSite);
		}
		if (Ar.IsLoading())
		{
			Disciples.Add(Id, D);
		}
	}

	Modes.GenerateKeyArray(Ids);
	Ids.Sort();
	Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > 65536 || (Ar.IsLoading() && Count > (Ar.TotalSize() - Ar.Tell()) / 5))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		uint8 Mode = uint8(Modes.FindRef(Id));
		Ar << Id << Mode;
		const auto* Anchor = Registry->Find(Id);
		if (Ar.IsError() || !Anchor || !IsAnchor(Anchor->GetDefinitionId()) || !Mode
			|| Mode > uint8(ERealmFormationKind::Gathering) || (Ar.IsLoading() && Modes.Contains(Id)))
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			Modes.Add(Id, ERealmFormationKind(Mode));
		}
	}

	AbilityReady.GenerateKeyArray(Ids);
	Ids.Sort();
	Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > 80)
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		int64 Ready = AbilityReady.FindRef(Id);
		Ar << Id << Ready;
		const auto* Caster = Registry->Find(Id);
		const FName Type = Caster ? Caster->GetDefinitionId() : NAME_None;
		if (Ar.IsError() || Ready <= 0 || Ready > Clock + 1000 || (Ar.IsLoading() && AbilityReady.Contains(Id))
			|| (Type != TEXT("TAI_U03") && Type != TEXT("TAI_U04") && Type != TEXT("TAI_U13")))
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			AbilityReady.Add(Id, Ready);
		}
	}
	return !Ar.IsError();
}

bool FRealmCultivation::CaptureCultivation(TArray<uint8>& Out) const
{
	if (!Production.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	auto Frame = *this;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Frame.TransferCultivation(Writer, Clock))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmCultivation::RestoreCultivation(int64 ExpectedStep, const TArray<uint8>& Bytes)
{
	if (!Production.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FRealmCultivation Frame;
	Frame.Configure(Production.Get(), Combat.Get());
	FMemoryReader Reader(Bytes, true);
	if (!Frame.TransferCultivation(Reader, ExpectedStep) || !Reader.AtEnd())
	{
		return false;
	}
	// Entities, research and navigation layers are restored before this point.
	// Rebuild membership without advancing cultivation or awarding a breakthrough.
	Frame.UpdateFormations();
	*this = MoveTemp(Frame);
	return true;
}
