#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmMatchSetup.generated.h"

UCLASS()
class URealmMatchSetup : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open(class URealmBootMenu* Menu);
	UFUNCTION(BlueprintCallable, Category = Match)
	bool Launch(bool bEmerald, int32 Spawn);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TWeakObjectPtr<class URealmBootMenu> ParentMenu;
	bool bCourt = false;
	int32 Shore = INDEX_NONE;
	FReply Back();
	FReply Start();
};
