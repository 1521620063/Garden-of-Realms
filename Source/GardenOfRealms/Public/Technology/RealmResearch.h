#pragma once

#include "CoreMinimal.h"

struct FRealmTechnologyDefinition;

struct GARDENOFREALMS_API FRealmResearch
{
	int32 Age = 1;
	TSet<FName> Completed;

	int32 Capacity() const;
	bool Eligible(const FRealmTechnologyDefinition& Tech) const;
	void Complete(FName Id);
};
