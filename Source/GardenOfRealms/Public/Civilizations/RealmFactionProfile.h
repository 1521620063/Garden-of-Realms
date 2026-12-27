#pragma once

#include "Engine/DataAsset.h"
#include "RealmFactionProfile.generated.h"

UCLASS(BlueprintType)
class GARDENOFREALMS_API URealmFactionProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = Civilization)
	FName CivilizationId;
	UPROPERTY(EditAnywhere, Category = Civilization)
	TArray<FName> Orders;
	UPROPERTY(EditAnywhere, Category = Civilization)
	FString MechanicName;
};
