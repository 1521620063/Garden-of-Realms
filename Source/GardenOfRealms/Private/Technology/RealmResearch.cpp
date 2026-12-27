#include "Technology/RealmResearch.h"

#include "Core/RealmCatalog.h"

int32 FRealmResearch::Capacity() const
{
	return 50 + 15 * (Age - 1);
}

bool FRealmResearch::Eligible(const FRealmTechnologyDefinition& Tech) const
{
	return Tech.Tier <= Age && !Completed.Contains(Tech.Id)
		&& (Tech.PriorId.IsNone() || Completed.Contains(Tech.PriorId));
}

void FRealmResearch::Complete(FName Id)
{
	if ((Age == 1 && Id == TEXT("Age2")) || (Age == 2 && Id == TEXT("Age3")))
	{
		++Age;
	}
	Completed.Add(Id);
}
