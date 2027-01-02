#include "AI/RealmTacticsPlanner.h"
#include "Navigation/RealmRoadGraph.h"

#include "AI/RealmReadiness.h"
#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalog.h"
#include "Core/RealmTypes.h"
#include "Technology/RealmResearch.h"

namespace
{
// Individual move orders get no formation offsets. Reserve home arrivals from
// the seat view before assigning recovery positions or guard posts.
struct FHomeSlots
{
	static constexpr double Spacing = 2. * FRealmPlacement::ExitRadius;
	static constexpr double Radius = 1250.;
	static constexpr double Outer = Radius + 2. * Spacing;
	static constexpr double RallyRadius = 3000.;
	static constexpr double DefenseRadius = 4200.;
	static constexpr double GuardDepth = 3200.;
	static constexpr double RowSpacing = 250.;
	static constexpr double ColumnSpacing = 350.;
	static constexpr int32 GuardRows = 4;
	static constexpr int32 GuardColumns = 7;
	const FRealmRoadGraph& Graph;
	const FVector Home;
	TArray<FBox2D> Buildings;
	TArray<FVector> Exits;
	TArray<FVector> Occupied;
	TSet<uint32> Inbound;

	static bool HeadingHome(const FRealmObservedEntity& Unit, FVector Center, bool bUseSlots)
	{
		return !Unit.bIdle && Unit.OrderKind == ERealmOrderKind::Move && !Unit.GoalLayer
			&& FVector::DistSquared2D(Unit.Goal, Center) < FMath::Square(bUseSlots ? Outer : Radius);
	}

	FHomeSlots(const FRealmSeatView& View, const FRealmCatalog& Catalog, const FRealmRoadGraph& Field, FVector Center)
		: Graph(Field), Home(Center)
	{
		auto Block = [&](const FRealmBuildingDefinition& Site, FVector Location)
		{
			const FVector2D Half = FVector2D(Site.Grid) * 100. + FVector2D(FRealmPlacement::ExitRadius, FRealmPlacement::ExitRadius);
			Buildings.Emplace(FVector2D(Location) - Half, FVector2D(Location) + Half);
			Exits.Add(FRealmPlacement::ExitPoint(Site, Location, false, &Graph));
		};
		if (const auto* Site = Catalog.FindBuilding(View.Construction))
		{
			Block(*Site, FRealmPlacement::FootprintCenter(View.BuildCell, Site->Grid));
		}
		for (const auto& Item : View.Entities)
		{
			if (Item.bRemembered || Item.bAir || Item.Layer || Item.Definition == TEXT("SoulLamp"))
			{
				continue;
			}
			if (Item.bBuilding)
			{
				if (const auto* Site = Catalog.FindBuilding(Item.Definition))
				{
					Block(*Site, Item.Location);
				}
			}
			else if (Item.Owner != View.Seat || Item.bIdle || Item.OrderKind != ERealmOrderKind::Move
				|| (RealmReadiness::Withdrawing(Item) && !HeadingHome(Item, Home, true)
					&& FVector::DistSquared2D(Item.Location, Home) < FMath::Square(Radius)))
			{
				// A wounded unit about to stop also holds its current position.
				if (FVector::DistSquared2D(Item.Location, Home) < FMath::Square(DefenseRadius + Spacing))
				{
					Occupied.Add(Item.Location);
				}
			}
		}
		// Seat views are sorted by ID. Keep the first valid arrival when old
		// orders share a goal, after accounting for any newly started building.
		for (const auto& Item : View.Entities)
		{
			if (Item.Owner != View.Seat || Item.bRemembered || Item.bBuilding || Item.bAir || Item.Layer
				|| Item.bIdle || Item.OrderKind != ERealmOrderKind::Move || Item.GoalLayer
				|| FVector::DistSquared2D(Item.Goal, Home) >= FMath::Square(DefenseRadius + Spacing))
			{
				continue;
			}
			if (FVector::DistSquared2D(Item.Goal, Home) < FMath::Square(Outer) && Free(Item.Goal))
			{
				Inbound.Add(Item.Id);
			}
			Occupied.Add(Item.Goal);
		}
	}

	bool BlocksExit(FVector Point) const
	{
		return Exits.ContainsByPredicate([&](const FVector& Exit)
		{
			return FVector::DistSquared2D(Exit, Point) < FMath::Square(Spacing);
		});
	}

