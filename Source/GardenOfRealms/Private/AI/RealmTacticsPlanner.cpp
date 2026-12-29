#include "AI/RealmTacticsPlanner.h"

#include "Core/RealmCatalog.h"

TArray<FRealmOrder> FRealmTacticsPlanner::Choose(const FRealmSeatView& View, int64 Step, int32 Fronts,
	int32 RoadSteps, const FRealmCatalog* Catalog) const
{
	using K = ERealmOrderKind;
	TArray<FRealmOrder> Orders;
	const auto* Home = View.Own(View.Type(TEXT("_B01")));
	if (!Home)
	{
		return Orders;
	}
	const auto Worker = View.Type(TEXT("_U01"));
	const auto Scout = View.Type(TEXT("_U02"));
	const auto Siege = View.Type(TEXT("_U08"));
	const bool bReady = View.Own(Siege) != nullptr;
	const FRealmObservedEntity* Core = nullptr;
	const FRealmObservedEntity* GroundThreat = nullptr;
	const FRealmObservedEntity* AirThreat = nullptr;
	const FRealmObservedEntity* Memory = nullptr;
	const FRealmObservedEntity* Miner = nullptr;
	auto Distance = [Home](const FRealmObservedEntity& Item)
	{
		return FVector::DistSquared2D(Home->Location, Item.Location);
	};
	for (const auto& Item : View.Entities)
	{
		if (Item.Owner == View.Seat || Item.Definition == TEXT("SoulLamp"))
		{
			continue;
		}
		if (Item.bRemembered)
		{
			if (Item.bBuilding && Step - Item.ObservedAt < 6000 && (!Memory || Item.ObservedAt > Memory->ObservedAt))
			{
				Memory = &Item;
			}
			continue;
		}
		if (Item.Owner == MAX_uint8 || Item.Layer != 0)
		{
			continue;
		}
		if (Item.bBuilding && Item.Definition.ToString().EndsWith(TEXT("_B01")) && (!Core || Distance(Item) < Distance(*Core)))
		{
			Core = &Item;
		}
		auto*& Threat = Item.bAir ? AirThreat : GroundThreat;
		if (Fronts >= 2 && !Item.bBuilding && Item.Definition.ToString().EndsWith(TEXT("_U01"))
			&& (!Miner || Distance(Item) < Distance(*Miner)))
		{
			Miner = &Item;
		}
		if (!Item.bBuilding && (Distance(Item) < FMath::Square(4200.) || View.Entities.ContainsByPredicate([&](const auto& Ally)
			{
				return Ally.Owner == View.Seat && Ally.Definition == Worker
					&& FVector::DistSquared2D(Ally.Location, Item.Location) < FMath::Square(2000.);
			})) && (!Threat || Distance(Item) < Distance(*Threat)))
		{
			Threat = &Item;
		}
	}
	const double Side = Home->Location.Y > 0. ? 1. : -1.;
	TMap<uint32, FAdvance> Active;
	int32 Column = 0;
	for (const auto& Unit : View.Entities)
	{
		if (Unit.Owner != View.Seat || Unit.bBuilding || Unit.Definition == TEXT("SoulLamp") || Unit.Definition == Worker || Unit.bRemembered)
		{
			continue;
		}
		FRealmOrder Order;
		Order.UnitIds = {Unit.Id};
		const bool bHurt = Unit.Health * 10 < Unit.MaxHealth * 3;
		const bool bGround = Unit.Targets == TEXT("地") || Unit.Targets == TEXT("地空");
		const bool bAir = Unit.Targets == TEXT("空") || Unit.Targets == TEXT("地空");
		const bool bCanFight = (bGround || bAir) && Unit.Definition != Scout;
		const auto* Threat = bGround ? GroundThreat : nullptr;
		if (bAir && AirThreat && (!Threat || Distance(*AirThreat) < Distance(*Threat)))
		{
			Threat = AirThreat;
		}
		const bool bAdvance = bReady && bGround;
		if (bHurt && (bCanFight || Unit.Definition == Scout))
		{
			if (Distance(Unit) < FMath::Square(1250.))
			{
				continue;
			}
			Order.Kind = K::Move;
			Order.Destination = Home->Location + FVector(900, -600. * Side, 0);
		}
		else if (!bCanFight)
		{
			continue;
		}
		else if (!Threat && Miner && Unit.Definition == View.Type(TEXT("_U07")))
		{
			Order.Kind = K::Attack;
			Order.TargetEntityId = Miner->Id;
		}
		else if (Threat || (bAdvance && Core))
		{
			Order.Kind = K::Attack;
			Order.TargetEntityId = Threat ? Threat->Id : Core->Id;
		}
		else if (bAdvance)
		{
			Order.Kind = K::AttackMove;
			const int32 Front = Unit.Definition == Siege ? 0 : ++Column % Fronts;
			if (Front)
			{
				Order.Destination = FVector(Front == 1 ? 12500. : -10500., -8200. * Side, 0.);
			}
			else
			{
				Order.Destination = Memory ? FVector(Memory->Location.X, Memory->Location.Y, 0.)
					: FVector(0,-15800. * Side,0);
			}
		}
		else if (Unit.bIdle && Distance(Unit) < FMath::Square(3000.))
		{
			Order.Kind = K::Move;
			Order.Destination = Home->Location + FVector((int32(Unit.Id % 7) - 3) * 350., -3200. * Side, 0.);
		}
		else
		{
			continue;
		}
		// Only divert a column that has stopped on the home bank, never one firing in range.
		if (!Threat && bAdvance && !bHurt && Unit.Location.Y * Side >= 2800.)
		{
			auto& Advance = Active.Add(Unit.Id, Marches.FindRef(Unit.Id));
			if (!Advance.Since || Unit.bIdle || Unit.bEngaged
				|| FVector::DistSquared2D(Advance.Position, Unit.Location) >= FMath::Square(100.))
			{
				Advance.Position = Unit.Location;
				Advance.Since = Step;
			}
			if (Step - Advance.Since >= 100)
			{
				Advance.bViaSalt = !Advance.bViaSalt;
				Advance.Since = Step;
			}
			if (Advance.bViaSalt)
			{
				Order.Kind = K::AttackMove;
				Order.TargetEntityId = 0;
				Order.Destination = FVector(12500., -4200. * Side, 0.);
			}
		}
		if (Fronts == 3 && View.bOldRoadOpen && RoadSteps > 0 && Order.Kind == K::AttackMove && Catalog
			&& FMath::Abs(Order.Destination.X) < 6000. && Unit.Location.Y * Order.Destination.Y < 0.)
		{
			const auto* Spec = Catalog->FindUnit(Unit.Definition);
			const double Travel = FVector::Dist2D(Unit.Location, FVector(-920., Side * 2800., 0.)) + 6500.;
			if (Spec && Spec->Movement == TEXT("小型地面") && Travel * 20. < (RoadSteps - 20) * Spec->SpeedCmPerSec)
			{
				Order.RoadLayer = 1;
			}
		}
		if (!Unit.bIdle && Unit.OrderKind == Order.Kind && Unit.GoalLayer == Order.RoadLayer && (Order.TargetEntityId ? Unit.Target == Order.TargetEntityId
			: Unit.Goal.Equals(Order.Destination, 1.)))
		{
			continue;
		}
		Orders.Add(Order);
	}
	Marches = MoveTemp(Active);
	return Orders;
}
