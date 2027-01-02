#include "Technology/RealmResearch.h"

#include "Core/RealmCatalog.h"

int32 FRealmResearch::Capacity() const
{
	return 50 + 15 * (Age - 1);
}

void FRealmResearch::ApplyHealth(FName Definition, int32 Base, int32 Rank, int32& Health, int32& MaxHealth) const
{
	if (Base <= 0 || MaxHealth <= 0)
	{
		return;
	}
	int32 Percent = 100;
	if (HasCompleted(TEXT("FED_T07")) && (Definition == TEXT("FED_U03") || Definition == TEXT("FED_U04") || Definition == TEXT("FED_U05")))
	{
		Percent = 110;
	}
	else if (HasCompleted(TEXT("FED_T08")) && (Definition == TEXT("FED_B02") || Definition == TEXT("FED_B07")))
	{
		Percent = 125;
	}
	else if (HasCompleted(TEXT("NGT_T07")) && (Definition == TEXT("NGT_U03") || Definition == TEXT("NGT_U04")))
	{
		Percent = 115;
	}
	else if (HasCompleted(TEXT("NGT_T08")) && (Definition == TEXT("NGT_B04") || Definition == TEXT("NGT_B11")))
	{
		Percent = 120;
	}
	else if (Rank > 0 && HasCompleted(TEXT("TAI_T07")))
	{
		Percent = 110;
	}
	// Rank and research are independent multipliers. Round once, then preserve the health fraction.
	const int64 Weighted = int64(Base) * Percent * (100 + 10 * FMath::Clamp(Rank, 0, 2));
	const int32 Limit = FMath::Min<int64>((Weighted + 5000) / 10000, MAX_int32);
	if (Limit != MaxHealth)
	{
		Health = Health > 0 ? FMath::Max<int32>(1, (int64(Health) * Limit + MaxHealth / 2) / MaxHealth) : 0;
		MaxHealth = Limit;
	}
}

double FRealmResearch::WeaponRange(FName Definition, double BaseCm, bool bInWoodland) const
{
	return ResolveWeaponRange(Definition, BaseCm, bInWoodland, [this](FName Id) { return HasCompleted(Id); });
}

double FRealmResearch::ResolveWeaponRange(FName Definition, double BaseCm, bool bInWoodland, TFunctionRef<bool(FName)> HasTech)
{
	if (Definition == TEXT("EMR_U03") && bInWoodland && HasTech(TEXT("EMR_T04")))
	{
		return BaseCm + 300.;
	}
	if ((Definition == TEXT("FED_U11") || Definition == TEXT("FED_U14")) && HasTech(TEXT("FED_T06")))
	{
		return BaseCm + 300.;
	}
	return Definition == TEXT("FED_B09") && HasTech(TEXT("FED_T09")) ? BaseCm + 400. : BaseCm;
}

int32 FRealmResearch::CargoLimit() const
{
	if (HasCompleted(TEXT("FED_T02")))
	{
		return 120;
	}
	if (HasCompleted(TEXT("TAI_T02")))
	{
		return 125;
	}
	if (HasCompleted(TEXT("EMR_T02")))
	{
		return 115;
	}
	return HasCompleted(TEXT("NGT_T02")) ? 130 : 100;
}

int32 FRealmResearch::LoadSteps(bool bBySpring) const
{
	if (bBySpring && HasCompleted(TEXT("EMR_T03")))
	{
		return 84;
	}
	return HasCompleted(TEXT("ARC_T01")) ? 100 : 120;
}

int32 FRealmResearch::UnloadSteps(FName Civilization) const
{
	if (HasCompleted(TEXT("FED_T03")))
	{
		return 20;
	}
	return Civilization == TEXT("ARC") || HasCompleted(TEXT("EMR_T02")) ? 30 : 40;
}

bool FRealmResearch::Eligible(const FRealmTechnologyDefinition& Tech) const
{
	return Tech.Tier <= Age && !Completed.Contains(Tech.Id)
		&& (Tech.PriorId.IsNone() || Completed.Contains(Tech.PriorId));
}

bool FRealmResearch::Complete(FName Id, const FRealmCatalog& Catalog)
{
	if ((Age == 1 && Id == TEXT("Age2")) || (Age == 2 && Id == TEXT("Age3")))
	{
		++Age;
		return true;
	}
	const auto* Tech = Catalog.GetTechnologies().Find(Id);
	if (!Tech || !Eligible(*Tech))
	{
		return false;
	}
	Completed.Add(Id);
	return true;
}

bool FRealmResearch::Restore(const FRealmCatalog& Catalog, FName Civilization, int32 SavedAge, const TArray<FName>& Technologies)
{
	if (SavedAge < 1 || SavedAge > 3 || Technologies.Num() > 12
		|| !Catalog.FindBuilding(FName(*(Civilization.ToString() + TEXT("_B01")))))
	{
		return false;
	}
	// Snapshots are unordered. Validate the complete prerequisite set before replacing anything.
	FRealmResearch Restored;
	Restored.Age = SavedAge;
	Restored.Completed.Append(Technologies);
	if (Restored.Completed.Num() != Technologies.Num())
	{
		return false;
	}
	for (FName Id : Technologies)
	{
		const auto* Tech = Catalog.GetTechnologies().Find(Id);
		if (!Tech || Tech->CivilizationId != Civilization || Tech->Tier > SavedAge
			|| (!Tech->PriorId.IsNone() && !Restored.HasCompleted(Tech->PriorId)))
		{
			return false;
		}
	}
	*this = MoveTemp(Restored);
	return true;
}
