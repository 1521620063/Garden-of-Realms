#pragma once

#include "Core/RealmTypes.h"

struct GARDENOFREALMS_API FRealmOfflineSnapshot
{
	FRealmMatchConfig Match;
	int64 Step = 0;
	TArray<uint8> Simulation;
};

struct GARDENOFREALMS_API FRealmSaveGame
{
	static bool Write(const FString& Slot, const FRealmOfflineSnapshot& Snapshot, FText& Error);
	static bool Read(const FString& Slot, FRealmOfflineSnapshot& Out, FText& Error, bool bPrevious = false);
};
