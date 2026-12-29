#include "UI/RealmOptions.h"

#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmPause.h"
#include "UI/RealmUserSettings.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void URealmOptions::Open(URealmBootMenu* Menu, URealmPause* Battle)
{
	Parent = Menu;
	PauseMenu = Battle;
	Draft = NewObject<URealmUserSettings>(GetGameInstance());
	Draft->Options = URealmUserSettings::For(GetWorld());
	SetIsFocusable(true);
	AddToViewport(Battle ? 7 : 5);
	GetOwningPlayer()->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

void URealmOptions::Close()
{
	RemoveFromParent();
	if (Parent.IsValid())
	{
		Parent->CloseSetup();
	}
	else if (PauseMenu.IsValid())
	{
		PauseMenu->ReturnFromOptions();
	}
}

void URealmOptions::Apply()
{
	if (!Capturing.IsNone())
	{
		Message = TEXT("请先选择按键，或按 Esc 取消改键。");
		return;
	}
	if (!Draft->SaveOptions(URealmUserSettings::LocalPath()))
	{
		Message = TEXT("设置保存失败，请检查本地存储空间。");
		return;
	}
	GetGameInstance()->GetSubsystem<URealmUserSettings>()->Options = Draft->Options;
	Close();
}

bool URealmOptions::HandleKey(FKey Key)
{
	if (Capturing.IsNone())
	{
		if (Key != EKeys::Escape)
		{
			return false;
		}
		Close();
		return true;
	}
	if (Key == EKeys::Escape)
	{
		Message = TEXT("已取消改键，原按键保留。");
	}
	else if (!Draft->TryBind(Capturing, Key))
	{
		Message = Draft->Options.IsCommand(Key) ? TEXT("按键已被占用，请换一个字母，或按 Esc 取消。")
			: TEXT("请按字母键。W、D 用于镜头移动，Esc 取消。");
		return true;
	}
	else
	{
		Message = TEXT("按键已调整，保存后生效。");
	}
	Capturing = NAME_None;
	return true;
}

FReply URealmOptions::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.IsRepeat() && (Event.GetKey() == EKeys::Escape || !Capturing.IsNone()))
	{
		return FReply::Handled();
	}
	return HandleKey(Event.GetKey()) ? FReply::Handled() : Super::NativeOnPreviewKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmOptions::RebuildWidget()
{
	if (!Draft)
	{
		return SNullWidget::NullWidget;
	}
	const auto Gold = FLinearColor::FromSRGBColor({247,208,142});
	const auto Cream = FLinearColor::FromSRGBColor({248,245,230});
	auto Label = [Cream](const FString& Text)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 18))
			.Text(FText::FromString(Text)).ColorAndOpacity(Cream);
	};
	auto Button = [Gold](FName Tag, TAttribute<FText> Text, TFunction<void()> Run)
	{
		return SNew(SButton).Tag(Tag).ButtonStyle(FCoreStyle::Get(), "NoBorder")
			.ContentPadding(FMargin(16,7)).HAlign(HAlign_Center)
			.OnClicked_Lambda([Run]() { Run(); return FReply::Handled(); })
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 17))
				.Text(Text).ColorAndOpacity(Gold)
			];
	};
	const auto List = SNew(SVerticalBox);
	List->AddSlot().AutoHeight().Padding(0,0,0,8)
	[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 30)).Text(FText::FromString(TEXT("设置"))).ColorAndOpacity(Gold)];
	List->AddSlot().AutoHeight().Padding(0,0,0,16)[Label(TEXT("指挥与镜头　 /　 选择指令后按下新的字母键"))];
	auto Row = [&](const TCHAR* Name, TSharedRef<SWidget> Control)
	{
		List->AddSlot().AutoHeight().Padding(0,3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Name)]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(220)[Control]]
		];
	};
	auto Bind = [&](const TCHAR* Caption, FName Action, FKey FRealmLocalOptions::*Field)
	{
		Row(Caption, Button(Action, TAttribute<FText>::CreateLambda([this, Action, Field]()
		{
			return FText::FromString(Capturing == Action ? FString(TEXT("等待按键…")) : (Draft->Options.*Field).ToString());
		}), [this, Action]()
		{
			Capturing = Action;
			Message = TEXT("按 Esc 取消改键。");
		}));
	};
	Bind(TEXT("攻击移动"), TEXT("AttackMove"), &FRealmLocalOptions::AttackMove);
	Bind(TEXT("停止"), TEXT("Stop"), &FRealmLocalOptions::Stop);
	Bind(TEXT("原地警戒"), TEXT("Guard"), &FRealmLocalOptions::Guard);
	auto Adjust = [this](int32 Delta)
	{
		Draft->Options.CameraPercent = FMath::Clamp(Draft->Options.CameraPercent + Delta, 50, 200);
	};
	Row(TEXT("镜头速度"), SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Slower"), FText::FromString(TEXT("−")), [Adjust]() { Adjust(-10); })]
		+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Center)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 17))
			.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("%d%%"), Draft->Options.CameraPercent)); })
		]
		+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Faster"), FText::FromString(TEXT("+")), [Adjust]() { Adjust(10); })]);
	Row(TEXT("边缘滚动"), Button(TEXT("EdgeScroll"), TAttribute<FText>::CreateLambda([this]()
	{
		return FText::FromString(Draft->Options.bEdgeScroll ? TEXT("开启") : TEXT("关闭"));
	}), [this]() { Draft->Options.bEdgeScroll = !Draft->Options.bEdgeScroll; }));
	Row(TEXT("会战操作提示"), Button(TEXT("ShowTips"), TAttribute<FText>::CreateLambda([this]()
	{
		return FText::FromString(Draft->Options.bShowTips ? TEXT("开启") : TEXT("关闭"));
	}), [this]() { Draft->Options.bShowTips = !Draft->Options.bShowTips; }));
	List->AddSlot().AutoHeight().Padding(0,14,0,16)
	[
		SNew(SBox).HeightOverride(36)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(Gold)
			.Text_Lambda([this]() { return FText::FromString(Message); })
		]
	];
	List->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[Button(TEXT("Defaults"), FText::FromString(TEXT("恢复默认")), [this]()
		{
			Capturing = NAME_None;
			Draft->ResetInputDefaults();
			Message = TEXT("已恢复默认按键和镜头设置，保存后生效。");
		})]
		+ SHorizontalBox::Slot().FillWidth(1)[SNullWidget::NullWidget]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0,0,12,0)
		[Button(TEXT("Cancel"), FText::FromString(TEXT("取消  Esc")), [this]() { Close(); })]
		+ SHorizontalBox::Slot().AutoWidth()
		[Button(TEXT("Apply"), FText::FromString(TEXT("保存设置")), [this]() { Apply(); })]
	];
	return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(.004f,.012f,.021f,.65f)).Padding(30).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox).WidthOverride(680)
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Gold).Padding(1)
					[
						SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.BorderBackgroundColor(FLinearColor(.012f,.036f,.048f,.99f)).Padding(38)[List]
					]
				]
			]
		];
}
