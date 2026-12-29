#include "SaveGame/RealmProductionSnapshot.h"

#include "Algo/BinarySearch.h"
#include "Units/RealmUnit.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmMatchRules.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 ProductionVersion = 3;

// Fleet order determines which worker reaches a free bay first. Preserve it separately
// from the queues at each dock, including partially loaded and stranded workers.
struct FHarvestState
{
	TArray<uint32> Deposits;
	TMap<uint32, int32> Remaining;
	TMap<uint32, FRealmHaul> Jobs;
	TMap<uint32, TArray<uint32>> Lines;
	TArray<uint32> Workers[MaxRealmSeats];
	TArray<uint32> Stations[MaxRealmSeats];

	static bool Ids(FArchive& Ar, TArray<uint32>& Values, int32 Limit)
	{
		int32 Count = Values.Num();
		Ar << Count;
		if (Ar.IsError() || Count < 0 || Count > Limit)
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			Values.SetNumZeroed(Count);
		}
		TSet<uint32> Seen;
		for (auto& Id : Values)
		{
			Ar << Id;
			if (Ar.IsError() || !Id || Seen.Contains(Id))
			{
				return false;
			}
			Seen.Add(Id);
		}
		return true;
	}

	bool Transfer(FArchive& Ar, const FRealmMatchConfig& Config, const URealmEntityRegistry& Registry)
	{
		if (!Ids(Ar, Deposits, 4096))
		{
			return false;
		}
		for (uint32 Id : Deposits)
		{
			auto* Mine = Cast<ARealmDeposit>(Registry.Find(Id));
			if (!Mine)
			{
				return false;
			}
			int32 Stock = Mine->Remaining;
			Ar << Stock;
			if (Ar.IsError() || Stock < 0)
			{
				return false;
			}
			Remaining.Add(Id, Stock);
		}
		TSet<uint32> Active;
		for (const auto& Seat : Config.Seats)
		{
			const uint8 Index = Seat.SeatId;
			if (!Ids(Ar, Stations[Index], 4096) || !Ids(Ar, Workers[Index], 80))
			{
				return false;
			}
			const FName Station(*(Seat.CivilizationId.ToString() + TEXT("_B02")));
			const FName Collector(*(Seat.CivilizationId.ToString() + TEXT("_U01")));
			for (uint32 Id : Stations[Index])
			{
				const auto* Actor = Cast<ARealmBuilding>(Registry.Find(Id));
				if (!Actor || Actor->GetOwnerSeat() != Index || Actor->GetDefinitionId() != Station)
				{
					return false;
				}
			}
			for (uint32 Id : Workers[Index])
			{
				const auto* Actor = Cast<ARealmUnit>(Registry.Find(Id));
				if (!Actor || Actor->GetOwnerSeat() != Index || Actor->GetDefinitionId() != Collector)
				{
					return false;
				}
				auto& Job = Jobs.FindOrAdd(Id);
				uint8 Full = Job.bFullAtLoading;
				Ar << Job.Sequence << Job.Trip << Job.Target << Job.LastMine << Job.LastMinePosition.X
					<< Job.LastMinePosition.Y << Job.LastMinePosition.Z << Job.Amount << Full << Job.Elapsed;
				Job.bFullAtLoading = Full != 0;
				if (Ar.IsError() || Full > 1 || Job.LastMinePosition.ContainsNaN()
					|| (Job.LastMine && !Remaining.Contains(Job.LastMine))
					|| Job.Amount < 0 || Job.Amount > 130 || (Job.Amount > 0) != (Job.Trip != 0)
					|| (!Job.Amount && Full) || Job.Elapsed < 0 || (!Job.Target && Job.Elapsed)
					|| Job.Elapsed >= (Job.Amount ? 40 : 120))
				{
					return false;
				}
				if (Job.Target)
				{
					if (!Job.Sequence || (Job.Amount ? !Stations[Index].Contains(Job.Target) : !Remaining.Contains(Job.Target)))
					{
						return false;
					}
					Active.Add(Id);
				}
			}
		}
		TArray<uint32> Targets;
		Lines.GenerateKeyArray(Targets);
		Targets.Sort();
		if (!Ids(Ar, Targets, Active.Num()))
		{
			return false;
		}
		for (uint32 Target : Targets)
		{
			auto& Queue = Lines.FindOrAdd(Target);
			if (!Ids(Ar, Queue, Active.Num()) || Queue.IsEmpty())
			{
				return false;
			}
			for (uint32 Worker : Queue)
			{
				if (!Active.Remove(Worker) || Jobs.FindChecked(Worker).Target != Target)
				{
					return false;
				}
			}
		}
		return Active.IsEmpty() && !Ar.IsError();
	}
};

