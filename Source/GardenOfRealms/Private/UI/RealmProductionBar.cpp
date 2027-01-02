#include "UI/RealmProductionBar.h"
#include "UI/RealmCommandIcons.h"
#include "UI/RealmAbilityBar.h"
#include "UI/RealmHUDViewModel.h"
#include "UI/RealmTideWarning.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "UObject/ConstructorHelpers.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

URealmProductionBar::URealmProductionBar(const FObjectInitializer& Initializer) : Super(Initializer)
{
	static ConstructorHelpers::FClassFinder<URealmAbilityBar> Bar(TEXT("/Game/UI/WBP_AbilityBar"));
	AbilityClass = Bar.Class;
	static ConstructorHelpers::FClassFinder<URealmTideWarning> Warning(TEXT("/Game/UI/WBP_TideWarning"));
	TideClass = Warning.Class;
}

const FRealmObservedEntity* URealmProductionBar::Observed(uint32 Id) const
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	return Player && !Player->HasAuthority() ? Player->BattleView().Entities.FindByPredicate(
		[Id, Player](const auto& Row) { return Row.Id == Id && Row.Owner == Player->GetSeatId(); }) : nullptr;
}

void URealmProductionBar::Open(const URealmCatalogAsset* Data, URealmProductionComponent* Lines)
{
	Catalog = Data;
	Production = Lines;
	AddToViewport(3);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	if (TideClass && Nav->Bay() && !Nav->Bay()->IsOpenField())
	{
		auto* Notice = CreateWidget<URealmTideWarning>(GetOwningPlayer(), TideClass);
		Notice->AddToViewport(3);
		Notice->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (AbilityClass)
	{
		CreateWidget<URealmAbilityBar>(GetOwningPlayer(), AbilityClass)->Open(Data, Lines);
	}
}

const ARealmBuilding* URealmProductionBar::Selected() const
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	return Player && Player->BlueprintId.IsNone() && Production ? Player->SelectedFacility() : nullptr;
}

TArray<FRealmSoulEntry> URealmProductionBar::Records() const
{
	const auto* Building = Selected();
	if (!Building)
	{
		return {};
	}
	const auto* Civ = Production->Civilization.Get();
	return Civ ? Civ->Souls.Stored(Building->GetOwnerSeat()) :
		CastChecked<ARealmPlayerController>(GetOwningPlayer())->BattleView().Souls;
}

bool URealmProductionBar::ShowChoice(FName Source, FName Id) const
{
	const auto* Building = Selected();
	if (!Building || Building->GetDefinitionId() != Source)
	{
		return false;
	}
	const uint8 Seat = Building->GetOwnerSeat();
	const int32 Age = Production->Age(Seat);
	if (Id == TEXT("NGT_A16") || Id == TEXT("NGT_A17") || Id == TEXT("NextSoul"))
	{
		return Id != TEXT("NextSoul") || Records().Num() > 1;
	}
	if (Id == TEXT("FED_A18"))
	{
		const uint32 Facility = Building->GetEntityId();
		const auto* Row = Observed(Facility);
		return Row ? !Row->AbilityCooldown : Production->Civilization.IsValid() && !Production->Civilization->Power.Switching(Facility);
	}
	if (const auto* Unit = Catalog->GetCatalog().GetUnits().Find(Id))
	{
		return Unit->Tier <= Age;
	}
	if (Production->GetJobs(Building->GetEntityId()).ContainsByPredicate([Id](const auto& Job) { return Job.Definition == Id; }))
	{
		return false;
	}
	if (const auto* Tech = Catalog->GetCatalog().GetTechnologies().Find(Id))
	{
		return Tech->Tier <= Age && !Production->HasTechnology(Seat, Id)
			&& (Tech->PriorId.IsNone() || Production->HasTechnology(Seat, Tech->PriorId));
	}
	return (Id == TEXT("Age2") && Age == 1) || (Id == TEXT("Age3") && Age == 2);
}

