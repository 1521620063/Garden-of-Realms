#pragma once

#include "CoreMinimal.h"

struct FRealmPath;

// L_VAL in centimetres. Only the two shallow strips between the banks and the island are temporary.
namespace RealmValley
{
	constexpr double Bank = 2800.;
	bool Water(FVector Point);
	bool InFord(FVector Point);
	bool Protected(FVector Point);
	FRealmPath Route(FVector Start, FVector Goal, bool bOpen);
}