struct FSeatLedger
{
	int32 Balance = 0;
	int64 Income = 0;
	int64 Collected = 0;
	int64 CoreIncome = 0;
	int64 Refunded = 0;
	uint8 FullHistory = 0;
	int32 IncomeSteps = 0;
	uint32 NextTrip = 1;
	TArray<uint32> Delivered;
};

// Resolve only names already present in the validated catalog. Never load an unbounded string.
bool Definition(FArchive& Ar, FName& Id)
{
	const FString Name = Ar.IsSaving() ? Id.ToString() : FString();
	uint8 Length = Name.Len();
	Ar << Length;
	if (Ar.IsError() || !Length || Length > 24)
	{
		return false;
	}
	ANSICHAR Buffer[25] = {};
	if (Ar.IsSaving())
	{
		FCStringAnsi::Strncpy(Buffer, TCHAR_TO_ANSI(*Name), UE_ARRAY_COUNT(Buffer));
	}
	Ar.Serialize(Buffer, Length);
	if (Ar.IsLoading())
	{
		if (Ar.IsError() || FCStringAnsi::Strlen(Buffer) != Length)
		{
			return false;
		}
		// Age orders need not have been queued yet in a newly started process.
		static const FName Second(TEXT("Age2"));
		static const FName Third(TEXT("Age3"));
		Id = FName(Buffer, FNAME_Find);
		if (Id == Second || Id == Third)
		{
			return true;
		}
	}
	return !Ar.IsError() && !Id.IsNone();
}

bool JobFields(FArchive& Ar, FRealmProductionJob& Job)
{
	uint8 Flags = uint8(Job.bReserved) | (Job.bPaused << 1) | (Job.bNeedsFunds << 2) | (Job.bAccelerated << 3);
	Ar << Job.Id << Job.DeathId << Job.Seat << Flags << Job.Cost << Job.Duration << Job.Population
		<< Job.Paid << Job.Steps << Job.Fraction;
	Job.bReserved = (Flags & 1) != 0;
	Job.bPaused = (Flags & 2) != 0;
	Job.bNeedsFunds = (Flags & 4) != 0;
	Job.bAccelerated = (Flags & 8) != 0;
	return Flags < 16 && Definition(Ar, Job.Definition);
}

