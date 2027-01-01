#include "UI/RealmAbilityBar.h"
#include "UI/RealmCommandIcons.h"

#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmHarvestComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
FString AbilityTarget(const FRealmAbilityDefinition& Skill, FName& Direct)
{
	const FName Id = Skill.Id;
	if (FRealmAbilityResolver::SelfSkillFor(Skill.OwnerId) == Id || Id == TEXT("NGT_A06") || Id == TEXT("ARC_A06")
		|| Id == TEXT("EMR_A04") || Id == TEXT("EMR_A07") || Id == TEXT("EMR_A14"))
	{
		Direct = Id;
		return TEXT("右键自身");
	}
	if (Id == TEXT("TAI_A13"))
	{
		Direct = Id;
		return TEXT("剑阵内 Ctrl + 右键");
	}
	if (Id == TEXT("FED_A16"))
	{
		return TEXT("右键供电，Ctrl + 右键维修");
	}
	if (Id == TEXT("FED_A18"))
	{
		return TEXT("生产栏切换本厂产线");
	}
	if (Id == TEXT("FED_A09"))
	{
		return TEXT("右键己方机械或建筑");
	}
	if (Id == TEXT("ARC_A09") || Id == TEXT("TAI_A09"))
	{
		return TEXT("右键己方受伤单位");
	}
	if (Id == TEXT("NGT_A09"))
	{
		return TEXT("右键己方魂灯");
	}
	if (Id == TEXT("NGT_A16"))
	{
		return TEXT("生产栏选择入库魂灯");
	}
	if (Id == TEXT("NGT_A17"))
	{
		return TEXT("在生产栏发动");
	}
	if (Id == TEXT("TAI_A16"))
	{
		return TEXT("右键阵眼切阵，弟子右键阵眼闭关");
	}
	if (Id == TEXT("EMR_A09"))
	{
		return FString::Printf(TEXT("%.0f 米内右键工坊装载，Ctrl + 右键地面展开"), FRealmMobileWorkshop::ReachCm / 100.);
	}
	if (Id == TEXT("TAI_A05") || Id == TEXT("NGT_A05"))
	{
		return TEXT("Ctrl + 右键敌方空军");
	}
	if (Id == TEXT("TAI_A04") || Id == TEXT("NGT_A04"))
	{
		return TEXT("Ctrl + 右键敌方重甲");
	}
	if (FRealmAbilityResolver::TargetsEnemyUnit(Id) || Id == TEXT("ARC_A05"))
	{
		return TEXT("Ctrl + 右键敌军");
	}
	const auto* Burst = FRealmAbilityResolver::BurstFor(Skill.OwnerId);
	if (Id == TEXT("TAI_A03") || (Burst && Burst->Directed()))
	{
		return Burst && Burst->Shape == FRealmGroundBurst::EShape::Rain ? TEXT("Ctrl + 右键指定落区") : TEXT("Ctrl + 右键指定方向");
	}
	if (FRealmAbilityResolver::DashFor(Skill.OwnerId) || Id == TEXT("ARC_A12"))
	{
		return TEXT("Ctrl + 右键同层落点");
	}
	return TEXT("Ctrl + 右键可见地面");
}

