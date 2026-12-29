#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmResult.generated.h"

UCLASS()
class URealmResult : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = Match)
	bool Rematch();
	void ExitResult();
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
};
