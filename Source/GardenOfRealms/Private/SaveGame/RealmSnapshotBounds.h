#pragma once

#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"

// Preserve the legacy safety margin for effect centers and explored cells.
// Actors and packed buildings must stay inside the playable rectangle itself.
struct FRealmSnapshotBounds
{
	explicit FRealmSnapshotBounds(const UWorld* World)
	{
		const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		const auto* Graph = Nav ? Nav->Bay() : nullptr;
		if (Graph && Graph->IsOpenField())
		{
			bOpenField = true;
			PointLimit = Graph->MapHalfExtent();
			MaxLayer = 0;
			// 2 m cells, plus the same 200 m sight margin as a full BAY layout.
			CellLimit = FMath::CeilToInt(PointLimit / 200.) + 100;
		}
	}

	double ActorLimit(int32 Seats) const
	{
		return bOpenField ? PointLimit : 26000. + 6000. * (Seats - 2);
	}

	bool bOpenField = false;
	double PointLimit = 50000.;
	uint8 MaxLayer = 1;
	int32 CellLimit = 320;
};
