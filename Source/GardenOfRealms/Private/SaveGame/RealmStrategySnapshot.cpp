#include "AI/RealmAIStrategyComponent.h"

#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "SaveGame/RealmSnapshotBounds.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Units/RealmUnit.h"

namespace
{
constexpr uint32 OriginalStrategy = 1;
constexpr uint32 StrategyWithClearedStarts = 2;

bool TransferStrategyPoint(FArchive& Ar, FVector& Point, double Limit)
{
	Ar << Point.X << Point.Y << Point.Z;
	return !Ar.IsError() && !Point.ContainsNaN() && Point.GetAbsMax() <= Limit;
}
}

bool URealmAIStrategyComponent::TransferStrategy(FArchive& Ar, FRealmScoutPlanner& Scout,
	FRealmTacticsPlanner& Army, uint32& Issued, uint32& Failed) const
{
	auto* World = GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone || !Economy.IsValid() || !Lines.IsValid()
		|| SeatId >= MaxRealmSeats || !Economy->GetEconomy(SeatId))
	{
		return false;
	}
	const FRealmSnapshotBounds Bounds(World);
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const int64 Current = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	uint32 Version = Army.ClearedStarts ? StrategyWithClearedStarts : OriginalStrategy;
	uint8 Seat = SeatId;
	int64 Step = Current;
	int32 Interval = Profile.StrategySteps;
	int32 Fronts = Profile.Fronts;
	FVector Mine = LocalMine;
	Ar << Version << Seat << Step << Interval << Fronts << Issued << Failed;
	if (!TransferStrategyPoint(Ar, Mine, Bounds.PointLimit) || (Version != OriginalStrategy && Version != StrategyWithClearedStarts)
		|| Seat != SeatId || Step < 0 || Step != Current
		|| Interval != Profile.StrategySteps || Fronts != Profile.Fronts || Mine != LocalMine
		|| Issued != Router->LastConsumed(SeatId) || Issued == MAX_uint32 || Failed > Issued)
	{
		return false;
	}

	// Units may die between two tactical updates. Preserve the next waypoint
	// for a replacement scout, but do not retain a dead unit as a live reference.
	if (Ar.IsSaving() && Scout.ScoutId && !Registry->Find(Scout.ScoutId))
	{
		Scout.ScoutId = 0;
		Scout.LastAdvance = 0;
		Scout.LastPosition = FVector::ZeroVector;
	}
	Ar << Scout.ScoutId << Scout.Waypoint << Scout.LastAdvance;
	if (!TransferStrategyPoint(Ar, Scout.LastPosition, Bounds.PointLimit) || Scout.Waypoint < 0
		|| Scout.Waypoint >= FRealmScoutPlanner::WaypointCount || Scout.LastAdvance < 0 || Scout.LastAdvance > Step)
	{
		return false;
	}
	if (Scout.ScoutId)
	{
		const auto* Unit = Cast<ARealmUnit>(Registry->Find(Scout.ScoutId));
		if (!Unit || Unit->GetOwnerSeat() != SeatId || !Unit->GetDefinitionId().ToString().EndsWith(TEXT("_U02")))
		{
			return false;
		}
	}
	else if (Scout.LastAdvance || !Scout.LastPosition.IsZero())
	{
		return false;
	}

	TArray<uint32> Ids;
	Army.Marches.GenerateKeyArray(Ids);
	Ids.RemoveAll([Registry](uint32 Id) { return !Registry->Find(Id); });
	Ids.Sort();
	int32 Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > 80 || (Ar.IsLoading() && Count > (Ar.TotalSize() - Ar.Tell()) / 37))
	{
		return false;
	}
	uint32 Previous = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		auto March = Army.Marches.FindRef(Id);
		uint8 Detour = March.bDetour;
		Ar << Id << March.Since << Detour;
		const auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
		if (!TransferStrategyPoint(Ar, March.Position, Bounds.PointLimit) || Id <= Previous || !Unit || Unit->GetOwnerSeat() != SeatId
			|| Id == Scout.ScoutId || March.Since <= 0 || March.Since > Step || Detour > 1)
		{
			return false;
		}
		Previous = Id;
		if (Ar.IsLoading())
		{
			March.bDetour = Detour != 0;
			Army.Marches.Add(Id, March);
		}
	}
	if (Version == StrategyWithClearedStarts)
	{
		Ar << Army.ClearedStarts;
		// A running skirmish always has another core to find.
		if (!Army.ClearedStarts || (Army.ClearedStarts & ~SearchableStarts) || Army.ClearedStarts == SearchableStarts)
		{
			return false;
		}
	}
	return !Ar.IsError();
}

bool URealmAIStrategyComponent::CaptureStrategy(TArray<uint8>& Out) const
{
	auto Scout = Scouting;
	auto Army = Tactics;
	uint32 Issued = Sequence;
	uint32 Failed = Rejected;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!TransferStrategy(Writer, Scout, Army, Issued, Failed))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool URealmAIStrategyComponent::RestoreStrategy(const TArray<uint8>& Bytes)
{
	FRealmScoutPlanner Scout;
	FRealmTacticsPlanner Army;
	uint32 Issued = 0;
	uint32 Failed = 0;
	FMemoryReader Reader(Bytes, true);
	if (!TransferStrategy(Reader, Scout, Army, Issued, Failed) || !Reader.AtEnd())
	{
		return false;
	}
	Scouting = MoveTemp(Scout);
	Tactics = MoveTemp(Army);
	Sequence = Issued;
	Rejected = Failed;
	return true;
}
