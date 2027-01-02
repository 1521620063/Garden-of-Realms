#include "AI/RealmFactionPlanner.h"

#include "AI/RealmReadiness.h"
#include "AI/RealmRecovery.h"
#include "Civilizations/RealmFieldSupport.h"
#include "Civilizations/RealmCultivation.h"
#include "Civilizations/RealmElementField.h"
#include "Civilizations/RealmMobileWorkshop.h"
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
	const double RainRadius = View.Technologies.Contains(TEXT("ARC_T04")) ? 1000. : 800.;
	constexpr double FireRadius = 500.;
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
		const bool bFire = Skill == TEXT("ARC_A08");
		if ((!bRain && !bBolt && !bFire && Skill != TEXT("ARC_A04")) || View.Elements < FRealmElementField::CostOf(Skill)
			|| (bFire && RealmReadiness::Withdrawing(Caster)))
		{
			continue;
		}
		for (const auto& Target : View.Entities)
		{
			if (Target.Layer != Caster.Layer || (Target.bAir && !bBolt)
				|| FVector::DistSquared2D(Target.Location, Caster.Location) > FMath::Square(double(Spec->RangeCm)))
			{
				continue;
			}
			// A stationary core stays in the burn for all six ticks. Never cast at a remembered site.
			if (bFire)
			{
				if (!Target.bBuilding || Target.bRemembered || Target.Owner >= MaxRealmSeats || Target.Owner == View.Seat
					|| Target.Health <= 0 || !Target.Definition.ToString().EndsWith(TEXT("_B01")))
				{
					continue;
				}
			}
			else if (!EnemyUnit(View, Target))
			{
				continue;
			}
			auto Overlaps = [&](FName Effect, double Radius = 0.)
			{
				return View.Surfaces.ContainsByPredicate([&](const FRealmSurfaceView& Surface)
				{
					return Surface.Effect == Effect && Surface.Layer == Target.Layer
						&& FVector::DistSquared2D(Surface.Center, Target.Location) <= FMath::Square(Surface.Radius + Radius);
				});
			};
			// Rain and fire cancel on contact, even when neither centre lies in the other zone.
			if (bFire)
			{
				if (Overlaps(TEXT("ARC_A08")) || Overlaps(TEXT("ARC_A03"), FireRadius))
				{
					continue;
				}
				FRealmOrder Fire;
				Fire.Kind = ERealmOrderKind::Ability;
				Fire.UnitIds = {Caster.Id};
				Fire.RoadLayer = Caster.Layer;
				Fire.DefinitionId = Skill;
				Fire.Destination = FVector(Target.Location.X, Target.Location.Y, 0.);
				return Fire;
			}
			const bool bWet = !Target.bAir && Overlaps(TEXT("ARC_A03"));
			if ((!bBolt && Overlaps(TEXT("ARC_A04"))) || (bRain && (bWet || Overlaps(TEXT("ARC_A08"), RainRadius))))
			{
				continue;
			}
			if (bRain && !View.Entities.ContainsByPredicate([&](const FContact& Ally)
			{
				if (Ally.Owner != View.Seat || Ally.bRemembered || Ally.Health <= 0 || Ally.Layer != Target.Layer
					|| Ally.StunSteps || Ally.AbilityCooldown || (Ally.Definition != TEXT("ARC_U04") && Ally.Definition != TEXT("ARC_U05")))
				{
					return false;
				}
				const auto* Follow = Catalog.FindUnit(Ally.Definition);
				return Follow && View.Elements >= FRealmElementField::CostOf(Skill) + FRealmElementField::CostOf(Follow->AbilityId)
					&& FVector::DistSquared2D(Ally.Location, Target.Location) <= FMath::Square(double(Follow->RangeCm));
			}))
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

FRealmOrder Action(uint32 Source, FName Skill, uint32 Target = 0)
{
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.DefinitionId = Skill;
	Order.UnitIds = {Source};
	Order.TargetEntityId = Target;
	return Order;
}

FRealmOrder Approach(uint32 Source, FVector Point)
{
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Move;
	Order.UnitIds = {Source};
	Order.Destination = FVector(Point.X, Point.Y, 0.);
	return Order;
}

bool Threatened(const FRealmSeatView& View, FVector Point)
{
	return View.Entities.ContainsByPredicate([&](const FContact& Enemy)
	{
		return EnemyUnit(View, Enemy) && FVector::DistSquared2D(Enemy.Location, Point) <= FMath::Square(2400.);
	});
}

TOptional<FRealmOrder> AidAtHome(const FRealmSeatView& View, const FRealmCatalog& Catalog, bool bOpenField)
{
	const auto* Medic = View.Own(View.Type(TEXT("_U09")));
	const auto* Home = View.Own(View.Type(TEXT("_B01")));
	// Reissuing the same channel every ten steps would reset its twenty-step progress.
	if (!Medic || !Home || Medic->bRemembered || Medic->Health <= 0 || Medic->Layer != Home->Layer
		|| Medic->StunSteps || Medic->AbilityCooldown || Medic->OrderKind == ERealmOrderKind::Ability)
	{
		return {};
	}
	const auto Skill = FRealmFieldSupport::AbilityFor(Medic->Definition);
	if (Skill.IsNone())
	{
		return {};
	}
	if (const auto* Patient = RealmRecovery::Patient(View, Catalog, *Home))
	{
		const double Reach = Skill == TEXT("FED_A09") ? 600. : 900.;
		const FVector Offset = Medic->Location - Patient->Location;
		if (Offset.SizeSquared2D() <= FMath::Square(Reach))
		{
			auto Order = Action(Medic->Id, Skill, Patient->Id);
			Order.RoadLayer = Medic->Layer;
			return Order;
		}
		// The edge of the casting circle can lie inside the core. Route toward the
		// stationary patient and replace the move as soon as the skill is in range.
		return Approach(Medic->Id, Patient->Location);
	}
	if (Medic->bIdle && FVector::DistSquared2D(Medic->Location, Home->Location) >= FMath::Square(1250.))
	{
		// A patient may have left before the specialist cleared the factory exit.
		const double Side = Home->Location.Y > 0. ? 1. : -1.;
		return Approach(Medic->Id, Home->Location + FVector(bOpenField ? Side * 900. : 900., -600. * Side, 0.));
	}
	return {};
}

TOptional<FRealmOrder> PrimeRunes(const FRealmSeatView& View)
{
	// Wait for deployment so a self-cast cannot delay the first march.
	for (const auto& Unit : View.Entities)
	{
		if (!RealmReadiness::Available(View, Unit, TEXT("ARC_U06")) || Unit.bIdle
			|| (Unit.OrderKind != ERealmOrderKind::AttackMove && Unit.OrderKind != ERealmOrderKind::Attack)
			|| Unit.StunSteps || Unit.AbilityCooldown || Unit.bRunesArmed || Unit.RuneSteps)
		{
			continue;
		}
		auto Order = Action(Unit.Id, TEXT("ARC_A06"));
		Order.RoadLayer = Unit.Layer;
		return Order;
	}
	return {};
}

TOptional<FRealmOrder> RotateDisciples(const FRealmSeatView& View)
{
	const auto* Anchor = View.Own(TEXT("TAI_B04"));
	if (!Anchor)
	{
		Anchor = View.Own(TEXT("TAI_B10"));
	}
	if (!Anchor || Anchor->RetreatSteps || Threatened(View, Anchor->Location))
	{
		return {};
	}
	const FContact* Candidate = nullptr;
	int32 Guards = 0;
	for (const auto& Unit : View.Entities)
	{
		if (Unit.Owner != View.Seat || Unit.bRemembered || Unit.Health <= 0 || Unit.StunSteps
			|| !FRealmCultivation::IsDisciple(Unit.Definition))
		{
			continue;
		}
		++Guards;
		if (!Unit.bEngaged && Unit.Layer == Anchor->Layer && Unit.Rank < 2 && Unit.Cultivation >= 100
			&& (!Candidate || Unit.Rank < Candidate->Rank))
		{
			Candidate = &Unit;
		}
	}
	if (!Candidate || Guards < 2)
	{
		return {};
	}
	const FVector Offset = Candidate->Location - Anchor->Location;
	const double Radius = View.Technologies.Contains(TEXT("TAI_T11")) ? 1200. : 1000.;
	if (Offset.SizeSquared2D() > FMath::Square(Radius))
	{
		return Approach(Candidate->Id, Anchor->Location + Offset.GetSafeNormal2D() * 750.);
	}
	return Action(Candidate->Id, TEXT("TAI_A16"), Anchor->Id);
}

TOptional<FRealmOrder> MoveWorkshop(const FRealmSeatView& View)
{
	// A player can hand off a packed workshop on any carrier.
	const auto* Beast = View.Entities.FindByPredicate([&](const auto& Unit)
	{
		return Unit.Owner == View.Seat && Unit.Definition == TEXT("EMR_U09")
			&& Unit.CampPhase == uint8(ERealmCampPhase::Travelling) && !Unit.Layer && !Unit.StunSteps;
	});
	if (!Beast)
	{
		Beast = View.Own(TEXT("EMR_U09"));
	}
	const auto* Home = View.Own(TEXT("EMR_B01"));
	const auto* Siege = RealmReadiness::First(View, TEXT("EMR_U08"));
	if (!Beast || !Home || Beast->Layer || Beast->StunSteps || Beast->CampSteps)
	{
		return {};
	}
	const bool bLoaded = Beast->CampPhase == uint8(ERealmCampPhase::Travelling);
	const bool bAdvance = Siege && Siege->Layer == 0 && !Threatened(View, Home->Location)
		&& FVector::Dist2D(Siege->Location, Home->Location) >= 5500.;
	if (!bLoaded)
	{
		const auto* Shop = View.Own(TEXT("EMR_B03"));
		if (!bAdvance || !Shop || !Shop->Producing.IsNone() || FVector::Dist2D(Shop->Location, Home->Location) > 4000.)
		{
			return {};
		}
		const FVector Offset = Beast->Location - Shop->Location;
		if (Offset.Size2D() > FRealmMobileWorkshop::ReachCm)
		{
			return Approach(Beast->Id, Shop->Location + Offset.GetSafeNormal2D() * 750.);
		}
		return Action(Beast->Id, TEXT("EMR_A09"), Shop->Id);
	}
	// Set up behind the siege line. If it falls, unload locally to resume recruitment.
	if (bAdvance && !Threatened(View, Beast->Location))
	{
		const FVector Direction = (Siege->Location - Home->Location).GetSafeNormal2D();
		const FVector Rally = Home->Location + Direction * 5200.;
		if (FVector::Dist2D(Beast->Location, Rally) > 500.)
		{
			return Approach(Beast->Id, Rally);
		}
	}
	auto Deploy = Action(Beast->Id, TEXT("EMR_A09"));
	Deploy.Destination = Beast->Location;
	return Deploy;
}

TOptional<FRealmOrder> BlackGuard(const FRealmSeatView& View, const FRealmCatalog& Catalog)
{
	for (const auto& Unit : View.Entities)
	{
		if (!RealmReadiness::Available(View, Unit, TEXT("NGT_U06"))
			|| Unit.StunSteps || Unit.AbilityCooldown || Unit.GuardSteps || Unit.Shield)
		{
			continue;
		}
		// Estimate reach from visible contacts and public weapon data only.
		for (const auto& Enemy : View.Entities)
		{
			if (!EnemyUnit(View, Enemy) || Enemy.Layer != Unit.Layer)
			{
				continue;
			}
			const auto* Spec = Catalog.FindUnit(Enemy.Definition);
			if (Spec && Spec->HasWeapon() && (Spec->Targets == TEXT("地") || Spec->Targets == TEXT("地空"))
				&& FVector::DistSquared2D(Enemy.Location, Unit.Location) <= FMath::Square(double(Spec->RangeCm)))
			{
				auto Order = Action(Unit.Id, TEXT("NGT_A06"));
				Order.RoadLayer = Unit.Layer;
				return Order;
			}
		}
	}
	return {};
}

TOptional<FRealmOrder> RecoverSouls(const FRealmSeatView& View, const FRealmCatalog& Catalog)
{
	const auto* Tower = View.Own(TEXT("NGT_B04"));
	if (!Tower)
	{
		return {};
	}
	const auto* Priest = View.Own(TEXT("NGT_U09"));
	const FContact* Nearest = nullptr;
	double Distance = TNumericLimits<double>::Max();
	if (Priest && !Priest->bCarryingSoul && !Priest->AbilityCooldown && !Priest->StunSteps)
	{
		for (const auto& Lamp : View.Entities)
		{
			if (Lamp.Owner != View.Seat || Lamp.Definition != TEXT("SoulLamp") || Lamp.bRemembered
				|| Lamp.Layer != Priest->Layer || Lamp.LampSteps <= 0)
			{
				continue;
			}
			const double Range = FVector::Dist2D(Lamp.Location, Priest->Location);
			const auto* Spec = Catalog.FindUnit(Priest->Definition);
			if (Spec && Range < Distance && Range <= 600. + Spec->SpeedCmPerSec * Lamp.LampSteps / 20.)
			{
				Nearest = &Lamp;
				Distance = Range;
			}
		}
		if (Nearest && Distance <= 600.)
		{
			return Action(Priest->Id, TEXT("NGT_A09"), Nearest->Id);
		}
	}
	if (Tower->Jobs.IsEmpty() && View.FreePopulation > 0)
	{
		for (const auto& Soul : View.Souls)
		{
			const auto* Spec = Catalog.FindUnit(Soul.Definition);
			if (Spec && Spec->Population <= View.FreePopulation && View.Balance - View.ConstructionDue >= (Spec->Cost * 3 + 4) / 5)
			{
				return Action(Tower->Id, TEXT("NGT_A16"), Soul.DeathId);
			}
		}
	}
	if (Nearest && !Threatened(View, Nearest->Location))
	{
		return Approach(Priest->Id, Nearest->Location);
	}
	return {};
}
}

