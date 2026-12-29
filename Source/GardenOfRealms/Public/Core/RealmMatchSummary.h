#pragma once

#include "CoreMinimal.h"

class ARealmGameState;

struct GARDENOFREALMS_API FRealmMatchSummary
{
	FString Outcome;
	FString LossOrder;
	TMap<uint8, int64> SurvivalSteps;
	int32 Winner = INDEX_NONE;
	bool bDraw = false;
};

GARDENOFREALMS_API FRealmMatchSummary BuildSummary(const ARealmGameState& State);
