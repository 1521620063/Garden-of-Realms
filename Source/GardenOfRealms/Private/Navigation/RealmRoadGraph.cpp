#include "Navigation/RealmRoadGraph.h"

#include "Core/RealmLayout.h"
#include "Navigation/RealmFormation.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"

namespace
{
constexpr double Salt = 12500.;
constexpr double Hall = -10500.;
constexpr double Ridge = -19500.;
constexpr double RidgeHalfWidth = 700.;
constexpr double BridgeHalfWidth = 480.;

double OldRoadX(double Y)
{
	return -920. * FMath::Clamp((FMath::Abs(Y) - 500.) / 900., 0., 1.);
}

double Crossing(double X, double Ring, bool bHeavy)
{
	if (Ring > 0. && FMath::Abs(X) >= Ring - 5000.)
	{
		return X > 0. ? Ring : -Ring;
	}
	if (FMath::Abs(X - Ridge) < 3200.)
	{
		return Ridge;
	}
	if (FMath::Abs(X - Salt) < 4300.)
	{
		return Salt;
	}
	if (!bHeavy && FMath::Abs(X - Hall) < 3600.)
	{
		return Hall;
	}
	return 0.;
}
}

double FRealmRoadGraph::SurfaceZ(double Y)
{
	return 800. * FMath::Clamp((Bank - FMath::Abs(Y)) / 1400., 0., 1.);
}

double FRealmRoadGraph::RaisedRoadScale(const FVector& Point)
{
	// The old road shares XY with the deck even after its entrances close.
	const double Scale = FMath::Abs(Point.X) <= BridgeHalfWidth ? 1. :
		FMath::Abs(Point.X - Ridge) <= RidgeHalfWidth ? .5 : 0.;
	return FMath::IsNearlyEqual(Point.Z, Scale * SurfaceZ(Point.Y), 2.) ? Scale : 0.;
}

uint8 FRealmRoadGraph::LayerAt(FVector Position, uint8 RouteLayer)
{
	return RouteLayer == 1 && FMath::Abs(Position.Y) < 1400. ? 1 : 0;
}

TOptional<FVector> FRealmRoadGraph::ProjectSurface(FVector Point, uint8 Layer) const
{
	if (Point.ContainsNaN() || Layer > 1)
	{
		return {};
	}
	const auto Hit = TraceLayer(FRay(FVector(Point.X, Point.Y, 2000.), FVector::DownVector), Layer);
	// A click can fall back to another route. A surface effect cannot change layers.
	if (!Hit.bHit || LayerAt(Hit.Position, Hit.Layer) != Layer)
	{
		return {};
	}
	return Hit.Position;
}

TOptional<FVector> FRealmRoadGraph::ProjectExistingEffect(FVector Point, uint8 Layer) const
{
	// Closing the entrances does not remove the road underneath departing units.
	if (!bOpenField && !bOldRoad)
	{
		FRealmRoadGraph Terrain = *this;
		Terrain.SetOldRoad(true);
		return Terrain.ProjectSurface(Point, Layer);
	}
	return ProjectSurface(Point, Layer);
}