TOptional<FRealmOrder> FRealmFactionPlanner::ChooseAbility(const FRealmSeatView& View, const FRealmCatalog& Catalog, bool bOpenField)
{
	if (View.Core && View.Civilization == TEXT("FED"))
	{
		if (auto Order = RoutePower(View))
		{
			return Order;
		}
		return AidAtHome(View, Catalog, bOpenField);
	}
	if (View.Core && View.Civilization == TEXT("ARC"))
	{
		if (auto Order = Weather(View, Catalog))
		{
			return Order;
		}
		if (auto Order = AidAtHome(View, Catalog, bOpenField))
		{
			return Order;
		}
		return bOpenField ? PrimeRunes(View) : TOptional<FRealmOrder>();
	}
	if (View.Core && View.Civilization == TEXT("TAI"))
	{
		if (auto Order = RotateDisciples(View))
		{
			return Order;
		}
		return AidAtHome(View, Catalog, bOpenField);
	}
	if (View.Core && View.Civilization == TEXT("EMR"))
	{
		return MoveWorkshop(View);
	}
	if (View.Core && View.Civilization == TEXT("NGT"))
	{
		if (auto Order = RecoverSouls(View, Catalog))
		{
			return Order;
		}
		return bOpenField ? BlackGuard(View, Catalog) : TOptional<FRealmOrder>();
	}
	return {};
}
