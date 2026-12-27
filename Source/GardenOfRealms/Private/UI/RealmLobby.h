#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmLobby.generated.h"

UCLASS()
class URealmLobby : public UUserWidget
{
	GENERATED_BODY()

public:
	explicit URealmLobby(const FObjectInitializer& Initializer);
	void Open(class URealmBootMenu* Parent);
	void Refresh();
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	FReply Back();
	void ShowBrowser();
	void ShowRoom();
	uint8 Editing = MAX_uint8;
	TWeakObjectPtr<class URealmBootMenu> Menu;
	TWeakObjectPtr<class ARealmLobbyController> Controller;
	TWeakObjectPtr<class URealmLanSessionService> Service;
	TSharedPtr<class SVerticalBox> Content;
	UPROPERTY()
	TSubclassOf<class URealmSwapPanel> SwapClass;
	UPROPERTY(Transient)
	TObjectPtr<class URealmSwapPanel> ActiveSwap;
	FString Address;
	int32 Capacity = 2;
};
