#include "UI/RealmResult.h"

#include "Commands/RealmPlayerController.h"
#include "Core/RealmGameState.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

FReply URealmResult::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Enter)
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmResult::RebuildWidget()
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* State = GetWorld() ? GetWorld()->GetGameState<ARealmGameState>() : nullptr;
	if (!State || !Player)
	{
		return SNullWidget::NullWidget;
	}
	const uint8 Seat = Player->GetSeatId();
	const FString Outcome = State->Drew(Seat) ? TEXT("平局") :
		State->Winner() == Seat ? TEXT("胜利") : TEXT("战败");
	const int32 Seconds = int32(State->TimePlayed(Seat) / 20);
	const FString Line = FString::Printf(TEXT("存活时间　%02d:%02d　　剩余席位　%d"), Seconds / 60, Seconds % 60, State->AliveCount());
	const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.008f,.024f,.032f,.97f)).Padding(48)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(Outcome))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 40)).ColorAndOpacity(FLinearColor(.98f,.73f,.37f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,22,0,32)
				[
					SNew(STextBlock).Text(FText::FromString(Line)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 18))
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder")
					.OnClicked_Lambda([this]()
					{
						UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("返回主菜单　Esc")))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 20)).ColorAndOpacity(FLinearColor(.36f,1.f,.79f))
					]
				]
			]
		];
}
