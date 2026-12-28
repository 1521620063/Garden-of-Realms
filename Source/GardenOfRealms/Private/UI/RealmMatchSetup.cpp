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

namespace
{
const FName Maps[] = {TEXT("BAY"), TEXT("VAL"), TEXT("SEA"), TEXT("SUN"), TEXT("STA")};
const FName Factions[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
}

FString URealmMatchSetup::MapTitle(FName Id)
{
	static const TCHAR* Titles[] = {TEXT("白鹭湾前哨"), TEXT("春牧谷"), TEXT("沉海"), TEXT("日冕城"), TEXT("山顶旧站")};
	for (int32 I = 0; I < UE_ARRAY_COUNT(Maps); ++I)
	{
		if (Id == Maps[I])
		{
			return Titles[I];
		}
	}
	return {};
}

FString URealmMatchSetup::FactionTitle(FName Id)
{
	static const TCHAR* Titles[] = {TEXT("曙光联邦"), TEXT("奥术议会"), TEXT("太虚仙盟"), TEXT("翡翠王庭"), TEXT("永夜帝国")};
	for (int32 I = 0; I < UE_ARRAY_COUNT(Factions); ++I)
	{
		if (Id == Factions[I])
		{
			return Titles[I];
		}
	}
	return {};
}

FString URealmMatchSetup::SpawnTitle(int32 Count, int32 Index)
{
	if (Index < 0 || Index >= Count)
	{
		return TEXT("随机");
	}
	if (Count == 2)
	{
		return Index ? TEXT("东侧") : TEXT("西侧");
	}
	return FString::Printf(TEXT("%d 号"), Index + 1);
}

bool URealmMatchSetup::SelectBattle(FName MapId, int32 Count, FName Civilization, int32 Spawn)
{
	if (MapTitle(MapId).IsEmpty() || Count < 2 || Count > MaxRealmSeats || !IsRealmCivilization(Civilization)
		|| Spawn < INDEX_NONE || Spawn >= Count)
	{
		return false;
	}
	Battlefield = MapId;
	SeatCount = Count;
	Faction = Civilization;
	SpawnIndex = Spawn;
	bLaunchFailed = false;
	return true;
}

bool URealmMatchSetup::LaunchSelected()
{
	return GetGameInstance()->GetSubsystem<URealmMatchTravel>()->LaunchSkirmish(Battlefield, SeatCount, Faction, SpawnIndex);
}

FReply URealmMatchSetup::Start()
{
	bLaunchFailed = !LaunchSelected();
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
	Content->AddSlot().AutoHeight()[Label(TEXT("单机对战    /    自由混战"), 15, Gold)];
	Content->AddSlot().AutoHeight().Padding(0,6,0,4)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 34)).ColorAndOpacity(Ivory)
		.Text_Lambda([this]() { return FText::FromString(MapTitle(Battlefield)); })
	];
	Content->AddSlot().AutoHeight()
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(Ivory)
		.Text_Lambda([this]()
		{
			return FText::FromString(Battlefield == TEXT("BAY") ? TEXT("守住核心，利用九拱桥和潮汐旧路进攻。")
				: Battlefield == TEXT("VAL") ? TEXT("从两座石桥过河，界潮时可抄近路穿过浅河渡口。")
				: TEXT("测试地图　·　地形通行限制和界潮路线尚未开放"));
		})
	];
	auto Options = [&](const TCHAR* Heading, int32 Num, auto Visible, auto Selected, auto Title, auto Choose)
	{
		Content->AddSlot().AutoHeight().Padding(0,18,0,7)[Label(Heading, 14, Gold)];
		const auto Row = SNew(SHorizontalBox);
		for (int32 I = 0; I < Num; ++I)
		{
			Row->AddSlot().FillWidth(1.f).Padding(I ? 5 : 0,0,0,0)
			[
				SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
				.Visibility_Lambda([Visible, I]() { return Visible(I) ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked_Lambda([Choose, I]() { Choose(I); return FReply::Handled(); })
				[
					SNew(SBorder).BorderImage(Brush).Padding(FMargin(4,11)).HAlign(HAlign_Center)
					.BorderBackgroundColor_Lambda([Selected, I, Gold]() { return FSlateColor(Selected(I) ? Gold : FLinearColor(.042f,.077f,.10f)); })
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
						.ColorAndOpacity_Lambda([Selected, I, Ink, Ivory]() { return FSlateColor(Selected(I) ? Ink : Ivory); })
						.Text_Lambda([Title, I]() { return FText::FromString(Title(I)); })
					]
				]
			];
		}
		Content->AddSlot().AutoHeight()[Row];
	};
	auto Always = [](int32) { return true; };
	Options(TEXT("战场"), UE_ARRAY_COUNT(Maps), Always, [this](int32 I) { return Battlefield == Maps[I]; },
		[](int32 I) { return MapTitle(Maps[I]); },
		[this](int32 I) { SelectBattle(Maps[I], SeatCount, Faction, SpawnIndex); });
	Options(TEXT("总席位"), MaxRealmSeats - 1, Always, [this](int32 I) { return SeatCount == I + 2; },
		[](int32 I) { return FString::Printf(TEXT("%d 人"), I + 2); },
		[this](int32 I) { SelectBattle(Battlefield, I + 2, Faction, SpawnIndex < I + 2 ? SpawnIndex : INDEX_NONE); });
	Options(TEXT("你的文明"), UE_ARRAY_COUNT(Factions), Always, [this](int32 I) { return Faction == Factions[I]; },
		[](int32 I) { return FactionTitle(Factions[I]); },
		[this](int32 I) { SelectBattle(Battlefield, SeatCount, Factions[I], SpawnIndex); });
	Options(TEXT("出生位置"), MaxRealmSeats + 1, [this](int32 I) { return I <= SeatCount; },
		[this](int32 I) { return SpawnIndex == I - 1; }, [this](int32 I) { return SpawnTitle(SeatCount, I - 1); },
		[this](int32 I) { SelectBattle(Battlefield, SeatCount, Faction, I - 1); });
	Content->AddSlot().AutoHeight().Padding(0,16,0,24)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Ivory)
		.Text_Lambda([this]()
		{
			if (bLaunchFailed)
			{
				return FText::FromString(TEXT("无法载入该战场，请检查游戏文件或改选其他地图。"));
			}
			const auto Config = URealmMatchTravel::Skirmish(Battlefield, SeatCount, Faction, SpawnIndex, 0);
			TArray<FString> Names;
			for (const auto& Seat : Config.Seats)
			{
				if (Seat.ControllerKind == ERealmControllerKind::AI)
				{
					Names.Add(FactionTitle(Seat.CivilizationId));
				}
			}
			return FText::FromString(TEXT("电脑对手　") + FString::Join(Names, TEXT("　·　")));
		})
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
				[SNew(SBox).WidthOverride(620)[Content]]
			]
		];
}
