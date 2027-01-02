#include "UI/RealmMatchSetup.h"

#include "Core/RealmMatchTravel.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/RealmRoadGraph.h"
#include "UI/RealmBootMenu.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"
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
	bLaunchFailed = !SelectBattle(Battlefield, SeatCount, Faction, SpawnIndex);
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
const FName Factions[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};

class SRealmMapPreview final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRealmMapPreview) {}
		SLATE_ARGUMENT(URealmMatchSetup*, Setup)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Setup = Args._Setup;
		SetVisibility(EVisibility::HitTestInvisible);
		SetCanTick(false);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(368.,368.); }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
		int32 Layer, const FWidgetStyle&, bool) const override
	{
		if (!Setup.IsValid() || Setup->Preview().HalfExtent <= 0.)
		{
			return Layer;
		}
		const auto& Map = Setup->Preview();
		const FVector2f Size(Geometry.GetLocalSize());
		const FVector2f Center = Size * .5f;
		const float Scale = (FMath::Min(Center.X, Center.Y) - 18.f) / Map.HalfExtent;
		auto ToMap = [&](FVector World) { return Center + FVector2f(World.Y, -World.X) * Scale; };
		const auto Gold = FLinearColor::FromSRGBColor(FColor(247,200,122));
		const auto Mint = FLinearColor::FromSRGBColor(FColor(119,229,211));
		const FLinearColor Terrain(.019f,.068f,.077f);
		const FLinearColor Road(.12f,.24f,.24f);
		auto Box = [&](FVector2f P, FVector2f Extent, FLinearColor Color)
		{
			FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(P)),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
		};
		auto Line = [&](TArray<FVector2f> Points, FLinearColor Color, float Width)
		{
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points),
				ESlateDrawEffect::None, Color, true, Width);
		};
		Box(FVector2f::ZeroVector, Size, Terrain);
		++Layer;
		for (int32 I = 1; I < 8; ++I)
		{
			const FVector2f P = Size * (I / 8.f);
			Line({{P.X,0},{P.X,Size.Y}}, {.3f,.55f,.6f,.09f}, 1);
			Line({{0,P.Y},{Size.X,P.Y}}, {.3f,.55f,.6f,.09f}, 1);
		}
		if (Map.bOpenField)
		{
			const float Radius = FRealmRoadGraph::RockRadius * Scale;
			for (const FVector& Rock : Map.Rocks)
			{
				const auto P = ToMap(Rock);
				const FVector2f X(Radius * .5f, 0.f);
				Line({P - X, P + X}, {.21f,.28f,.29f}, Radius * 1.75f);
			}
		}
		else
		{
			const float River = FRealmRoadGraph::Bank * Scale;
			Box({Center.X - River,0}, {2 * River,Size.Y}, {.013f,.135f,.21f});
			++Layer;
			const float Coast = FRealmRoadGraph::Quay * Scale;
			float North = 12500.f * Scale;
			float South = 19500.f * Scale;
			FRealmRoadGraph Graph;
			Graph.ConfigureLayout(Map.Starts.Num());
			if (Graph.OuterRadius() > 0.)
			{
				const float Ring = Graph.OuterRadius() * Scale;
				North = South = Ring;
				for (float Sign : {-1.f, 1.f})
				{
					const float Y = Center.Y + Sign * Ring;
					Line({{Center.X - Coast,Y}, {Center.X + Coast,Y}}, Road, 3);
				}
			}
			for (const FVector& Start : Map.Starts)
			{
				const auto Base = ToMap(Start);
				North = FMath::Max(North, Center.Y - Base.Y);
				South = FMath::Max(South, Base.Y - Center.Y);
				Line({Base, {Center.X + FMath::Sign(Base.X - Center.X) * Coast, Base.Y}}, Road, 3);
			}
			for (float Side : {-1.f, 1.f})
			{
				const float X = Center.X + Side * Coast;
				Line({{X, Center.Y - North}, {X, Center.Y + South}}, Road, 3);
			}
			for (float Crossing : {12500.f, 0.f, -10500.f, -19500.f})
			{
				const float Y = Center.Y - Crossing * Scale;
				Line({{Center.X - Coast,Y}, {Center.X + Coast,Y}}, Road, Crossing == 0.f ? 7.f : 4.f);
			}
		}
		for (int32 I = 0; I < Map.Starts.Num(); ++I)
		{
			Line({ToMap(Map.Starts[I]), ToMap(Map.Expansions[I])}, {.07f,.37f,.22f}, 6);
		}
		++Layer;
		for (const auto& Mine : Map.Expansions)
		{
			Box(ToMap(Mine) - FVector2f(4,4), {8,8}, Mint);
		}
		for (const auto& Mine : Map.RichMines)
		{
			const auto P = ToMap(Mine);
			const FVector2f X(8,0), Y(0,8);
			Line({P - X, P - Y, P + X, P + Y, P - X}, Gold, 3);
		}
		++Layer;
		for (int32 I = 0; I < Map.Starts.Num(); ++I)
		{
			const bool bSelected = Setup->SelectedSpawn() == I;
			const auto Base = ToMap(Map.Starts[I]);
			const auto Mine = ToMap(Map.NearMines[I]);
			const auto Away = (Base - Mine).GetSafeNormal();
			const FVector2f P = Base + Away * (Map.bOpenField ? 14.f : 10.f);
			const auto Color = bSelected ? Gold : FLinearColor(.74f,.87f,.86f);
			Box(P - FVector2f(13,13), {26,26}, Color);
			if (bSelected)
			{
				const FVector2f X(18,0), Y(0,18);
				Line({P-X-Y,P+X-Y,P+X+Y,P-X+Y,P-X-Y}, Gold, 1.5f);
			}
			Box(Mine - FVector2f(4,4), {8,8}, Mint);
			FSlateDrawElement::MakeText(Elements, Layer + 1, Geometry.ToPaintGeometry(FVector2f(18,22),
				FSlateLayoutTransform(P - FVector2f(5,11))), FString::FromInt(I + 1),
				FCoreStyle::GetDefaultFontStyle("Bold", 13), ESlateDrawEffect::None, Terrain);
		}
		return Layer + 1;
	}

