#include "Practice/RealmPracticeBar.h"

#include "Camera/RealmCameraPawn.h"
#include "Core/RealmGameState.h"
#include "UI/RealmMatchSetup.h"
#include "Core/RealmGameMode.h"
#include "Navigation/RealmNavigationSubsystem.h"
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

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SBox.h"
#include "TimerManager.h"
#include "UI/RealmInsignia.h"
#include "UI/RealmUserSettings.h"
#include "Engine/GameInstance.h"


void URealmPracticeBar::Open(ARealmPlayerController* Player, bool bBattle)
{
	auto* Type = bBattle ? LoadClass<URealmPracticeBar>(nullptr, TEXT("/Game/UI/WBP_BattleHUD.WBP_BattleHUD_C")) : nullptr;
	auto* Bar = CreateWidget<URealmPracticeBar>(Player, Type ? Type : StaticClass());
	if (bBattle)
	{
		Bar->HUD = NewObject<URealmHUDViewModel>(Bar);
	}
	Bar->AddToViewport();
	Bar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void URealmPracticeBar::NativeConstruct()
{
	Super::NativeConstruct();
	if (HUD)
	{
		Rows.Reset();
		RefreshHUD();
		GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &URealmPracticeBar::RefreshHUD, .2f, true);
	}
}

void URealmPracticeBar::NativeDestruct()
{
	if (auto* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}
	Super::NativeDestruct();
}

void URealmPracticeBar::RefreshHUD()
{
	auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* State = GetWorld()->GetGameState<ARealmGameState>();
	if (!Player || Player->IsEliminated() || (State && State->IsFinished()))
	{
		HUD->Refresh({});
	}
	else if (GetWorld()->GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>();
		HUD->Refresh(Mode ? Mode->BuildSeatView(Player->GetSeatId()) : FRealmSeatView());
	}
	else if (Player->BattleView().Seat == Player->GetSeatId())
	{
		HUD->Refresh(Player->BattleView());
	}
	else
	{
		HUD->Refresh({});
	}
	UpdateGroups();
}

void URealmPracticeBar::UpdateGroups()
{
	const auto Strip = GroupStrip.Pin();
	if (!Strip || !HUD)
	{
		return;
	}
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto Ids = Player && Data && !Player->IsEliminated() && Player->BlueprintId.IsNone()
		? Player->GetSelectedIds() : TArray<uint32>();
	auto Next = Ids.Num() > 1 ? HUD->Groups(Ids) : TArray<FRealmSelectionGroup>();
	bool bSameTypes = Next.Num() == Rows.Num();
	for (int32 I = 0; bSameTypes && I < Next.Num(); ++I)
	{
		bSameTypes = Next[I].Definition == Rows[I].Definition;
	}
	Rows = MoveTemp(Next);
	if (bSameTypes)
	{
		return;
	}
	Strip->ClearChildren();
	Strip->ScrollToStart();
	bHasUnits = false;
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const auto Type = Rows[I].Definition;
		const auto* Unit = Data->GetCatalog().FindUnit(Type);
		const auto* Building = Data->GetCatalog().FindBuilding(Type);
		if (!Unit && !Building)
		{
			continue;
		}
		bHasUnits |= Unit != nullptr;
		const FString Name = Unit ? Unit->NameZh : Building->NameZh;
		Strip->AddSlot().Padding(2,0)
		[
			SNew(SButton).Tag(Type).ButtonStyle(FCoreStyle::Get(), "NoBorder")
			.IsFocusable(false).ContentPadding(0)
			.ToolTipText(FText::FromString(TEXT("仅选择编队中的") + Name))
			.OnClicked_Lambda([this, Type]()
			{
				if (auto* Owner = Cast<ARealmPlayerController>(GetOwningPlayer()))
				{
					Owner->FocusSelectionType(Type);
				}
				return FReply::Handled();
			})
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(.028f,.084f,.093f)).Padding(FMargin(12,5))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
						.ColorAndOpacity_Lambda([this]() { return FSlateColor(HUD->Accent); })
						.Text_Lambda([this, I, Name]()
						{
							return Rows.IsValidIndex(I) ? FText::FromString(FString::Printf(TEXT("%s × %d"), *Name, Rows[I].Count)) : FText::GetEmpty();
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
						.Text_Lambda([this, I]()
						{
							return Rows.IsValidIndex(I) ? FText::FromString(FString::Printf(TEXT("生命 %d / %d"), Rows[I].Health, Rows[I].MaxHealth)) : FText::GetEmpty();
						})
					]
				]
			]
		];
	}
}

