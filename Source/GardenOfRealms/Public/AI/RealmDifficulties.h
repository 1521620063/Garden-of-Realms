#pragma once

#include "Core/RealmTypes.h"
#include "Engine/DataAsset.h"
#include "RealmDifficulties.generated.h"

USTRUCT()
struct FRealmAIProfile
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	int32 StrategySteps = 120;

	UPROPERTY(EditDefaultsOnly)
	int32 Fronts = 2;
};

UCLASS()
class GARDENOFREALMS_API URealmDifficulties : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly)
	FRealmAIProfile Easy{240, 1};

	UPROPERTY(EditDefaultsOnly)
	FRealmAIProfile Normal;

	UPROPERTY(EditDefaultsOnly)
	FRealmAIProfile Hard{60, 3};

	FRealmAIProfile Profile(ERealmAIDifficulty Level) const
	{
		return Level == ERealmAIDifficulty::Easy ? Easy : Level == ERealmAIDifficulty::Hard ? Hard : Normal;
	}
};
