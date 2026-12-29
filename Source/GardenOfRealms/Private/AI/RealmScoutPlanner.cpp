#include "AI/RealmScoutPlanner.h"

TOptional<FRealmOrder> FRealmScoutPlanner::Choose(const FRealmSeatView& View, int64 Step)
{
	const auto* Scout = View.Own(View.Type(TEXT("_U02")));
	const auto* Home = View.Own(View.Type(TEXT("_B01")));
	if (!Scout || !Home || Scout->Health * 10 < Scout->MaxHealth * 3)
	{
		return {};
	}
	// BAY public geography only. Survey expansion, bridge, opposite shore, then sweep across the basin.
	const double Side = Home->Location.Y > 0 ? 1. : -1.;
	const FVector Goals[] = {{12500,8200 * Side,0}, {0,0,0}, {0,-5800 * Side,0},
		{0,-16600 * Side,0}, {5200,-16700 * Side,0}, {-5200,-16700 * Side,0},
		{-10500,-4200 * Side,0}, {12500,-8200 * Side,0}};
	static_assert(UE_ARRAY_COUNT(Goals) == WaypointCount);
	if (ScoutId != Scout->Id)
	{
		ScoutId = Scout->Id;
		LastAdvance = Step;
		LastPosition = Scout->Location;
	}
	if (FVector::DistSquared2D(LastPosition, Scout->Location) > FMath::Square(100.))
	{
		LastAdvance = Step;
		LastPosition = Scout->Location;
	}
	const bool bStalled = Step - LastAdvance >= 100;
	FRealmOrder Order;
	Order.UnitIds = {Scout->Id};
	for (const auto& Item : View.Entities)
	{
		if (!Item.bRemembered && Item.Owner != View.Seat && Item.Definition.ToString().EndsWith(TEXT("_B01"))
			&& FVector::DistSquared2D(Scout->Location, Item.Location) <= FMath::Square(2400.))
		{
			LastAdvance = Step;
			if (Scout->bIdle)
			{
				return {};
			}
			Order.Kind = ERealmOrderKind::Stop;
			return Order;
		}
	}
	if (!Scout->bIdle && !bStalled)
	{
		return {};
	}
	Order.Kind = ERealmOrderKind::Move;
	Order.Destination = Goals[Waypoint];
	Waypoint = (Waypoint + 1) % UE_ARRAY_COUNT(Goals);
	LastAdvance = Step;
	return Order;
}
