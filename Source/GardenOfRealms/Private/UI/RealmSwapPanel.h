#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmSwapPanel.generated.h"

UCLASS()
class URealmSwapPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetRequest(const FString& Text, bool bCanConfirm, bool bCanCancel, uint32 Id);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FString Prompt;
	bool bResponder = false;
	bool bRequester = false;
	uint32 RequestId = 0;
};
