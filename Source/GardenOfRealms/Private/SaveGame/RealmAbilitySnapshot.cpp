#include "Combat/RealmAbilityResolver.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmMatchRules.h"
#include "Engine/World.h"
#include "SaveGame/RealmSnapshotBounds.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Units/RealmUnit.h"

namespace
{
bool EffectPoint(FArchive& Ar, FVector& Point, double Limit)
{
	Ar << Point.X << Point.Y << Point.Z;
	return !Ar.IsError() && !Point.ContainsNaN() && Point.GetAbsMax() <= Limit;
}

bool EffectCount(FArchive& Ar, int32& Count, int32 Limit)
{
	Ar << Count;
	return !Ar.IsError() && Count >= 0 && Count <= Limit
		&& (Ar.IsSaving() || Count <= (Ar.TotalSize() - Ar.Tell()) / 4);
}

// Only live recipients can be hit again. A pulse may outlive its source.
bool TransferRecipients(FArchive& Ar, TSet<uint32>& Set, const URealmEntityRegistry& Registry,
	const FRealmMatchConfig& Config, FName Faction, bool bFriendly)
{
	auto Ids = Set.Array();
	Ids.RemoveAll([&](uint32 Id) { return !Registry.Find(Id); });
	Ids.Sort();
	int32 Count = Ids.Num();
	if (!EffectCount(Ar, Count, MaxRealmSeats * 80))
	{
		return false;
	}
	uint32 Previous = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Ids[I] : 0;
		Ar << Id;
		const auto* Unit = Cast<ARealmUnit>(Registry.Find(Id));
		if (Ar.IsError() || Id <= Previous || !Unit || !Config.Seats.IsValidIndex(Unit->GetOwnerSeat())
			|| (Config.Seats[Unit->GetOwnerSeat()].CivilizationId == Faction) != bFriendly)
		{
			return false;
		}
		Previous = Id;
		if (Ar.IsLoading())
		{
			Set.Add(Id);
		}
	}
	return true;
}
}