FRealmRoadHit FRealmRoadGraph::TraceLayer(const FRay& Ray, uint8 PreferredLayer) const
{
	if (Ray.Direction.Z >= -UE_SMALL_NUMBER || Ray.Origin.ContainsNaN() || Ray.Direction.ContainsNaN())
	{
		return {};
	}
	const FVector Ground = Ray.Origin - Ray.Direction * (Ray.Origin.Z / Ray.Direction.Z);
	const double Half = HalfExtent;
	if (Ray.Origin.Z < 0. || FMath::Abs(Ground.X) > Half || FMath::Abs(Ground.Y) > Half)
	{
		return {};
	}
	if (bOpenField && OverlapsRock(Ground, FVector2D::ZeroVector))
	{
		return {};
	}
	if (bOpenField || FMath::Abs(Ground.Y) >= Bank)
	{
		return {true, ERealmBayRoute::Shore, Ground, 0};
	}
	// Intersect a flat crown and its two approach ramps, including oblique camera rays.
	auto RaisedRoad = [&](double Center, double Width, double Height) -> TOptional<FVector>
	{
		for (int32 Sign : {0, -1, 1})
		{
			const double Slope = Sign * Height / 1400.;
			const double Denominator = Ray.Direction.Z + Slope * Ray.Direction.Y;
			if (FMath::IsNearlyZero(Denominator))
			{
				continue;
			}
			const double T = ((Sign ? 2. : 1.) * Height - Ray.Origin.Z - Slope * Ray.Origin.Y) / Denominator;
			const FVector P = Ray.Origin + Ray.Direction * T;
			const bool bInside = Sign ? P.Y * Sign >= 1400. && P.Y * Sign <= Bank : FMath::Abs(P.Y) <= 1400.;
			if (T >= 0. && bInside && FMath::Abs(P.X - Center) <= Width)
			{
				return P;
			}
		}
		return {};
	};
	const auto Deck = RaisedRoad(0., BridgeHalfWidth, SurfaceZ(0.));
	const bool bLower = bOldRoad && FMath::Abs(Ground.X - OldRoadX(Ground.Y)) <= 330.;
	if (bLower && (!Deck || PreferredLayer == 1))
	{
		return {true, ERealmBayRoute::OldRoad, Ground, 1};
	}
	if (Deck)
	{
		return {true, ERealmBayRoute::Bridge, *Deck, 0};
	}
	if (const auto Pass = RaisedRoad(Ridge, RidgeHalfWidth, SurfaceZ(0.) * .5))
	{
		return {true, ERealmBayRoute::Ridge, *Pass, 0};
	}
	if (FMath::Abs(Ground.X - Salt) <= 800.)
	{
		return {true, ERealmBayRoute::Salt, Ground, 0};
	}
	if (FMath::Abs(Ground.X - Hall) <= 450.)
	{
		return {true, ERealmBayRoute::Hall, Ground, 0};
	}
	if (Ring > 0. && FMath::Abs(FMath::Abs(Ground.X) - Ring) <= 800.)
	{
		return {true, ERealmBayRoute::Outer, Ground, 0};
	}
	return {};
}

FVector FRealmRoadGraph::FormationSlot(FVector Goal, uint8 Preferred, bool bHeavy, int32 Index, int32 Count, double HalfMap) const
{
	if (bOpenField)
	{
		// Shift the formation as a group so the back rank cannot clip the rock.
		const double Width = (FMath::CeilToInt(FMath::Sqrt(double(Count))) - 1) * FRealmFormation::Pitch * .5;
		const double Depth = FRealmFormation::HalfDepth(Count);
		const double Radius = RockRadius + FMath::Sqrt(Width * Width + Depth * Depth) + 1.;
		for (const auto& Rock : Rocks)
		{
			const FVector Delta = Goal - Rock;
			if (Delta.SizeSquared2D() < Radius * Radius)
			{
				const FVector Direction = Delta.IsNearlyZero() ? FVector::ForwardVector : Delta.GetSafeNormal2D();
				Goal = Rock + Direction * Radius;
			}
		}
		return FRealmFormation::Slot(Goal, Index, Count, HalfMap);
	}
	if (Count == 1)
	{
		return Goal;
	}
	constexpr double Pitch = FRealmFormation::Pitch;
	if (FMath::Abs(Goal.Y) >= Bank)
	{
		const double Limit = Bank + FRealmFormation::HalfDepth(Count) + Pitch * .5;
		Goal.Y = FMath::Sign(Goal.Y) * FMath::Max(FMath::Abs(Goal.Y), Limit);
		return FRealmFormation::Slot(Goal, Index, Count, HalfMap);
	}
	// The narrowest road fits two columns. Follow its bend at each row, not just at the click.
	const double X = Crossing(Goal.X, Ring, bHeavy);
	const bool bLow = X == 0. && Preferred == 1 && bOldRoad && !bHeavy;
	const double Depth = ((Count - 1) / 2) * Pitch * .5;
	const double Limit = FMath::Max(0., Bank - Depth - Pitch * .5);
	const double Y = FMath::Clamp(Goal.Y, -Limit, Limit) + (Index / 2) * Pitch - Depth;
	const double Offset = (Index % 2 - .5) * Pitch;
	return FVector((bLow ? OldRoadX(Y) : X) + Offset, Y, 0.);
}

