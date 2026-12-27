#pragma once

#include "Engine/DataAsset.h"
#include "RealmLayout.generated.h"

UCLASS()
class GARDENOFREALMS_API URealmLayout : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = Layout)
	FName LayoutId;
	UPROPERTY(EditAnywhere, Category = Layout)
	double HalfExtent = 0.;
	UPROPERTY(EditAnywhere, Category = Layout)
	TArray<FVector> Starts;
	UPROPERTY(EditAnywhere, Category = Layout)
	TArray<FVector> NearMines;
	UPROPERTY(EditAnywhere, Category = Layout)
	TArray<FVector> Expansions;
	UPROPERTY(EditAnywhere, Category = Layout)
	TArray<FVector> RichMines;
};