bool FRealmAbilityResolver::TransferAbilities(FArchive& Ar, const FRealmMatchConfig& Config, int64 Step)
{
	const auto* World = Production->GetWorld();
	const FRealmSnapshotBounds Bounds(World);
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	uint32 Version = 1;
	int32 Seats = Config.Seats.Num();
	Ar << Version << Clock << Seats;
	if (!Data || Ar.IsError() || Version != 1 || Clock != Step || Step < 0 || Step > MAX_int64 - MAX_int32
		|| Seats != Config.Seats.Num() || FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid)
	{
		return false;
	}
	const auto& Skills = Data->GetCatalog().GetAbilities();
	const FName Codes[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
	auto Owns = [&](uint8 Seat, FName Code)
	{
		return Config.Seats.IsValidIndex(Seat) && Config.Seats[Seat].CivilizationId == Code;
	};
	for (int32 I = 0; I < Seats; ++I)
	{
		const auto& Seat = Config.Seats[I];
		uint8 Code = 0;
		while (Code < UE_ARRAY_COUNT(Codes) && Codes[Code] != Seat.CivilizationId)
		{
			++Code;
		}
		Ar << Code;
		if (Ar.IsError() || Code >= UE_ARRAY_COUNT(Codes) || !Owns(I, Codes[Code]) || Seat.SeatId != I
			|| Seat.ControllerKind != (I ? ERealmControllerKind::AI : ERealmControllerKind::Human))
		{
			return false;
		}
		auto Ids = Registry->OwnedIds(I);
		Ids.Sort();
		for (uint32 Id : Ids)
		{
			const auto Type = Registry->Find(Id)->GetDefinitionId();
			const auto Ultimate = UltimateFor(Type);
			const auto* Spec = ReconFor(Type);
			if (Ultimate.IsNone() && !Spec)
			{
				continue;
			}
			uint32 SavedId = Id;
			Ar << SavedId;
			const auto* Skill = Skills.Find(Spec ? Spec->Skill : Ultimate);
			if (Ar.IsError() || SavedId != Id || !Skill || Skill->CivilizationId != Seat.CivilizationId)
			{
				return false;
			}
			if (!Spec)
			{
				int64 Start = Started.FindRef(Id);
				Ar << Start;
				if (Ar.IsError() || Start < 0 || Start > Clock || (Ar.IsSaving() && !Started.Contains(Id)))
				{
					return false;
				}
				if (Ar.IsLoading())
				{
					Started.Add(Id, Start);
				}
				continue;
			}
			// Firing can end concealment before its cooldown expires.
			int32 Active = ReconSteps(Id);
			int32 Ready = ReconCooldown(Id);
			Ar << Active << Ready;
			const int32 Delay = FMath::RoundToInt(Skill->CooldownS * 20.f);
			const int32 Expected = FMath::Max(0, Spec->Duration - (Delay - Ready));
			if (Ar.IsError() || Ready < 0 || Ready > Delay || (Ready && Delay - Ready > Clock)
				|| (Active != Expected && (Spec->Radius || Active != 0)))
			{
				return false;
			}
			if (Ar.IsLoading() && Ready)
			{
				Recon.Add(Id, FReconState{Clock + Active, Clock + Ready, Spec->Radius});
			}
		}
	}

	int32 Count = Fields.Num();
	if (!EffectCount(Ar, Count, 4096))
	{
		return false;
	}
	TSet<uint32> Sources;
	for (int32 I = 0; I < Count; ++I)
	{
		auto& Field = Ar.IsSaving() ? Fields[I] : Fields.Add_GetRef(FField{});
		Ar << Field.Source << Field.Effect << Field.Steps;
		const auto* Source = Cast<ARealmUnit>(Registry->Find(Field.Source));
		const bool bMark = Field.Effect == Jam || Field.Effect == Roar;
		const FName Type = Source ? Source->GetDefinitionId() : FName(Field.Effect == Jam ? TEXT("FED_U13") : TEXT("EMR_U06"));
		const auto* Spec = FieldFor(Type);
		const auto* Skill = Spec ? Skills.Find(Spec->Skill) : nullptr;
		if (Ar.IsError() || !Field.Source || Sources.Contains(Field.Source) || !Skill || Spec->Effect != Field.Effect
			|| Field.Steps <= 0 || Field.Steps > Spec->Duration || (!Source && (!bMark || Registry->Find(Field.Source)))
			|| (Source && !Owns(Source->GetOwnerSeat(), Skill->CivilizationId))
			|| !Config.Seats.ContainsByPredicate([&](const auto& Seat) { return Seat.CivilizationId == Skill->CivilizationId; }))
		{
			return false;
		}
		Sources.Add(Field.Source);
		Field.Radius = Spec->Radius;
		if (bMark && !TransferRecipients(Ar, Field.Marked, *Registry, Config, Skill->CivilizationId, Field.Effect == Roar))
		{
			return false;
		}
	}

	TArray<uint32> Targets;
	Corrosion.GenerateKeyArray(Targets);
	Targets.Sort();
	Count = Targets.Num();
	if (!EffectCount(Ar, Count, 65536))
	{
		return false;
	}
	uint32 Previous = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Targets[I] : 0;
		auto Status = Corrosion.FindRef(Id);
		Ar << Id << Status.Owner << Status.Next << Status.Until;
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Id));
		if (Ar.IsError() || Id <= Previous || !Site || !Owns(Status.Owner, TEXT("NGT")) || Site->GetOwnerSeat() == Status.Owner
			|| Status.Next <= Clock || Status.Next > Clock + 20 || Status.Until <= Clock || Status.Until > Clock + 120)
		{
			return false;
		}
		Previous = Id;
		if (Ar.IsLoading())
		{
			Corrosion.Add(Id, Status);
		}
	}

	Count = Nightfalls.Num();
	if (!EffectCount(Ar, Count, 4096))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		auto& Zone = Ar.IsSaving() ? Nightfalls[I] : Nightfalls.Add_GetRef(FNightfall{});
		Ar << Zone.Owner << Zone.Layer << Zone.Until;
		if (!EffectPoint(Ar, Zone.Center, Bounds.PointLimit) || !Owns(Zone.Owner, TEXT("NGT")) || Zone.Layer > Bounds.MaxLayer
			|| !FMath::IsNearlyZero(Zone.Center.Z, .01) || Zone.Until <= Clock || Zone.Until > Clock + NightfallDuration)
		{
			return false;
		}
	}

	// Preserve strike order and the next impact location, even after the
	// aircraft or dragon moves away. Damage and geometry come from the rules.
	Count = Salvos.Num();
	if (!EffectCount(Ar, Count, 4096))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		auto& Run = Ar.IsSaving() ? Salvos[I] : Salvos.Add_GetRef(FSalvo{});
		auto& Area = Run.Area;
		Ar << Run.Owner << Run.Layer << Run.Next << Area.Pulses;
		const bool bAsh = Owns(Run.Owner, TEXT("NGT"));
		const bool bBombs = Owns(Run.Owner, TEXT("FED"));
		const auto* Spec = BurstFor(bAsh ? TEXT("NGT_U15") : bBombs ? TEXT("FED_U11") : TEXT("TAI_U08"));
		Run.Interval = bAsh ? 20 : FRealmGroundBurst::SalvoInterval;
		if (!Spec || (!bAsh && !bBombs && !Owns(Run.Owner, TEXT("TAI"))) || Run.Layer > Bounds.MaxLayer
			|| Run.Next <= Clock || Run.Next > Clock + Run.Interval || Area.Pulses <= 0
			|| Area.Pulses > (bAsh ? 5 : FRealmGroundBurst::SalvoCount)
			|| (Ar.IsSaving() && Area.Ability != Spec->Skill)
			|| !EffectPoint(Ar, Area.Center, Bounds.PointLimit) || !EffectPoint(Ar, Run.Stride, Bounds.PointLimit)
			|| !EffectPoint(Ar, Area.Forward, Bounds.PointLimit)
			|| !FMath::IsNearlyZero(Area.Center.Z, .01) || Run.Stride.Z != 0. || Area.Forward.Z != 0.
			|| (bAsh ? !Area.Forward.IsUnit() : !Area.Forward.IsZero())
			|| (bBombs ? !FMath::IsNearlyEqual(Run.Stride.Size(), 2. * Spec->Radius, .001) : !Run.Stride.IsZero()))
		{
			return false;
		}
		Area.Ability = Spec->Skill;
		Area.Radius = Spec->Radius;
		Run.Damage = bAsh ? 20 : Spec->Damage;
	}

	Count = Casts.Num();
	if (!EffectCount(Ar, Count, 4096))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		auto& Event = Ar.IsSaving() ? Casts[I] : Casts.Add_GetRef(FCast{});
		auto& Area = Event.Area;
		Ar << Event.Owner << Event.Next << Area.Pulses;
		if (!EffectPoint(Ar, Area.Center, Bounds.PointLimit) || !Config.Seats.IsValidIndex(Event.Owner))
		{
			return false;
		}
		const auto Code = Config.Seats[Event.Owner].CivilizationId;
		const FName Ability = UltimateFor(FName(*(Code.ToString() + TEXT("_B12"))));
		const auto* Skill = Skills.Find(Ability);
		const auto Effect = AreaUltimate(Ability, *Production.Get(), Event.Owner);
		const bool bHeal = Code == TEXT("EMR");
		if (!Skill || (Ar.IsSaving() && Area.Ability != Ability) || Area.Pulses <= 0 || Area.Pulses > Effect.Pulses
			|| Event.Next <= Clock || Event.Next > Clock + (bHeal ? 20 : FMath::RoundToInt(Skill->TelegraphS * 20.f)))
		{
			return false;
		}
		Area.Ability = Ability;
		Area.Radius = Effect.RadiusCm;
		Event.Damage = Effect.Damage;
		Event.bHitsAir = Effect.bHitsAir;

		// A fallen core can never be rebuilt. Its entry can be discarded.
		TArray<uint32> Cores;
		Event.Spent.GenerateKeyArray(Cores);
		Cores.RemoveAll([&](uint32 Id) { return !Registry->Find(Id); });
		Cores.Sort();
		int32 Number = Cores.Num();
		if (!EffectCount(Ar, Number, Seats - 1))
		{
			return false;
		}
		Previous = 0;
		for (int32 Index = 0; Index < Number; ++Index)
		{
			uint32 Id = Ar.IsSaving() ? Cores[Index] : 0;
			int32 Used = Event.Spent.FindRef(Id);
			Ar << Id << Used;
			const auto* Site = Cast<ARealmBuilding>(Registry->Find(Id));
			if (Ar.IsError() || Id <= Previous || !Site || Site->GetOwnerSeat() == Event.Owner
				|| !Site->GetDefinitionId().ToString().EndsWith(TEXT("_B01")) || Used <= 0
				|| Used > Site->GetMaxHealth() / 4 || Used > (Effect.Pulses - Area.Pulses) * Effect.Damage)
			{
				return false;
			}
			Previous = Id;
			if (Ar.IsLoading())
			{
				Event.Spent.Add(Id, Used);
			}
		}
	}
	return TransferRecipients(Ar, Wards, *Registry, Config, TEXT("EMR"), true) && !Ar.IsError();
}

bool FRealmAbilityResolver::CaptureAbilities(const FRealmMatchConfig& Config, TArray<uint8>& Out) const
{
	if (!Production.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	auto Frame = *this;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Frame.TransferAbilities(Writer, Config, Clock))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmAbilityResolver::RestoreAbilities(const FRealmMatchConfig& Config, int64 Step, const TArray<uint8>& Bytes)
{
	if (!Production.IsValid() || Production->GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	FRealmAbilityResolver Frame;
	Frame.Configure(Production.Get());
	FMemoryReader Reader(Bytes, true);
	if (!Frame.TransferAbilities(Reader, Config, Step) || !Reader.AtEnd())
	{
		return false;
	}
	*this = MoveTemp(Frame);
	return true;
}
