#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmPracticeBar.generated.h"

UCLASS()
class URealmPracticeBar : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
