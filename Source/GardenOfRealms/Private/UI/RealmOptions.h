#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmOptions.generated.h"

UCLASS()
class URealmOptions : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open(class URealmBootMenu* Menu, class URealmPause* Battle = nullptr);
	bool HandleKey(FKey Key);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	enum class EPage { Input, Audio };
	EPage Page = EPage::Input;
	void Close();
	void Apply();
	TWeakObjectPtr<class URealmBootMenu> Parent;
	TWeakObjectPtr<class URealmPause> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<class URealmUserSettings> Draft;
	FName Capturing;
	FString Message;
};
