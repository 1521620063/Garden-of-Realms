#include "Core/RealmMatchTravel.h"
#include "Core/RealmMatchRules.h"

TOptional<FRealmMatchConfig> URealmMatchTravel::Consume(const FString& LevelName, bool bCatalogValid)
{
	TOptional<FRealmMatchConfig> Candidate = MoveTemp(Pending);
	Pending.Reset();
	if (!bCatalogValid || !Candidate || FRealmMatchRules::Validate(*Candidate) != ERealmConfigResult::Valid
		|| !LevelName.Equals(TEXT("L_") + Candidate->MapId.ToString(), ESearchCase::IgnoreCase))
	{
		return {};
	}
	return Candidate;
}