bool ValidJob(const FRealmProductionJob& Job, const FRealmCatalog& Catalog, const FRealmResearch& Research,
	const FRealmBuildingDefinition& Site, bool bFirst)
{
	if (Job.Duration <= 0 || Job.Steps < 0 || Job.Steps > Job.Duration || Job.Fraction < 0 || Job.Fraction >= 1000
		|| Job.Paid != int64(Job.Cost) * Job.Steps / Job.Duration || (Job.bAccelerated && !Job.DeathId)
		|| (!bFirst && (Job.bPaused || Job.bReserved || Job.bNeedsFunds || Job.Steps || Job.Fraction))
		|| (Job.bReserved && !Job.Population)
		|| (Job.Population && !Job.bReserved && (Job.Steps || Job.Fraction || Job.bNeedsFunds)))
	{
		return false;
	}
	if (const auto* Unit = Catalog.GetUnits().Find(Job.Definition))
	{
		if (Unit->CivilizationId != Site.CivilizationId || Job.Population != Unit->Population)
		{
			return false;
		}
		if (Job.DeathId)
		{
			// The price was locked at enqueue, possibly before the discount was researched.
			return Site.Id == TEXT("NGT_B04") && Unit->Id != TEXT("NGT_U01") && Unit->Id != TEXT("NGT_U02")
				&& Unit->Id != TEXT("NGT_U15")
				&& Job.Duration == FMath::DivideAndRoundUp(Unit->Seconds * 3, 4) * (Job.bAccelerated ? 10 : 20)
				&& (Job.Cost == FMath::DivideAndRoundUp(Unit->Cost * 60, 100)
					|| (Research.HasCompleted(TEXT("NGT_T12")) && Job.Cost == FMath::DivideAndRoundUp(Unit->Cost * 55, 100)));
		}
		return Unit->ProducerId == Site.Id && Unit->Tier <= Research.CurrentAge()
			&& Job.Cost == Unit->Cost && Job.Duration == Unit->Seconds * 20;
	}
	if (Job.Population || Job.DeathId || Job.Steps == Job.Duration)
	{
		return false;
	}
	if (const auto* Tech = Catalog.GetTechnologies().Find(Job.Definition))
	{
		return Tech->CivilizationId == Site.CivilizationId && Tech->LabId == Site.Id && Research.Eligible(*Tech)
			&& Job.Cost == Tech->Cost && Job.Duration == Tech->Seconds * 20;
	}
	return Site.Id.ToString().EndsWith(TEXT("_B06"))
		&& ((Job.Definition == TEXT("Age2") && Research.CurrentAge() == 1 && Job.Cost == 900 && Job.Duration == 1200)
			|| (Job.Definition == TEXT("Age3") && Research.CurrentAge() == 2 && Job.Cost == 1800 && Job.Duration == 1800));
}

bool Ready(const URealmProductionComponent& Lines, const FRealmMatchConfig& Config)
{
	if (!Lines.GetWorld() || Lines.GetWorld()->GetNetMode() != NM_Standalone
		|| FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid)
	{
		return false;
	}
	for (int32 I = 0; I < Config.Seats.Num(); ++I)
	{
		const auto& Seat = Config.Seats[I];
		if (Seat.SeatId != I || Seat.ControllerKind != (I ? ERealmControllerKind::AI : ERealmControllerKind::Human))
		{
			return false;
		}
	}
	return true;
}
}

