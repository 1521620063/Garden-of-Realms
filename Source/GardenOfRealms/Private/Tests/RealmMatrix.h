#pragma once

#include "Core/RealmTypes.h"

namespace RealmMatrix
{
	struct FRealmMatrixCase
	{
		FString Id;
		FString Combination;
		TArray<FString> Spawns;
		FString PlannedMatches;
		FString SeedRange;
		FRealmMatchConfig Config;
	};

	bool Load(TArray<FRealmMatrixCase>& Cases);
	bool ValidateMatrix(const TArray<FRealmMatrixCase>& Cases, FString& Invalid);
}
