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
	auto* Settings = GetGameInstance()->GetSubsystem<URealmUserSettings>();
	Settings->Options = Draft->Options;
	Settings->OnOptionsApplied.Broadcast();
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
	const auto Tabs = SNew(SHorizontalBox);
	List->AddSlot().AutoHeight().Padding(0,0,0,16)[Tabs];
	auto Tab = [&](EPage Target, FName Tag, const TCHAR* Title)
	{
		Tabs->AddSlot().FillWidth(1).Padding(2,0)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(0)
			.BorderBackgroundColor_Lambda([this, Target]()
			{
				return Page == Target ? FLinearColor(.13f,.22f,.23f) : FLinearColor(.022f,.064f,.081f);
			})
			[Button(Tag, FText::FromString(Title), [this, Target]()
			{
				Capturing = NAME_None;
				Message.Reset();
				Page = Target;
			})]
		];
	};
	Tab(EPage::Input, TEXT("InputTab"), TEXT("指挥与镜头"));
	Tab(EPage::Audio, TEXT("AudioTab"), TEXT("声音"));
	auto Section = [&](EPage Target, const TCHAR* Help)
	{
		const auto Panel = SNew(SVerticalBox).Visibility_Lambda([this, Target]()
		{
			return Page == Target ? EVisibility::Visible : EVisibility::Collapsed;
		});
		List->AddSlot().AutoHeight()[Panel];
		Panel->AddSlot().AutoHeight().Padding(0,0,0,12)[Label(Help)];
		return Panel;
	};
	auto Rows = Section(EPage::Input, TEXT("选择指令后按下新的字母键"));
	auto Row = [&](const TCHAR* Name, TSharedRef<SWidget> Control)
	{
		Rows->AddSlot().AutoHeight().Padding(0,3)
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
	auto Percent = [&](const TCHAR* Name, FName Less, FName More, int32 FRealmLocalOptions::*Field, int32 Min = 0, int32 Max = 100)
	{
		auto Adjust = [this, Field, Min, Max](int32 Delta)
		{
			int32& Value = Draft->Options.*Field;
			Value = FMath::Clamp(Value + Delta, Min, Max);
			if (Capturing.IsNone())
			{
				Message.Reset();
			}
		};
		Row(Name, SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Button(Less, FText::FromString(TEXT("−")), [Adjust]() { Adjust(-10); })]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 17))
				.Text_Lambda([this, Field]() { return FText::FromString(FString::Printf(TEXT("%d%%"), Draft->Options.*Field)); })
			]
			+ SHorizontalBox::Slot().AutoWidth()[Button(More, FText::FromString(TEXT("+")), [Adjust]() { Adjust(10); })]);
	};
	auto Toggle = [&](const TCHAR* Name, FName Tag, bool FRealmLocalOptions::*Field)
	{
		Row(Name, Button(Tag, TAttribute<FText>::CreateLambda([this, Field]()
		{
			return FText::FromString(Draft->Options.*Field ? TEXT("开启") : TEXT("关闭"));
		}), [this, Field]() { Draft->Options.*Field = !(Draft->Options.*Field); }));
	};
	Percent(TEXT("镜头速度"), TEXT("Slower"), TEXT("Faster"), &FRealmLocalOptions::CameraPercent, 50, 200);
	Toggle(TEXT("边缘滚动"), TEXT("EdgeScroll"), &FRealmLocalOptions::bEdgeScroll);
	Toggle(TEXT("会战操作提示"), TEXT("ShowTips"), &FRealmLocalOptions::bShowTips);
	Rows = Section(EPage::Audio, TEXT("静音保留各组音量，界潮预警仍显示倒数。"));
	Toggle(TEXT("全部静音"), TEXT("Mute"), &FRealmLocalOptions::bMuted);
	Percent(TEXT("音乐"), TEXT("MusicDown"), TEXT("MusicUp"), &FRealmLocalOptions::Music);
	Percent(TEXT("音效与站钟"), TEXT("EffectsDown"), TEXT("EffectsUp"), &FRealmLocalOptions::Effects);
	Percent(TEXT("语音"), TEXT("VoiceDown"), TEXT("VoiceUp"), &FRealmLocalOptions::Voice);
	Percent(TEXT("环境声"), TEXT("AmbienceDown"), TEXT("AmbienceUp"), &FRealmLocalOptions::Ambience);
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
			if (Page == EPage::Audio)
			{
				const FRealmLocalOptions Defaults;
				auto& Audio = Draft->Options;
				Audio.bMuted = Defaults.bMuted;
				Audio.Music = Defaults.Music;
				Audio.Effects = Defaults.Effects;
				Audio.Voice = Defaults.Voice;
				Audio.Ambience = Defaults.Ambience;
				Message = TEXT("已恢复默认声音设置，保存后生效。");
				return;
			}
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