private:
	TWeakObjectPtr<URealmMatchSetup> Setup;
};
}

FString URealmMatchSetup::MapTitle(FName Id)
{
	return Id == TEXT("OPEN") ? TEXT("八区大地图") : Id == TEXT("BAY") ? TEXT("白鹭湾前哨") : TEXT("");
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
	return FString::Printf(TEXT("%d 号"), Index + 1);
}

bool URealmMatchSetup::SelectBattle(FName MapId, int32 Count, FName Civilization, int32 Spawn)
{
	if (MapTitle(MapId).IsEmpty() || Count < 2 || Count > MaxRealmSeats || !IsRealmCivilization(Civilization)
		|| Spawn < INDEX_NONE || Spawn >= Count)
	{
		return false;
	}
	if (Battlefield != MapId || SeatCount != Count || Layout.Starts.IsEmpty())
	{
		FRealmLayoutData Candidate;
		if (!URealmLayout::LoadForMatch(URealmMatchTravel::Skirmish(MapId, Count, Civilization, Spawn, 0), Candidate))
		{
			return false;
		}
		Layout = MoveTemp(Candidate);
	}
	Battlefield = MapId;
	SeatCount = Count;
	Faction = Civilization;
	SpawnIndex = Spawn;
	if (const auto Widget = MapWidget.Pin())
	{
		Widget->Invalidate(EInvalidateWidgetReason::Paint);
	}
	bLaunchFailed = false;
	return true;
}

FString URealmMatchSetup::DifficultyTitle(ERealmAIDifficulty Level)
{
	switch (Level)
	{
	case ERealmAIDifficulty::Easy: return TEXT("简单");
	case ERealmAIDifficulty::Normal: return TEXT("普通");
	case ERealmAIDifficulty::Hard: return TEXT("困难");
	default: return TEXT("未知");
	}
}

bool URealmMatchSetup::SelectDifficulty(ERealmAIDifficulty Level)
{
	if (Level > ERealmAIDifficulty::Hard)
	{
		return false;
	}
	Difficulty = Level;
	return true;
}

