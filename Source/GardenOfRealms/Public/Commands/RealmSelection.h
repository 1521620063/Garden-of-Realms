#pragma once

#include "CoreMinimal.h"

class URealmEntityRegistry;

class GARDENOFREALMS_API FRealmSelection
{
public:
	explicit FRealmSelection(URealmEntityRegistry* InRegistry = nullptr);
	void Replace(uint8 SeatId, const TArray<uint32>& Candidates);
	TArray<uint32> GetLiveIds() const;
	void Toggle(const TArray<uint32>& Candidates);
	void StoreGroup(uint8 Index);
	void RecallGroup(uint8 Index);

private:
	TArray<uint32> Filter(const TArray<uint32>& Candidates) const;
	TWeakObjectPtr<URealmEntityRegistry> Registry;
	uint8 Seat = MAX_uint8;
	TArray<uint32> Selection;
	TMap<uint8, TArray<uint32>> Groups;
};