FString UnitEffect(const FRealmAbilityDefinition& Skill, const URealmProductionComponent& Lines, uint8 Seat)
{
	const FName Id = Skill.Id;
	if (Id == TEXT("ARC_A03"))
	{
		return FString::Printf(TEXT("半径 %d 米的湿地持续 10 秒"), Lines.HasTechnology(Seat, TEXT("ARC_T04")) ? 10 : 8);
	}
	if (Id == TEXT("ARC_A04"))
	{
		return TEXT("湿地减速 35%，干地减速 15%，持续 6 秒");
	}
	if (Id == TEXT("ARC_A05"))
	{
		return FString::Printf(TEXT("造成 65 伤害，湿地额外弹射至多 %d 个不同目标，弹射伤害减半"),
			Lines.HasTechnology(Seat, TEXT("ARC_T11")) ? 4 : 3);
	}
	if (Id == TEXT("ARC_A06"))
	{
		return FString::Printf(TEXT("首次受击后 %d 秒内减伤 20%%"), Lines.HasTechnology(Seat, TEXT("ARC_T05")) ? 7 : 5);
	}
	if (Id == TEXT("ARC_A13"))
	{
		return FString::Printf(TEXT("半径 %d 米内敌方地面单位定身 2 秒"), Lines.HasTechnology(Seat, TEXT("ARC_T06")) ? 8 : 6);
	}
	if (Id == TEXT("TAI_A03"))
	{
		return FString::Printf(TEXT("直线 8 米内至多 %d 名敌人受到 20 伤害"), Lines.HasTechnology(Seat, TEXT("TAI_T04")) ? 4 : 3);
	}
	if (Id == TEXT("TAI_A04"))
	{
		return FString::Printf(TEXT("重甲目标承受伤害提高 15%%，持续 %d 秒"), Lines.HasTechnology(Seat, TEXT("TAI_T05")) ? 7 : 5);
	}
	if (Id == TEXT("EMR_A04"))
	{
		return FString::Printf(TEXT("静止 6 秒，承受伤害降低 %d%%"), Lines.HasTechnology(Seat, TEXT("EMR_T07")) ? 45 : 35);
	}
	if (Id == TEXT("EMR_A14"))
	{
		return FString::Printf(TEXT("半径 %d 米内敌军受到 110 伤害并被击晕 1 秒"), Lines.HasTechnology(Seat, TEXT("EMR_T06")) ? 8 : 6);
	}
	if (Id == TEXT("NGT_A06"))
	{
		return FString::Printf(TEXT("获得 %d 点护盾，持续 7 秒"), Lines.HasTechnology(Seat, TEXT("NGT_T05")) ? 225 : 160);
	}
	if (Id == TEXT("FED_A09"))
	{
		return TEXT("6 米内每秒为己方机械或建筑恢复 15 生命");
	}
	return Skill.EffectZh;
}

FString HarvestDetail(FName Civilization, const FRealmResearch& Research)
{
	auto Seconds = [](int32 Steps) { return FString::SanitizeFloat(Steps / 20., 0); };
	FString Detail = FString::Printf(TEXT("上限 %d 庭晶　·　装载 %s 秒　·　卸货 %s 秒"),
		Research.CargoLimit(), *Seconds(Research.LoadSteps(false)), *Seconds(Research.UnloadSteps(Civilization)));
	if (Civilization == TEXT("FED"))
	{
		Detail += TEXT("\n满载自动返程");
		if (Research.HasCompleted(TEXT("FED_T01")))
		{
			Detail += TEXT("，空载加速 15%");
		}
	}
	else if (Civilization == TEXT("ARC"))
	{
		if (Research.HasCompleted(TEXT("ARC_T02")))
		{
			Detail += TEXT("\n满载加速 20%");
		}
		if (Research.HasCompleted(TEXT("ARC_T03")))
		{
			Detail += TEXT("，整批交付额外获得 10 庭晶");
		}
	}
	else if (Civilization == TEXT("TAI"))
	{
		Detail += Research.HasCompleted(TEXT("TAI_T01")) ? TEXT("\n返程加速 20%") : TEXT("\n返程加速 10%");
	}
	else if (Civilization == TEXT("EMR"))
	{
		Detail += Research.HasCompleted(TEXT("EMR_T01")) ? TEXT("\n林道加速 25%") : TEXT("\n林道加速 15%");
		if (Research.LoadSteps(true) != Research.LoadSteps(false))
		{
			Detail += FString::Printf(TEXT("，泉内矿点 %s 秒装满"), *Seconds(Research.LoadSteps(true)));
		}
	}
	else if (Civilization == TEXT("NGT"))
	{
		Detail += Research.HasCompleted(TEXT("NGT_T01")) ? TEXT("\n满载减伤 20%") : TEXT("\n满载减伤 10%");
	}
	return Detail;
}