bool FRealmRoadGraph::OverlapsRock(FVector Center, FVector2D HalfSize) const
{
	for (const FVector& Rock : Rocks)
	{
		const double X = FMath::Max(0., FMath::Abs(Center.X - Rock.X) - HalfSize.X);
		const double Y = FMath::Max(0., FMath::Abs(Center.Y - Rock.Y) - HalfSize.Y);
		if (X * X + Y * Y <= RockRadius * RockRadius)
		{
			return true;
		}
	}
	return false;
}

bool FRealmRoadGraph::ClearGroundLeg(FVector A, FVector B, const TArray<FBox>& Bounds) const
{
	for (const FVector& Rock : Rocks)
	{
		if (FMath::PointDistToSegmentSquared(Rock, A, B) <= RockRadius * RockRadius)
		{
			return false;
		}
	}
	return !Bounds.ContainsByPredicate([&](const FBox& Box)
	{
		return FMath::LineBoxIntersection(Box, A, B, B - A);
	});
}

// Search visible corners only when a leg becomes obstructed. The bank is a convex
// half-plane, so two corners on the same bank cannot shortcut across the water.
bool FRealmRoadGraph::GroundDetour(FVector From, FVector Goal, const TArray<FBox>& Bounds, TArray<FVector>& Turns) const
{
	const double Limit = HalfExtent;
	Turns.Reset();
	TArray<FVector> Nodes{From, Goal};
	const double Side = FMath::Sign(From.Y);
	for (const FBox& Box : Bounds)
	{
		for (double X : {Box.Min.X - 1., Box.Max.X + 1.})
		{
			for (double Y : {Box.Min.Y - 1., Box.Max.Y + 1.})
			{
				if (FMath::Abs(X) <= Limit && (bOpenField || Side * Y >= Bank) && FMath::Abs(Y) <= Limit)
				{
					Nodes.Emplace(X, Y, 0.);
				}
			}
		}
	}
	// The sides of this octagon stay outside the disk. Include both terrain and
	// visible building corners so a local detour cannot pass through a rock.
	for (const FVector& Rock : Rocks)
	{
		constexpr int32 Count = 8;
		const double Radius = (RockRadius + 120.) / FMath::Cos(UE_DOUBLE_PI / Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const double Angle = Index * (2. * UE_DOUBLE_PI / Count);
			const FVector Point = Rock + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.) * Radius;
			if (Point.GetAbsMax() <= Limit)
			{
				Nodes.Add(Point);
			}
		}
	}
	TArray<int32> Parent;
	TArray<double> Distance;
	TBitArray<> Visited(false, Nodes.Num());
	Parent.Init(INDEX_NONE, Nodes.Num());
	Distance.Init(BIG_NUMBER, Nodes.Num());
	Distance[0] = 0.;
	for (;;)
	{
		int32 Best = INDEX_NONE;
		double Lowest = BIG_NUMBER;
		for (int32 I = 0; I < Nodes.Num(); ++I)
		{
			if (!Visited[I] && Distance[I] < Lowest)
			{
				const double Score = Distance[I] + FVector::Dist2D(Nodes[I], Goal);
				if (Score < Lowest)
				{
					Best = I;
					Lowest = Score;
				}
			}
		}
		if (Best == INDEX_NONE)
		{
			return false;
		}
		if (Best == 1)
		{
			for (int32 I = Parent[Best]; I > 0; I = Parent[I])
			{
				Turns.Add(Nodes[I]);
			}
			return true;
		}
		Visited[Best] = true;
		for (int32 I = 1; I < Nodes.Num(); ++I)
		{
			if (Visited[I])
			{
				continue;
			}
			const double Cost = Distance[Best] + FVector::Dist2D(Nodes[Best], Nodes[I]);
			if (Cost < Distance[I] && ClearGroundLeg(Nodes[Best], Nodes[I], Bounds))
			{
				Distance[I] = Cost;
				Parent[I] = Best;
			}
		}
	}
}

