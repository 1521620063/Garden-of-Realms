#include "UI/RealmOptions.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Styling/CoreStyle.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmPause.h"
#include "UI/RealmUserSettings.h"
#include "UnrealClient.h"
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
	CollectDisplays();
	SetIsFocusable(true);
	AddToViewport(Battle ? 7 : 5);
	GetOwningPlayer()->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

void URealmOptions::CollectDisplays()
{
	Displays.Reset();
	const auto* View = GetWorld()->GetGameViewport();
	auto* Video = UGameUserSettings::GetGameUserSettings();
	if (!Video || !View || !View->Viewport || GetWorld()->WorldType != EWorldType::Game
		|| FPlatformProperties::HasFixedResolution())
	{
		return;
	}
	const FDisplayChoice Current{View->Viewport->GetSizeXY(), View->Viewport->GetWindowMode()};
	const FIntPoint Desktop = Video->GetDesktopResolution();
	for (FIntPoint Size : {FIntPoint(1024,768), FIntPoint(1280,720), FIntPoint(1366,768),
		FIntPoint(1600,900), FIntPoint(1920,1080), FIntPoint(2560,1440), FIntPoint(3840,2160)})
	{
		if (Size.X <= Desktop.X && Size.Y <= Desktop.Y)
		{
			Displays.Add(FDisplayChoice{Size, EWindowMode::Windowed});
		}
	}
	if (Desktop.X > 0 && Desktop.Y > 0)
	{
		Displays.Add(FDisplayChoice{Desktop, EWindowMode::WindowedFullscreen});
	}
	DisplayIndex = OriginalIndex = Displays.AddUnique(Current);
}

void URealmOptions::RequestDisplay(int32 Index)
{
	const auto& Choice = Displays[Index];
	UGameUserSettings::RequestResolutionChange(Choice.Size.X, Choice.Size.Y, Choice.Mode, false);
	IConsoleManager::Get().CallAllConsoleVariableSinks();
}

void URealmOptions::RestoreDisplay()
{
	if (RevertAt > 0)
	{
		RevertAt = 0;
		DisplayIndex = OriginalIndex;
		RequestDisplay(OriginalIndex);
		Message = TEXT("已恢复原来的显示设置。");
	}
}

void URealmOptions::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	if (RevertAt > 0 && FPlatformTime::Seconds() >= RevertAt)
	{
		RestoreDisplay();
	}
}

void URealmOptions::NativeDestruct()
{
	RestoreDisplay();
	Super::NativeDestruct();
}

