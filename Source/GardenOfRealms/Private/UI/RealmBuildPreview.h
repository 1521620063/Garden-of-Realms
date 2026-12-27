#pragma once

#include "Blueprint/UserWidget.h"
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

private:
	UPROPERTY()
	TObjectPtr<const URealmCatalogAsset> Catalog;
	FString Status() const;
	TSharedRef<SWidget> Button(const FString& Title, FName Id);
};
