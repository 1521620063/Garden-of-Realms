#include "UI/RealmCodex.h"

#include "Core/RealmCatalogAsset.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "UI/RealmBootMenu.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void URealmCodex::Populate(const URealmCatalogAsset* Data)
{
	Pages.Reset();
	Current = INDEX_NONE;
	if (!Data)
	{
		return;
	}
	auto Add = [this](const TCHAR* Title, const TCHAR* Subtitle, const TCHAR* Story, FName Id = NAME_None)
	{
		Pages.Add(FRealmCodexEntry{Title, Subtitle, Story, Id, {}});
	};
	Add(TEXT("第七站台"), TEXT("序章　　2177 年 9 月 23 日　·　地球，白鹭湾"),
		TEXT("凌晨四点十七分，调度台上一盏封存多年的灯亮了。电话里，一个女孩踮着脚告诉林遥，洪水已经淹到了钟楼。女孩看得见海边的红灯。林遥把灯切成绿色，听筒那头立刻传来了回答。\n\n")
		TEXT("十一分钟后，列车驶过半截桥墩，消失在清晨里。天亮前，它从山顶旧站带回三百一十二名乘客、四十七袋种子和一枚铜币。币上那座临海车站，林遥许多年后才认出来。"));
	Add(TEXT("陌生的天空"), TEXT("第一章　　2177 至 2179 年　·　庭中腹地"),
		TEXT("地球测绘队沿着干涸的河床走了十七天，才认出两岸的石壁是桥栏。无人机升到万米高空，拍到另一队旅人。松梢旁泊着一条渡船，穿蓑衣的剑修打出旗语，请它靠左飞。\n\n")
		TEXT("两年后，五方使者带着五个名字来这里会盟。他们合力读懂了桥栏上写给旅人的古字，凡带来一抔故土、一粒种子的人，皆可入庭。第一幅合绘的地图上从此有了万象之庭。"));
	Add(TEXT("坠落的浮空城"), TEXT("第二章　　2178 年　·　艾瑟兰，第九城"),
		TEXT("大交汇那天，十三座学院城校过钟，海面又传来第十四声。第二年，第九城的果园从云里落下。测绘船四周漂满红苹果，最后落在伊蕾船头的，是一架缠满牵牛花的秋千。\n\n")
		TEXT("议会决定合编十三种律典。试验新律时，来访的永夜使者走过月桂树，脚印却在沙地上断了。伊蕾俯身抠掉了表示「活物」的词。过了好一阵，下一枚脚印才出现。"));
	Add(TEXT("天门之外"), TEXT("第三章　　2180 年　·　云海九洲，渡口"),
		TEXT("仙山一座接一座地往云下沉。沈照微在群山根部找到了绷紧的金线，每一根都穿过庭门，系在异乡人固守疆土的界桩上。九宗掌门命她持剑断脉。\n\n")
		TEXT("渡口对岸的石碑上，还留着她幼年刻过的字。故乡遭过山洪，三千户人家迁到了这里。斩下这一剑，群山会复起，对岸的田土却会沉没。那夜，三万六千名弟子收到传书。明日辰时，随我负山。"));
	Add(TEXT("世界树的挽歌"), TEXT("第四章　　2181 年　·　九拱桥"),
		TEXT("联邦要把净水机组送到东岸，王庭七村要赶往春牧谷。伊蕾记起拓片上有两层拱券。众人抢修桥下旧路，沈照微撤剑，承露峰的山门落在两座桥墩之间，接住了断坡。\n\n")
		TEXT("第七头巨兽跪倒在碎石间。村民卸下门板搭成长滑道，把老人和孩子送上河岸。天亮后，榛枝在破碎的信号灯上刻下七个村名，请书记员把它们都写进地图。"));
	Add(TEXT("永夜的钟声"), TEXT("第五章　　2182 年冬　·　沉海，百里长碑"),
		TEXT("钻头离长碑只剩四十尺。弥珂拔剑登上脚手架，听见一名联邦青年正用古语念碑上的姓名。他每念错一次，下面就有人纠正。那位刚刚苏醒的亡灵，教了他整整一夜。\n\n")
		TEXT("黎明时陆铎下令停钻二十四小时。五方把第一份停火令签在钻井深度表背面。三十万册空白的书送到各军阵中，士兵们挨着坐下，开始抄录陌生人的一生。"));
	Add(TEXT("失落的庭院"), TEXT("第六章　　2182 年　·　日冕城"),
		TEXT("沉海下，一百零八座钟楼接连鸣响。长碑、拓片和旧车票把五方带回日冕城的往事。长昼王曾把正午留给自己的王都，代价却沿着古道传到了远方。城沉入海底，只用了十一分钟。\n\n")
		TEXT("五方复原了古代的通行时刻。只要各军肯依次交出道路，五个故乡就都有归路。谁先松开界桩，谁便先把家门敞在别人的军队面前。"));
	Add(TEXT("万象归途"), TEXT("终章　　2183 年 9 月 23 日　·　总枢纽"),
		TEXT("凌晨四点十七分，林遥扳下总闸。第二分钟，伊蕾托起沉海。第四分钟，沈照微散尽修为，山脉重新抬头。第七分钟，榛枝用锔好的木碗舀起泉水。第十分钟，五军齐声念出亡者的姓名。\n\n")
		TEXT("第十一分钟，远方号卸下龙骨，最后一座界桩沉入大海。五条归路第一次轮换通行。白鹭湾前哨改为自由港。次年，地球侧的七号站台正式通车。"));

	Add(TEXT("曙光联邦"), TEXT("地球　·　科技文明　　跨界运输总调度长　林遥"),
		TEXT("2178 年，各国签署《曙光公约》。最早的架线人在庭门外建起检疫站、学校和电台，把铁路架上石柱。第一座轨道中继站升空，失联七个月的勘探员纷纷打电话回家，白鹭湾的通信网瘫痪了半个下午。"), TEXT("FED"));
	Add(TEXT("奥术议会"), TEXT("艾瑟兰　·　魔法文明　　律典校订者　伊蕾"),
		TEXT("艾瑟兰人最早想把粮仓升到洪水够不到的地方。后来连学校和葡萄园也升上了天空。十三座学院城各掌一部律典。庭门重开后，法师们要让法术在异乡依然有效，也要给灯火里的生命留下位置。"), TEXT("ARC"));
	Add(TEXT("太虚仙盟"), TEXT("云海九洲　·　修仙文明　　守脉人　沈照微"),
		TEXT("九洲修士飞升前要下山还债。借过河神的水，就沿岸种柳。修为若取自山河，也要如数归还。沈照微十六岁时，见一位老道士为了堵好田埂上的豁口，错过了天门。第二年春天，那条沟里开满了白莲。"), TEXT("TAI"));
	Add(TEXT("翡翠王庭"), TEXT("艾尔维亚　·　奇幻文明　　领航员　榛枝"),
		TEXT("七村每年推选一位认路的人，把一只木碗交给她。她去谁家讨水喝，谁家门前就是当天的王庭。世界树扎根于艾尔维亚，根系穿过庭门汲取泉水。守住古道，兽群和背上的村落才能赶上季节。"), TEXT("EMR"));
	Add(TEXT("永夜帝国"), TEXT("永夜之境　·　亡灵文明　　第九任守名人　弥珂"),
		TEXT("太阳熄灭那天，人们把第二天想做的事写进《明日》。祭司把祖陵的灯火分给每户人家。只要还有人叫得出你的名字，记得你生前的一件事，你就能在灯下保持原貌。失去最后一位亲友的人，由守名人接手。"), TEXT("NGT"));
	const auto& Abilities = Data->GetCatalog().GetAbilities();
	for (auto& Entry : Pages)
	{
		if (Entry.Civilization.IsNone())
		{
			continue;
		}
		for (const TCHAR* Suffix : {TEXT("_A16"), TEXT("_A17")})
		{
			const auto& Skill = Abilities.FindChecked(FName(*(Entry.Civilization.ToString() + Suffix)));
			Entry.Rules += (Entry.Rules.IsEmpty() ? TEXT("") : TEXT("\n\n")) + Skill.NameZh + TEXT("　") + Skill.EffectZh;
		}
	}
	SelectEntry(0);
}