FRealmMatchConfig URealmMatchSetup::SelectedConfig(int32 Seed) const
{
	auto Config = URealmMatchTravel::Skirmish(Battlefield, SeatCount, Faction, SpawnIndex, Seed);
	for (auto& Seat : Config.Seats)
	{
		if (Seat.ControllerKind == ERealmControllerKind::AI)
		{
			Seat.Difficulty = Difficulty;
		}
	}
	return Config;
}

bool URealmMatchSetup::LaunchSelected()
{
	return GetGameInstance()->GetSubsystem<URealmMatchTravel>()->LaunchConfigured(SelectedConfig(FMath::Rand()));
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
	Content->AddSlot().AutoHeight()[Label(TEXT("从外围建立基地，沿侧翼开矿，或深入内圈争夺富矿。"), 15, Ivory)];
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
	Options(TEXT("总席位"), MaxRealmSeats - 1, Always, [this](int32 I) { return SeatCount == I + 2; },
		[](int32 I) { return FString::Printf(TEXT("%d 人"), I + 2); },
		[this](int32 I) { SelectBattle(Battlefield, I + 2, Faction, SpawnIndex < I + 2 ? SpawnIndex : INDEX_NONE); });
	Options(TEXT("你的文明"), UE_ARRAY_COUNT(Factions), Always, [this](int32 I) { return Faction == Factions[I]; },
		[](int32 I) { return FactionTitle(Factions[I]); },
		[this](int32 I) { SelectBattle(Battlefield, SeatCount, Factions[I], SpawnIndex); });
	Options(TEXT("出生位置"), MaxRealmSeats + 1, [this](int32 I) { return I <= SeatCount; },
		[this](int32 I) { return SpawnIndex == I - 1; }, [this](int32 I) { return SpawnTitle(SeatCount, I - 1); },
		[this](int32 I) { SelectBattle(Battlefield, SeatCount, Faction, I - 1); });
	Options(TEXT("电脑难度"), 3, Always, [this](int32 I) { return I == int32(Difficulty); },
		[](int32 I) { return DifficultyTitle(ERealmAIDifficulty(I)); },
		[this](int32 I) { SelectDifficulty(ERealmAIDifficulty(I)); });
	Content->AddSlot().AutoHeight().Padding(0,10,0,0)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Gold)
		.Text_Lambda([this]()
		{
			switch (Difficulty)
			{
			case ERealmAIDifficulty::Easy: return FText::FromString(TEXT("集中一路进攻，基地遇袭时回防。"));
			case ERealmAIDifficulty::Hard: return FText::FromString(TEXT("最多三路推进，伺机袭击采矿队。"));
			default: return FText::FromString(TEXT("最多两路推进，根据侦察结果增派反甲或防空部队。"));
			}
		})
	];
	Content->AddSlot().AutoHeight().Padding(0,12,0,20)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Ivory)
		.Text_Lambda([this]()
		{
			if (bLaunchFailed)
			{
				return FText::FromString(TEXT("无法载入该战场，请检查游戏文件。"));
			}
			const auto Config = SelectedConfig(0);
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
	const auto Chart = SNew(SRealmMapPreview).Setup(this);
	MapWidget = Chart;
	const auto Briefing = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 16)).ColorAndOpacity(Gold)
			.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("战场预览　·　%d 人布局"), SeatCount)); })
		]
		+ SVerticalBox::Slot().AutoHeight()[Chart]
		+ SVerticalBox::Slot().AutoHeight().Padding(0,14,0,8)
		[Label(TEXT("数字　出生点　　　■　晶矿　　　◇　富矿"), 14, Ivory)]
		+ SVerticalBox::Slot().AutoHeight()[Label(TEXT("全图 1,200 × 1,200 米，灰色岩区阻挡地面单位。"), 14, Gold)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)[Label(TEXT("矿区数量随人数变化，空出生区不会额外产矿。"), 14, Ivory)];
	return SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.004f,.012f,.021f,.52f))
		.HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.007f,.02f,.032f,.96f)).Padding(30)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(596)[Content]]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36,0,0,0)
					[SNew(SBox).WidthOverride(368)[Briefing]]
				]
			]
		];
}