TSharedRef<SWidget> URealmPracticeBar::GroupPanel()
{
	if (!HUD)
	{
		return SNullWidget::NullWidget;
	}
	const auto Strip = SNew(SScrollBox).Orientation(Orient_Horizontal).ConsumeMouseWheel(EConsumeMouseWheel::Always);
	GroupStrip = Strip;
	const auto Commands = SNew(SHorizontalBox);
	auto Add = [&](FName Tag, const TCHAR* Caption, ERealmOrderKind Kind)
	{
		Commands->AddSlot().AutoWidth().Padding(3,0)
		[
			SNew(SButton).Tag(Tag).ButtonStyle(FCoreStyle::Get(), "NoBorder").IsFocusable(false)
			.ContentPadding(FMargin(12,5))
			.OnClicked_Lambda([this, Kind]()
			{
				auto* Owner = Cast<ARealmPlayerController>(GetOwningPlayer());
				if (Owner && Owner->BlueprintId.IsNone() && Owner->GetSelectionCount() > 1)
				{
					Owner->CommandSelection(Kind);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
				.Text_Lambda([this, Caption, Kind]()
				{
					const auto& Keys = URealmUserSettings::For(GetWorld());
					const auto& Key = Kind == ERealmOrderKind::AttackMove ? Keys.AttackMove :
						Kind == ERealmOrderKind::Stop ? Keys.Stop : Keys.Guard;
					return FText::FromString(FString(Caption) + TEXT("  ") + Key.ToString());
				})
				.ColorAndOpacity(FLinearColor(.96f,.84f,.58f))
			]
		];
	};
	Add(TEXT("GroupAttack"), TEXT("攻击移动"), ERealmOrderKind::AttackMove);
	Add(TEXT("GroupStop"), TEXT("停止"), ERealmOrderKind::Stop);
	Add(TEXT("GroupGuard"), TEXT("警戒"), ERealmOrderKind::Guard);
	return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.Visibility_Lambda([this]()
		{
			const auto* Owner = Cast<ARealmPlayerController>(GetOwningPlayer());
			return !Rows.IsEmpty() && Owner && !Owner->IsEliminated() && Owner->BlueprintId.IsNone() && Owner->GetSelectionCount() > 1
				? EVisibility::Visible : EVisibility::Collapsed;
		})
		.BorderBackgroundColor(FLinearColor(.007f,.022f,.03f,.97f)).Padding(7)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[Strip]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBox).Visibility_Lambda([this]() { return bHasUnits ? EVisibility::Visible : EVisibility::Collapsed; })
				[Commands]
			]
		];
}

