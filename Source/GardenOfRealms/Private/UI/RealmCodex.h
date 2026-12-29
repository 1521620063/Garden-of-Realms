#pragma once

#include "Blueprint/UserWidget.h"
#include "RealmCodex.generated.h"

struct FRealmCodexEntry
{
	FString Title;
	FString Subtitle;
	FString Story;
	FName Civilization;
	FString Rules;
};

UCLASS()
class URealmCodex : public UUserWidget
{
	GENERATED_BODY()

public:
	void Populate(const class URealmCatalogAsset* Data);
	bool SelectEntry(int32 Index);
	const TArray<FRealmCodexEntry>& Entries() const { return Pages; }
	int32 SelectedIndex() const { return Current; }

	void Open(class URealmBootMenu* Menu, const class URealmCatalogAsset* Data);
	FReply Back();
	FReply Turn(int32 Direction);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TWeakObjectPtr<class URealmBootMenu> Parent;
	TWeakPtr<class SScrollBox> ReadingPane;
	TArray<FRealmCodexEntry> Pages;
	int32 Current = INDEX_NONE;
};
