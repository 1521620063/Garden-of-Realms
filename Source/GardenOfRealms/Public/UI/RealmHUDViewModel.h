#pragma once

#include "CoreMinimal.h"
#include "RealmHUDViewModel.generated.h"

struct FRealmProductionJob;
struct FRealmSeatView;

UCLASS()
class GARDENOFREALMS_API URealmHUDViewModel : public UObject
{
	GENERATED_BODY()

public:
	void Refresh(const FRealmSeatView& View);
	FString Selection(const TArray<uint32>& Ids) const;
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
	TMap<uint32, FName> Owned;
};
