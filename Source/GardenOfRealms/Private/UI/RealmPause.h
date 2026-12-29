#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmPause.generated.h"

UCLASS()
class URealmPause : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open();
	void Dismiss();
	UFUNCTION(BlueprintCallable, Category = Match)
	void Resume();
	UFUNCTION(BlueprintCallable, Category = Match)
	void OpenOptions();
	void ReturnFromOptions();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	bool bPausedHere = false;
	FText SaveNotice;
	TWeakObjectPtr<class URealmOptions> Options;
};
