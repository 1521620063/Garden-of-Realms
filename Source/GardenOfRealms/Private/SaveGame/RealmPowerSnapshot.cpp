#include "Civilizations/RealmPowerGrid.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 PowerVersion = 1;
}

bool FRealmPowerGrid::TransferPower(FArchive& Ar, int64 ExpectedStep)
{
	uint32 Version = PowerVersion;
	Ar << Version << Clock;
	if (Ar.IsError() || Version != PowerVersion || Clock != ExpectedStep || Clock < 0 || Clock > MAX_int64 - 100)
	{
		return false;
	}
	auto ValidBuilding = [this](uint32 Id, FName Type)
	{
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Id));
		const auto* Core = Site ? Registry->Find(Harvest->GetCore(Site->GetOwnerSeat())) : nullptr;
		return Site && Site->GetDefinitionId() == Type && Core && Core->GetDefinitionId() == TEXT("FED_B01");
	};
	auto CountFits = [&Ar](int32& Count, int32 Width)
	{
		Ar << Count;
		return !Ar.IsError() && Count >= 0 && Count <= 65536
			&& (Ar.IsSaving() || Count <= (Ar.TotalSize() - Ar.Tell()) / Width);
	};

	// A station keeps its cooldown after its target is destroyed or fully repaired.
	TArray<uint32> Ids;
	ReadyAt.GenerateKeyArray(Ids);
	Ids.Sort();
	int32 Count = Ids.Num();
	if (!CountFits(Count, 12))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		int64 Due = ReadyAt.FindRef(Id);
		Ar << Id << Due;
		if (Ar.IsError() || !ValidBuilding(Id, TEXT("FED_B04")) || Due <= 0 || Due > Clock + 100
			|| (Ar.IsLoading() && ReadyAt.Contains(Id)))
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			ReadyAt.Add(Id, Due);
		}
	}

	// Preserve link order because repairs can compete for the last crystal.
	Targets.GenerateKeyArray(Ids);
	Count = Ids.Num();
	if (!CountFits(Count, 12) || Count > ReadyAt.Num())
	{
		return false;
	}
	TSet<uint32> Assigned;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Station = Ar.IsSaving() ? Ids[I] : 0;
		uint32 Target = Targets.FindRef(Station);
		const int32* Timer = Repairs.Find(Target);
		int32 Progress = Timer ? *Timer : -1;
		Ar << Station << Target << Progress;
		const auto* Source = Registry->Find(Station);
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Target));
		if (Ar.IsError() || !ReadyAt.Contains(Station) || !Source || !Site || Station == Target
			|| Site->GetOwnerSeat() != Source->GetOwnerSeat() || Assigned.Contains(Target)
			|| (Ar.IsLoading() && Targets.Contains(Station)) || Progress < -1 || Progress >= 20)
		{
			return false;
		}
		const FName Type = Site->GetDefinitionId();
		if (Progress < 0 ? !CanPower(Type) : (Type == TEXT("FED_B01") || !Type.ToString().StartsWith(TEXT("FED_"))))
		{
			return false;
		}
		Assigned.Add(Target);
		if (Ar.IsLoading())
		{
			Targets.Add(Station, Target);
			if (Progress >= 0)
			{
				Repairs.Add(Target, Progress);
			}
		}
	}

	// At Due == Clock the line has flipped but production is still stopped.
	// Keep that entry until AdvanceOneStep removes it on the following step.
	TSet<uint32> Factories = Heavy;
	for (const auto& Pair : SwitchingUntil)
	{
		Factories.Add(Pair.Key);
	}
	Ids = Factories.Array();
	Ids.Sort();
	Count = Ids.Num();
	if (!CountFits(Count, 13))
	{
		return false;
	}
	uint32 Previous = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		uint8 Mode = Heavy.Contains(Id);
		int64 Due = SwitchingUntil.FindRef(Id);
		Ar << Id << Mode << Due;
		if (Ar.IsError() || Id <= Previous || !ValidBuilding(Id, TEXT("FED_B07")) || Mode > 1
			|| (!Due && !Mode) || (Due && (Due < Clock || Due > Clock + 100)))
		{
			return false;
		}
		Previous = Id;
		if (Ar.IsLoading())
		{
			if (Mode)
			{
				Heavy.Add(Id);
			}
			if (Due)
			{
				SwitchingUntil.Add(Id, Due);
			}
		}
	}
	return !Ar.IsError();
}

bool FRealmPowerGrid::CapturePower(TArray<uint8>& Out) const
{
	if (!Registry.IsValid() || !Harvest.IsValid() || !Production.IsValid() || Registry->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	auto Frame = *this;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Frame.TransferPower(Writer, Clock))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmPowerGrid::RestorePower(int64 ExpectedStep, const TArray<uint8>& Bytes)
{
	if (!Registry.IsValid() || !Harvest.IsValid() || !Production.IsValid() || Registry->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FRealmPowerGrid Frame;
	Frame.Configure(Harvest.Get(), Production.Get());
	FMemoryReader Reader(Bytes, true);
	if (!Frame.TransferPower(Reader, ExpectedStep) || !Reader.AtEnd())
	{
		return false;
	}
	*this = MoveTemp(Frame);
	return true;
}
