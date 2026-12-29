#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/RealmSidebar.h"
#include "RealmBuildPreview.generated.h"

class URealmCatalogAsset;
class ARealmPlayerController;

UCLASS()
class URealmBuildPreview : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open(const URealmCatalogAsset* Data);
	virtual TSharedRef<SWidget> RebuildWidget() override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	FRealmSidebar Sidebar;
	ERealmPanel Current = ERealmPanel::Base;
	FTimerHandle StateTimer;
	void UpdateState();
	void Activate(const FRealmSidebarItem& Item);
	TSharedRef<SWidget> BattlePanel();
	TSharedRef<SWidget> Choice(const FRealmSidebarItem& Item);
	FString Explanation(const FRealmSidebarItem& Item) const;
	bool bBattle = false;
	uint32 LastFacility = 0;
	UPROPERTY()
	TObjectPtr<const URealmCatalogAsset> Catalog;
	FString Status() const;
	TSharedRef<SWidget> Button(const FString& Title, FName Id);
};
