#include "Technology/RealmResearch.h"

#include "Core/RealmCatalog.h"

int32 FRealmResearch::Capacity() const
{
	return 50 + 15 * (Age - 1);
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
