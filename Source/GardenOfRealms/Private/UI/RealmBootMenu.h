#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmBootMenu.generated.h"

class URealmCatalogAsset;
class UTexture2D;

UCLASS()
class URealmBootMenu : public UUserWidget
{
	GENERATED_BODY()

public:
	explicit URealmBootMenu(const FObjectInitializer& Initializer);
	void Open(const URealmCatalogAsset* InCatalog);
	UFUNCTION(BlueprintCallable, Category = Match)
	void OpenSetup();
	UFUNCTION(BlueprintCallable, Category = Match)
	void ContinueOffline();
	static FText OfflineNotice(const FString& Slot);
	void CloseSetup();
	void OpenCodex();
	UFUNCTION(BlueprintCallable, Category = Match)
	void OpenLan();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	FReply Quit();
	FReply Practice();
	FText Notice;

	UPROPERTY()
	TObjectPtr<UTexture2D> Background;

	UPROPERTY(Transient)
	TObjectPtr<const URealmCatalogAsset> Catalog;

	UPROPERTY()
	TSubclassOf<class URealmMatchSetup> SetupClass;
	bool bInSetup = false;
	FSlateBrush Artwork;
	UPROPERTY()
	TSubclassOf<class URealmCodex> CodexClass;
};
