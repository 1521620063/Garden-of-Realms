#include "Navigation/RealmFormation.h"

double FRealmFormation::HalfDepth(int32 Count)
{
	const int32 Columns = FMath::CeilToInt(FMath::Sqrt(double(Count)));
	return (FMath::DivideAndRoundUp(Count, Columns) - 1) * Pitch * .5;
}

FVector FRealmFormation::Slot(FVector Center, int32 Index, int32 Count, double HalfMap)
{
	if (Count == 1)
	{
		return Center;
	}
	const int32 Columns = FMath::CeilToInt(FMath::Sqrt(double(Count)));

	const double X = (Columns - 1) * Pitch * .5;
	const double Y = HalfDepth(Count);
	// Move the whole formation in at the boundary. Clamping individual slots stacks units.
	const double Limit = HalfMap - Pitch * .5;
	Center.X = FMath::Clamp(Center.X, -Limit + X, Limit - X) + (Index % Columns) * Pitch - X;
	Center.Y = FMath::Clamp(Center.Y, -Limit + Y, Limit - Y) + (Index / Columns) * Pitch - Y;
	return Center;
}
