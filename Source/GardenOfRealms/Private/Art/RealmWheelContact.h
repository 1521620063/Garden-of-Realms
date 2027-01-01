#pragma once

#include "Art/RealmBayPlazaVisual.h"
#include "Navigation/RealmRoadGraph.h"

// Highest supporting point on the bank, slope or crown. At a sharp crest
// the tyre follows a circular arc around the edge until it reaches the deck.
inline double RealmHubHeight(double Y, double Scale, double TyreRadius)
{
	if (Scale == 0.)
	{
		return TyreRadius;
	}
	constexpr double Crest = 1400.;
	const double Height = Scale * FRealmRoadGraph::SurfaceZ(0.);
	const double Along = FMath::Abs(Y);
	if (Along <= Crest)
	{
		return Height + TyreRadius;
	}
	const double Grade = Height / (FRealmRoadGraph::Bank - Crest);
	const double Tangent = Along - TyreRadius * Grade / FMath::Sqrt(1. + Grade * Grade);
	const double Contact = FMath::Max(Crest, Tangent);
	if (Contact >= FRealmRoadGraph::Bank)
	{
		return TyreRadius;
	}
	const double Rise = FMath::Sqrt(FMath::Square(TyreRadius) - FMath::Square(Along - Contact));
	return FMath::Max(TyreRadius, Scale * FRealmRoadGraph::SurfaceZ(Contact) + Rise);
}

inline double RealmHubHeight(UWorld* World, const FVector& Hub, double Scale, double Radius)
{
	return RealmHubHeight(Hub.Y, Scale, Radius) + ARealmBayPlazaVisual::PavingHeight(World, Hub);
}
