#include "UI/RealmHUDViewModel.h"

#include "Civilizations/RealmMobileWorkshop.h"
#include "Civilizations/RealmPowerGrid.h"
#include "Core/RealmTypes.h"
#include "Network/RealmSeatView.h"

void URealmHUDViewModel::Refresh(const FRealmSeatView& View)
{
	static const FColor Colors[] = {
		{87,185,255}, {255,130,122}, {244,212,91}, {101,223,177}, {193,163,255}
	};
	static_assert(UE_ARRAY_COUNT(Colors) == MaxRealmSeats);
	Owned.Reset();
	Nation.Reset();
	Resources.Reset();
	Special.Reset();
	Seat = MAX_uint8;
	Civilization = NAME_None;
	Accent = SeatColor = FLinearColor::White;
	if (View.Seat >= MaxRealmSeats || !View.Core)
	{
		return;
	}

	Seat = View.Seat;
	SeatColor = FLinearColor::FromSRGBColor(Colors[Seat]);
	Civilization = View.Civilization;
	Resources = FString::Printf(TEXT("庭晶 %d　　在途 %d　　空余人口 %d　　时代 %d"),
		View.Balance, View.Cargo, View.FreePopulation, View.Age);
	if (View.bNeedsStation)
	{
		Resources += TEXT("　　请重建处理站");
	}

	int32 Powered = 0, Repairing = 0, Retreats = 0, Carrying = 0, Reforming = 0;
	int32 Packing = 0, Moving = 0, Deploying = 0;
	for (const auto& Item : View.Entities)
	{
		if (Item.Owner != Seat || Item.bRemembered || Item.Definition.IsNone())
		{
			continue;
		}
		Owned.Add(Item.Id, FMember{Item.Definition, Item.Health, Item.MaxHealth});
		Powered += Item.bPowered;
		Repairing += Item.bPowerRepair;
		Retreats += Item.RetreatSteps > 0;
		Carrying += Item.bCarryingSoul;
		for (const auto& Job : Item.Jobs)
		{
			Reforming += Job.DeathId != 0;
		}
		if (Item.Definition == TEXT("EMR_U09"))
		{
			Packing += Item.CampPhase == uint8(ERealmCampPhase::Packing);
			Moving += Item.CampPhase == uint8(ERealmCampPhase::Travelling);
			Deploying += Item.CampPhase == uint8(ERealmCampPhase::Deploying);
		}
	}
	if (Civilization == TEXT("FED"))
	{
		Nation = TEXT("曙光联邦");
		Accent = FLinearColor::FromSRGBColor({82,226,255});
		Special = FString::Printf(TEXT("供电 %d　维修 %d"), Powered, Repairing);
	}
	else if (Civilization == TEXT("ARC"))
	{
		Nation = TEXT("奥术议会");
		Accent = FLinearColor::FromSRGBColor({189,151,255});
		Special = FString::Printf(TEXT("元素 %d / %d"), View.Elements, View.ElementCapacity);
	}
	else if (Civilization == TEXT("TAI"))
	{
		Nation = TEXT("太虚仙盟");
		Accent = FLinearColor::FromSRGBColor({133,230,206});
		Special = FString::Printf(TEXT("闭关中 %d"), Retreats);
	}
	else if (Civilization == TEXT("EMR"))
	{
		Nation = TEXT("翡翠王庭");
		Accent = FLinearColor::FromSRGBColor({255,195,109});
		Special = Packing + Moving + Deploying
			? FString::Printf(TEXT("装载 %d　在途 %d　展开 %d　迁营停产"), Packing, Moving, Deploying)
			: TEXT("无工坊迁营");
	}
	else if (Civilization == TEXT("NGT"))
	{
		Nation = TEXT("永夜帝国");
		Accent = FLinearColor::FromSRGBColor({99,191,231});
		Special = FString::Printf(TEXT("魂灯在途 %d　入库 %d　重塑队列 %d"), Carrying, View.Souls.Num(), Reforming);
	}
}

TArray<FRealmSelectionGroup> URealmHUDViewModel::Groups(const TArray<uint32>& Ids) const
{
	TSet<uint32> Seen;
	TMap<FName, FRealmSelectionGroup> Totals;
	for (uint32 Id : Ids)
	{
		const auto* Member = Owned.Find(Id);
		if (!Member || Seen.Contains(Id))
		{
			continue;
		}
		Seen.Add(Id);
		auto& Row = Totals.FindOrAdd(Member->Definition);
		Row.Definition = Member->Definition;
		++Row.Count;
		Row.Health += Member->Health;
		Row.MaxHealth += Member->MaxHealth;
	}
	TArray<FRealmSelectionGroup> Result;
	Totals.GenerateValueArray(Result);
	Result.Sort([](const auto& A, const auto& B) { return A.Definition.LexicalLess(B.Definition); });
	return Result;
}

FString URealmHUDViewModel::Selection(const TArray<uint32>& Ids) const
{
	if (Seat == MAX_uint8)
	{
		return {};
	}
	FName First;
	for (uint32 Id : Ids)
	{
		if (const auto* Type = Owned.Find(Id))
		{
			if (!First.IsNone() && First != Type->Definition)
			{
				return TEXT("混选 · 点选分组");
			}
			First = Type->Definition;
		}
	}
	return First.IsNone() ? TEXT("未选择") : FString();
}

FString URealmHUDViewModel::Blocker(const FRealmProductionJob& Job, bool bSwitching)
{
	if (Job.bPaused || bSwitching)
	{
		return Job.bPaused ? TEXT("生产已暂停") : TEXT("换线中，暂时停产");
	}
	if (Job.Population && !Job.bReserved)
	{
		return TEXT("等待空余人口");
	}
	if (Job.Steps >= Job.Duration && Job.Duration > 0)
	{
		return TEXT("出口受阻，请移开单位");
	}
	return Job.bNeedsFunds ? TEXT("庭晶不足，等待收入") : FString();
}

FString URealmHUDViewModel::PowerHint(FName Facility, bool bPowered)
{
	if (!FRealmPowerGrid::CanPower(Facility))
	{
		return {};
	}
	if (!bPowered)
	{
		return TEXT("未供电 · 保持基础速率");
	}
	return Facility == TEXT("FED_B05") || Facility == TEXT("FED_B09")
		? TEXT("已供电 · 射击间隔缩短 20%") : TEXT("已供电 · 生产速率 +25%");
}
