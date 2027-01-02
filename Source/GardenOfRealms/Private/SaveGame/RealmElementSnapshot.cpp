#include "Civilizations/RealmElementField.h"

#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Core/RealmTypes.h"
#include "Engine/World.h"
#include "SaveGame/RealmSnapshotBounds.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 ElementVersion = 1;
const FName ElementsByCode[] = {NAME_None, TEXT("ARC_A03"), TEXT("ARC_A04"), TEXT("ARC_A05"), TEXT("ARC_A08")};

bool TransferEffect(FArchive& Ar, FName& Effect)
{
	uint8 Code = 0;
	if (Ar.IsSaving())
	{
		while (Code < UE_ARRAY_COUNT(ElementsByCode) && ElementsByCode[Code] != Effect)
		{
			++Code;
		}
	}
	Ar << Code;
	if (Ar.IsError() || Code >= UE_ARRAY_COUNT(ElementsByCode))
	{
		return false;
	}
	Effect = ElementsByCode[Code];
	return true;
}
}

bool FRealmElementField::TransferElements(FArchive& Ar, int64 ExpectedStep)
{
	auto* World = Production->GetWorld();
	const FRealmSnapshotBounds Bounds(World);
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	uint32 Version = ElementVersion;
	Ar << Version << Clock;
	if (!Data || Ar.IsError() || Version != ElementVersion || Clock != ExpectedStep || Clock < 0 || Clock > MAX_int64 - MAX_int32)
	{
		return false;
	}

	// The match permits only one Council. Bind the pool to its surviving core
	// and derive capacity from live towers, even if the last tower was lost.
	uint8 Seat = MAX_uint8;
	TArray<uint32> Sites;
	for (uint8 Owner = 0; Owner < MaxRealmSeats; ++Owner)
	{
		for (uint32 Id : Registry->OwnedIds(Owner))
		{
			const FName Type = Registry->Find(Id)->GetDefinitionId();
			if (Type == TEXT("ARC_B01"))
			{
				Seat = Owner;
			}
			else if (Type == TEXT("ARC_B04"))
			{
				Sites.Add(Id);
			}
		}
	}
	Sites.Sort();
	uint8 SavedSeat = Seat;
	int32 Count = Sites.Num();
	int32 Pool = Energy(Seat);
	FName Previous = LastElement(Seat);
	Ar << SavedSeat << Count << Pool;
	if (!TransferEffect(Ar, Previous) || SavedSeat != Seat || Count != Sites.Num() || Pool < 0 || Pool > Count * 30
		|| (!Previous.IsNone() && !CostOf(Previous)) || (Seat == MAX_uint8 && (Count || !Previous.IsNone()))
		|| (Ar.IsSaving() && (Count != Towers.Num() || Capacity(Seat) != Count * 30)))
	{
		return false;
	}
	for (uint32 Site : Sites)
	{
		uint32 Id = Site;
		const auto* Tower = Towers.Find(Site);
		int32 Progress = Tower ? Tower->Progress : 0;
		Ar << Id << Progress;
		// Research may shorten the period after this step's tower update.
		if (Ar.IsError() || Id != Site || Registry->Find(Site)->GetOwnerSeat() != Seat || Progress < 0 || Progress >= 60
			|| (Ar.IsSaving() && (!Tower || Tower->Seat != Seat)))
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			Towers.Add(Id, FTower{Seat, Progress});
		}
	}
	if (Ar.IsLoading() && Seat != MAX_uint8)
	{
		Stored.Add(Seat, Pool);
		Limits.Add(Seat, Count * 30);
		if (!Previous.IsNone())
		{
			Last.Add(Seat, Previous);
		}
	}

	TArray<uint32> Ids;
	Ready.GenerateKeyArray(Ids);
	Ids.Sort();
	Count = Ids.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > 80 || (Seat == MAX_uint8 && Count))
	{
		return false;
	}
	uint32 LastId = 0;
	const auto& Catalog = Data->GetCatalog();
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		int64 Due = Ready.FindRef(Id);
		Ar << Id << Due;
		const auto* Actor = Registry->Find(Id);
		const auto* Unit = Actor ? Catalog.FindUnit(Actor->GetDefinitionId()) : nullptr;
		const auto* Skill = Unit ? Catalog.GetAbilities().Find(Unit->AbilityId) : nullptr;
		if (Ar.IsError() || Id <= LastId || !Skill || Actor->GetOwnerSeat() != Seat || Skill->OwnerId != Unit->Id
			|| Due <= 0 || Due > Clock + FMath::RoundToInt(Skill->CooldownS * 20.f))
		{
			return false;
		}
		LastId = Id;
		if (Ar.IsLoading())
		{
			Ready.Add(Id, Due);
		}
	}

	// The first intersecting rain field is consumed. Preserve order and the
	// original end step so that the last fire tick occurs exactly once.
	Count = Active.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > 65536 || (Seat == MAX_uint8 && Count)
		|| (Ar.IsLoading() && Count > (Ar.TotalSize() - Ar.Tell()) / 44))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		FRealmElementZone Zone = Ar.IsSaving() ? Active[I] : FRealmElementZone{};
		auto& Cell = Zone.Cell;
		uint8 Frozen = Zone.bFrozen;
		Ar << Cell.Center.X << Cell.Center.Y << Cell.Center.Z << Cell.Layer << Cell.Seat << Zone.Radius << Zone.End << Frozen;
		if (!TransferEffect(Ar, Zone.Effect) || Cell.Seat != Seat || Cell.Layer > Bounds.MaxLayer || Cell.Center.ContainsNaN()
			|| Cell.Center.GetAbsMax() > Bounds.PointLimit || Frozen > 1 || Zone.End <= Clock)
		{
			return false;
		}
		const bool bRain = Zone.Effect == TEXT("ARC_A03");
		const bool bFrost = Zone.Effect == TEXT("ARC_A04");
		const bool bFire = Zone.Effect == TEXT("ARC_A08");
		if ((!bRain && !bFrost && !bFire) || (Frozen && !bFrost) || Zone.End > Clock + (bRain ? 200 : 120)
			|| (bFire ? Zone.Radius != 500. : Zone.Radius != 800. && (!(bRain || Frozen) || Zone.Radius != 1000.)))
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			Zone.bFrozen = Frozen != 0;
			Active.Add(Zone);
		}
	}
	return !Ar.IsError();
}

bool FRealmElementField::CaptureElements(TArray<uint8>& Out) const
{
	if (!Production.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	auto Frame = *this;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Frame.TransferElements(Writer, Clock))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmElementField::RestoreElements(int64 ExpectedStep, const TArray<uint8>& Bytes)
{
	if (!Production.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FRealmElementField Frame;
	Frame.Configure(Production.Get());
	Frame.BindCombat(Combat.Get());
	FMemoryReader Reader(Bytes, true);
	if (!Frame.TransferElements(Reader, ExpectedStep) || !Reader.AtEnd())
	{
		return false;
	}
	*this = MoveTemp(Frame);
	return true;
}
