#include "UI/RealmAbilityBar.h"

#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Core/RealmGameState.h"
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
		return TEXT("右键己方设施供电，Ctrl + 右键维修");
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
		return TEXT("生产栏重塑前 5 盏魂灯");
	}
	if (Id == TEXT("TAI_A16"))
	{
		return TEXT("右键阵眼切阵，弟子右键阵眼闭关");
	}
	if (Id == TEXT("EMR_A09"))
	{
		return TEXT("右键工坊装载，Ctrl + 右键地面展开");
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
	if (FRealmAbilityResolver::DashFor(Skill.OwnerId) || Id == TEXT("ARC_A12"))
	{
		return TEXT("Ctrl + 右键同层落点");
	}
	return TEXT("Ctrl + 右键可见地面");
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
		Card.Detail = Skill.EffectZh;
		return Card;
	}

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
	if (Id == TEXT("NGT_A16") || Id == TEXT("NGT_A17"))
	{
		Price = Lines.HasTechnology(Seat, TEXT("NGT_T12")) ? TEXT("原价 55% 庭晶") : TEXT("原价 60% 庭晶");
	}
	const int32 Seconds = AbilityPeriod(Skill, Lines, Seat);
	const TCHAR* Timer = Id == TEXT("NGT_A16") ? TEXT("收灯") : Id == TEXT("FED_A18") ? TEXT("停产")
		: Skill.Kind == TEXT("终极能力") ? TEXT("充能") : TEXT("冷却");
	FString Window = Skill.TelegraphS > 0.f ? FString::Printf(TEXT("敌方预警 %.0f 秒"), double(Skill.TelegraphS)) : TEXT("无预警");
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
		Window = TEXT("装卸各 6 秒");
	}
	if (Id == TEXT("TAI_A16"))
	{
		Window = TEXT("闭关 20 秒可中断");
	}
	Card.Action = AbilityTarget(Skill, Card.Direct);
	Card.Title = Skill.NameZh + TEXT("　·　主动　·　") + Card.Action;
	Card.Detail = FString::Printf(TEXT("%s　·　%s %d 秒　·　%s"), *Price, Timer, Seconds, *Window);
	if (Id == TEXT("EMR_A17"))
	{
		const int32 Duration = Lines.HasTechnology(Seat, TEXT("EMR_T12")) ? 15 : 12;
		Card.Detail += FString::Printf(TEXT("\n15 米内己方部队每秒恢复 60 生命，减伤 20%%，持续 %d 秒"), Duration);
	}
	if (Remaining > 0)
	{
		Card.Title += FString::Printf(TEXT("　|　%s剩余 %.1f 秒"), Timer, Remaining * .05);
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
	auto Describe = [&](int32 Remaining, int32 Elements, bool bRestoring)
	{
		auto Card = FRealmAbilityCard::Describe(*Skill, *Production, Seat, Remaining, Elements);
		if (bRestoring)
		{
			Card.Detail += TEXT("\n万物复苏生效中　·　每秒恢复 60 生命　·　减伤 20%");
		}
		return Card;
	};
	if (Player->HasAuthority())
	{
		const auto* Civ = Production->Civilization.Get();
		return Civ ? Describe(Civ->AbilityCooldown(*Source), Civ->Elements.Energy(Seat),
			Civ->Abilities.Protected(Source->GetEntityId())) : FRealmAbilityCard{};
	}
	const auto& View = Player->BattleView();
	const auto* Row = View.Entities.FindByPredicate([Source, Seat](const auto& Item)
	{
		return Item.Id == Source->GetEntityId() && Item.Owner == Seat && !Item.bRemembered;
	});
	return Row ? Describe(Row->AbilityCooldown, View.Elements, Row->bRestorationWard) : FRealmAbilityCard{};
}

FString URealmAbilityBar::AbilitySummary() const
{
	const auto Card = SelectionCard();
	return Card.Title.IsEmpty() ? FString() : Card.Title + TEXT("\n") + Card.Detail;
}

TSharedRef<SWidget> URealmAbilityBar::RebuildWidget()
{
	const auto Font = FCoreStyle::GetDefaultFontStyle("Regular", 15);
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
