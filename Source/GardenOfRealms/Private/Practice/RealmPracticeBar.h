#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/RealmHUDViewModel.h"
#include "RealmPracticeBar.generated.h"

UCLASS()
class URealmPracticeBar : public UUserWidget
{
	GENERATED_BODY()

public:
	static void Open(class ARealmPlayerController* Player, bool bBattle);
	const class URealmHUDViewModel* Model() const { return HUD; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Battle")
	TObjectPtr<class URealmHUDViewModel> HUD;
	FTimerHandle RefreshTimer;
	void RefreshHUD();
	void UpdateGroups();
	TSharedRef<SWidget> GroupPanel();
	TWeakPtr<class SScrollBox> GroupStrip;
	TArray<FRealmSelectionGroup> Rows;
	bool bHasUnits = false;
	TSharedRef<SWidget> BattleSummary();
	TSharedRef<SWidget> BattleTips();
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
