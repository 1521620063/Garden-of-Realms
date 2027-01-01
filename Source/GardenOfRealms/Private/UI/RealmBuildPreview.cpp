#include "UI/RealmBuildPreview.h"
#include "UI/RealmCommandIcons.h"

#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "TimerManager.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void URealmBuildPreview::Open(const URealmCatalogAsset* Data)
{
	Catalog = Data;
	const auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>();
	bBattle = GetWorld()->GetNetMode() != NM_Standalone || (Mode && Mode->IsDuel());
	AddToViewport(2);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

TSharedRef<SWidget> URealmBuildPreview::Button(const FString& Title, FName Id)
{
	return SNew(SButton).Tag(Id)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(8, 5))
		.Visibility_Lambda([this, Id]()
		{
			if (Catalog && Catalog->GetCatalog().GetBuildings().Contains(Id))
			{
				const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
				const auto* Lines = Player ? Player->GetProduction() : nullptr;
				const auto& Spec = Catalog->GetCatalog().GetBuildings().FindChecked(Id);
				if (Spec.Tier > 1 && (!Player || !Lines || Lines->Age(Player->GetSeatId()) < Spec.Tier))
				{
					return EVisibility::Collapsed;
				}
			}
			return EVisibility::Visible;
		})
		.OnClicked_Lambda([this, Id]()
		{
			if (auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
			{
				Player->ChooseBuilding(Id);
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(FText::FromString(Title))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
			.ColorAndOpacity_Lambda([this, Id]()
			{
				const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
				return FSlateColor(Player && Player->BlueprintId == Id ? FLinearColor(.39f,1.f,.82f) : FLinearColor(.94f,.87f,.72f));
			})
		];
}

FString URealmBuildPreview::Status() const
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	if (!Player || !Catalog)
	{
		return {};
	}
	const auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	if (const auto* Job = Rules.Current(Player->GetSeatId()))
	{
		const auto& Spec = Catalog->GetCatalog().GetBuildings().FindChecked(Job->Definition);
		return FString::Printf(TEXT("%s　%d%%\n已付 %d / %d"), *Spec.NameZh, Job->Steps * 5 / Spec.Seconds, Job->Paid, Spec.Cost);
	}
	if (const auto* Spec = Catalog->GetCatalog().GetBuildings().Find(Player->BlueprintId))
	{
		const auto Cell = Player->BuildCell();
		const FString Message = Cell ? FRealmPlacement::Message(Rules.Check(Player->GetSeatId(), Player->BlueprintId, *Cell))
			: FString(TEXT("移至施工位置"));
		if (Player->BlueprintId.ToString().EndsWith(TEXT("_B10")))
		{
			return FString::Printf(TEXT("侦察扩张矿旁的十字标记\n%s"), *Message);
		}
		return FString::Printf(TEXT("占地 %d × %d 格\n%s"), Spec->Grid.X, Spec->Grid.Y, *Message);
	}
	return TEXT("选择建筑后落位\n右键退出预览");
}

TSharedRef<SWidget> URealmBuildPreview::RebuildWidget()
{
	if (bBattle && Catalog && GetOwningPlayer())
	{
		return BattlePanel();
	}
	const auto List = SNew(SVerticalBox);
	const auto Font = FCoreStyle::GetDefaultFontStyle("Regular", 17);
	const FLinearColor Gold(.97f,.74f,.35f);
	List->AddSlot().AutoHeight().Padding(8, 6, 8, 12)
	[
		SNew(STextBlock).Font(Font).ColorAndOpacity(Gold).Text(FText::FromString(TEXT("基地施工")))
	];
	if (Catalog)
	{
		const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
		const FString Code = Player ? Player->CivilizationCode() : FString();
		for (int32 Index = 2; Index <= 12; ++Index)
		{
			const FName Id(*FString::Printf(TEXT("%s_B%02d"), *Code, Index));
			const auto* Spec = Catalog->GetCatalog().GetBuildings().Find(Id);
			if (Spec)
			{
				const FString Title = FString::Printf(TEXT("%s　%d　%d 秒"), *Spec->NameZh, Spec->Cost, Spec->Seconds);
				List->AddSlot().AutoHeight()[Button(Title, Id)];
			}
		}
	}
	List->AddSlot().AutoHeight().Padding(8, 12)
	[
		SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
		.Text_Lambda([this]() { return FText::FromString(Status()); })
	];
	List->AddSlot().AutoHeight()[Button(TEXT("取消在建项目"), TEXT("Cancel"))];
	List->AddSlot().AutoHeight()[Button(TEXT("切换所选建筑维修"), TEXT("Repair"))];
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(22, 0)
		[
			SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
				return Player && !Player->IsEliminated() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(.009f,.026f,.031f,.95f))
			.Padding(FMargin(14, 16))[List]
		];
}

void URealmBuildPreview::NativeConstruct()
{
	Super::NativeConstruct();
	if (bBattle)
	{
		UpdateState();
		GetWorld()->GetTimerManager().SetTimer(StateTimer, this, &URealmBuildPreview::UpdateState, .15f, true);
	}
}

void URealmBuildPreview::NativeDestruct()
{
	if (auto* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StateTimer);
	}
	Super::NativeDestruct();
}