void URealmCodex::Open(URealmBootMenu* Menu, const URealmCatalogAsset* Data)
{
	Parent = Menu;
	Populate(Data);
	SetIsFocusable(true);
	AddToViewport(5);
	GetOwningPlayer()->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

bool URealmCodex::SelectEntry(int32 Index)
{
	if (!Pages.IsValidIndex(Index))
	{
		return false;
	}
	Current = Index;
	if (const auto Scroll = ReadingPane.Pin())
	{
		Scroll->ScrollToStart();
	}
	return true;
}

FReply URealmCodex::Turn(int32 Direction)
{
	if (Pages.Num())
	{
		SelectEntry((Current + Direction + Pages.Num()) % Pages.Num());
	}
	return FReply::Handled();
}

FReply URealmCodex::Back()
{
	if (Parent.IsValid())
	{
		Parent->CloseSetup();
	}
	RemoveFromParent();
	return FReply::Handled();
}

FReply URealmCodex::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		return Back();
	}
	if (Event.GetKey() == EKeys::Left || Event.GetKey() == EKeys::Right)
	{
		return Turn(Event.GetKey() == EKeys::Left ? -1 : 1);
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmCodex::RebuildWidget()
{
	if (!Pages.IsValidIndex(Current))
	{
		return SNullWidget::NullWidget;
	}
	const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(243,202,137));
	const FLinearColor Ivory = FLinearColor::FromSRGBColor(FColor(255,248,224));
	const FLinearColor Ink(.007f,.021f,.034f);
	const FLinearColor Muted(.48f,.66f,.69f);
	auto Label = [](FString Caption, int32 Size, FLinearColor Tint)
	{
		return SNew(STextBlock).Text(FText::FromString(Caption))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size)).ColorAndOpacity(Tint);
	};
	auto Action = [&](FString Caption, FOnClicked Handler)
	{
		return SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(FMargin(14,10))
			.OnClicked(Handler)[Label(Caption, 15, Gold)];
	};
	const auto List = SNew(SVerticalBox);
	for (int32 I = 0; I < Pages.Num(); ++I)
	{
		if (I == 0 || (!Pages[I].Civilization.IsNone() && Pages[I-1].Civilization.IsNone()))
		{
			List->AddSlot().AutoHeight().Padding(10,I ? 14 : 0,0,6)
				[Label(I ? TEXT("五个故乡") : TEXT("交汇之年"), 14, Gold)];
		}
		List->AddSlot().AutoHeight().Padding(0,1)
		[
			SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
			.OnClicked_Lambda([this,I]() { SelectEntry(I); return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(Brush).Padding(FMargin(10,6))
				.BorderBackgroundColor_Lambda([this,I,Gold]() { return FSlateColor(Current == I ? Gold : FLinearColor(.023f,.055f,.072f)); })
				[
					SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("%02d    %s"), I+1, *Pages[I].Title)))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
					.ColorAndOpacity_Lambda([this,I,Ink,Ivory]() { return FSlateColor(Current == I ? Ink : Ivory); })
				]
			]
		];
	}
	auto Field = [this](FString FRealmCodexEntry::*Value, int32 Size, FLinearColor Tint)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size)).ColorAndOpacity(Tint)
			.Text_Lambda([this,Value]() { return FText::FromString(Pages[Current].*Value); }).WrapTextAt(600.f).LineHeightPercentage(1.25f);
	};
	const auto Scroll = SNew(SScrollBox)
		+ SScrollBox::Slot()[Field(&FRealmCodexEntry::Story,18,Ivory)]
		+ SScrollBox::Slot().Padding(0,16,0,0)
		[
			SNew(SBox).Visibility_Lambda([this]() { return Pages[Current].Rules.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
			[Field(&FRealmCodexEntry::Rules,16,Gold)]
		];
	ReadingPane = Scroll;
	return SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.002f,.01f,.02f,.54f))
		.Padding(24).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Ink).Padding(32)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(248)[List]]
					+ SHorizontalBox::Slot().AutoWidth().Padding(40,0,0,0)
					[
						SNew(SBox).WidthOverride(632)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[Label(TEXT("万象之庭　 /　 文明百科"), 15, Gold)]
							+ SVerticalBox::Slot().AutoHeight().Padding(0,16,0,0)[Field(&FRealmCodexEntry::Title,34,Ivory)]
							+ SVerticalBox::Slot().AutoHeight()[Field(&FRealmCodexEntry::Subtitle,15,Muted)]
							+ SVerticalBox::Slot().AutoHeight().Padding(0,20,0,0)[SNew(SBox).HeightOverride(350)[Scroll]]
							+ SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Bottom)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Action(TEXT("← 上一篇"), FOnClicked::CreateUObject(this, &ThisClass::Turn,-1))]
								+ SHorizontalBox::Slot().AutoWidth()[Action(TEXT("下一篇 →"), FOnClicked::CreateUObject(this, &ThisClass::Turn,1))]
								+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right)
								[Action(TEXT("返回主菜单　Esc"), FOnClicked::CreateUObject(this, &ThisClass::Back))]
							]
						]
					]
				]
			]
		];
}
