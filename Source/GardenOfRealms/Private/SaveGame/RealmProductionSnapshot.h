#pragma once

#include "Core/RealmTypes.h"

class URealmProductionComponent;

struct FRealmProductionSnapshot
{
	static bool Capture(const URealmProductionComponent& Source, const FRealmMatchConfig& Config, TArray<uint8>& Out);
	static bool Restore(URealmProductionComponent& Target, const FRealmMatchConfig& Config, const TArray<uint8>& Bytes);
};
