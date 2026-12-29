#pragma once

#include "Core/RealmTypes.h"

class URealmNavigationSubsystem;

struct FRealmMovementSnapshot
{
	static bool Capture(const URealmNavigationSubsystem& Nav, const FRealmMatchConfig& Config, TArray<uint8>& Out);
	static bool Restore(URealmNavigationSubsystem& Nav, const FRealmMatchConfig& Config, int64 Step, const TArray<uint8>& Bytes);
};
