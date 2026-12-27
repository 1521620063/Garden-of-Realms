#pragma once

#include "CoreMinimal.h"

struct GARDENOFREALMS_API FRealmFormation
{
	static constexpr double Pitch = 360.;
	static double HalfDepth(int32 Count);
	static FVector Slot(FVector Center, int32 Index, int32 Count, double HalfMap);
};