int32 AbilityPeriod(const FRealmAbilityDefinition& Skill, const URealmProductionComponent& Lines, uint8 Seat)
{
	const FName Id = Skill.Id;
	if (Id == TEXT("FED_A16") && Lines.HasTechnology(Seat, TEXT("FED_T10")))
	{
		return 4;
	}
	if (Id == TEXT("FED_A18") && Lines.HasTechnology(Seat, TEXT("FED_T11")))
	{
		return 3;
	}
	if (Id == TEXT("FED_A17") && Lines.HasTechnology(Seat, TEXT("FED_T12")))
	{
		return 165;
	}
	if (Id == TEXT("TAI_A13") && Lines.HasTechnology(Seat, TEXT("TAI_T12")))
	{
		return 40;
	}
	if (Id == TEXT("EMR_A07") && Lines.HasTechnology(Seat, TEXT("EMR_T05")))
	{
		return 16;
	}
	return FMath::RoundToInt(Skill.CooldownS);
}
}

FRealmAbilityCard FRealmAbilityCard::Describe(const FRealmAbilityDefinition& Skill, const URealmProductionComponent& Lines,
	uint8 Seat, int32 Remaining, int32 Elements)
{
	FRealmAbilityCard Card;
	const FName Id = Skill.Id;
	if (!GetDefault<URealmCivilizationComponent>()->HasAbilityOrder(Id))
	{
		Card.Title = Skill.NameZh + TEXT("　·　自动");
		if (Skill.Kind == TEXT("采集"))
		{
			static const FRealmResearch Base;
			const auto* Research = Lines.ResearchFor(Seat);
			Card.Detail = HarvestDetail(Skill.CivilizationId, Research ? *Research : Base);
		}
		else if (Id == TEXT("EMR_A16"))
		{
			const int32 Radius = Lines.HasTechnology(Seat, TEXT("EMR_T10")) ? 12 : 10;
			Card.Detail = FString::Printf(TEXT("半径 %d 米内己方部队每秒恢复 6 生命，重叠只生效一次"), Radius);
		}
		else if (Id == TEXT("ARC_A16"))
		{
			const TCHAR* Period = Lines.HasTechnology(Seat, TEXT("ARC_T10")) ? TEXT("2.5") : TEXT("3");
			Card.Detail = FString::Printf(TEXT("每 %s 秒获得 1 元素，每塔最多 30 点"), Period);
		}
		else
		{
			Card.Detail = Skill.EffectZh;
		}
		return Card;
	}

	Card.Command = Id;
	const int32 Cost = FRealmElementField::CostOf(Id);
	FString Price = Cost ? FString::Printf(TEXT("%d 元素"), Cost) : TEXT("无消耗");
	if (Id == TEXT("FED_A09"))
	{
		Price = TEXT("每秒 2 庭晶");
	}
	if (Id == TEXT("FED_A16"))
	{
		Price = TEXT("供电免费，维修每秒至多 2 庭晶");
	}
	if (Id == TEXT("TAI_A16"))
	{
		Price = TEXT("切阵免费，闭关完成消耗 100 修为");
	}
	if (Id == TEXT("NGT_A16") || Id == TEXT("NGT_A17"))
	{
		Price = Lines.HasTechnology(Seat, TEXT("NGT_T12")) ? TEXT("原价 55% 庭晶") : TEXT("原价 60% 庭晶");
	}
	const int32 Seconds = AbilityPeriod(Skill, Lines, Seat);
	const TCHAR* Timer = Id == TEXT("NGT_A16") ? TEXT("收灯") : Id == TEXT("FED_A18") ? TEXT("停产")
		: Skill.Kind == TEXT("终极能力") ? TEXT("充能") : TEXT("冷却");
	FString Window = Skill.TelegraphS > 0.f ? FString::Printf(TEXT("敌方预警 %.0f 秒"), double(Skill.TelegraphS)) : TEXT("无预警");
	if (const auto* Burst = FRealmAbilityResolver::BurstFor(Skill.OwnerId); Burst && Burst->IsSalvo())
	{
		const TCHAR* Pattern = Burst->Shape == FRealmGroundBurst::EShape::BombRun ? TEXT("沿直线投弹") : TEXT("打击同一落区");
		Window += FString::Printf(TEXT("\n每隔 %.1f 秒%s一次"), FRealmGroundBurst::SalvoInterval / 20., Pattern);
	}
	if (Id == TEXT("FED_A04"))
	{
		Window = TEXT("引导 2 秒可打断");
	}
	if (Id == TEXT("FED_A08"))
	{
		Window = TEXT("展开 3 秒");
	}
	if (Id == TEXT("EMR_A09"))
	{
		Window = Lines.HasTechnology(Seat, TEXT("EMR_T11")) ? TEXT("装卸各 4 秒") : TEXT("装卸各 6 秒");
	}
	if (Id == TEXT("TAI_A16"))
	{
		Window = Lines.HasTechnology(Seat, TEXT("TAI_T10")) ? TEXT("闭关 17 秒可中断") : TEXT("闭关 20 秒可中断");
	}
	Card.Action = AbilityTarget(Skill, Card.Direct);
	Card.Title = Skill.NameZh + TEXT("　·　主动　·　") + Card.Action;
	const TCHAR* PriceSeparator = Id == TEXT("TAI_A16") ? TEXT("\n") : TEXT("　·　");
	Card.Detail = FString::Printf(TEXT("%s%s%s %d 秒　·　%s"), *Price, PriceSeparator, Timer, Seconds, *Window);
	if (Id == TEXT("FED_A16"))
	{
		Card.Detail += TEXT("\n每站一条回路，生产加速 25% 或射击间隔缩短 20%")
			TEXT("\n维修受损非核心建筑，每秒最多恢复 20 生命");
	}
	else if (Id == TEXT("FED_A18"))
	{
		Card.Detail += TEXT("\n常规线　·　磁轨战车、轮式护卫车\n重装线　·　攻城炮车、工程无人机")
			TEXT("\n匹配加速 10%，换线保留队列");
	}
	else if (Id == TEXT("EMR_A09"))
	{
		Card.Detail += TEXT("\n运输时工坊停产，巨兽减速 20%");
		if (Lines.HasTechnology(Seat, TEXT("EMR_T08")))
		{
			Card.Detail += TEXT("，携带工坊时获得 200 点护盾");
		}
	}
	else if (Id == TEXT("TAI_A16"))
	{
		const int32 Radius = Lines.HasTechnology(Seat, TEXT("TAI_T11")) ? 12 : 10;
		Card.Detail += FString::Printf(TEXT("\n阵眼 %d 米内至少 3 人结阵，每次仅供一人闭关\n中断闭关保留修为"), Radius);
	}
	else if (Id == TEXT("NGT_A16"))
	{
		const int32 Reach = Lines.HasTechnology(Seat, TEXT("NGT_T11")) ? 18 : 15;
		Card.Detail += FString::Printf(TEXT("\n自动回收 %d 米内己方魂灯，重塑工时 75%%，向上取整"), Reach);
	}
	else if (Id == TEXT("NGT_A17"))
	{
		Card.Detail += TEXT("\n按入库顺序取至多 5 盏，重塑时间减半，仍占人口和守名塔队列");
	}
	else if (Skill.Kind == TEXT("终极能力"))
	{
		const auto Effect = FRealmAbilityResolver::AreaUltimate(Id, Lines, Seat);
		if (Id == TEXT("EMR_A17"))
		{
			Card.Detail += FString::Printf(TEXT("\n%d 米内己方部队每秒恢复 60 生命，减伤 20%%，持续 %d 秒"),
				Effect.RadiusCm / 100, Effect.Pulses);
		}
		else if (Effect.Damage > 0)
		{
			const TCHAR* Targets = Effect.bHitsAir ? TEXT("地面、空中和建筑") : TEXT("地面和建筑");
			Card.Detail += FString::Printf(TEXT("\n半径 %d 米，敌方%s　·　%d 批，每批 %d 伤害%s\n锁定落点，单次施法对每座核心上限 25%%"),
				Effect.RadiusCm / 100, Targets, Effect.Pulses, Effect.Damage, Effect.Pulses > 1 ? TEXT("，间隔 1 秒") : TEXT(""));
		}
	}
	else
	{
		Card.Detail += TEXT("\n") + UnitEffect(Skill, Lines, Seat);
	}
	if (Remaining > 0)
	{
		const bool bFacility = Id == TEXT("FED_A16") || Id == TEXT("FED_A18");
		Card.Title += FString::Printf(TEXT("%s%s剩余 %.1f 秒"), bFacility ? TEXT("\n") : TEXT("　|　"), Timer, Remaining * .05);
		Card.bWaiting = Id != TEXT("NGT_A16");
	}
	else if (Cost > Elements)
	{
		Card.Title += TEXT("　|　元素不足");
		Card.bWaiting = true;
	}
	return Card;
}

