#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "RealmMatchSetup.generated.h"

UCLASS()
class URealmMatchSetup : public UUserWidget
{
	GENERATED_BODY()

public:
	static FString MapTitle(FName Id);
	static FString FactionTitle(FName Id);
	static FString SpawnTitle(int32 Count, int32 Index);
	static FString DifficultyTitle(ERealmAIDifficulty Level);
	int32 SelectedSpawn() const { return SpawnIndex; }
	bool SelectDifficulty(ERealmAIDifficulty Level);
	FRealmMatchConfig SelectedConfig(int32 Seed) const;
	const FRealmLayoutData& Preview() const { return Layout; }
	void Open(class URealmBootMenu* Menu);
	UFUNCTION(BlueprintCallable, Category = Match)
	bool Launch(bool bEmerald, int32 Spawn);
	UFUNCTION(BlueprintCallable, Category = Match)
	bool SelectBattle(FName MapId, int32 Count, FName Civilization, int32 Spawn);
	UFUNCTION(BlueprintCallable, Category = Match)
	bool LaunchSelected();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TWeakObjectPtr<class URealmBootMenu> ParentMenu;
	FName Battlefield = URealmMatchTravel::DefaultMap();
	FName Faction = TEXT("FED");
	int32 SeatCount = 2;
	int32 SpawnIndex = INDEX_NONE;
	bool bLaunchFailed = false;
	FRealmLayoutData Layout;
	TWeakPtr<SWidget> MapWidget;
	ERealmAIDifficulty Difficulty = ERealmAIDifficulty::Normal;
	FReply Back();
	FReply Start();
};
