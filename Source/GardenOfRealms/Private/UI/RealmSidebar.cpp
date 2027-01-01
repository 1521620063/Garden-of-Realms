#include "UI/RealmSidebar.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Buildings/RealmPlacement.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"

TArray<FRealmSidebarItem> FRealmSidebar::Items(const URealmCatalogAsset& Asset, FName Civilization)
{
	using P = ERealmPanel;
	const auto& Data = Asset.GetCatalog();
	TArray<FRealmSidebarItem> Result;
	const FString Code = Civilization.ToString();
	auto Id = [&](const TCHAR* Kind, int32 Index)
	{
		return FName(*FString::Printf(TEXT("%s_%s%02d"), *Code, Kind, Index));
	};
	auto Add = [&](P Panel, const FRealmPurchaseDefinition& Def, FName Source, const FString& Detail)
	{
		Result.Add({Panel, Def.Id, Source, Def.NameZh, Detail,
			FString::Printf(TEXT("%d · %d 秒"), Def.Cost, Def.Seconds)});
	};
	for (int32 I = 2; I <= 12; ++I)
	{
		if (const auto* Site = Data.FindBuilding(Id(TEXT("B"), I)))
		{
			Add(I == 5 || I == 9 ? P::Defense : P::Base, *Site, NAME_None, Site->Role);
		}
	}
	for (int32 I = 1; I <= 15; ++I)
	{
		if (const auto* Unit = Data.FindUnit(Id(TEXT("U"), I)))
		{
			Add(Unit->Movement == TEXT("空") ? P::Air : P::Ground, *Unit, Unit->ProducerId,
				FString::Printf(TEXT("%s · 人口 %d"), *Unit->Role, Unit->Population));
		}
	}
	const auto Lab = Id(TEXT("B"), 6);
	if (Data.FindBuilding(Lab))
	{
		Result.Add({P::Research, TEXT("Age2"), Lab, TEXT("第二时代"), TEXT("解锁二阶单位与科技"), TEXT("900 · 60 秒")});
		Result.Add({P::Research, TEXT("Age3"), Lab, TEXT("第三时代"), TEXT("解锁三阶单位与科技"), TEXT("1800 · 90 秒")});
	}
	for (int32 I = 1; I <= 12; ++I)
	{
		if (const auto* Tech = Data.GetTechnologies().Find(Id(TEXT("T"), I)))
		{
			Add(P::Research, *Tech, Tech->LabId, Tech->EffectZh);
		}
	}
	for (int32 I = 16; I <= 18; ++I)
	{
		if (const auto* Skill = Data.GetAbilities().Find(Id(TEXT("A"), I)))
		{
			Result.Add({P::Special, Skill->Id, Skill->OwnerId, Skill->NameZh, Skill->EffectZh, {}});
		}
	}
	return Result;
}

void FRealmSidebar::Refresh(const ARealmPlayerController& Player)
{
	Sources.Reset();
	Owned.Reset();
	Queued.Reset();
	Researched.Reset();
	const auto* Lines = Player.GetProduction();
	if (!Lines || Player.IsEliminated())
	{
		return;
	}
	const uint8 Seat = Player.GetSeatId();
	const auto* Registry = Player.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Selected = Player.SelectedFacility();
	const auto* Civ = Lines->Civilization.Get();
	const auto& Rules = Player.GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	Age = Lines->Age(Seat);
	bBuilding = Rules.Current(Seat) != nullptr;
	if (const auto* Asset = Rules.GetData())
	{
		for (const auto& Pair : Asset->GetCatalog().GetTechnologies())
		{
			if (Lines->HasTechnology(Seat, Pair.Key))
			{
				Researched.Add(Pair.Key);
			}
		}
	}
	for (const uint32 Id : Registry->OwnedIds(Seat))
	{
		const auto* Entity = Registry->Find(Id);
		if (!Entity || !Entity->IsVisibleTo(Seat))
		{
			continue;
		}
		const FName Type = Entity->GetDefinitionId();
		++Owned.FindOrAdd(Type);
		if (!Entity->IsA<ARealmBuilding>())
		{
			continue;
		}
		const auto& Jobs = Lines->GetJobs(Id);
		for (const auto& Job : Jobs)
		{
			Queued.Add(Job.Definition);
		}
		if (Civ && Civ->Workshops.Paused(Id))
		{
			continue;
		}
		const uint32 Old = Sources.FindRef(Type);
		const int32 Previous = Lines->GetJobs(Old).Num();
		// Prefer a selected producer, then a short queue and a stable entity id.
		if (!Old || Entity == Selected || ((!Selected || Selected->GetEntityId() != Old)
			&& (Jobs.Num() < Previous || (Jobs.Num() == Previous && Id < Old))))
		{
			Sources.Add(Type, Id);
		}
	}
}

FString FRealmSidebar::Requirement(const URealmCatalogAsset& Asset, const FRealmSidebarItem& Item) const
{
	const auto& Data = Asset.GetCatalog();
	auto Missing = [&](FName Id) -> FString
	{
		const auto* Need = Data.FindBuilding(Id);
		return Need ? TEXT("需建成") + Need->NameZh : TEXT("缺少生产设施");
	};
	auto Tier = [](int32 Level) { return FString::Printf(TEXT("需要时代 %d"), Level); };
	if (const auto* Building = Data.FindBuilding(Item.Id))
	{
		if (Building->Tier > Age)
		{
			return Tier(Building->Tier);
		}
		if (Building->Limit && Owned.FindRef(Item.Id) >= Building->Limit)
		{
			return TEXT("已达到建筑上限");
		}
		for (const FName Required : Building->Prerequisites)
		{
			if (!Owned.Contains(Required))
			{
				return Missing(Required);
			}
		}
		return bBuilding ? TEXT("等待当前施工完成") : FString();
	}
	const auto* Unit = Data.FindUnit(Item.Id);
	const auto* Tech = Data.GetTechnologies().Find(Item.Id);
	if (Unit && Unit->Tier > Age)
	{
		return Tier(Unit->Tier);
	}
	if (Tech && Tech->Tier > Age)
	{
		return Tier(Tech->Tier);
	}
	if (Researched.Contains(Item.Id) || (Item.Id == TEXT("Age2") && Age >= 2) || (Item.Id == TEXT("Age3") && Age >= 3))
	{
		return TEXT("已完成");
	}
	if (!Sources.Contains(Item.Source))
	{
		return Owned.Contains(Item.Source) ? TEXT("迁营中，暂时停产") : Missing(Item.Source);
	}
	if (Unit)
	{
		if (!Unit->ExtraBuildingId.IsNone() && !Owned.Contains(Unit->ExtraBuildingId))
		{
			return Missing(Unit->ExtraBuildingId);
		}
		if (Unit->Limit && Owned.FindRef(Item.Id) + int32(Queued.Contains(Item.Id)) >= Unit->Limit)
		{
			return TEXT("已达到单位上限");
		}
	}
	else if (Queued.Contains(Item.Id))
	{
		return TEXT("已在队列中");
	}
	if (Item.Id == TEXT("Age3"))
	{
		if (Age < 2)
		{
			return Tier(2);
		}
		const FName Factory(*(Item.Source.ToString().Left(3) + TEXT("_B07")));
		if (!Owned.Contains(Factory))
		{
			return Missing(Factory);
		}
	}
	if (Tech && !Tech->PriorId.IsNone() && !Researched.Contains(Tech->PriorId))
	{
		return TEXT("需先研究") + Data.GetTechnologies().FindChecked(Tech->PriorId).NameZh;
	}
	return {};
}