TSharedRef<SWidget> URealmPracticeBar::BattleSummary()
{
	if (!HUD)
	{
		return SNullWidget::NullWidget;
	}
	auto Summary = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SRealmInsignia)
			.Seat_Lambda([this]() { return HUD->Seat; })
			.Civilization_Lambda([this]() { return HUD->Civilization; })
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10,0,28,0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
				.ColorAndOpacity_Lambda([this]() { return FSlateColor(HUD->Accent); })
				.Text_Lambda([this]() { return FText::FromString(HUD->Nation); })
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
				.Text(FText::FromString(URealmMatchSetup::MapTitle(UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_OPEN")
					? TEXT("OPEN") : TEXT("BAY"))))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
				.Text_Lambda([this]()
				{
					const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
					if (Player && Player->IsEliminated())
					{
						const auto* State = GetWorld()->GetGameState<ARealmGameState>();
						return FText::FromString(FString::Printf(TEXT("剩余 %d 席"), State ? State->AliveCount() : 0));
					}
					return FText::FromString(HUD->Resources);
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
				.ColorAndOpacity_Lambda([this]() { return FSlateColor(HUD->Accent); })
				.Text_Lambda([this]() { return FText::FromString(HUD->Special); })
			]
		];
	return SNew(SOverlay)
		+ SOverlay::Slot().Padding(0,0,16,0)
		[
			SNew(SRealmCivilizationFrame)
			.Tag(TEXT("RealmCivilizationFrame"))
			.Civilization_Lambda([this]() { return HUD->Civilization; })
		]
		+ SOverlay::Slot().Padding(20,5,44,5)
		[Summary];
}

TSharedRef<SWidget> URealmPracticeBar::BattleTips()
{
	if (!HUD)
	{
		return SNullWidget::NullWidget;
	}
	const FLinearColor Gold = FLinearColor::FromSRGBColor({247,208,142});
	const auto TextFont = FCoreStyle::GetDefaultFontStyle("Regular", 15);
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(.006f,.021f,.035f,.93f))
		.Padding(FMargin(16,12))
		.Visibility_Lambda([this]()
		{
			const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
			return Player && !Player->IsEliminated() && URealmUserSettings::For(GetWorld()).bShowTips
				&& !Player->SelectedFacility()
				? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox).Visibility(EVisibility::SelfHitTestInvisible)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 17))
					.Text(FText::FromString(TEXT("会战操作"))).ColorAndOpacity(Gold)
					.Visibility(EVisibility::HitTestInvisible)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton).Tag(TEXT("DismissTips")).IsFocusable(false)
					.ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(FMargin(8,5))
					.ToolTipText(FText::FromString(TEXT("关闭后可在设置中重新开启")))
					.OnClicked_Lambda([this]()
					{
						auto* Local = GetGameInstance()->GetSubsystem<URealmUserSettings>();
						Local->Options.bShowTips = false;
						if (!Local->SaveOptions(URealmUserSettings::LocalPath()))
						{
							UE_LOG(LogTemp, Warning, TEXT("Could not save battle tip preference"));
						}
						return FReply::Handled();
					})
					[SNew(STextBlock).Font(TextFont).Text(FText::FromString(TEXT("关闭"))).ColorAndOpacity(Gold)]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)
			[
				SNew(STextBlock).Font(TextFont).LineHeightPercentage(1.25f)
				.Visibility(EVisibility::HitTestInvisible)
				.Text(FText::FromString(TEXT("左键框选，右键移动或攻击\n选中采集者，右键点击晶矿\nCtrl + 数字编队，双按数字定位")))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0,7,0,0)
			[
				SNew(STextBlock).Tag(TEXT("TipCommands")).Font(TextFont).ColorAndOpacity(Gold)
				.Visibility(EVisibility::HitTestInvisible)
				.Text_Lambda([this]()
				{
					const auto& Keys = URealmUserSettings::For(GetWorld());
					return FText::FromString(FString::Printf(TEXT("%s 攻击移动　%s 停止　%s 警戒"),
						*Keys.AttackMove.ToString(), *Keys.Stop.ToString(), *Keys.Guard.ToString()));
				})
			]
		];
}

