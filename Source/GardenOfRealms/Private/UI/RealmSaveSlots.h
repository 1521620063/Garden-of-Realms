#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmSaveSlots.generated.h"

UCLASS()
class URealmSaveSlots : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open(class URealmBootMenu* Menu);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TWeakObjectPtr<class URealmBootMenu> ParentMenu;
	FText Notice;
	bool bLoading = false;
	void Cancel();
	void Load(bool bPrevious);
};
