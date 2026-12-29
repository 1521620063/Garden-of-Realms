#pragma once

#include "Navigation/RealmRoadGraph.h"

// Independent of the suspension solver. Include the exact crest and toe even
// when the current simulation step puts the hub between whole centimetres.
inline double HaulerContactError(FVector Hub, double Scale = 1.)
{
	const double Bank = FRealmRoadGraph::Bank;
	const FVector P(0., FMath::Abs(Hub.Y), Hub.Z);
	const FVector Crest(0., 1400., Scale * FRealmRoadGraph::SurfaceZ(0.));
	const FVector Toe(0., Bank, 0.);
	const double Deck = FMath::PointDistToSegment(P, FVector(0., 0., Crest.Z), Crest);
	const double Ramp = FMath::PointDistToSegment(P, Crest, Toe);
	const double Ground = FVector::Distance(P, FVector(0., FMath::Max(P.Y, Bank), 0.));
	return FMath::Abs(FMath::Min3(Deck, Ramp, Ground) - 54.);
}