	bool Free(FVector Point) const
	{
		return !BlocksExit(Point) && !Occupied.ContainsByPredicate([&](const FVector& Other)
			{
				return FVector::DistSquared2D(Other, Point) < FMath::Square(Spacing);
			})
			&& !Buildings.ContainsByPredicate([&](const FBox2D& Box) { return Box.IsInsideOrOn(FVector2D(Point)); })
			&& !Graph.OverlapsRock(Point, FVector2D(FRealmPlacement::ExitRadius, FRealmPlacement::ExitRadius));
	}

	static bool IsPost(FVector Delta, double Side)
	{
		const int32 Row = FMath::RoundToInt((-Side * Delta.Y - GuardDepth) / RowSpacing);
		const int32 Column = FMath::RoundToInt(Delta.X / ColumnSpacing);
		return Row >= 0 && Row < GuardRows && FMath::Abs(Column) <= GuardColumns / 2
			&& FMath::IsNearlyEqual(-Side * Delta.Y, GuardDepth + Row * RowSpacing, 1.)
			&& FMath::IsNearlyEqual(Delta.X, Column * ColumnSpacing, 1.);
	}

	// The first idle defender in seat order holds the position.
	static bool SharesPosition(const FRealmSeatView& View, const FRealmObservedEntity& Unit, double Tolerance)
	{
		return View.Entities.ContainsByPredicate([&](const auto& Other)
		{
			return Other.Owner == View.Seat && Other.Id < Unit.Id && Other.bIdle && !Other.bBuilding
				&& !Other.bAir && !Other.Layer && !Other.bRemembered && Other.Definition != TEXT("SoulLamp")
				&& FVector::DistSquared2D(Other.Location, Unit.Location) < FMath::Square(Tolerance);
		});
	}

	// Pursuers may all stop at the same last sighting. Keep them on that flank.
	TOptional<FVector> ClaimFlank(FVector Origin, int32 Orientation)
	{
		for (int32 Ring = 1; Ring <= 2; ++Ring)
		{
			for (int32 Y = -Ring; Y <= Ring; ++Y)
			{
				for (int32 X = -Ring; X <= Ring; ++X)
				{
					if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) != Ring)
					{
						continue;
					}
					const FVector Point = Origin + FVector(X, Y, 0.) * (Spacing * Orientation);
					const double Range2 = FVector::DistSquared2D(Point, Home);
					if (Range2 >= FMath::Square(RallyRadius) && Range2 < FMath::Square(DefenseRadius) && Free(Point))
					{
						Occupied.Add(Point);
						return Point;
					}
				}
			}
		}
		return {};
	}

	TOptional<FVector> ClaimPost(uint32 Id, int32 Orientation, double Side)
	{
		const int32 Preferred = int32(Id % GuardColumns) - GuardColumns / 2;
		for (int32 Row = 0; Row < GuardRows; ++Row)
		{
			// Scan the preferred column, then alternating neighbours at increasing distances.
			for (int32 I = 0; I < 2 * GuardColumns - 1; ++I)
			{
				const int32 Column = Preferred + (I % 2 ? (I + 1) / 2 : -I / 2);
				if (FMath::Abs(Column) > GuardColumns / 2)
				{
					continue;
				}
				const FVector Point = Home + FVector(Column * ColumnSpacing * Orientation, -(GuardDepth + Row * RowSpacing) * Side, 0.);
				if (Free(Point))
				{
					Occupied.Add(Point);
					return Point;
				}
			}
		}
		return {};
	}

	TOptional<FVector> ClaimRetreat(FVector Preferred, int32 Orientation, bool bAllowOverflow)
	{
		if (Free(Preferred))
		{
			Occupied.Add(Preferred);
			return Preferred;
		}
		// Stagger rows by half a diameter. Round the row pitch up so neighbours
		// cannot overlap. Try the treatment radius before using the outer rows.
		const double RowPitch = FMath::CeilToDouble(Spacing * FMath::Sqrt(.75));
		for (double Range : {Radius, Outer})
		{
			if (Range == Outer && !bAllowOverflow)
			{
				break;
			}
			const int32 Rows = FMath::FloorToInt(Range / RowPitch);
			const int32 Columns = FMath::CeilToInt(Range / Spacing);
			for (int32 Row = -Rows; Row <= Rows; ++Row)
			{
				for (int32 Column = -Columns; Column <= Columns; ++Column)
				{
					const FVector Offset((Column + (Row % 2 ? 0. : .5)) * Spacing, Row * RowPitch, 0.);
					if (Offset.SizeSquared2D() >= FMath::Square(Range)
						|| (Range == Outer && Offset.SizeSquared2D() < FMath::Square(Radius)))
					{
						continue;
					}
					const FVector Point = Home + Offset * Orientation;
					if (Free(Point))
					{
						Occupied.Add(Point);
						return Point;
					}
				}
			}
		}
		return {};
	}
};

