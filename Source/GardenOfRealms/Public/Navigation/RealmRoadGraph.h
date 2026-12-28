#pragma once

#include "CoreMinimal.h"
#include "Math/Ray.h"

struct FRealmPath;

enum class ERealmBayRoute : uint8
{
	Shore, Bridge, OldRoad, Hall, Salt, Outer, Ridge
};

struct FRealmRoadHit
{
	bool bHit = false;
	ERealmBayRoute Route = ERealmBayRoute::Shore;
	FVector Position = FVector::ZeroVector;
	uint8 Layer = 0;
};

struct GARDENOFREALMS_API FRealmRoadGraph
{
	void SetOldRoad(bool bOpen) { bOldRoad = bOpen; }
	bool IsOldRoadOpen() const { return bOldRoad; }
	static bool CanStrike(uint8 From, uint8 To) { return From == To; }
	static constexpr double ShortRingRadius = 27000.;
	void ConfigureLayout(int32 Count)
	{
		HalfExtent = 26000. + 6000. * (Count - 2);
		Ring = Count == 2 ? 0. : Count == 3 ? ShortRingRadius : 34000.;
	}
	static constexpr double Bank = 2800.;
	double MapHalfExtent() const { return HalfExtent; }
	static uint8 LayerAt(FVector Position, uint8 RouteLayer);
	static double SurfaceZ(double Y);
	FRealmRoadHit TraceLayer(const FRay& Ray, uint8 PreferredLayer) const;
	TOptional<FVector> ProjectSurface(FVector Point, uint8 Layer) const;
	TOptional<FVector> ProjectExistingEffect(FVector Point, uint8 Layer) const;
	FVector FormationSlot(FVector Goal, uint8 Preferred, bool bHeavy, int32 Index, int32 Count, double HalfMap) const;
	FRealmPath Route(FVector Start, FVector Goal, uint8 Layer, uint8 Preferred, bool bHeavy) const;

private:
	bool bOldRoad = false;
	double HalfExtent = 26000.;
	double Ring = 0.;
};
