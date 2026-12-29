#include "Civilizations/RealmSoulLedger.h"

#include "Buildings/RealmProductionComponent.h"
#include "Core/RealmTypes.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 SoulVersion = 1;
}

bool FRealmSoulLedger::TransferSouls(FArchive& Ar, int64 ExpectedStep)
{
	uint32 Version = SoulVersion;
	Ar << Version << Clock << NextRecovery;
	if (Ar.IsError() || Version != SoulVersion || Clock != ExpectedStep || Clock < 0
		|| Clock > MAX_int64 - MAX_int32 || !NextRecovery || NextRecovery == MAX_uint32)
	{
		return false;
	}

	// Validate both directions. A lamp or production job without its death record
	// would otherwise survive loading but could never expire or return to storage.
	TSet<uint32> Lamps;
	TSet<uint32> Sites;
	uint8 NightSeat = MAX_uint8;
	struct FReform
	{
		uint32 Tower;
		FName Definition;
		uint8 Seat;
	};
	TMap<uint32, FReform> Jobs;
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		for (uint32 Id : Registry->OwnedIds(Seat))
		{
			const auto* Entity = Registry->Find(Id);
			const FName Type = Entity->GetDefinitionId();
			if (Type == TEXT("NGT_B01"))
			{
				NightSeat = Seat;
			}
			if (Entity->IsA<ARealmSoulLamp>())
			{
				Lamps.Add(Id);
			}
			if (Type == TEXT("NGT_B04") || Type == TEXT("NGT_B12"))
			{
				Sites.Add(Id);
			}
			if (Type == TEXT("NGT_B04"))
			{
				for (const auto& Job : Production->GetJobs(Id))
				{
					if (Job.DeathId)
					{
						if (Jobs.Contains(Job.DeathId))
						{
							return false;
						}
						Jobs.Add(Job.DeathId, FReform{Id, Job.Definition, Job.Seat});
					}
				}
			}
		}
	}

	TArray<uint32> Ids;
	// Preserve iteration order when multiple priests reach a tower in the same step.
	Records.GenerateKeyArray(Ids);
	int32 Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || (Ar.IsLoading() && Count > (Ar.TotalSize() - Ar.Tell()) / 21))
	{
		return false;
	}
	TSet<uint32> Recoveries, Carriers;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Death = Ar.IsSaving() ? Ids[I] : 0;
		FRecord Record = Ar.IsSaving() ? Records.FindChecked(Death) : FRecord{};
		uint8 Phase = uint8(Record.Phase);
		ANSICHAR Name[8] = {};
		if (Ar.IsSaving())
		{
			FCStringAnsi::Strncpy(Name, TCHAR_TO_ANSI(*Record.Definition.ToString()), UE_ARRAY_COUNT(Name));
		}
		Ar << Death << Record.Seat << Phase << Record.Holder << Record.Recovery;
		Ar.Serialize(Name, 7);
		Record.Definition = FName(Name, FNAME_Find);
		Record.Phase = EPhase(Phase);
		if (Ar.IsError() || !Death || Registry->Find(Death) || (Ar.IsLoading() && Records.Contains(Death))
			|| !EligibleSoul(Record.Definition) || Phase > uint8(EPhase::Queued)
			|| Record.Seat >= MaxRealmSeats || Record.Seat != NightSeat || Record.Recovery >= NextRecovery)
		{
			return false;
		}
		const auto* Holder = Registry->Find(Record.Holder);
		if (Record.Phase == EPhase::Stored || Record.Phase == EPhase::Queued)
		{
			if (!Record.Recovery || Recoveries.Contains(Record.Recovery))
			{
				return false;
			}
			Recoveries.Add(Record.Recovery);
		}
		else if (Record.Recovery)
		{
			return false;
		}
		if (Record.Phase != EPhase::Stored && (!Holder || Holder->GetOwnerSeat() != Record.Seat))
		{
			return false;
		}
		switch (Record.Phase)
		{
		case EPhase::Ground:
		{
			const auto* Lamp = Cast<ARealmSoulLamp>(Holder);
			if (!Lamp || Lamp->DeathId != Death || !Lamps.Remove(Record.Holder))
			{
				return false;
			}
			break;
		}
		case EPhase::Carried:
			if (Holder->GetDefinitionId() != TEXT("NGT_U09") || Carriers.Contains(Record.Holder))
			{
				return false;
			}
			Carriers.Add(Record.Holder);
			break;
		case EPhase::Stored:
			if (Record.Holder)
			{
				return false;
			}
			break;
		case EPhase::Queued:
		{
			const auto* Job = Jobs.Find(Death);
			if (!Job || Job->Definition != Record.Definition || Job->Seat != Record.Seat
				|| Job->Tower != Record.Holder)
			{
				return false;
			}
			Jobs.Remove(Death);
			break;
		}
		}
		if (Ar.IsLoading())
		{
			Records.Add(Death, Record);
		}
	}
	if (!Jobs.IsEmpty() || !Lamps.IsEmpty())
	{
		return false;
	}

	ReadyAt.GenerateKeyArray(Ids);
	Ids.Sort();
	Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > Sites.Num() + 80)
	{
		return false;
	}
	uint32 Previous = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		int64 Due = ReadyAt.FindRef(Id);
		Ar << Id << Due;
		const auto* Source = Registry->Find(Id);
		if (Ar.IsError() || Id <= Previous || !Source || Due <= 0)
		{
			return false;
		}
		Previous = Id;
		const FName Type = Source->GetDefinitionId();
		if (Due > Clock + (Type == TEXT("NGT_B12") ? 3600 : 40)
			|| (Type != TEXT("NGT_U09") && !Sites.Remove(Id)))
		{
			return false;
		}
		Carriers.Remove(Id);
		if (Ar.IsLoading())
		{
			ReadyAt.Add(Id, Due);
			if (Type == TEXT("NGT_B04"))
			{
				Towers.Add(Id);
			}
		}
	}
	return !Ar.IsError() && Sites.IsEmpty() && Carriers.IsEmpty();
}

bool FRealmSoulLedger::CaptureSouls(TArray<uint8>& Out) const
{
	if (!Production.IsValid() || !Registry.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	auto Frame = *this;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Frame.TransferSouls(Writer, Clock))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmSoulLedger::RestoreSouls(int64 ExpectedStep, const TArray<uint8>& Bytes)
{
	if (!Production.IsValid() || !Registry.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FRealmSoulLedger Frame;
	Frame.Configure(Production.Get());
	FMemoryReader Reader(Bytes, true);
	if (!Frame.TransferSouls(Reader, ExpectedStep) || !Reader.AtEnd())
	{
		return false;
	}
	*this = MoveTemp(Frame);
	return true;
}