void URealmAbilityBar::Open(const URealmCatalogAsset* Data, URealmProductionComponent* Lines)
{
	Catalog = Data;
	Production = Lines;
	for (const auto& Pair : Data->GetCatalog().GetAbilities())
	{
		ByOwner.Add(Pair.Value.OwnerId, Pair.Key);
	}
	AddToViewport(3);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

FRealmAbilityCard URealmAbilityBar::SelectionCard() const
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* State = GetWorld() ? GetWorld()->GetGameState<ARealmGameState>() : nullptr;
	if (!Player || !Catalog || !Production || !Player->BlueprintId.IsNone() || Player->IsEliminated()
		|| Player->HasResult() || (State && State->IsFinished()))
	{
		return {};
	}
	const auto Ids = Player->GetSelectedIds();
	const auto* Source = Ids.Num() == 1 ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Ids[0]) : nullptr;
	if (!Source || Source->GetOwnerSeat() != Player->GetSeatId())
	{
		return {};
	}
	const auto* Skill = Catalog->GetCatalog().GetAbilities().Find(ByOwner.FindRef(Source->GetDefinitionId()));
	if (!Skill)
	{
		return {};
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bHarvester = Skill->Kind == TEXT("采集");
	auto Describe = [&](int32 Remaining, int32 Elements, bool bRestoring, int32 Cargo, bool bFull,
		const FRealmObservedEntity* Row)
	{
		auto Card = FRealmAbilityCard::Describe(*Skill, *Production, Seat, Remaining, Elements);
		if (bHarvester)
		{
			const TCHAR* StateText = bFull ? TEXT("满载") : Cargo ? TEXT("未满载") : TEXT("空载");
			Card.Title += FString::Printf(TEXT("　|　本趟 %d 庭晶（%s）"), Cargo, StateText);
		}
		if (Skill->Id == TEXT("FED_A18"))
		{
			const auto* Civ = Production->Civilization.Get();
			const bool bHeavy = Row ? Row->bHeavyLine : Civ->Power.IsHeavy(Ids[0]);
			const bool bPowered = Row ? Row->bPowered : Civ->Power.Rate(Ids[0]) > 1.f;
			const TCHAR* Line = bHeavy ? TEXT("重装线") : TEXT("常规线");
			const TCHAR* Next = bHeavy ? TEXT("常规线") : TEXT("重装线");
			Card.Title += Remaining ? FString::Printf(TEXT("　|　转入%s"), Next) : FString::Printf(TEXT("　|　%s"), Line);
			const FString Matched = FString::SanitizeFloat(FRealmPowerGrid::RunningRate(bPowered, true) / 10., 0);
			Card.Detail += FString::Printf(TEXT("\n%s　·　%s匹配 %s%%，其他 %d%%"),
				bPowered ? TEXT("已供电") : TEXT("未供电"), Remaining ? TEXT("复产后") : TEXT(""),
				*Matched, FRealmPowerGrid::RunningRate(bPowered, false) / 10);
		}
		if (bRestoring)
		{
			Card.Detail += TEXT("\n万物复苏生效中　·　每秒恢复 60 生命　·　减伤 20%");
		}
		return Card;
	};
	if (Player->HasAuthority())
	{
		const auto* Civ = Production->Civilization.Get();
		const auto* Mode = bHarvester ? GetWorld()->GetAuthGameMode() : nullptr;
		const auto* Mine = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		return Civ ? Describe(Civ->AbilityCooldown(*Source), Civ->Elements.Energy(Seat),
			Civ->Abilities.Protected(Ids[0]), Mine ? Mine->Cargo(Ids[0]) : 0, Mine && Mine->FullLoad(Ids[0]), nullptr) : FRealmAbilityCard{};
	}
	const auto& View = Player->BattleView();
	const auto* Row = View.Entities.FindByPredicate([Source, Seat](const auto& Item)
	{
		return Item.Id == Source->GetEntityId() && Item.Owner == Seat && !Item.bRemembered;
	});
	return Row ? Describe(Row->AbilityCooldown, View.Elements, Row->bRestorationWard,
		Row->CarriedCrystals, Row->bFullAtLoading, Row) : FRealmAbilityCard{};
}