// Idle support and resting casualties can block a finished deployment.
// Current support orders take precedence in Think.
TOptional<FVector> YieldExit(const FRealmSeatView& View, const FRealmObservedEntity& Unit, const FRealmCatalog& Catalog,
	const FRealmRoadGraph* Bay, const FRealmObservedEntity* Shelter = nullptr)
{
	if (!Unit.bIdle || Unit.Health <= 0 || Unit.StunSteps || Unit.RootSteps || Unit.RetreatSteps
		|| Unit.bCarryingSoul || Unit.CampPhase != MAX_uint8)
	{
		return {};
	}
	constexpr double Clearance = 2. * FRealmPlacement::ExitRadius;
	for (const auto& Plant : View.Entities)
	{
		if (Plant.Owner != View.Seat || !Plant.bBuilding || Plant.bRemembered || Plant.Layer != Unit.Layer
			|| Plant.Jobs.IsEmpty())
		{
			continue;
		}
		const auto& Job = Plant.Jobs[0];
		if (Job.bPaused || !Job.bReserved || Job.Steps != Job.Duration || Job.Paid != Job.Cost)
		{
			continue;
		}
		const auto* Site = Catalog.FindBuilding(Plant.Definition);
		const auto* Recruit = Catalog.FindUnit(Job.Definition);
		if (!Site || !Recruit || Unit.bAir != (Recruit->Movement == TEXT("空")))
		{
			continue;
		}
		const FVector Exit = FRealmPlacement::ExitPoint(*Site, Plant.Location, Unit.bAir, Bay);
		if (FVector::DistSquared2D(Exit, Unit.Location) >= FMath::Square(Clearance))
		{
			continue;
		}
		const bool bReverse = Shelter && Shelter->Location.X != Exit.X
			? Shelter->Location.X < Exit.X : Bay && Bay->IsOpenField() && Exit.Y < Plant.Location.Y;
		for (double Offset : {350., -350., 700., -700.})
		{
			const FVector Goal(Exit.X + (bReverse ? -Offset : Offset), Exit.Y, 0.);
			const bool bOccupied = View.Entities.ContainsByPredicate([&](const auto& Other)
			{
				if (Other.Id == Unit.Id || Other.bRemembered || Other.Layer != Unit.Layer || Other.bAir != Unit.bAir)
				{
					return false;
				}
				if (const auto* Building = Catalog.FindBuilding(Other.Definition))
				{
					const FVector Delta = (Goal - Other.Location).GetAbs();
					return (Delta.X < Building->Grid.X * 100. + FRealmPlacement::ExitRadius
						&& Delta.Y < Building->Grid.Y * 100. + FRealmPlacement::ExitRadius)
						|| FVector::DistSquared2D(Goal, FRealmPlacement::ExitPoint(*Building, Other.Location, false, Bay)) < FMath::Square(Clearance);
				}
				return FVector::DistSquared2D(Goal, Other.Location) < FMath::Square(Clearance);
			});
			if (!bOccupied)
			{
				return Goal;
			}
		}
	}
	return {};
}
}

