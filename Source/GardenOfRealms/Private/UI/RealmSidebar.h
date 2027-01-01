#pragma once

#include "CoreMinimal.h"

class URealmCatalogAsset;
class ARealmPlayerController;

enum class ERealmPanel : uint8
{
	Base, Defense, Ground, Air, Research, Special
};

struct FRealmSidebarItem
{
	ERealmPanel Panel;
	FName Id;
	FName Source;
	FString Label;
	FString Detail;
	FString PriceAndTime;
};

struct FRealmSidebar
{
	static TArray<FRealmSidebarItem> Items(const URealmCatalogAsset& Asset, FName Civilization);
	void Refresh(const ARealmPlayerController& Player);
	FString Requirement(const URealmCatalogAsset& Asset, const FRealmSidebarItem& Item) const;

	int32 Age = 1;
	bool bBuilding = false;
	TMap<FName, uint32> Sources;
	TMap<FName, int32> Owned;
	TSet<FName> Queued;
	TSet<FName> Researched;
};
