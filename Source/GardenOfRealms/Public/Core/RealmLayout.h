#pragma once

#include "Engine/DataAsset.h"
#include "RealmLayout.generated.h"

struct FRealmLayoutWoodland
{
	FVector Center;
	FVector Direction;
};

struct FRealmLayoutData
{
	double HalfExtent = 0.;
	TArray<FVector> Starts;
	TArray<FVector> NearMines;
	TArray<FVector> Expansions;
	TArray<FVector> RichMines;
	TArray<FRealmLayoutWoodland> Woodlands;
};

UCLASS()
class GARDENOFREALMS_API URealmLayout : public UDataAsset
{
	GENERATED_BODY()

public:
	static const URealmLayout* LoadForMatch(const struct FRealmMatchConfig& Config, FRealmLayoutData& OutLayout);
	bool Resolve(FName MapId, uint8 SeatCount, FRealmLayoutData& OutLayout) const;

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
