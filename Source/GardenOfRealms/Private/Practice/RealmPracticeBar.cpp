#include "Practice/RealmPracticeBar.h"

#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> URealmPracticeBar::RebuildWidget()
{
	const bool bBridge = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_NavTest");
	const FLinearColor Gold(.97f, .73f, .37f);
	const FLinearColor Ink(.012f, .03f, .032f, .92f);
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 17);
	return SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 24)
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Ink)
			.Padding(FMargin(24, 12))
			[
				SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
				.Text_Lambda([this]()
				{
					const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
					return Player ? FText::FromString(Player->GetSelectionMessage()) : FText::GetEmpty();
				})
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 24)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Ink)
			.Padding(FMargin(24, 12))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
					.Text(FText::FromString(bBridge ? TEXT("双层桥训练") : TEXT("操作训练场")))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36, 0)
				[
					SNew(STextBlock).Font(Font)
					.Text(FText::FromString(bBridge ? TEXT("框选后右键对岸　·　步兵走旧路　·　战车走桥面　·　S 停止") :
						TEXT("方向键平移　·　滚轮缩放　·　右键下令　·　A 攻击移动　S 停止　H 警戒")))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 36, 0)
				[
					SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
					.Text_Lambda([this]()
					{
						const auto* Camera = Cast<ARealmCameraPawn>(GetOwningPlayerPawn());
						const double Width = Camera ? Camera->GetViewExtent().Y / 50. : 0.;
						return FText::FromString(FString::Printf(TEXT("%.0f 米"), Width));
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 22, 0)
				[
					SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder")
					.OnClicked_Lambda([this, bBridge]()
					{
						UGameplayStatics::OpenLevel(this, bBridge ? TEXT("/Game/Maps/L_Practice") : TEXT("/Game/Maps/L_NavTest"));
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
						.Text(FText::FromString(bBridge ? TEXT("操作训练场") : TEXT("双层桥训练")))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder")
					.OnClicked_Lambda([this]()
					{
						UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font).Text(FText::FromString(TEXT("返回  Esc")))
					]
				]
			]
		];
}
