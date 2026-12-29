#include "SaveGame/RealmProductionSnapshot.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmMatchRules.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 ProductionVersion = 1;

struct FSeatLedger
{
	int32 Balance = 0;
	int64 Income = 0;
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
	if (Writer.IsError())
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
	if (Reader.IsError() || Version != ProductionVersion || !NextId || Count != Config.Seats.Num())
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
		if (Reader.IsError() || Ledger.Balance < 0 || Ledger.Income < 0 || Ledger.Income > MAX_int64 - MAX_int32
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
	if (Reader.IsError() || !Reader.AtEnd())
	{
		return false;
	}
	for (const auto& Seat : Config.Seats)
	{
		if (Target.Population(Seat.SeatId) + Reserved[Seat.SeatId] > Studies.FindChecked(Seat.SeatId).Capacity())
		{
			return false;
		}
	}
	// No queue submission, refunds, completion callbacks or tech effects during restore.
	Target.NextId = NextId;
	Target.Lines = MoveTemp(Lines);
	Target.Research = MoveTemp(Studies);
	auto& Rules = Target.GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	for (const auto& Seat : Config.Seats)
	{
		const uint8 Id = Seat.SeatId;
		const auto& Ledger = Ledgers[Id];
		auto* Wallet = Target.Harvest->GetEconomy(Id);
		Wallet->Balance = Ledger.Balance;
		Wallet->Income = Ledger.Income;
		Wallet->IncomeSteps = Ledger.IncomeSteps;
		Wallet->Delivered.Reset();
		Wallet->Delivered.Append(Ledger.Delivered);
		Target.Harvest->Fleets.FindChecked(Id).NextTrip = Ledger.NextTrip;
		Rules.SetTier(Id, Target.Age(Id));
	}
	return true;
}