void URealmOptions::Close()
{
	if (RevertAt > 0)
	{
		RestoreDisplay();
		return;
	}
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
	if (DisplayIndex != OriginalIndex)
	{
		if (RevertAt == 0)
		{
			Page = EPage::Display;
			RevertAt = FPlatformTime::Seconds() + 12.;
			RequestDisplay(DisplayIndex);
			return;
		}
		const auto* View = GetWorld()->GetGameViewport();
		const auto& Choice = Displays[DisplayIndex];
		if (FPlatformTime::Seconds() >= RevertAt || !View || !View->Viewport
			|| View->Viewport->GetSizeXY() != Choice.Size || View->Viewport->GetWindowMode() != Choice.Mode)
		{
			RestoreDisplay();
			Message = TEXT("未能确认所选显示模式，已恢复原设置。");
			return;
		}
	}
	if (!Draft->SaveOptions(URealmUserSettings::LocalPath()))
	{
		RestoreDisplay();
		Message = TEXT("设置保存失败，请检查本地存储空间。");
		return;
	}
	if (RevertAt > 0)
	{
		const auto& Choice = Displays[DisplayIndex];
		auto* Video = UGameUserSettings::GetGameUserSettings();
		Video->SetFullscreenMode(Choice.Mode);
		Video->SetScreenResolution(Choice.Size);
		Video->ConfirmVideoMode();
		Video->SaveSettings();
		RevertAt = 0;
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
	const auto Tabs = SNew(SHorizontalBox).IsEnabled_Lambda([this]() { return RevertAt == 0; });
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
	Tab(EPage::Display, TEXT("DisplayTab"), TEXT("显示"));
	Tab(EPage::Access, TEXT("AccessTab"), TEXT("视觉辅助"));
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
		}), [this, Field]()
		{
			Draft->Options.*Field = !(Draft->Options.*Field);
			if (Capturing.IsNone())
			{
				Message.Reset();
			}
		}));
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
	Rows = Section(EPage::Display, Displays.IsEmpty() ? TEXT("请在独立游戏窗口中调整分辨率。")
		: TEXT("保存时可预览新尺寸，12 秒内未确认将自动恢复。"));
	if (!Displays.IsEmpty())
	{
		auto Step = [this](int32 Delta)
		{
			DisplayIndex = (DisplayIndex + Delta + Displays.Num()) % Displays.Num();
			Message.Reset();
		};
		Row(TEXT("分辨率"), SNew(SHorizontalBox).IsEnabled_Lambda([this]() { return RevertAt == 0; })
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Smaller"), FText::FromString(TEXT("‹")), [Step]() { Step(-1); })]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
				.Text_Lambda([this]()
				{
					const auto Size = Displays[DisplayIndex].Size;
					return FText::FromString(FString::Printf(TEXT("%d × %d"), Size.X, Size.Y));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Larger"), FText::FromString(TEXT("›")), [Step]() { Step(1); })]);
		Row(TEXT("显示模式"), SNew(SBox).HAlign(HAlign_Center).Padding(0,6)
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 17))
				.Text_Lambda([this]()
				{
					const auto Mode = Displays[DisplayIndex].Mode;
					return FText::FromString(Mode == EWindowMode::Windowed ? TEXT("窗口")
						: Mode == EWindowMode::WindowedFullscreen ? TEXT("无边框全屏") : TEXT("全屏"));
				})]);
	}
	Rows = Section(EPage::Access, TEXT("各项可单独开启，预警边界、方向和倒数始终保留。"));
	Toggle(TEXT("色觉辅助"), TEXT("ColorAssist"), &FRealmLocalOptions::bColorAssist);
	Toggle(TEXT("减弱闪光"), TEXT("ReduceFlashes"), &FRealmLocalOptions::bReduceFlashes);
	Toggle(TEXT("减少动态效果"), TEXT("ReduceMotion"), &FRealmLocalOptions::bReduceMotion);
	Rows->AddSlot().AutoHeight().Padding(0,14,0,0)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
		.LineHeightPercentage(1.35f).ColorAndOpacity(Cream)
		.Text(FText::FromString(TEXT("蓝色标记己方，橙色标记敌方，敌军血条带刻度。\n减弱射击亮光，或用固定箭头代替供电光点。")))
	];
	List->AddSlot().AutoHeight().Padding(0,14,0,16)
	[
		SNew(SBox).HeightOverride(36)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(Gold)
			.Text_Lambda([this]()
			{
				return RevertAt > 0 ? FText::FromString(FString::Printf(TEXT("保留当前画面？%d 秒后恢复原设置。"),
					FMath::Max(0, FMath::CeilToInt32(RevertAt - FPlatformTime::Seconds())))) : FText::FromString(Message);
			})
		]
	];
	List->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[SNew(SBox).IsEnabled_Lambda([this]() { return RevertAt == 0 && (Page != EPage::Display || !Displays.IsEmpty()); })
		[Button(TEXT("Defaults"), FText::FromString(TEXT("恢复默认")), [this]()
		{
			Capturing = NAME_None;
			if (Page == EPage::Access)
			{
				const FRealmLocalOptions Defaults;
				Draft->Options.bColorAssist = Defaults.bColorAssist;
				Draft->Options.bReduceFlashes = Defaults.bReduceFlashes;
				Draft->Options.bReduceMotion = Defaults.bReduceMotion;
				Message = TEXT("已恢复默认视觉辅助设置，保存后生效。");
				return;
			}
			if (Page == EPage::Display)
			{
				const int32 Desktop = Displays.IndexOfByPredicate([](const FDisplayChoice& D)
				{
					return D.Mode == EWindowMode::WindowedFullscreen;
				});
				DisplayIndex = Desktop == INDEX_NONE ? OriginalIndex : Desktop;
				Message = TEXT("已选择默认显示模式，保存后生效。");
				return;
			}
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
		})]]
		+ SHorizontalBox::Slot().FillWidth(1)[SNullWidget::NullWidget]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0,0,12,0)
		[Button(TEXT("Cancel"), TAttribute<FText>::CreateLambda([this]()
		{
			return FText::FromString(RevertAt > 0 ? TEXT("还原  Esc") : TEXT("取消  Esc"));
		}), [this]() { Close(); })]
		+ SHorizontalBox::Slot().AutoWidth()
		[Button(TEXT("Apply"), TAttribute<FText>::CreateLambda([this]()
		{
			return FText::FromString(RevertAt > 0 ? TEXT("保留并保存") : TEXT("保存设置"));
		}), [this]() { Apply(); })]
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
