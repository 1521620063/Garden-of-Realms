#include "UI/RealmPause.h"

#include "Commands/RealmPlayerController.h"
#include "Core/RealmGameMode.h"
#include "Engine/GameInstance.h"
#include "SaveGame/RealmSnapshotService.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "UI/RealmOptions.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

void URealmPause::Open()
{
	auto* Player = GetOwningPlayer();
	Player->FlushPressedKeys();
	bPausedHere = GetWorld()->GetNetMode() == NM_Standalone && !UGameplayStatics::IsGamePaused(this)
		&& UGameplayStatics::SetGamePaused(this, true);
	SetIsFocusable(true);
	AddToViewport(6);
	Player->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

void URealmPause::Dismiss()
{
	if (Options.IsValid())
	{
		Options->RemoveFromParent();
		Options.Reset();
	}
	if (bPausedHere)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedHere = false;
	}
	RemoveFromParent();
}

void URealmPause::Resume()
{
	if (!IsInViewport() || Options.IsValid())
	{
		return;
	}
	auto* Player = GetOwningPlayer();
	Dismiss();
	Player->FlushPressedKeys();
	Player->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
		.SetWidgetToFocus(GetWorld()->GetGameViewport()->GetGameViewportWidget())
		.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen));
}

void URealmPause::OpenOptions()
{
	if (Options.IsValid() || !IsInViewport())
	{
		return;
	}
	auto* Type = LoadClass<URealmOptions>(nullptr, TEXT("/Game/UI/WBP_Options.WBP_Options_C"));
	if (auto* Panel = CreateWidget<URealmOptions>(GetOwningPlayer(), Type ? Type : URealmOptions::StaticClass()))
	{
		Options = Panel;
		SetVisibility(ESlateVisibility::Collapsed);
		Panel->Open(nullptr, this);
	}
}

void URealmPause::ReturnFromOptions()
{
	Options.Reset();
	SetVisibility(ESlateVisibility::Visible);
	GetOwningPlayer()->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

FReply URealmPause::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		if (!Event.IsRepeat())
		{
			Resume();
		}
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmPause::RebuildWidget()
{
	const bool bOffline = GetWorld() && GetWorld()->GetNetMode() == NM_Standalone;
	const bool bPaused = bOffline && UGameplayStatics::IsGamePaused(this);
	const auto Gold = FLinearColor::FromSRGBColor({247,208,142});
	const auto* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	auto List = SNew(SVerticalBox);
	List->AddSlot().AutoHeight().Padding(0,0,0,8)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 30)).ColorAndOpacity(Gold)
		.Text(FText::FromString(bPaused ? TEXT("会战已暂停") : TEXT("会战菜单")))
	];
	List->AddSlot().AutoHeight().Padding(0,0,0,24)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
		.Text(FText::FromString(!bOffline ? TEXT("局域网会战仍在进行，其他玩家可继续行动。")
			: bPaused ? TEXT("单机会战　 /　 计时与电脑行动已暂停。") : TEXT("会战仍在进行。")))
	];
	auto Add = [&](FName Tag, TAttribute<FText> Caption, TFunction<void()> Run)
	{
		List->AddSlot().AutoHeight().Padding(0,4)
		[
			SNew(SButton).Tag(Tag).ButtonStyle(FCoreStyle::Get(), "NoBorder").HAlign(HAlign_Left)
			.ContentPadding(FMargin(14,9)).OnClicked_Lambda([Run]() { Run(); return FReply::Handled(); })
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18)).ColorAndOpacity(Gold).Text(Caption)]
		];
	};
	Add(TEXT("Resume"), FText::FromString(TEXT("继续会战　 Esc")), [this]() { Resume(); });
	const auto* Mode = bPaused ? GetWorld()->GetAuthGameMode<ARealmGameMode>() : nullptr;
	if (Mode && Mode->IsDuel())
	{
		Add(TEXT("SaveOffline"), FText::FromString(TEXT("保存会战")), [this]()
		{
			auto* Service = GetGameInstance()->GetSubsystem<URealmSnapshotService>();
			SaveNotice = FText::FromString(Service->WriteSlot(URealmSnapshotService::MenuSlot())
				? TEXT("已保存。可从主菜单选择「继续单机」。") : TEXT("保存失败，原存档已保留。"));
		});
		List->AddSlot().AutoHeight().Padding(14,0,0,4)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
			.Text_Lambda([this]() { return SaveNotice; })
			.Visibility_Lambda([this]() { return SaveNotice.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		];
	}
	Add(TEXT("BattleOptions"), FText::FromString(TEXT("设置")), [this]() { OpenOptions(); });
	Add(TEXT("LeaveBattle"), TAttribute<FText>::CreateLambda([this]()
	{
		const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
		return Player ? FText::FromString(Player->ExitLabel()) : FText::GetEmpty();
	}), [this, bOffline]()
	{
		if (auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
		{
			if (bOffline)
			{
				Dismiss();
			}
			Player->RequestExit();
		}
	});
	return SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.004f,.012f,.021f,.56f))
		.Padding(32).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox).WidthOverride(570)
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(Gold).Padding(2)
					[
						SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.012f,.036f,.048f,.99f))
						.Padding(38)[List]
					]
				]
			]
		];
}
