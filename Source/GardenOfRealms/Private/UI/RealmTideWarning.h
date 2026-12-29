#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmTideWarning.generated.h"

UCLASS()
class URealmTideWarning : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = Tide)
	TObjectPtr<class USoundWave> StationBell;

	UFUNCTION(BlueprintPure, Category = Tide)
	FString TideCaption() const { return Caption; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	void RefreshSignal();
	void UpdateBellVolume();
	TWeakObjectPtr<class UAudioComponent> ActiveBell;
	FTimerHandle SignalTimer;
	FString Caption;
	bool bOpen = false;
	bool bWarning = false;
	int32 Seconds = INDEX_NONE;
};