FString URealmProductionBar::Status() const
{
	const auto* Building = Selected();
	if (!Building)
	{
		return {};
	}
	const auto& Data = Catalog->GetCatalog();
	const auto* Spec = Data.GetBuildings().Find(Building->GetDefinitionId());
	const uint8 Seat = Building->GetOwnerSeat();
	const int32 Reserved = Production->Reserved(Seat);
	const int32 Population = GetWorld()->GetNetMode() == NM_Client
		? Production->Capacity(Seat) - CastChecked<ARealmPlayerController>(GetOwningPlayer())->BattleView().FreePopulation - Reserved
		: Production->Population(Seat);
	FString Info = FString::Printf(TEXT("%s　时代 %d\n人口 %d + %d / %d"), Spec ? *Spec->NameZh : TEXT(""),
		Production->Age(Seat), Population, Reserved, Production->Capacity(Seat));
	if (Building->GetDefinitionId().ToString().EndsWith(TEXT("_B06")))
	{
		Info += FString::Printf(TEXT("\n专属研究 %d / 12"), Production->Studies(Seat));
	}
	if (Building->GetDefinitionId() == TEXT("NGT_B04") || Building->GetDefinitionId() == TEXT("NGT_B12"))
	{
		const auto Entries = Records();
		Info += FString::Printf(TEXT("\n已入库 %d 盏"), Entries.Num());
		if (Building->GetDefinitionId() == TEXT("NGT_B12"))
		{
			const auto* Civ = Production->Civilization.Get();
			const auto& View = CastChecked<ARealmPlayerController>(GetOwningPlayer())->BattleView();
			const auto* Site = View.Own(TEXT("NGT_B12"));
			const int32 Left = Civ ? Civ->Souls.Cooldown(Building->GetEntityId()) : Site ? Site->AbilityCooldown : 0;
			Info += Left ? FString::Printf(TEXT("\n充能剩余 %.1f 秒"), Left * .05) : TEXT("\n亡者归来已就绪");
			return Info + TEXT("\n按入库顺序在最近守名塔\n加速重塑至多 5 名部队");
		}
		if (!Entries.IsEmpty())
		{
			const int32 Index = FMath::Max(0, Entries.IndexOfByPredicate([this](const auto& Item) { return Item.DeathId == SelectedDeath; }));
			const auto& Specimen = Data.GetUnits().FindChecked(Entries[Index].Definition);
			const int32 Percent = Production->HasTechnology(Seat, TEXT("NGT_T12")) ? 55 : 60;
			Info += FString::Printf(TEXT("\n%d/%d　%s\n重塑 %d 庭晶　%d 秒"), Index + 1, Entries.Num(), *Specimen.NameZh,
				FMath::DivideAndRoundUp(Specimen.Cost * Percent, 100), FMath::DivideAndRoundUp(Specimen.Seconds * 3, 4));
		}
	}
	if (Building->GetDefinitionId() == TEXT("ARC_B04"))
	{
		const auto* Player = CastChecked<ARealmPlayerController>(GetOwningPlayer());
		if (Production->HasTechnology(Seat, TEXT("ARC_T08")))
		{
			Info += TEXT("\n守律壁垒 · 攻城减伤 20%");
		}
		const auto* Council = Production->Civilization.Get();
		const int32 Amount = Council ? Council->Elements.Energy(Seat) : Player->ObservedElements();
		const int32 Limit = Council ? Council->Elements.Capacity(Seat) : Player->BattleView().ElementCapacity;
		return Info + FString::Printf(TEXT("\n元素 %d / %d　·　每塔 %.1f 秒 +1\n雨幕 4　寒霜 5　引雷 6"), Amount, Limit,
			Production->HasTechnology(Seat, TEXT("ARC_T10")) ? 2.5 : 3.);
	}
	const auto* Civ = Production->Civilization.Get();
	const uint32 Facility = Building->GetEntityId();
	const auto* Row = Observed(Facility);
	int32 Switching = 0;
	if (Civ || Row)
	{
		if (Building->GetDefinitionId() == TEXT("FED_B04"))
		{
			const auto* Target = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Civ ? Civ->Power.Links().FindRef(Facility) : Row->PowerTarget);
			const auto* Item = Target ? Data.GetBuildings().Find(Target->GetDefinitionId()) : nullptr;
			Info += Item ? FString::Printf(TEXT("\n%s · %s"), (Civ ? Civ->Power.IsRepairing(Target->GetEntityId()) : Row->bPowerRepair) ? TEXT("维修") : TEXT("供电"), *Item->NameZh)
				: TEXT("\n未接入回路");
			const int32 Steps = Civ ? Civ->Power.Cooldown(Facility) : Row->AbilityCooldown;
			if (Steps)
			{
				Info += FString::Printf(TEXT("\n调度冷却 %.1f 秒"), Steps * .05);
			}
			return Info + TEXT("\n\n右键生产设施或炮塔供电\nCtrl + 右键维修受损建筑");
		}
		if (Building->GetDefinitionId() == TEXT("FED_B07"))
		{
			Info += (Civ ? Civ->Power.IsHeavy(Facility) : Row->bHeavyLine) ? TEXT("\n重装线 · 炮车与无人机 +10%") : TEXT("\n常规线 · 战车与护卫车 +10%");
			Switching = Civ ? Civ->Power.Switching(Facility) : Row->AbilityCooldown;
			if (Switching)
			{
				Info += FString::Printf(TEXT("\n切换剩余 %.1f 秒"), Switching * .05);
			}
		}
		const FString Hint = URealmHUDViewModel::PowerHint(Building->GetDefinitionId(),
			Civ ? Civ->Power.Rate(Facility) > 1.f : Row->bPowered);
		if (!Hint.IsEmpty())
		{
			Info += TEXT("\n") + Hint;
		}
	}
	const auto& Jobs = Production->GetJobs(Building->GetEntityId());
	if (Jobs.IsEmpty())
	{
		return Info + TEXT("\n队列空闲");
	}
	const auto& Job = Jobs[0];
	const auto* Unit = Data.GetUnits().Find(Job.Definition);
	const auto* Tech = Data.GetTechnologies().Find(Job.Definition);
	const FString Name = Unit ? Unit->NameZh : Tech ? Tech->NameZh : TEXT("时代升级");
	Info += FString::Printf(TEXT("\n%s　%d%%\n已付 %d / %d　队列 %d"), *Name,
		Job.Steps * 100 / Job.Duration, Job.Paid, Job.Cost, Jobs.Num());
	if (Job.DeathId)
	{
		const int32 Fast = Jobs.FilterByPredicate([](const auto& Item) { return Item.bAccelerated; }).Num();
		Info += FString::Printf(TEXT("\n%s　加速队列 %d"), Job.bAccelerated ? TEXT("工时减半") : TEXT("常规重塑"), Fast);
	}
	const FString Reason = URealmHUDViewModel::Blocker(Job, Switching > 0);
	return Reason.IsEmpty() ? Info : Info + TEXT("\n") + Reason;
}