FString URealmAbilityBar::AbilitySummary() const
{
	const auto Card = SelectionCard();
	return Card.Title.IsEmpty() ? FString() : Card.Title + TEXT("\n") + Card.Detail;
}

TSharedRef<SWidget> URealmAbilityBar::RebuildWidget()
{
	const auto Font = FCoreStyle::GetDefaultFontStyle("Regular", 15);
	const auto* Icons = URealmCommandIcons::ForPanel(*this, Catalog);
	const auto Command = TAttribute<FName>::CreateLambda([this]() { return SelectionCard().Command; });
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 116)
		[
			SNew(SBorder)
			.Visibility_Lambda([this]() { return SelectionCard().Title.IsEmpty() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(.009f,.023f,.046f,.96f))
			.Padding(FMargin(18, 9))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Icons ? Icons->Selected(Command) : SNullWidget::NullWidget
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10,0,0,0)
				[
					SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font).WrapTextAt(610)
						.ColorAndOpacity_Lambda([this]() -> FSlateColor
						{
							return FSlateColor(SelectionCard().bWaiting ? FLinearColor(1.f,.68f,.26f) : FLinearColor(.36f,1.f,.84f));
						})
						.Text_Lambda([this]() { return FText::FromString(SelectionCard().Title); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
					[
						SNew(STextBlock).Font(Font).WrapTextAt(610)
						.ColorAndOpacity(FLinearColor(.78f,.87f,1.f))
						.Text_Lambda([this]() { return FText::FromString(SelectionCard().Detail); })
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)
				[
					SNew(SButton).Tag(TEXT("CastSelf")).ContentPadding(FMargin(14, 7))
					.Visibility_Lambda([this]() { return SelectionCard().Direct.IsNone() ? EVisibility::Collapsed : EVisibility::Visible; })
					.IsEnabled_Lambda([this]() { return !SelectionCard().bWaiting; })
					.OnClicked_Lambda([this]()
					{
						const auto Card = SelectionCard();
						if (!Card.Direct.IsNone() && !Card.bWaiting)
						{
							CastChecked<ARealmPlayerController>(GetOwningPlayer())->UseAbility(Card.Direct);
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font).Text(FText::FromString(TEXT("施放")))
					]
				]
			]
		];
}
