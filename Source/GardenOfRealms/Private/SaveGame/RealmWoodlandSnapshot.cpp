#include "Civilizations/RealmCivilizationComponent.h"

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmTypes.h"
#include "Engine/World.h"
#include "SaveGame/RealmSnapshotBounds.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Units/RealmUnit.h"

bool URealmCivilizationComponent::TransferWoodland(FArchive& Ar, int64 Step,
	TMap<uint32, FAmbush>& Ambushes, TMap<uint32, FRoot>& Timers) const
{
	const FRealmSnapshotBounds Bounds(GetWorld());
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(TEXT("EMR_A04")) : nullptr;
	uint32 Version = 1;
	int64 Saved = Step;
	Ar << Version << Saved;
	if (Ar.IsError() || Version != 1 || Step < 0 || Saved != Step || !Skill)
	{
		return false;
	}
	const int32 Delay = FMath::RoundToInt(Skill->CooldownS * 20.f);
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		auto Ids = Registry->OwnedIds(Seat);
		Ids.Sort();
		for (uint32 Id : Ids)
		{
			const auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			const bool bHunter = Unit && Unit->GetDefinitionId() == TEXT("EMR_U12");
			if (!Unit || (!bHunter && Unit->GetDefinitionId() != Skill->OwnerId))
			{
				continue;
			}
			uint32 SavedId = Id;
			uint8 Owner = Seat;
			uint8 Hunter = bHunter;
			Ar << SavedId << Owner << Hunter;
			if (Ar.IsError() || SavedId != Id || Owner != Seat || Hunter != uint8(bHunter))
			{
				return false;
			}
			if (bHunter)
			{
				const auto* Current = Hunters.Find(Id);
				if (Ar.IsSaving() && !Current)
				{
					return false;
				}
				// Movement can occur after the last check, so the actor location
				// cannot replace the previous position in the stillness test.
				FAmbush Entry = Ar.IsSaving() ? *Current : FAmbush{FVector::ZeroVector};
				auto& Point = Entry.Previous;
				Ar << Point.X << Point.Y << Point.Z << Entry.Still << Entry.Cooldown;
				if (Ar.IsError() || Point.ContainsNaN() || Point.GetAbsMax() > Bounds.PointLimit
					|| Entry.Still < 0 || Entry.Still > 60 || Entry.Cooldown < 0 || Entry.Cooldown > 160
					|| (Entry.Cooldown && Entry.Still > 160 - Entry.Cooldown))
				{
					return false;
				}
				if (Ar.IsLoading())
				{
					Ambushes.Add(Id, Entry);
				}
			}
			else
			{
				// Both counters tick together. The cooldown alone determines
				// whether the guard is still immobilized and protected.
				int32 Cooldown = RootCooldown(Id);
				Ar << Cooldown;
				if (Ar.IsError() || Cooldown < 0 || Cooldown > Delay)
				{
					return false;
				}
				const int32 Remaining = FMath::Max(0, FRoot{}.Remaining - (Delay - Cooldown));
				if (Ar.IsSaving() && RootSteps(Id) != Remaining)
				{
					return false;
				}
				if (Ar.IsLoading() && Cooldown)
				{
					Timers.Add(Id, FRoot{Remaining, Cooldown});
				}
			}
		}
	}
	return !Ar.IsError();
}

bool URealmCivilizationComponent::CaptureWoodland(int64 Step, TArray<uint8>& Out) const
{
	if (!bConfigured || GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	TMap<uint32, FAmbush> Ambushes;
	TMap<uint32, FRoot> Timers;
	if (!TransferWoodland(Writer, Step, Ambushes, Timers))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool URealmCivilizationComponent::RestoreWoodland(int64 ExpectedStep, const TArray<uint8>& Bytes)
{
	if (!bConfigured || GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	TMap<uint32, FAmbush> Ambushes;
	TMap<uint32, FRoot> Timers;
	FMemoryReader Reader(Bytes, true);
	if (!TransferWoodland(Reader, ExpectedStep, Ambushes, Timers) || !Reader.AtEnd())
	{
		return false;
	}
	Hunters = MoveTemp(Ambushes);
	Roots = MoveTemp(Timers);
	return true;
}
