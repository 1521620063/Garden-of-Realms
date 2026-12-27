#pragma once

#include "Commands/RealmSelection.h"
#include "GameFramework/PlayerController.h"
#include "RealmPlayerController.generated.h"

class ARealmEntity;

UCLASS()
class GARDENOFREALMS_API ARealmPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual void FlushPressedKeys() override;
	void AssignSeat(uint8 InSeat);
	TArray<uint32> GetSelectedIds() const { return Selection.GetLiveIds(); }
	TOptional<FBox2D> GetDragRect() const;
	UFUNCTION(BlueprintCallable, Category = Selection)
	void SelectScreen(FVector2D Start, FVector2D End, bool bToggle, bool bSameType);
	UFUNCTION(BlueprintCallable, Category = Selection)
	void UseGroup(uint8 Index, bool bStore, double Time);
	UFUNCTION(BlueprintPure, Category = Selection)
	int32 GetSelectionCount() const { return GetSelectedIds().Num(); }
	FString GetSelectionMessage() const;

private:
	uint8 Seat = MAX_uint8;
	FRealmSelection Selection;
	TOptional<FVector2D> Press;
	FVector2D PreviousClick = FVector2D::ZeroVector;
	double LastClickTime = -1.;
	double LastGroupTime = -1.;
	uint8 LastGroup = MAX_uint8;
	FString GroupMessage;
};