FRealmPath FRealmRoadGraph::Route(FVector Start, FVector Goal, uint8 Layer, uint8 Preferred, bool bHeavy) const
{
	FRealmPath Path;
	if (bOpenField)
	{
		Start.Z = Goal.Z = 0.;
		if (Layer != 0 || Preferred != 0 || !ProjectSurface(Start, 0) || !ProjectSurface(Goal, 0))
		{
			return Path;
		}
		if (!ClearGroundLeg(Start, Goal, {}))
		{
			TArray<FVector> Turns;
			if (!GroundDetour(Start, Goal, {}, Turns))
			{
				return Path;
			}
			for (int32 I = Turns.Num() - 1; I >= 0; --I)
			{
				Path.Points.Add({Turns[I], 0});
			}
		}
		Path.Points.Add({Goal, 0});
		return Path;
	}
	const bool bInside = FMath::Abs(Start.Y) < Bank;
	const bool bToRoad = FMath::Abs(Goal.Y) < Bank;
	const double D = Goal.Y >= Start.Y ? 1. : -1.;
	if (!bInside && !bToRoad && Start.Y * Goal.Y > 0.)
	{
		Goal.Z = 0.;
		Path.Points.Add({Goal, 0});
		return Path;
	}
	// A reroute while crossing retains the physical corridor until the next bank.
	const double X = bInside ? Crossing(Start.X, Ring, false) : Crossing(Goal.X, Ring, bHeavy);
	const bool bLow = X == 0. && (bInside ? Layer == 1 : Preferred == 1 && bOldRoad && !bHeavy);
	const uint8 Transit = bLow ? 1 : 0;
	Path.bUsedAlternate = (Preferred == 1 && !bLow) || (bHeavy && FMath::Abs(Goal.X - Hall) < 3600.);
	auto Point = [&](double Y)
	{
		return FVector((bLow ? OldRoadX(Y) : X) + 170. * D, Y, X == Ridge ? SurfaceZ(Y) * .5 : X == 0. && !bLow ? SurfaceZ(Y) : 0.);
	};
	if (bToRoad && (Crossing(Goal.X, Ring, false) != X || (bInside && Preferred != Transit)))
	{
		// No lateral connections over water. Issue a fresh order from the bank.
		Goal = Point(D * Bank);
		Path.bUsedAlternate = true;
	}
	for (double Along : {-Bank, -1400., -500., 500., 1400., Bank})
	{
		if ((Along > Start.Y * D || (!bInside && Along == -Bank)) && Along < Goal.Y * D)
		{
			Path.Points.Add({Point(Along * D), Transit});
		}
	}
	if (FMath::Abs(Goal.Y) < Bank)
	{
		const double Center = bLow ? OldRoadX(Goal.Y) : X;
		Goal.X = FMath::Clamp(Goal.X, Center - 300., Center + 300.);
		Goal.Z = Point(Goal.Y).Z;
		Path.Points.Add({Goal, Transit});
	}
	else
	{
		Goal.Z = 0.;
		Path.Points.Add({Goal, 0});
	}
	return Path;
}

void FRealmRoadGraph::ConfigureLayout(const FRealmLayoutData& Layout)
{
	ConfigureLayout(Layout.Starts.Num());
	HalfExtent = Layout.HalfExtent;
	Starts = Layout.Starts;
	Expansions = Layout.Expansions;
	NearMines = Layout.NearMines;
	RichMines = Layout.RichMines;
	bOpenField = Layout.bOpenField;
	if (bOpenField)
	{
		Rocks = Layout.Rocks;
		bOldRoad = false;
		Ring = 0.;
	}
	for (int32 Index = 0; Index < Starts.Num(); ++Index)
	{
		if (Layout.MineSide(Index) < 0)
		{
			ReversedPads.Add(Starts[Index]);
			ReversedPads.Add(Starts[Index] - FVector(0., FRealmLayoutData::RefineryOffset, 0.));
			ReversedPads.Add(Layout.NearMines[Index]);
		}
	}
}

int32 FRealmRoadGraph::MineSide(FVector Site) const
{
	// A rebuilt 4 x 4 refinery snaps up to half a grid cell off its original centre on each axis.
	return ReversedPads.ContainsByPredicate([Site](const FVector& Pad)
	{
		return Site.Equals(Pad, 100.);
	}) ? -1 : 1;
}