void URealmBuildPreview::UpdateState()
{
	if (const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
	{
		Sidebar.Refresh(*Player);
	}
}

void URealmBuildPreview::Activate(const FRealmSidebarItem& Item)
{
	auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	if (!Player || Player->IsEliminated() || !Catalog)
	{
		return;
	}
	UpdateState();
	if (!Sidebar.Requirement(*Catalog, Item).IsEmpty())
	{
		return;
	}
	if (Item.Source.IsNone())
	{
		Player->ChooseBuilding(Item.Id);
		return;
	}
	const uint32 Facility = Sidebar.Sources.FindRef(Item.Source);
	if (Item.Panel == ERealmPanel::Special)
	{
		Player->SelectFacility(Facility);
	}
	else if (Player->OrderProductionAt(Facility, Item.Id))
	{
		LastFacility = Facility;
		UpdateState();
	}
}

FString URealmBuildPreview::Explanation(const FRealmSidebarItem& Item) const
{
	const FString Reason = Sidebar.Requirement(*Catalog, Item);
	if (!Reason.IsEmpty())
	{
		return Reason;
	}
	if (Item.Source.IsNone())
	{
		const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
		return Player && Player->BlueprintId == Item.Id ? TEXT("正在选址") : Item.Detail;
	}
	const auto* Spec = Catalog->GetCatalog().FindBuilding(Item.Source);
	if (Item.Panel == ERealmPanel::Special)
	{
		return Spec ? TEXT("选中") + Spec->NameZh : TEXT("设施不可用");
	}
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* Lines = Player ? Player->GetProduction() : nullptr;
	const uint32 Source = Sidebar.Sources.FindRef(Item.Source);
	const int32 Count = Lines ? Lines->GetJobs(Source).Num() : 0;
	return Spec ? FString::Printf(TEXT("%s · 队列 %d"), *Spec->NameZh, Count) : TEXT("设施不可用");
}

TSharedRef<SWidget> URealmBuildPreview::Choice(const FRealmSidebarItem& Item)
{
	const auto Font = FCoreStyle::GetDefaultFontStyle("Regular", 15);
	const auto* Icons = URealmCommandIcons::ForPanel(*this, Catalog);
	const auto LabelColor = [this, Item]()
	{
		return FSlateColor(Sidebar.Requirement(*Catalog, Item).IsEmpty()
			? FLinearColor(.98f,.91f,.76f) : FLinearColor(.54f,.62f,.65f));
	};
	return SNew(SOverlay)
		.Visibility_Lambda([this, Tab = Item.Panel]() { return Current == Tab ? EVisibility::Visible : EVisibility::Collapsed; })
		.ToolTipText(FText::FromString(Item.Detail))
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this, Id = Item.Id]()
			{
				const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
				return FSlateColor(Player && Player->BlueprintId == Id ? FLinearColor(.025f,.18f,.17f) : FLinearColor(.021f,.053f,.064f));
			})
			.Padding(FMargin(10,6))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Icons ? Icons->Fixed(Item.Id) : SNullWidget::NullWidget
				]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(9,0,0,0)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1)
						[
							SNew(STextBlock).Font(Font).Text(FText::FromString(Item.Label))
							.ColorAndOpacity_Lambda(LabelColor).AutoWrapText(true)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,0,0)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
							.Text(FText::FromString(Item.PriceAndTime)).ColorAndOpacity_Lambda(LabelColor)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0,2,0,0)
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
						.ColorAndOpacity_Lambda([this, Item]()
						{
							return FSlateColor(Sidebar.Requirement(*Catalog, Item).IsEmpty()
								? FLinearColor(.42f,.88f,.76f) : FLinearColor(1.f,.69f,.42f));
						})
						.Text_Lambda([this, Item]() { return FText::FromString(Explanation(Item)); }).WrapTextAt(239.f)
					]
				]
			]
		]
		+ SOverlay::Slot()
		[
			SNew(SButton).Tag(Item.Id).ButtonStyle(FCoreStyle::Get(), "NoBorder")
			.ContentPadding(0).IsFocusable(false)
			.IsEnabled_Lambda([this, Item]() { return Sidebar.Requirement(*Catalog, Item).IsEmpty(); })
			.OnClicked_Lambda([this, Item]()
			{
				Activate(Item);
				return FReply::Handled();
			})
		];
}

