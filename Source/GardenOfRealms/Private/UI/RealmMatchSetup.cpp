#include "UI/RealmMatchSetup.h"

#include "Core/RealmMatchTravel.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "UI/RealmBootMenu.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void URealmMatchSetup::Open(URealmBootMenu* Menu)
{
	ParentMenu = Menu;
	SetIsFocusable(true);
	AddToViewport(5);
	GetOwningPlayer()->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

bool URealmMatchSetup::Launch(bool bEmerald, int32 Spawn)
{
	return GetGameInstance()->GetSubsystem<URealmMatchTravel>()->LaunchDuel(bEmerald, Spawn);
}

FReply URealmMatchSetup::Start()
{
	Launch(bCourt, Shore);
	return FReply::Handled();
}

FReply URealmMatchSetup::Back()
{
	if (ParentMenu.IsValid())
	{
		ParentMenu->CloseSetup();
	}
	RemoveFromParent();
	return FReply::Handled();
}

FReply URealmMatchSetup::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		return Back();
	}
	if (Event.GetKey() == EKeys::Enter)
	{
		return Start();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmMatchSetup::RebuildWidget()
{
	const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(243,202,137));
	const FLinearColor Ivory = FLinearColor::FromSRGBColor(FColor(255,248,224));
	const FLinearColor Ink(.008f,.022f,.034f);
	auto Label = [](const FString& Text, int32 Size, FLinearColor Tint)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size)).ColorAndOpacity(Tint);
	};
	const auto Content = SNew(SVerticalBox);
	Content->AddSlot().AutoHeight()[Label(TEXT("单机对战     /     双人会战"), 15, Gold)];
	Content->AddSlot().AutoHeight().Padding(0,8,0,4)[Label(TEXT("白鹭湾前哨"), 38, Ivory)];
	Content->AddSlot().AutoHeight()[Label(TEXT("守住己方核心，越过海峡摧毁对手的核心。"), 16, Ivory)];
	auto Options = [&](const TCHAR* Heading, bool bFaction)
	{
		Content->AddSlot().AutoHeight().Padding(0,28,0,10)[Label(Heading, 15, Gold)];
		const auto Row = SNew(SHorizontalBox);
		for (int32 I = 0; I < (bFaction ? 2 : 3); ++I)
		{
			const int32 Value = bFaction ? I : I - 1;
			const FString Option = bFaction ? (I ? TEXT("翡翠王庭") : TEXT("曙光联邦"))
				: (I == 0 ? TEXT("随机") : I == 1 ? TEXT("西岸") : TEXT("东岸"));
			const FLinearColor Accent = !bFaction ? Gold : I ? FLinearColor::FromSRGBColor(FColor(154,221,136))
				: FLinearColor::FromSRGBColor(FColor(82,226,255));
			auto Selected = [this, bFaction, Value]() { return (bFaction ? int32(bCourt) : Shore) == Value; };
			Row->AddSlot().FillWidth(1.f).Padding(I ? 6 : 0,0,0,0)
			[
				SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
				.OnClicked_Lambda([this, bFaction, Value]()
				{
					if (bFaction)
					{
						bCourt = Value != 0;
					}
					else
					{
						Shore = Value;
					}
					return FReply::Handled();
				})
				[
					SNew(SBorder).BorderImage(Brush).Padding(FMargin(10,14)).HAlign(HAlign_Center)
					.BorderBackgroundColor_Lambda([Selected, Accent]() { return FSlateColor(Selected() ? Accent : FLinearColor(.042f,.077f,.10f)); })
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 18))
						.ColorAndOpacity_Lambda([Selected, Ink, Ivory]() { return FSlateColor(Selected() ? Ink : Ivory); })
						.Text_Lambda([Selected, Option]() { return FText::FromString((Selected() ? TEXT("◆  ") : TEXT("")) + Option); })
					]
				]
			];
		}
		Content->AddSlot().AutoHeight()[Row];
	};
	Options(TEXT("选择文明"), true);
	Content->AddSlot().AutoHeight().Padding(0,10,0,0)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(Ivory)
		.Text_Lambda([this]() { return FText::FromString(bCourt ? TEXT("驮队沿林道加速，巨兽可搬迁工坊。") : TEXT("供能站可为工厂提速，或接入炮塔。")); })
	];
	Options(TEXT("出生位置"), false);
	Content->AddSlot().AutoHeight().Padding(0,18,0,30)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 16)).ColorAndOpacity(Ivory)
		.Text_Lambda([this]() { return FText::FromString(bCourt ? TEXT("对手　曙光联邦　·　普通电脑") : TEXT("对手　翡翠王庭　·　普通电脑")); })
	];
	Content->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0).OnClicked(FOnClicked::CreateUObject(this, &URealmMatchSetup::Start))
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Gold).HAlign(HAlign_Center).Padding(FMargin(24,14))
				[Label(TEXT("开始会战　Enter"), 18, Ink)]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(28,0,4,0)
		[
			SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").OnClicked(FOnClicked::CreateUObject(this, &URealmMatchSetup::Back))
			[Label(TEXT("返回　Esc"), 16, Ivory)]
		]
	];
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(102,36)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.007f,.02f,.032f,.95f)).Padding(38)
				[SNew(SBox).WidthOverride(470)[Content]]
			]
		];
}
