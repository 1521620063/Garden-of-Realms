#include "Practice/RealmPracticeBar.h"

#include "Camera/RealmCameraPawn.h"
#include "Economy/RealmHarvestComponent.h"
#include "Economy/RealmEconomyComponent.h"
#include "GameFramework/GameModeBase.h"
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
	const bool bRecon = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_ScoutTest");
	const bool bBuild = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_BuildTest");
	const bool bQuarry = bBuild || UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_HarvestTest");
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
					.Text(FText::FromString(bBuild ? TEXT("基地训练场") : bRecon ? TEXT("侦察训练场") : bQuarry ? TEXT("采集训练场") : bBridge ? TEXT("双层桥训练") : TEXT("操作训练场")))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36, 0)
				[
					SNew(STextBlock).Font(Font)
					.Text(FText::FromString(bBuild ? TEXT("右栏施工　·　点选建筑生产　·　右键设集结点") :
						bRecon ? TEXT("侦察车向东移动　·　视野 24 米　·　探隐 8 米　·　灰框为旧影") :
						bQuarry ? TEXT("框选金顶采晶车　·　右键晶矿　·　S 停止") :
						bBridge ? TEXT("框选后右键对岸　·　步兵走旧路　·　战车走桥面　·　S 停止") :
						TEXT("方向键平移　·　滚轮缩放　·　右键下令　·　A 攻击移动　S 停止　H 警戒")))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 36, 0)
				[
					SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
					.Text_Lambda([this, bQuarry]()
					{
						if (bQuarry)
						{
							const auto* Mode = GetWorld()->GetAuthGameMode();
							const auto* Mine = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
							if (Mine && Mine->GetEconomy(0))
							{
								if (Mine->NeedsStation(0))
								{
									return FText::FromString(TEXT("请重建处理站"));
								}
								int32 Cargo = 0;
								for (uint32 Worker : Mine->GetWorkers(0))
								{
									Cargo += Mine->Cargo(Worker);
								}
								return FText::FromString(FString::Printf(TEXT("庭晶 %d　·　在途 %d"), Mine->GetEconomy(0)->GetBalance(), Cargo));
							}
						}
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
