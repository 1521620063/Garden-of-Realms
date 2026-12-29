#include "AI/RealmFactionPlanner.h"

#include "Civilizations/RealmElementField.h"
#include "Core/RealmCatalog.h"
#include "Core/RealmTypes.h"
#include "Network/RealmSeatView.h"

namespace
{
using FContact = FRealmObservedEntity;

bool EnemyUnit(const FRealmSeatView& View, const FContact& Item)
{
	return Item.Owner < MaxRealmSeats && Item.Owner != View.Seat && !Item.bRemembered
		&& !Item.bBuilding && Item.Health > 0 && Item.Definition != TEXT("SoulLamp");
}

TOptional<FRealmOrder> RoutePower(const FRealmSeatView& View)
{
	TSet<uint32> Connected;
	for (const auto& Item : View.Entities)
	{
		if (Item.Owner == View.Seat && Item.PowerTarget)
		{
			Connected.Add(Item.PowerTarget);
		}
	}
	auto Priority = [&](const FContact& Site)
	{
		if (!Site.bBuilding || Site.Owner != View.Seat || Site.bRemembered || Site.Health <= 0)
		{
			return 0;
		}
		const bool bFlak = Site.Definition == TEXT("FED_B09");
		if (bFlak || Site.Definition == TEXT("FED_B05"))
		{
			return View.Entities.ContainsByPredicate([&](const FContact& Threat)
			{
				return EnemyUnit(View, Threat) && Threat.bAir == bFlak && Threat.Layer == Site.Layer
					&& FVector::DistSquared2D(Threat.Location, Site.Location) <= FMath::Square(bFlak ? 2300. : 1700.);
			}) ? 4 : 0;
		}
		if (Site.Producing.IsNone() || Site.bPaused)
		{
			return 0;
		}
		if (Site.Definition == TEXT("FED_B02"))
		{
			return 3;
		}
		if (Site.Definition == TEXT("FED_B07") || Site.Definition == TEXT("FED_B08") || Site.Definition == TEXT("FED_B11"))
		{
			return 2;
		}
		return Site.Definition == TEXT("FED_B03") ? 1 : 0;
	};
	const FContact* Best = nullptr;
	int32 Score = 0;
	for (const auto& Site : View.Entities)
	{
		if (!Connected.Contains(Site.Id))
		{
			const int32 Value = Priority(Site);
			if (Value > Score)
			{
				Best = &Site;
				Score = Value;
			}
		}
	}
	if (!Best)
	{
		return {};
	}
	const FContact* Supply = nullptr;
	for (const auto& Station : View.Entities)
	{
		if (Station.Owner != View.Seat || Station.Definition != TEXT("FED_B04") || Station.bRemembered
			|| Station.AbilityCooldown || Station.bPowerRepair || Station.Health <= 0)
		{
			continue;
		}
		const auto* Existing = View.Entities.FindByPredicate([&](const FContact& Site) { return Site.Id == Station.PowerTarget; });
		const int32 Current = Existing ? Priority(*Existing) : 0;
		if (Current < Score)
		{
			Score = Current;
			Supply = &Station;
		}
	}
	if (!Supply)
	{
		return {};
	}
	FRealmOrder Result;
	Result.Kind = ERealmOrderKind::Ability;
	Result.UnitIds = {Supply->Id};
	Result.DefinitionId = TEXT("FED_A16");
	Result.TargetEntityId = Best->Id;
	return Result;
}

TOptional<FRealmOrder> Weather(const FRealmSeatView& View, const FRealmCatalog& Catalog)
{
	if (View.Elements < FRealmElementField::CostOf(TEXT("ARC_A03")))
	{
		return {};
	}
	TOptional<FRealmOrder> Best;
	int32 BestPriority = 0;
	for (const auto& Caster : View.Entities)
	{
		if (Caster.Owner != View.Seat || Caster.bRemembered || Caster.AbilityCooldown || Caster.StunSteps || Caster.Health <= 0)
		{
			continue;
		}
		const auto* Spec = Catalog.FindUnit(Caster.Definition);
		if (!Spec)
		{
			continue;
		}
		const FName Skill = Spec->AbilityId;
		const bool bRain = Skill == TEXT("ARC_A03");
		const bool bBolt = Skill == TEXT("ARC_A05");
		if ((!bRain && !bBolt && Skill != TEXT("ARC_A04")) || View.Elements < FRealmElementField::CostOf(Skill))
		{
			continue;
		}
		for (const auto& Target : View.Entities)
		{
			if (!EnemyUnit(View, Target) || Target.Layer != Caster.Layer || (Target.bAir && !bBolt)
				|| FVector::DistSquared2D(Target.Location, Caster.Location) > FMath::Square(double(Spec->RangeCm)))
			{
				continue;
			}
			auto Covered = [&](FName Effect)
			{
				return View.Surfaces.ContainsByPredicate([&](const FRealmSurfaceView& Surface)
				{
					return Surface.Effect == Effect && Surface.Layer == Target.Layer
						&& FVector::DistSquared2D(Surface.Center, Target.Location) <= FMath::Square(double(Surface.Radius));
				});
			};
			const bool bWet = !Target.bAir && Covered(TEXT("ARC_A03"));
			if ((!bBolt && Covered(TEXT("ARC_A04"))) || (bRain && (bWet || Covered(TEXT("ARC_A08")))))
			{
				continue;
			}
			// Spend a wet patch on one reaction before starting another patch.
			const int32 Priority = bWet ? (bBolt ? 5 : 4) : bRain ? 3 : bBolt ? 2 : 1;
			if (Priority > BestPriority)
			{
				BestPriority = Priority;
				FRealmOrder Order;
				Order.Kind = ERealmOrderKind::Ability;
				Order.UnitIds = {Caster.Id};
				Order.RoadLayer = Caster.Layer;
				Order.DefinitionId = Skill;
				if (bBolt)
				{
					Order.TargetEntityId = Target.Id;
				}
				else
				{
					Order.Destination = FVector(Target.Location.X, Target.Location.Y, 0.);
				}
				Best = MoveTemp(Order);
			}
		}
	}
	return Best;
}
}

TOptional<FRealmOrder> FRealmFactionPlanner::ChooseAbility(const FRealmSeatView& View, const FRealmCatalog& Catalog)
{
	if (View.Core && View.Civilization == TEXT("FED"))
	{
		return RoutePower(View);
	}
	if (View.Core && View.Civilization == TEXT("ARC"))
	{
		return Weather(View, Catalog);
	}
	return {};
}
