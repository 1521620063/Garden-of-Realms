#pragma once

#include "CoreMinimal.h"
#include "RealmHUDViewModel.generated.h"

struct FRealmProductionJob;
struct FRealmSeatView;

struct FRealmSelectionGroup
{
	FName Definition;
	int32 Count = 0;
	int32 Health = 0;
	int32 MaxHealth = 0;
};

UCLASS()
class GARDENOFREALMS_API URealmHUDViewModel : public UObject
{
	GENERATED_BODY()

public:
	void Refresh(const FRealmSeatView& View);
	FString Selection(const TArray<uint32>& Ids) const;
	TArray<FRealmSelectionGroup> Groups(const TArray<uint32>& Ids) const;
	static FString Blocker(const FRealmProductionJob& Job, bool bSwitching = false);
	static FString PowerHint(FName Facility, bool bPowered);

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Battle")
	FString Resources;
	FString Nation;
	FString Special;
	FLinearColor Accent = FLinearColor::White;
	FLinearColor SeatColor = FLinearColor::White;
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Battle")
	uint8 Seat = MAX_uint8;
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Battle")
	FName Civilization;

private:
	struct FMember
	{
		FName Definition;
		int32 Health;
		int32 MaxHealth;
	};
	TMap<uint32, FMember> Owned;
};
