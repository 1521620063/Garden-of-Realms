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
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	virtual void NativeDestruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	enum class EPage { Input, Audio, Display, Access };
	EPage Page = EPage::Input;
	struct FDisplayChoice
	{
		FIntPoint Size;
		EWindowMode::Type Mode;
		bool operator==(const FDisplayChoice&) const = default;
	};
	TArray<FDisplayChoice> Displays;
	int32 DisplayIndex = 0;
	int32 OriginalIndex = 0;
	double RevertAt = 0;
	void CollectDisplays();
	void RequestDisplay(int32 Index);
	void RestoreDisplay();
	void Close();
	void Apply();
	TWeakObjectPtr<class URealmBootMenu> Parent;
	TWeakObjectPtr<class URealmPause> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<class URealmUserSettings> Draft;
	FName Capturing;
	FString Message;
};
