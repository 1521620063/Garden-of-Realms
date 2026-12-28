#include "Navigation/RealmValley.h"

#include "Navigation/RealmNavigationSubsystem.h"

namespace RealmValley
{
namespace
{
struct FDisc
{
	double X;
	double Radius;

	bool Contains(FVector Point) const
	{
		return FMath::Square(Point.X - X) + FMath::Square(Point.Y) <= FMath::Square(Radius);
	}
};

constexpr FDisc Spring{17000., 3700.};
constexpr FDisc Pool{-19500., 4500.};
constexpr FDisc Islands[] = {{-5800., 1900.}, {0., 1900.}, {5800., 1900.}};
constexpr double BridgeX = 16500.;
constexpr double BridgeHalfWidth = 900.;
constexpr double FordHalfWidth = 800.;
constexpr double LeveeHalfWidth = 700.;

bool Channel(FVector P)
{
	return (P.X >= Pool.X && P.X <= Spring.X && FMath::Abs(P.Y) < Bank)
		|| Spring.Contains(P) || Pool.Contains(P);
}
}

bool Water(FVector Point)
{
	if (!Channel(Point) || FMath::Abs(FMath::Abs(Point.X) - BridgeX) <= BridgeHalfWidth
		|| (FMath::Abs(Point.X) <= BridgeX && FMath::Abs(Point.Y) <= LeveeHalfWidth))
	{
		return false;
	}
	for (const auto& Island : Islands)
	{
		if (Island.Contains(Point))
		{
			return false;
		}
	}
	return true;
}

bool InFord(FVector Point)
{
	return FMath::Abs(Point.X) <= FordHalfWidth && Water(Point);
}

bool Protected(FVector Point)
{
	// Include the bridge abutments, ford exits, and the entire river bed even at low tide.
	return Channel(Point) || (FMath::Abs(FMath::Abs(Point.X) - BridgeX) <= 1500. && FMath::Abs(Point.Y) <= 5200.)
		|| (FMath::Abs(Point.X) <= 1200. && FMath::Abs(Point.Y) <= 3800.);
}

namespace
{
// Split at all shape boundaries so even a short chord through a curved bank is checked.
bool Clear(FVector A, FVector B, bool bOpen)
{
	if (FMath::Min(A.Y, B.Y) > Pool.Radius || FMath::Max(A.Y, B.Y) < -Pool.Radius
		|| FMath::Max(A.X, B.X) < Pool.X - Pool.Radius || FMath::Min(A.X, B.X) > Spring.X + Spring.Radius)
	{
		return true;
	}
	const FVector D = B - A;
	const double LengthSq = D.SizeSquared2D();
	if (LengthSq < UE_DOUBLE_SMALL_NUMBER)
	{
		return !Water(A) || (bOpen && InFord(A));
	}
	TArray<double, TInlineAllocator<32>> Cuts{0., 1.};
	auto Cut = [&](double T)
	{
		if (T > 0. && T < 1.)
		{
			Cuts.Add(T);
		}
	};
	if (D.X != 0.)
	{
		for (double X : {Pool.X, Spring.X, -BridgeX - BridgeHalfWidth, -BridgeX, -BridgeX + BridgeHalfWidth,
			BridgeX - BridgeHalfWidth, BridgeX, BridgeX + BridgeHalfWidth, -FordHalfWidth, FordHalfWidth})
		{
			Cut((X - A.X) / D.X);
		}
	}
	if (D.Y != 0.)
	{
		for (double Y : {-Bank, Bank, -LeveeHalfWidth, LeveeHalfWidth})
		{
			Cut((Y - A.Y) / D.Y);
		}
	}
	for (const auto& Disc : {Spring, Pool, Islands[0], Islands[1], Islands[2]})
	{
		const double Center = ((Disc.X - A.X) * D.X - A.Y * D.Y) / LengthSq;
		const FVector Nearest = A + Center * D;
		const double ChordSq = FMath::Square(Disc.Radius) - FMath::Square(Nearest.X - Disc.X) - FMath::Square(Nearest.Y);
		if (ChordSq > 0.)
		{
			const double Half = FMath::Sqrt(ChordSq / LengthSq);
			Cut(Center - Half);
			Cut(Center + Half);
		}
	}
	Cuts.Sort();
	for (int32 I = 1; I < Cuts.Num(); ++I)
	{
		const FVector P = A + D * ((Cuts[I - 1] + Cuts[I]) * .5);
		if (Water(P) && !(bOpen && InFord(P)))
		{
			return false;
		}
	}
	return true;
}
}

FRealmPath Route(FVector Start, FVector Goal, bool bOpen)
{
	FRealmPath Path;
	Goal.Z = Start.Z = 0.;
	// The shallows allow transit only. Reversing a move on dry land is always legal.
	if (Water(Goal) || (Water(Start) && !(bOpen && InFord(Start))))
	{
		return Path;
	}
	if (Clear(Start, Goal, bOpen))
	{
		Path.Points.Add({Goal, 0});
		return Path;
	}

	// Find the shortest visible chain via the two bridges, levee, outer banks and open ford.
	TArray<FVector, TInlineAllocator<32>> Nodes{Start, Goal};
	for (const double Side : {-1., 1.})
	{
		Nodes.Add({BridgeX * Side, 0., 0.});
		Nodes.Add({5800. * Side, 0., 0.});
		for (const double X : {-24500., -BridgeX, BridgeX, 21400.})
		{
			Nodes.Add({X, Side * 4900., 0.});
		}
		if (bOpen)
		{
			Nodes.Add({0., Side * 3100., 0.});
		}
	}
	Nodes.Add(FVector::ZeroVector);
	struct FVisit
	{
		double Distance = BIG_NUMBER;
		int32 Previous = INDEX_NONE;
		bool bDone = false;
	};
	TArray<FVisit, TInlineAllocator<32>> Visits;
	Visits.SetNum(Nodes.Num());
	Visits[0].Distance = 0.;
	for (;;)
	{
		int32 Current = INDEX_NONE;
		double Best = BIG_NUMBER;
		for (int32 I = 0; I < Nodes.Num(); ++I)
		{
			if (!Visits[I].bDone && Visits[I].Distance < Best)
			{
				Best = Visits[I].Distance;
				Current = I;
			}
		}
		if (Current == INDEX_NONE)
		{
			return {};
		}
		if (Current == 1)
		{
			break;
		}
		Visits[Current].bDone = true;
		for (int32 I = 1; I < Nodes.Num(); ++I)
		{
			auto& Visit = Visits[I];
			if (Visit.bDone)
			{
				continue;
			}
			const double Distance = Best + FVector::Dist2D(Nodes[Current], Nodes[I]);
			if (Distance < Visit.Distance && Clear(Nodes[Current], Nodes[I], bOpen))
			{
				Visit = {Distance, Current, false};
			}
		}
	}
	for (int32 I = 1; I != 0; I = Visits[I].Previous)
	{
		Path.Points.Insert(FRealmPathPoint{Nodes[I], 0}, 0);
	}
	Path.bUsedAlternate = true;
	return Path;
}
}
