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
	bool bOpenField = false;
	TArray<FVector> Rocks;
	TArray<FVector> Starts;
	TArray<FVector> NearMines;
	TArray<FVector> Expansions;
	TArray<FVector> RichMines;
	TArray<FRealmLayoutWoodland> Woodlands;

	static constexpr double RefineryOffset = 1300.;
	int32 MineSide(int32 Index) const
	{
		return Starts.IsValidIndex(Index) && NearMines.IsValidIndex(Index) && NearMines[Index].Y < Starts[Index].Y ? -1 : 1;
	}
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