TSharedRef<SWidget> URealmPracticeBar::RebuildWidget()
{
	const bool bBridge = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_NavTest");
	const bool bRecon = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_ScoutTest");
	const bool bBay = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_BAY");
	const bool bOpenField = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_OPEN");
	const bool bBattlefield = bBay || bOpenField;
	const auto* Controller = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* Match = GetWorld() ? GetWorld()->GetAuthGameMode<ARealmGameMode>() : nullptr;
	const bool bDuel = Match && Match->IsDuel() && Match->GetMatchConfig();
	const bool bNetwork = bBattlefield && GetWorld()->GetNetMode() != NM_Standalone;
	const bool bCamp = bBay && !bNetwork && !bDuel && Controller && Controller->CivilizationCode() == TEXT("EMR");
	const bool bCombat = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_CombatTest");
	const bool bBuild = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_BuildTest");
	const bool bQuarry = bDuel || bBattlefield || bBuild || UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_HarvestTest");
	const FLinearColor Gold(.97f, .73f, .37f);
	const FLinearColor Ink(.012f, .03f, .032f, .92f);
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 17);
	return SNew(SOverlay)
		.Visibility_Lambda([this]()
		{
			const auto* State = GetWorld() ? GetWorld()->GetGameState<ARealmGameState>() : nullptr;
			return State && State->IsFinished() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
		})
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24,112,0,0)
		[BattleTips()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(304,0,366,94)
		[GroupPanel()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 24)
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Ink)
			.Padding(FMargin(24, 12))
			[
				SNew(STextBlock).Font(Font).ColorAndOpacity(Gold).WrapTextAt(850.f)
				.Text_Lambda([this]()
				{
					const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
					const auto* State = GetWorld() ? GetWorld()->GetGameState<ARealmGameState>() : nullptr;
					if (Player && State && !State->IsFinished())
					{
						FString Message = Player->IsEliminated()
							? FString(TEXT("已战败　·　会战仍在进行")) : Player->GetSelectionMessage();
						if (HUD && !Player->IsEliminated())
						{
							const FString Hint = HUD->Selection(Player->GetSelectedIds());
							if (!Hint.IsEmpty())
							{
								Message = Hint + TEXT("　　") + Message;
							}
						}
						for (uint8 Seat : State->Takeovers())
						{
							Message += FString::Printf(TEXT("　·　第 %d 席由 AI 接管"), Seat + 1);
						}
						return FText::FromString(Message);
					}
					return Player ? FText::FromString(Player->GetSelectionMessage()) : FText::GetEmpty();
				})
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(12, 12)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Ink)
			.Padding(HUD ? FMargin(6, 7, 24, 7) : FMargin(24, 12))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[BattleSummary()]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Font).ColorAndOpacity(Gold).Visibility(HUD ? EVisibility::Collapsed : EVisibility::Visible)
					.Text(FText::FromString(bDuel ? URealmMatchSetup::MapTitle(Match->GetMatchConfig()->MapId) : bOpenField ? URealmMatchSetup::MapTitle(TEXT("OPEN")) : bBay ? TEXT("白鹭湾前哨") : bCombat ? TEXT("交战训练场") : bBuild ? TEXT("基地训练场") : bRecon ? TEXT("侦察训练场") : bQuarry ? TEXT("采集训练场") : bBridge ? TEXT("双层桥训练") : TEXT("操作训练场")))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36, 0)
				[
					SNew(STextBlock).Font(Font)
					.Visibility_Lambda([this, bNetwork]()
					{
						const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
						return HUD || (!bNetwork && Player && Player->IsEliminated()) ? EVisibility::Collapsed : EVisibility::Visible;
					})
					.Text(FText::FromString(bNetwork ? FString::Printf(TEXT("局域网　·　第 %d 席"), Controller ? Controller->GetSeatId() + 1 : 0) : bDuel ? TEXT("选中采集者，右键晶矿　·　右栏建造　·　A 攻击移动") : bCamp ? TEXT("选择金顶巨兽，右键兽背工坊装载") : bBay ? TEXT("右键过桥　·　Alt + 右键走旧路") : bCombat ? TEXT("派侦察车向东探路　·　为攻城炮车照亮敌方核心") : bBuild ? TEXT("右栏施工　·　点选建筑生产　·　右键设集结点") :
						bRecon ? TEXT("侦察车向东移动　·　视野 24 米　·　探隐 8 米　·　灰框为旧影") :
						bQuarry ? TEXT("框选金顶采晶车　·　右键晶矿　·　S 停止") :
						bBridge ? TEXT("框选后右键对岸　·　步兵走旧路　·　战车走桥面　·　S 停止") :
						TEXT("方向键平移　·　滚轮缩放　·　右键下令　·　A 攻击移动　S 停止　H 警戒")))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 36, 0)
				[
					SNew(STextBlock).Font(Font).ColorAndOpacity(Gold).Visibility(HUD ? EVisibility::Collapsed : EVisibility::Visible)
					.Text_Lambda([this, bQuarry]()
					{
						if (bQuarry)
						{
							const auto* Mode = GetWorld()->GetAuthGameMode();
							const auto* Mine = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
							const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
							const uint8 Seat = Player ? Player->GetSeatId() : MAX_uint8;
							if (Player && Player->IsEliminated())
							{
								const auto* State = GetWorld()->GetGameState<ARealmGameState>();
								return FText::FromString(FString::Printf(TEXT("剩余 %d 席"), State ? State->AliveCount() : 0));
							}
							if (Player && Player->GetNetMode() != NM_Standalone)
							{
								const auto& View = Player->BattleView();
								return FText::FromString(View.bNeedsStation ? FString(TEXT("请重建处理站"))
									: FString::Printf(TEXT("庭晶 %d　·　在途 %d"), View.Balance, View.Cargo));
							}
							if (Mine && Mine->GetEconomy(Seat))
							{
								if (Mine->NeedsStation(Seat))
								{
									return FText::FromString(TEXT("请重建处理站"));
								}
								int32 Cargo = 0;
								for (uint32 Worker : Mine->GetWorkers(Seat))
								{
									Cargo += Mine->Cargo(Worker);
								}
								return FText::FromString(FString::Printf(TEXT("庭晶 %d　·　在途 %d"), Mine->GetEconomy(Seat)->GetBalance(), Cargo));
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
					.Visibility_Lambda([this]()
					{
						const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
						return Player && Player->IsEliminated() ? EVisibility::Collapsed : EVisibility::Visible;
					})
					.OnClicked_Lambda([this, bBridge, bCombat, bBay, bDuel, bNetwork]()
					{
						if (bBay && !bDuel && !bNetwork)
						{
							if (auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
							{
								Player->ToggleOldRoad();
							}
							return FReply::Handled();
						}
						if (bCombat || bDuel || bNetwork)
						{
							if (auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
							{
								Player->Surrender();
							}
							return FReply::Handled();
						}
						UGameplayStatics::OpenLevel(this, bBridge ? TEXT("/Game/Maps/L_Practice") : TEXT("/Game/Maps/L_NavTest"));
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
						.Text_Lambda([this, bBay, bBridge, bCombat, bDuel, bNetwork]()
						{
							if (bBay && !bDuel && !bNetwork)
							{
								const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
								return FText::FromString(Bay && Bay->IsOldRoadOpen() ? TEXT("关闭旧路") : TEXT("开放旧路"));
							}
							return FText::FromString((bCombat || bDuel || bNetwork) ? TEXT("投降") : bBridge ? TEXT("操作训练场") : TEXT("双层桥训练"));
						})
					]
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton).Tag(TEXT("BattleMenu")).ButtonStyle(FCoreStyle::Get(), "NoBorder")
					.OnClicked_Lambda([this, bBattlefield]()
					{
						if (auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
						{
							if (bBattlefield)
							{
								Player->OpenBattleMenu();
							}
							else
							{
								Player->RequestExit();
							}
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font).Text(FText::FromString(bBattlefield ? TEXT("菜单  Esc") : TEXT("返回")))
					]
				]
			]
		];
}