TArray<FRealmOrder> FRealmTacticsPlanner::Choose(const FRealmSeatView& View, int64 Step, int32 Fronts,
	int32 RoadSteps, const FRealmCatalog* Catalog, TConstArrayView<FVector> Approaches, const FRealmRoadGraph* Bay) const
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
	const auto Support = View.Type(TEXT("_U09"));
	const bool bReady = RealmReadiness::First(View, Siege) != nullptr;
	const FRealmObservedEntity* Core = nullptr;
	const FRealmObservedEntity* GroundThreat = nullptr;
	const FRealmObservedEntity* AirThreat = nullptr;
	const FRealmObservedEntity* Memory = nullptr;
	const FRealmObservedEntity* Miner = nullptr;
	auto Distance = [Home](const FRealmObservedEntity& Item)
	{
		return FVector::DistSquared2D(Home->Location, Item.Location);
	};
	auto AtClearedBase = [&](const FVector& Point)
	{
		// Other buildings in the core's construction radius may still be in fog.
		if (ClearedStarts && Bay)
		{
			const auto Starts = Bay->PublicStarts();
			for (int32 I = 0; I < Starts.Num(); ++I)
			{
				if ((ClearedStarts & (1 << I)) && FVector::DistSquared2D(Point, Starts[I]) <= FMath::Square(3600.))
				{
					return true;
				}
			}
		}
		return false;
	};
	for (const auto& Item : View.Entities)
	{
		if (Item.Owner == View.Seat || Item.Definition == TEXT("SoulLamp"))
		{
			continue;
		}
		if (Item.bRemembered)
		{
			if (Item.bBuilding && Step - Item.ObservedAt < 6000 && (!Memory || Item.ObservedAt > Memory->ObservedAt)
				&& !AtClearedBase(Item.Location))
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
	const auto* Spring = View.Civilization == TEXT("EMR") ? View.Own(TEXT("EMR_B04")) : nullptr;
	if (Spring && (Spring->Health <= 0 || Spring->bRemembered || Spring->Layer != Home->Layer
		|| View.Entities.ContainsByPredicate([&](const auto& Enemy)
		{
			return Enemy.Owner < MaxRealmSeats && Enemy.Owner != View.Seat && !Enemy.bRemembered && Enemy.Health > 0
				&& Enemy.Layer == Spring->Layer && FVector::DistSquared2D(Enemy.Location, Spring->Location) <= FMath::Square(2400.);
		})))
	{
		Spring = nullptr;
	}
	const double SpringRange = View.Technologies.Contains(TEXT("EMR_T10")) ? 1200. : 1000.;
	const double Side = Home->Location.Y > 0. ? 1. : -1.;
	// Search a new public site every six minutes. The simulation clock survives a save.
	constexpr int64 SearchSteps = 6 * 60 * 20;
	const FVector Site = Approaches.IsEmpty() ? FVector(0, -15800. * Side, 0)
		: Approaches[(Step / SearchSteps) % Approaches.Num()];
	const FVector Goal = Memory && !Core ? FVector(Memory->Location.X, Memory->Location.Y, 0.) : Site;
	const bool bOpenField = Bay && Bay->IsOpenField();
	const int32 Orientation = bOpenField ? Bay->MineSide(Home->Location) : 1;
	const bool bDuel = Approaches.Num() == 1 && Fronts >= 2;
	// Approach the neighbouring field by the near flank. Opposite homes have
	// opposite flanks, so their siege columns can pass instead of meeting head-on.
	TOptional<FVector> FieldApproach;
	if (bOpenField && bDuel)
	{
		const int32 Spawn = Bay->PublicStarts().IndexOfByPredicate([&](const FVector& P)
		{
			return P.Equals(Home->Location, 1.);
		});
		if (Bay->PublicRichMines().IsValidIndex(Spawn))
		{
			FieldApproach = Bay->PublicRichMines()[Spawn];
		}
	}
	auto CanHitGround = [](const FRealmObservedEntity& Unit)
	{
		return Unit.Targets == TEXT("地") || Unit.Targets == TEXT("地空");
	};
	auto CanHitAir = [](const FRealmObservedEntity& Unit)
	{
		return Unit.Targets == TEXT("空") || Unit.Targets == TEXT("地空");
	};
	// Empty queues still fire at visible enemies, even beyond the home perimeter.
	auto CanFireFromHere = [&](const FRealmObservedEntity& Unit)
	{
		const auto* Spec = Catalog->FindUnit(Unit.Definition);
		if (!Spec || !Spec->HasWeapon())
		{
			return false;
		}
		const double Reach = FRealmResearch::ResolveWeaponRange(Unit.Definition, Spec->RangeCm, Unit.bInWoodland,
			[&](FName Tech) { return View.Technologies.Contains(Tech); });
		return View.Entities.ContainsByPredicate([&](const auto& Enemy)
		{
			return Enemy.Owner < MaxRealmSeats && Enemy.Owner != View.Seat && !Enemy.bRemembered
				&& Enemy.Health > 0 && Enemy.Layer == Unit.Layer && Enemy.Definition != TEXT("SoulLamp")
				&& (Enemy.bAir ? CanHitAir(Unit) : CanHitGround(Unit))
				&& FVector::DistSquared2D(Unit.Location, Enemy.Location) <= FMath::Square(Reach);
		});
	};
	auto SelectThreat = [&](const FRealmObservedEntity& Unit)
	{
		// Only nearby guards respond to a raid on a distant worker.
		auto CanRespond = [&](const FRealmObservedEntity* Enemy)
		{
			// Reserves close to home handle raids. On the large field a remote column
			// cannot cover a raid in time and would abandon its entire crossing.
			return Enemy && ((!bOpenField || Distance(Unit) <= FMath::Square(9000.)) && Distance(*Enemy) < FMath::Square(4200.)
				|| FVector::DistSquared2D(Unit.Location, Enemy->Location) < FMath::Square(4200.));
		};
		const auto* Threat = CanHitGround(Unit) && CanRespond(GroundThreat) ? GroundThreat : nullptr;
		if (CanHitAir(Unit) && CanRespond(AirThreat) && (!Threat || Distance(*AirThreat) < Distance(*Threat)))
		{
			return AirThreat;
		}
		return Threat;
	};
	// Keep the siege across the bay only if a defender selects this raider inside its base range.
	const bool bCovered = bDuel && Catalog && GroundThreat && Distance(*GroundThreat) < FMath::Square(4200.)
		&& View.Entities.ContainsByPredicate([&](const auto& Guard)
		{
			if (Guard.Owner != View.Seat || Guard.bBuilding || Guard.bRemembered || Guard.Definition == Scout
				|| Guard.Layer != GroundThreat->Layer || Guard.StunSteps || Guard.RetreatSteps
				|| Guard.Health <= 0 || RealmReadiness::Withdrawing(Guard)
				|| SelectThreat(Guard) != GroundThreat)
			{
				return false;
			}
			const auto* Spec = Catalog->FindUnit(Guard.Definition);
			return Spec && Spec->HasWeapon()
				&& FVector::DistSquared2D(Guard.Location, GroundThreat->Location) <= FMath::Square(double(Spec->RangeCm));
		});
	const FVector Flank(Site.X < 0. ? -19500. : 12500., -8200. * Side, 0.);
	TMap<uint32, FAdvance> Active;
	TOptional<FHomeSlots> HomeSlots;
	auto Slots = [&]() -> FHomeSlots&
	{
		if (!HomeSlots)
		{
			HomeSlots.Emplace(View, *Catalog, *Bay, Home->Location);
		}
		return *HomeSlots;
	};
	int32 Column = 0;
	for (const auto& Unit : View.Entities)
	{
		if (Unit.Owner != View.Seat || Unit.bBuilding || Unit.Definition == TEXT("SoulLamp") || Unit.Definition == Worker || Unit.bRemembered)
		{
			continue;
		}
		FRealmOrder Order;
		Order.UnitIds = {Unit.Id};
		const bool bHurt = RealmReadiness::Withdrawing(Unit);
		const bool bGround = CanHitGround(Unit);
		const bool bCanFight = (bGround || CanHitAir(Unit)) && Unit.Definition != Scout;
		const auto* Threat = SelectThreat(Unit);
		// Finish an existing assault after the guns withdraw. Keep the home reserve in place.
		const bool bAcross = bDuel && (bOpenField
			? FVector::DistSquared2D(Unit.Location, Goal) < Distance(Unit)
			: Unit.Location.Y * Side <= -2800. && Goal.Y * Side < 0.);
		if (bCovered && bAcross && Unit.Definition == Siege && Threat == GroundThreat)
		{
			Threat = nullptr;
		}
		const bool bAdvance = bGround && (bReady || bAcross);
		if (bHurt && (bCanFight || Unit.Definition == Scout))
		{
			if (bOpenField && (Unit.RetreatSteps || Unit.LockSteps || Unit.bSiegeLocked))
			{
				continue;
			}
			const bool bToSpring = Spring && Unit.Layer == Spring->Layer && Distance(Unit) <= FMath::Square(4200.);
			const bool bUseSlots = !bToSpring && bOpenField && Catalog && !Unit.bAir && !Unit.Layer;
			const bool bArrived = bToSpring
				? FVector::DistSquared2D(Unit.Location, Spring->Location) <= FMath::Square(SpringRange)
				: Distance(Unit) < FMath::Square(FHomeSlots::Radius);
			if (bArrived)
			{
				if (!bOpenField)
				{
					continue;
				}
				if (Unit.bIdle)
				{
					if (Catalog)
					{
						if (const auto Point = YieldExit(View, Unit, *Catalog, Bay, bToSpring ? Spring : Home))
						{
							Order.Kind = K::Move;
							Order.Destination = *Point;
							Orders.Add(Order);
						}
					}
					continue;
				}
				if (Unit.OrderKind != K::Attack && Unit.OrderKind != K::AttackMove && Unit.OrderKind != K::Move)
				{
					continue;
				}
				// Finish a local move, rechecking ground slots for conflicts. A queued
				// pursuit would take the casualty back out and prevent treatment.
				const bool bLocalMove = bToSpring
					? Unit.OrderKind == K::Move && Unit.GoalLayer == Spring->Layer
						&& FVector::DistSquared2D(Unit.Goal, Spring->Location) <= FMath::Square(SpringRange)
					: FHomeSlots::HeadingHome(Unit, Home->Location, bUseSlots);
				if (bLocalMove && !bUseSlots)
				{
					continue;
				}
				if (!bLocalMove && (!bUseSlots || !Slots().BlocksExit(Unit.Location)))
				{
					Order.Kind = K::Stop;
					Orders.Add(Order);
					continue;
				}
			}
			Order.Kind = K::Move;
			if (bToSpring)
			{
				Order.Destination = Spring->Location + (Home->Location - Spring->Location).GetSafeNormal2D() * 700.;
			}
			else
			{
				Order.Destination = Home->Location + FVector(900. * Orientation, -600. * Side, 0);
				if (bUseSlots)
				{
					auto& Rally = Slots();
					if (Rally.Inbound.Contains(Unit.Id))
					{
						continue;
					}
					const auto Slot = Rally.ClaimRetreat(Order.Destination, Orientation,
						Distance(Unit) >= FMath::Square(FHomeSlots::Outer));
					if (!Slot)
					{
						continue;
					}
					Order.Destination = *Slot;
				}
			}
		}
		else if (!bCanFight)
		{
			if (!Catalog || Unit.Definition != Support)
			{
				continue;
			}
			const auto GoalPoint = YieldExit(View, Unit, *Catalog, Bay);
			if (!GoalPoint)
			{
				continue;
			}
			Order.Kind = K::Move;
			Order.Destination = *GoalPoint;
		}
		else if (!Threat && Miner && Unit.Definition == View.Type(TEXT("_U07")))
		{
			Order.Kind = K::Attack;
			Order.TargetEntityId = Miner->Id;
		}
		else if (Threat)
		{
			Order.Kind = K::Attack;
			Order.TargetEntityId = Threat->Id;
		}
		else if (bAdvance)
		{
			const bool bSiege = Unit.Definition == Siege;
			int32 Front = bSiege ? 0 : ++Column % Fronts;
			const bool bCrossing = !bOpenField && Unit.Location.Y * Side > -2800. && Goal.Y * Side < 0.;
			// Retain each column's crossing as units withdraw or the spotter gains sight.
			if (bDuel && bCrossing && !bSiege && !Unit.bIdle && Unit.OrderKind == K::AttackMove)
			{
				Front = Unit.Goal.Equals(Flank, 1.) ? 1 : Unit.Goal.X == -10500. && Fronts == 3 ? 2 : 0;
			}
			const bool bOnFlank = bDuel && bCrossing && (bSiege || Front == 1);
			bool bViaField = bSiege || Front == 1;
			const bool bBeforeField = FieldApproach
				&& FVector::DotProduct(Unit.Location - *FieldApproach, Home->Location.GetSafeNormal2D()) > 300.;
			// Keep an escort on its active approach when earlier units drop out of the formation.
			if (bBeforeField && !bSiege && !Unit.bIdle && !Unit.Layer && !Unit.GoalLayer
				&& Unit.OrderSequence > InheritedThrough)
			{
				const bool bMarching = Unit.OrderKind == K::AttackMove && !Unit.Target;
				if (bMarching && Unit.Goal.Equals(*FieldApproach, 1.))
				{
					bViaField = true;
				}
				else if ((bMarching && (Unit.Goal.Equals(Site, 1.) || Unit.Goal.Equals(Goal, 1.)))
					|| (Core && Unit.OrderKind == K::Attack && Unit.Target == Core->Id))
				{
					bViaField = false;
				}
			}
			if (bBeforeField && bViaField)
			{
				Order.Kind = K::AttackMove;
				Order.Destination = *FieldApproach;
			}
			else if (Core && !bOnFlank)
			{
				Order.Kind = K::Attack;
				Order.TargetEntityId = Core->Id;
			}
			else
			{
				Order.Kind = K::AttackMove;
				Order.Destination = Goal;
				if (bOnFlank)
				{
					Order.Destination = Flank;
				}
				else if (Front && bCrossing)
				{
					Order.Destination = FVector(Front == 1 ? 12500. : -10500., -8200. * Side, 0.);
				}
				if (Unit.bIdle && FVector::DistSquared2D(Order.Destination, Unit.Location) <= FMath::Square(100.))
				{
					continue;
				}
			}
		}
		else if (Unit.bIdle && bOpenField && Catalog && !Unit.bAir && !Unit.Layer)
		{
			if (Unit.LockSteps || Unit.bSiegeLocked || Unit.RetreatSteps || Unit.RootSteps || Unit.StunSteps || Unit.BindSteps)
			{
				continue;
			}
			TOptional<FVector> Post;
			const double Range2 = Distance(Unit);
			if (Range2 < FMath::Square(FHomeSlots::RallyRadius))
			{
				Post = Slots().ClaimPost(Unit.Id, Orientation, Side);
			}
			else if (Range2 < FMath::Square(FHomeSlots::DefenseRadius))
			{
				const bool bOnPost = FHomeSlots::IsPost(Unit.Location - Home->Location, Side);
				if (FHomeSlots::SharesPosition(View, Unit, bOnPost ? FHomeSlots::Spacing : 1.) && !CanFireFromHere(Unit))
				{
					Post = bOnPost ? Slots().ClaimPost(Unit.Id, Orientation, Side) : Slots().ClaimFlank(Unit.Location, Orientation);
				}
			}
			// A full line or a relocated workshop must not strand a ready recruit.
			if (!Post)
			{
				Post = YieldExit(View, Unit, *Catalog, Bay);
			}
			if (!Post)
			{
				continue;
			}
			Order.Kind = K::Move;
			Order.Destination = *Post;
		}
		else if (Unit.bIdle && Distance(Unit) < FMath::Square(FHomeSlots::RallyRadius))
		{
			Order.Kind = K::Move;
			Order.Destination = Home->Location + FVector((int32(Unit.Id % 7) - 3) * 350. * Orientation, -3200. * Side, 0.);
		}
		else
		{
			continue;
		}
		// Only divert a column that has stopped on the home bank, never one firing in range.
		if (!bOpenField && !Threat && bAdvance && !bHurt && Unit.Location.Y * Side >= 2800.
			&& (Core ? Core->Location.Y : Order.Destination.Y) * Side < 0.)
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
				Advance.bDetour = !Advance.bDetour;
				Advance.Since = Step;
			}
			if (Advance.bDetour)
			{
				// A different Y on the salt route still uses the same crossing.
				const bool bDetouring = !Unit.bIdle && Unit.OrderKind == K::AttackMove && Unit.Goal.Y == -4200. * Side;
				const bool bViaRidge = bDetouring ? Unit.Goal.X == -19500. : Order.Destination.X == 12500.;
				Order.Kind = K::AttackMove;
				Order.TargetEntityId = 0;
				Order.Destination = FVector(bViaRidge ? -19500. : 12500., -4200. * Side, 0.);
			}
		}
		if (!bOpenField && Fronts == 3 && View.bOldRoadOpen && RoadSteps > 0 && Order.Kind == K::AttackMove && Catalog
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
