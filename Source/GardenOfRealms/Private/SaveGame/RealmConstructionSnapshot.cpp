#include "Buildings/RealmPlacement.h"

#include "Buildings/RealmBuilding.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmTypes.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 ConstructionVersion = 1;

bool TransferSites(FArchive& Ar, TMap<uint8, FRealmConstruction>& Jobs, TMap<uint32, int32>& Repairs,
	const URealmHarvestComponent& Harvest, const FRealmCatalog& Catalog, double HalfMap)
{
	const auto* Registry = Harvest.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	uint32 Version = ConstructionVersion;
	TArray<uint8> Seats;
	Jobs.GetKeys(Seats);
	Seats.Sort();
	int32 Count = Seats.Num();
	Ar << Version << Count;
	if (Ar.IsError() || Version != ConstructionVersion || Count < 0 || Count > MaxRealmSeats)
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		uint8 Seat = Ar.IsSaving() ? Seats[I] : 0;
		FRealmConstruction Job = Ar.IsSaving() ? Jobs.FindChecked(Seat) : FRealmConstruction{};
		ANSICHAR Code[8] = {};
		if (Ar.IsSaving())
		{
			const FString Name = Job.Definition.ToString();
			if (Name.Len() != 7)
			{
				return false;
			}
			FCStringAnsi::Strncpy(Code, TCHAR_TO_ANSI(*Name), UE_ARRAY_COUNT(Code));
		}
		Ar << Seat;
		Ar.Serialize(Code, 7);
		Ar << Job.Cell.X << Job.Cell.Y << Job.Steps << Job.Paid;
		Job.Definition = FName(Code, FNAME_Find);
		const auto* Spec = Catalog.GetBuildings().Find(Job.Definition);
		const auto* Core = Registry->Find(Harvest.GetCore(Seat));
		if (Ar.IsError() || Seat >= MaxRealmSeats || !Core || !Spec || Spec->Seconds <= 0
			|| !Core->GetDefinitionId().ToString().StartsWith(Spec->CivilizationId.ToString() + TEXT("_"))
			|| Job.Definition == Core->GetDefinitionId() || (Ar.IsLoading() && Jobs.Contains(Seat)))
		{
			return false;
		}
		// A legitimate last step may be blocked by a unit or lost sight. Recheck
		// occupancy on completion, without issuing another Begin or charging again.
		const int32 Duration = Spec->Seconds * 20;
		const FVector Center = FRealmPlacement::FootprintCenter(Job.Cell, Spec->Grid);
		if (Job.Steps < 0 || Job.Steps >= Duration || Job.Paid != int64(Spec->Cost) * Job.Steps / Duration
			|| FMath::Abs(Center.X) + Spec->Grid.X * 100. > HalfMap
			|| FMath::Abs(Center.Y) + Spec->Grid.Y * 100. > HalfMap)
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			Jobs.Add(Seat, Job);
		}
	}

	// Repair iteration order determines who spends the last crystal.
	TArray<uint32> Ids;
	Repairs.GetKeys(Ids);
	Ids.RemoveAll([Registry](uint32 Id) { return !Registry->Find(Id); });
	Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > 65536 || (Ar.IsLoading() && Count > (Ar.TotalSize() - Ar.Tell()) / 8))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		int32 Steps = Repairs.FindRef(Id);
		Ar << Id << Steps;
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Id));
		if (Ar.IsError() || !Site || !Registry->Find(Harvest.GetCore(Site->GetOwnerSeat()))
			|| Steps < 0 || Steps >= MAX_int32 || (Ar.IsLoading() && Repairs.Contains(Id)))
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			Repairs.Add(Id, Steps);
		}
	}
	return !Ar.IsError();
}
}

bool FRealmPlacement::CaptureConstruction(TArray<uint8>& Out) const
{
	if (bClosed || !World.IsValid() || !Harvest.IsValid() || !Catalog.IsValid() || World->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	auto Jobs = Pending;
	auto Timers = Repairs;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!TransferSites(Writer, Jobs, Timers, *Harvest, Catalog->GetCatalog(), HalfMap))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmPlacement::RestoreConstruction(const TArray<uint8>& Bytes)
{
	if (bClosed || !World.IsValid() || !Harvest.IsValid() || !Catalog.IsValid() || World->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	TMap<uint8, FRealmConstruction> Jobs;
	TMap<uint32, int32> Timers;
	FMemoryReader Reader(Bytes, true);
	if (!TransferSites(Reader, Jobs, Timers, *Harvest, Catalog->GetCatalog(), HalfMap) || !Reader.AtEnd())
	{
		return false;
	}
	Pending = MoveTemp(Jobs);
	Repairs = MoveTemp(Timers);
	return true;
}