FVector FRealmRoadGraph::Flank(FVector Home, int32 Side)
{
	return Home + FVector(2800. * Side, 0., 0.);
}

FRealmPath FRealmRoadGraph::ProtectedRoute(uint8 From, uint8 To, int32 Side, ERealmMobility Mobility, const FRealmTideState& Tide) const
{
	FRealmPath Path;
	if (!Starts.IsValidIndex(From) || !Starts.IsValidIndex(To) || From == To || (Side != -1 && Side != 1))
	{
		return Path;
	}
	const FVector A = Starts[From];
	const FVector B = Starts[To];
	const FVector Offset(1050. * Side, 0., 0.);
	if (Mobility == ERealmMobility::Air)
	{
		Path.bAir = true;
		Path.Points.Add({B + Offset + FVector(0., 0., 1200.), 0});
		return Path;
	}
	const FVector Entry = Flank(A, Side);
	const FVector Exit = Flank(B, Side);
	if (bOpenField)
	{
		// Probe opposite sides of the centre line without assuming a particular spawn axis.
		const FVector Normal = FVector::CrossProduct(FVector::UpVector, B - A).GetSafeNormal2D();
		FVector Start = A + Offset;
		for (const FVector& End : {Entry, Normal * (6000. * Side), Exit, B + Offset})
		{
			const auto Leg = Route(Start, End, 0, 0, Mobility == ERealmMobility::Heavy);
			if (Leg.Points.IsEmpty())
			{
				return {};
			}
			Path.Points.Append(Leg.Points);
			Start = End;
		}
		return Path;
	}
	const double NearY = FMath::Sign(A.Y) * Quay;
	const double FarY = FMath::Sign(B.Y) * Quay;
	Path.Points.Add({Entry, 0});
	Path.Points.Add({FVector(Entry.X, NearY, 0.), 0});
	if (NearY != FarY)
	{
		// Two independent heavy-capable crossings. Neither depends on the tidal underpass.
		const double X = Side < 0 ? Ridge : Salt;
		const FVector Near(X, NearY, 0.);
		Path.Points.Add({Near, 0});
		const auto CrossingPath = Route(Near, FVector(X, FarY, 0.), 0, 0, Mobility == ERealmMobility::Heavy);
		Path.Points.Append(CrossingPath.Points);
	}
	Path.Points.Add({FVector(Exit.X, FarY, 0.), 0});
	Path.Points.Add({Exit, 0});
	Path.Points.Add({B + Offset, 0});
	return Path;
}

bool FRealmRoadGraph::CanReach(uint8 From, uint8 To, ERealmMobility Mobility, const FRealmTideState& Tide) const
{
	if (Mobility != ERealmMobility::Light && Mobility != ERealmMobility::Heavy && Mobility != ERealmMobility::Air)
	{
		return false;
	}
	for (int32 Side : {-1, 1})
	{
		const auto Path = ProtectedRoute(From, To, Side, Mobility, Tide);
		if (Path.Points.IsEmpty())
		{
			return false;
		}
		FVector P = Starts[From] + FVector(1050. * Side, 0., 0.);
		if (Path.bAir)
		{
			P.Z = Path.Points.Last().Location.Z;
		}
		for (const auto& Target : Path.Points)
		{
			const FVector End = Target.Location;
			if (P.ContainsNaN() || End.ContainsNaN() || FMath::Max(P.GetAbsMax(), End.GetAbsMax()) > HalfExtent)
			{
				return false;
			}
			if (!Path.bAir)
			{
				// Each ramp is split at its changes of slope by Route.
				for (double T : {0., .5, 1.})
				{
					const FVector Sample = FMath::Lerp(P, End, T);
					const auto Surface = ProjectSurface(Sample, Target.Layer);
					if (!Surface || !Surface->Equals(Sample, .1) || (Target.Layer && (!Tide.bOpen || Mobility == ERealmMobility::Heavy)))
					{
						return false;
					}
				}
			}
			P = End;
		}
	}
	return true;
}