TSharedRef<SWidget> URealmBuildPreview::BattlePanel()
{
	const auto* Player = CastChecked<ARealmPlayerController>(GetOwningPlayer());
	const auto List = SNew(SVerticalBox);
	const auto Scroll = SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always);
	const auto Font = FCoreStyle::GetDefaultFontStyle("Regular", 15);
	const FLinearColor Gold(.97f,.74f,.35f);
	const FLinearColor Ink(.007f,.021f,.03f,.97f);
	const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	const TCHAR* Titles[] = {TEXT("基地建设"), TEXT("防御"), TEXT("陆军"), TEXT("空军"), TEXT("科技"), TEXT("特殊能力")};
	const TCHAR* Tags[] = {TEXT("TabBase"), TEXT("TabDefense"), TEXT("TabGround"), TEXT("TabAir"), TEXT("TabResearch"), TEXT("TabSpecial")};
	for (int32 Row = 0; Row < 2; ++Row)
	{
		const auto Tabs = SNew(SHorizontalBox);
		List->AddSlot().AutoHeight()[Tabs];
		for (int32 Col = 0; Col < 3; ++Col)
		{
			const int32 Index = 3 * Row + Col;
			const auto Tab = static_cast<ERealmPanel>(Index);
			Tabs->AddSlot().FillWidth(1).Padding(1)
			[
				SNew(SButton).Tag(FName(Tags[Index])).IsFocusable(false)
				.ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
				.OnClicked_Lambda([this, Tab, Scroll]()
				{
					Current = Tab;
					UpdateState();
					Scroll->ScrollToStart();
					return FReply::Handled();
				})
				[
					SNew(SBorder).BorderImage(Brush).HAlign(HAlign_Center).Padding(FMargin(2,8))
					.BorderBackgroundColor_Lambda([this, Tab, Gold]()
					{
						return FSlateColor(Current == Tab ? Gold : FLinearColor(.04f,.084f,.10f));
					})
					[
						SNew(STextBlock).Font(Font).Text(FText::FromString(Titles[Index]))
						.ColorAndOpacity_Lambda([this, Tab, Ink]()
						{
							return FSlateColor(Current == Tab ? Ink : FLinearColor::White);
						})
					]
				]
			];
		}
	}
	for (const auto& Item : FRealmSidebar::Items(*Catalog, FName(*Player->CivilizationCode())))
	{
		Scroll->AddSlot().Padding(0,1)[Choice(Item)];
	}
	List->AddSlot().FillHeight(1).Padding(0,8)[Scroll];
	List->AddSlot().AutoHeight().Padding(6,4)
	[
		SNew(STextBlock).Font(Font).ColorAndOpacity(Gold).WrapTextAt(288.f)
		.Text_Lambda([this]()
		{
			if (Current == ERealmPanel::Base || Current == ERealmPanel::Defense || Sidebar.bBuilding)
			{
				return FText::FromString(Status());
			}
			if (Current == ERealmPanel::Special)
			{
				return FText::FromString(TEXT("点选设施查看能力与操作方式"));
			}
			return FText::FromString(TEXT("选中同类设施可指定生产队列"));
		})
	];
	List->AddSlot().AutoHeight()
	[
		SNew(SVerticalBox).Visibility_Lambda([this]()
		{
			return Current == ERealmPanel::Base || Current == ERealmPanel::Defense ? EVisibility::Visible : EVisibility::Collapsed;
		})
		+ SVerticalBox::Slot().AutoHeight()[Button(TEXT("取消在建项目"), TEXT("Cancel"))]
		+ SVerticalBox::Slot().AutoHeight()[Button(TEXT("切换所选建筑维修"), TEXT("Repair"))]
	];
	List->AddSlot().AutoHeight()
	[
		SNew(SButton).Tag(TEXT("LastQueue")).IsFocusable(false).ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(6,8))
		.Visibility_Lambda([this]()
		{
			const auto* Owner = Cast<ARealmPlayerController>(GetOwningPlayer());
			const auto* Lines = Owner ? Owner->GetProduction() : nullptr;
			return LastFacility && Lines && !Lines->GetJobs(LastFacility).IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.OnClicked_Lambda([this]()
		{
			if (auto* Owner = Cast<ARealmPlayerController>(GetOwningPlayer()))
			{
				Owner->SelectFacility(LastFacility);
			}
			return FReply::Handled();
		})
		[SNew(STextBlock).Font(Font).ColorAndOpacity(Gold).Text(FText::FromString(TEXT("查看最近队列与退款")))]
	];
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(0,112,18,120)
		[
			SNew(SBox).WidthOverride(338.f).MaxDesiredHeight(810.f)
			.Visibility_Lambda([this]()
			{
				const auto* Owner = Cast<ARealmPlayerController>(GetOwningPlayer());
				const auto* State = GetWorld()->GetGameState<ARealmGameState>();
				return Owner && !Owner->IsEliminated() && State && !State->IsFinished() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Ink).Padding(12)[List]
			]
		];
}
