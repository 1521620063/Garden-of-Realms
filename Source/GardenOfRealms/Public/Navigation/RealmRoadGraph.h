#pragma once

#include "CoreMinimal.h"
#include "Math/Ray.h"

struct FRealmPath;
struct FRealmLayoutData;
struct FRealmTideState;

enum class ERealmMobility : uint8
{
	Light, Heavy, Air
};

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
	void SetOldRoad(bool bOpen) { bOldRoad = bOpen && !bOpenField; }
	bool IsOldRoadOpen() const { return bOldRoad; }
	bool IsOpenField() const { return bOpenField; }
	static constexpr double RockRadius = 2200.;
	TConstArrayView<FVector> PublicRocks() const { return Rocks; }
	TConstArrayView<FVector> PublicRichMines() const { return RichMines; }
	TConstArrayView<FVector> PublicNearMines() const { return NearMines; }
	bool OverlapsRock(FVector Center, FVector2D HalfSize) const;
	bool ClearGroundLeg(FVector A, FVector B, const TArray<FBox>& Bounds) const;
	bool GroundDetour(FVector From, FVector Goal, const TArray<FBox>& Bounds, TArray<FVector>& Turns) const;
	static bool CanStrike(uint8 From, uint8 To) { return From == To; }
	static constexpr double ShortRingRadius = 27000.;
	void ConfigureLayout(int32 Count)
	{
		Starts.Reset();
		ReversedPads.Reset();
		Expansions.Reset();
		Rocks.Reset();
		NearMines.Reset();
		RichMines.Reset();
		bOpenField = false;
		HalfExtent = 26000. + 6000. * (Count - 2);
		Ring = Count == 2 ? 0. : Count == 3 ? ShortRingRadius : 34000.;
	}
	void ConfigureLayout(const FRealmLayoutData& Layout);
	// Only home cores, their refinery pads and their near deposits follow the layout's mine side.
	int32 MineSide(FVector Site) const;
	TConstArrayView<FVector> PublicStarts() const { return Starts; }
	TConstArrayView<FVector> PublicExpansions() const { return Expansions; }
	// Dry connections from the two flanks to the public quays, shared with construction.
	static FVector Flank(FVector Home, int32 Side);
	static constexpr double Quay = 6000.;
	bool CanReach(uint8 From, uint8 To, ERealmMobility Mobility, const FRealmTideState& Tide) const;
	FRealmPath ProtectedRoute(uint8 From, uint8 To, int32 Side, ERealmMobility Mobility, const FRealmTideState& Tide) const;
	static constexpr double Bank = 2800.;
	double MapHalfExtent() const { return HalfExtent; }
	double OuterRadius() const { return Ring; }
	static uint8 LayerAt(FVector Position, uint8 RouteLayer);
	static double SurfaceZ(double Y);
	static double RaisedRoadScale(const FVector& Point);
	FRealmRoadHit TraceLayer(const FRay& Ray, uint8 PreferredLayer) const;
	TOptional<FVector> ProjectSurface(FVector Point, uint8 Layer) const;
	TOptional<FVector> ProjectExistingEffect(FVector Point, uint8 Layer) const;
	FVector FormationSlot(FVector Goal, uint8 Preferred, bool bHeavy, int32 Index, int32 Count, double HalfMap) const;
	FRealmPath Route(FVector Start, FVector Goal, uint8 Layer, uint8 Preferred, bool bHeavy) const;

private:
	TArray<FVector> Starts;
	TArray<FVector> ReversedPads;
	TArray<FVector> Expansions;
	TArray<FVector> Rocks;
	TArray<FVector> NearMines;
	TArray<FVector> RichMines;
	bool bOpenField = false;
	bool bOldRoad = false;
	double HalfExtent = 26000.;
	double Ring = 0.;
};