bool FRealmProductionSnapshot::Capture(const URealmProductionComponent& Source, const FRealmMatchConfig& Config, TArray<uint8>& Out)
{
	if (!Ready(Source, Config) || !Source.Catalog || !Source.Harvest || Source.bClosed
		|| Source.Research.Num() != Config.Seats.Num())
	{
		return false;
	}
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	uint32 Version = ProductionVersion;
	uint32 NextId = Source.NextId;
	int32 Count = Config.Seats.Num();
	Writer << Version << NextId << Count;
	for (const auto& Seat : Config.Seats)
	{
		const auto* Research = Source.ResearchFor(Seat.SeatId);
		const auto* Fleet = Source.Harvest->Fleets.Find(Seat.SeatId);
		auto* Wallet = Source.Harvest->GetEconomy(Seat.SeatId);
		if (!Research || !Wallet || !Fleet || Fleet->Civilization != Seat.CivilizationId)
		{
			return false;
		}
		FName Code = Fleet->Civilization;
		if (!Definition(Writer, Code))
		{
			return false;
		}
		auto Delivered = Wallet->Delivered.Array();
		Delivered.Sort();
		uint32 NextTrip = Fleet->NextTrip;
		int32 Trips = Delivered.Num();
		Writer << Wallet->Balance << Wallet->Income << Wallet->IncomeSteps << NextTrip << Trips;
		uint8 FullHistory = Wallet->bFullHistory;
		Writer << Wallet->Collected << Wallet->CoreIncome << Wallet->Refunded << FullHistory;
		for (uint32 Trip : Delivered)
		{
			Writer << Trip;
		}
		auto Studies = Research->Completed.Array();
		Studies.Sort(FNameLexicalLess());
		int32 Age = Research->CurrentAge();
		int32 Num = Studies.Num();
		Writer << Age << Num;
		for (auto Study : Studies)
		{
			if (!Definition(Writer, Study))
			{
				return false;
			}
		}
	}
	TArray<uint32> Sites;
	Source.Lines.GenerateKeyArray(Sites);
	Sites.Sort();
	int32 NumSites = Sites.Num();
	Writer << NumSites;
	for (uint32 Site : Sites)
	{
		const auto& Jobs = Source.GetJobs(Site);
		int32 Num = Jobs.Num();
		Writer << Site << Num;
		for (auto Job : Jobs)
		{
			if (!JobFields(Writer, Job))
			{
				return false;
			}
		}
	}
	const auto* Registry = Source.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto& Harvest = *Source.Harvest;
	FHarvestState State;
	State.Deposits = Harvest.Deposits;
	for (const auto& Seat : Config.Seats)
	{
		const uint8 Id = Seat.SeatId;
		const auto& Fleet = Harvest.Fleets.FindChecked(Id);
		State.Stations[Id] = Fleet.Stations;
		State.Workers[Id] = Fleet.Workers;
		// Destruction can happen after this step's harvest phase.
		State.Stations[Id].RemoveAll([Registry](uint32 Site) { return !Registry->Find(Site); });
		State.Workers[Id].RemoveAll([Registry](uint32 Worker) { return !Registry->Find(Worker); });
		for (uint32 Worker : State.Workers[Id])
		{
			auto& Job = State.Jobs.Add(Worker, Harvest.Jobs.FindRef(Worker));
			if (Job.Target && !Registry->Find(Job.Target))
			{
				Job.Target = 0;
				Job.Elapsed = 0;
			}
		}
	}
	for (const auto& Pair : Harvest.Lines)
	{
		for (uint32 Worker : Pair.Value)
		{
			const auto* Job = State.Jobs.Find(Worker);
			if (Job && Job->Target == Pair.Key)
			{
				State.Lines.FindOrAdd(Pair.Key).Add(Worker);
			}
		}
	}
	if (!State.Transfer(Writer, Config, *Registry))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmProductionSnapshot::Restore(URealmProductionComponent& Target, const FRealmMatchConfig& Config,
	const TArray<uint8>& Bytes)
{
	if (!Ready(Target, Config) || !Target.Catalog || !Target.Harvest || Target.bClosed
		|| Target.Research.Num() != Config.Seats.Num())
	{
		return false;
	}
	const auto& Catalog = Target.Catalog->GetCatalog();
	const auto* Registry = Target.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	FMemoryReader Reader(Bytes, true);
	uint32 Version = 0;
	uint32 NextId = 0;
	int32 Count = 0;
	Reader << Version << NextId << Count;
	if (Reader.IsError() || (Version != 2 && Version != ProductionVersion) || !NextId || Count != Config.Seats.Num())
	{
		return false;
	}
	FSeatLedger Ledgers[MaxRealmSeats];
	TMap<uint8, FRealmResearch> Studies;
	for (const auto& Seat : Config.Seats)
	{
		const uint8 Id = Seat.SeatId;
		const auto* Fleet = Target.Harvest->Fleets.Find(Id);
		FName Code;
		if (!Target.Harvest->GetEconomy(Id) || !Fleet || !Definition(Reader, Code)
			|| Code != Seat.CivilizationId || Code != Fleet->Civilization)
		{
			return false;
		}
		auto& Ledger = Ledgers[Id];
		int32 Trips = 0;
		Reader << Ledger.Balance << Ledger.Income << Ledger.IncomeSteps << Ledger.NextTrip << Trips;
		// Version 2 only stored the total. Never attribute that balance to a guessed source.
		if (Version >= 3)
		{
			Reader << Ledger.Collected << Ledger.CoreIncome << Ledger.Refunded << Ledger.FullHistory;
		}
		if (Reader.IsError() || Ledger.Balance < 0 || Ledger.Income < 0 || Ledger.Income > MAX_int64 - MAX_int32
			|| Ledger.Collected < 0 || Ledger.Collected > Ledger.Income || Ledger.CoreIncome < 0
			|| Ledger.CoreIncome > Ledger.Income - Ledger.Collected || Ledger.FullHistory > 1
			|| (Ledger.FullHistory && Ledger.CoreIncome != Ledger.Income - Ledger.Collected)
			|| Ledger.Refunded < 0 || Ledger.Refunded > MAX_int64 - MAX_int32
			|| Ledger.IncomeSteps < 0 || Ledger.IncomeSteps >= 20 || !Ledger.NextTrip || Trips < 0
			|| Trips > (Reader.TotalSize() - Reader.Tell()) / 4)
		{
			return false;
		}
		uint32 Last = 0;
		for (int32 I = 0; I < Trips; ++I)
		{
			uint32 Trip = 0;
			Reader << Trip;
			if (Trip <= Last || Trip >= Ledger.NextTrip)
			{
				return false;
			}
			Ledger.Delivered.Add(Trip);
			Last = Trip;
		}
		int32 Age = 0;
		int32 Num = 0;
		Reader << Age << Num;
		if (Reader.IsError() || Num < 0 || Num > 12)
		{
			return false;
		}
		TArray<FName> Completed;
		for (int32 I = 0; I < Num; ++I)
		{
			if (!Definition(Reader, Completed.AddDefaulted_GetRef()))
			{
				return false;
			}
		}
		if (!Studies.Add(Id).Restore(Catalog, Code, Age, Completed))
		{
			return false;
		}
	}
	TMap<uint32, TArray<FRealmProductionJob>> Lines;
	TSet<uint32> JobIds;
	TSet<uint32> Deaths;
	TSet<FName> Pending[MaxRealmSeats];
	int32 Reserved[MaxRealmSeats] = {};
	int32 Sites = 0;
	Reader << Sites;
	if (Reader.IsError() || Sites < 0 || Sites > (Reader.TotalSize() - Reader.Tell()) / 8)
	{
		return false;
	}
	for (int32 I = 0; I < Sites; ++I)
	{
		uint32 Site = 0;
		int32 Num = 0;
		Reader << Site << Num;
		const auto* Building = Cast<ARealmBuilding>(Registry->Find(Site));
		if (!Building && Target.Civilization.IsValid())
		{
			for (const auto& Pair : Target.Civilization->Workshops.Camps)
			{
				if (Pair.Value.Id == Site && Pair.Value.Phase != ERealmCampPhase::Packing)
				{
					Building = Pair.Value.Workshop.Get();
					break;
				}
			}
		}
		const auto* Spec = Building ? Catalog.GetBuildings().Find(Building->GetDefinitionId()) : nullptr;
		if (Reader.IsError() || !Spec || Lines.Contains(Site) || Num <= 0 || Num > (Reader.TotalSize() - Reader.Tell()) / 36)
		{
			return false;
		}
		auto& Line = Lines.Add(Site);
		for (int32 J = 0; J < Num; ++J)
		{
			FRealmProductionJob Job;
			if (!JobFields(Reader, Job) || Job.Seat >= Count || Job.Seat != Building->GetOwnerSeat()
				|| Config.Seats[Job.Seat].CivilizationId != Spec->CivilizationId || !Job.Id || Job.Id >= NextId
				|| JobIds.Contains(Job.Id) || (Job.DeathId && Deaths.Contains(Job.DeathId))
				|| (!Job.Population && Pending[Job.Seat].Contains(Job.Definition))
				|| !ValidJob(Job, Catalog, Studies.FindChecked(Job.Seat), *Spec, J == 0))
			{
				return false;
			}
			JobIds.Add(Job.Id);
			if (Job.DeathId)
			{
				Deaths.Add(Job.DeathId);
			}
			if (!Job.Population)
			{
				Pending[Job.Seat].Add(Job.Definition);
			}
			if (Job.bReserved)
			{
				Reserved[Job.Seat] += Job.Population;
			}
			Line.Add(Job);
		}
	}
	FHarvestState State;
	if (!State.Transfer(Reader, Config, *Registry) || !Reader.AtEnd()
		|| State.Deposits.Num() != Target.Harvest->Deposits.Num())
	{
		return false;
	}
	for (const auto& Seat : Config.Seats)
	{
		const uint8 Id = Seat.SeatId;
		const auto& Ledger = Ledgers[Id];
		TSet<uint32> InTransit;
		for (uint32 Entity : Registry->OwnedIds(Id))
		{
			const auto* Actor = Registry->Find(Entity);
			if ((URealmHarvestComponent::CanHarvest(Actor->GetDefinitionId()) && !State.Workers[Id].Contains(Entity))
				|| (Actor->GetDefinitionId().ToString().EndsWith(TEXT("_B02")) && !State.Stations[Id].Contains(Entity)))
			{
				return false;
			}
		}
		for (uint32 Worker : State.Workers[Id])
		{
			const auto& Job = State.Jobs.FindChecked(Worker);
			if (Job.Trip && (Job.Trip >= Ledger.NextTrip || InTransit.Contains(Job.Trip)
				|| Algo::BinarySearch(Ledger.Delivered, Job.Trip) != INDEX_NONE
				|| Job.Amount > Studies.FindChecked(Id).CargoLimit()))
			{
				return false;
			}
			if (Job.Trip)
			{
				InTransit.Add(Job.Trip);
			}
		}
		if (Target.Population(Seat.SeatId) + Reserved[Seat.SeatId] > Studies.FindChecked(Seat.SeatId).Capacity())
		{
			return false;
		}
	}
	// No queue submission, refunds, completion callbacks or tech effects during restore.
	Target.NextId = NextId;
	Target.Lines = MoveTemp(Lines);
	Target.Research = MoveTemp(Studies);
	Target.Harvest->Jobs = MoveTemp(State.Jobs);
	Target.Harvest->Lines = MoveTemp(State.Lines);
	Target.Harvest->Deposits = MoveTemp(State.Deposits);
	for (const auto& Pair : State.Remaining)
	{
		CastChecked<ARealmDeposit>(Registry->Find(Pair.Key))->Remaining = Pair.Value;
	}
	auto& Rules = Target.GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	for (const auto& Seat : Config.Seats)
	{
		const uint8 Id = Seat.SeatId;
		const auto& Ledger = Ledgers[Id];
		auto* Wallet = Target.Harvest->GetEconomy(Id);
		Wallet->Balance = Ledger.Balance;
		Wallet->Income = Ledger.Income;
		Wallet->Collected = Ledger.Collected;
		Wallet->CoreIncome = Ledger.CoreIncome;
		Wallet->Refunded = Ledger.Refunded;
		Wallet->bFullHistory = Ledger.FullHistory != 0;
		Wallet->IncomeSteps = Ledger.IncomeSteps;
		Wallet->Delivered.Reset();
		Wallet->Delivered.Append(Ledger.Delivered);
		auto& Fleet = Target.Harvest->Fleets.FindChecked(Id);
		Fleet.NextTrip = Ledger.NextTrip;
		Fleet.Stations = MoveTemp(State.Stations[Id]);
		Fleet.Workers = MoveTemp(State.Workers[Id]);
		Rules.SetTier(Id, Target.Age(Id));
	}
	return true;
}