TSharedRef<SWidget> URealmProductionBar::RebuildWidget()
{
	const auto List = SNew(SVerticalBox);
	const auto Font = FCoreStyle::GetDefaultFontStyle("Regular", 16);
	const FLinearColor Mint(.39f,1.f,.82f);
	const auto* Icons = URealmCommandIcons::ForPanel(*this, Catalog);
	const auto Facility = TAttribute<FName>::CreateLambda([this]()
	{
		const auto* Building = Selected();
		return Building ? Building->GetDefinitionId() : NAME_None;
	});
	List->AddSlot().AutoHeight().Padding(8, 4, 8, 12)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
		[
			Icons ? Icons->Selected(Facility) : SNullWidget::NullWidget
		]
		+ SHorizontalBox::Slot().FillWidth(1).Padding(10,0,0,0)
		[
			SNew(STextBlock).Font(Font).ColorAndOpacity(Mint).WrapTextAt(264.f)
			.Text_Lambda([this]() { return FText::FromString(Status()); })
		]
	];
	auto Add = [&](FName Source, FName Id, const FString& Label)
	{
		List->AddSlot().AutoHeight()
		[
			SNew(SButton).Tag(Id).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(FMargin(8, 8))
			.Visibility_Lambda([this, Source, Id]()
			{
				const auto* Building = Selected();
				const bool bShow = Id.IsNone() ? Building && !Production->GetJobs(Building->GetEntityId()).IsEmpty()
					: ShowChoice(Source, Id);
				return bShow ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.OnClicked_Lambda([this, Id]()
			{
				if (auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
				{
					if (Id == TEXT("NGT_A16") || Id == TEXT("NextSoul"))
					{
						const auto Entries = Records();
						const int32 Index = FMath::Max(0, Entries.IndexOfByPredicate([this](const auto& Item) { return Item.DeathId == SelectedDeath; }));
						if (Id == TEXT("NGT_A16"))
						{
							Player->UseAbility(Id, Entries.IsEmpty() ? 0 : Entries[Index].DeathId);
						}
						else if (!Entries.IsEmpty())
						{
							SelectedDeath = Entries[(Index + 1) % Entries.Num()].DeathId;
						}
					}
					else if (Id == TEXT("FED_A18") || Id == TEXT("NGT_A17"))
					{
						Player->UseAbility(Id);
					}
					else
					{
						Id.IsNone() ? Player->CancelProduction() : Player->OrderProduction(Id);
					}
				}
				return FReply::Handled();
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Icons ? Icons->Fixed(Id) : SNullWidget::NullWidget
				]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(10,0,0,0)
				[
					SNew(STextBlock).Font(Font).Text(FText::FromString(Label)).WrapTextAt(264.f)
					.ColorAndOpacity(Id.IsNone() ? FLinearColor(.99f,.62f,.43f) : FLinearColor(.94f,.87f,.72f))
				]
			]
		];
	};
	if (Catalog)
	{
		const auto& Data = Catalog->GetCatalog();
		auto Title = [](const FRealmPurchaseDefinition& Item)
		{
			return FString::Printf(TEXT("%s　%d　%d 秒"), *Item.NameZh, Item.Cost, Item.Seconds);
		};
		const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
		const FString Code = Player ? Player->CivilizationCode() : FString();
		auto Definition = [&Code](const TCHAR* Type, int32 Index)
		{
			return FName(*FString::Printf(TEXT("%s_%s%02d"), *Code, Type, Index));
		};
		for (int32 I = 1; I <= 15; ++I)
		{
			if (const auto* Unit = Data.GetUnits().Find(Definition(TEXT("U"), I)))
			{
				const auto* Extra = Data.FindBuilding(Unit->ExtraBuildingId);
				const FString Requirement = Extra ? FString::Printf(TEXT("\n需建成%s · 限 1 名"), *Extra->NameZh) : FString();
				Add(Unit->ProducerId, Unit->Id, Title(*Unit) + Requirement);
			}
		}
		Add(Definition(TEXT("B"), 6), TEXT("Age2"), TEXT("第二时代　900　60 秒"));
		Add(Definition(TEXT("B"), 6), TEXT("Age3"), TEXT("第三时代　1800　90 秒\n需建成重型生产设施"));
		for (int32 I = 1; I <= 12; ++I)
		{
			if (const auto* Tech = Data.GetTechnologies().Find(Definition(TEXT("T"), I)))
			{
				Add(Tech->LabId, Tech->Id, Title(*Tech) + TEXT("\n") + Tech->EffectZh);
			}
		}
		Add(TEXT("NGT_B04"), TEXT("NextSoul"), TEXT("下一条记录"));
		Add(TEXT("NGT_B04"), TEXT("NGT_A16"), TEXT("重塑所选部队"));
		Add(TEXT("NGT_B12"), TEXT("NGT_A17"), TEXT("发动亡者归来"));
		Add(TEXT("FED_B07"), TEXT("FED_A18"), TEXT("切换生产线"));
		Add(NAME_None, NAME_None, TEXT("取消首项并退款"));
	}
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(22, 112)
		[
			SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				const auto* Building = Selected();
				if (Building)
				{
					const FString Id = Building->GetDefinitionId().ToString();
					if (Id.EndsWith(TEXT("_B01")) || Id.EndsWith(TEXT("_B02")) || Id.EndsWith(TEXT("_B03"))
						|| Id == TEXT("FED_B04") || Id == TEXT("ARC_B04") || Id == TEXT("NGT_B04") || Id == TEXT("NGT_B12")
						|| Id.EndsWith(TEXT("_B06")) || Id.EndsWith(TEXT("_B07"))
						|| Id.EndsWith(TEXT("_B08")) || Id.EndsWith(TEXT("_B11")))
					{
						return EVisibility::Visible;
					}
				}
				return EVisibility::Collapsed;
			})
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(.009f,.026f,.031f,.95f))
			.Padding(FMargin(14, 16))
			[
				SNew(SBox).WidthOverride(338.f).MaxDesiredHeight(580.f)
				[SNew(SScrollBox) + SScrollBox::Slot()[List]]
			]
		];
}
