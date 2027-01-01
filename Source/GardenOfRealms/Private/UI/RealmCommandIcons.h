#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RealmCommandIcons.generated.h"

class FDeferredCleanupSlateBrush;
class URealmCatalogAsset;
class UUserWidget;

// One set of stable, GC-referenced brushes per local battle world.
UCLASS()
class URealmCommandIcons : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static URealmCommandIcons* ForPanel(const UUserWidget& Panel, const URealmCatalogAsset* Asset);
	TSharedRef<SWidget> Fixed(FName Id) const;
	TSharedRef<SWidget> Selected(TAttribute<FName> Id) const;

private:
	TMap<FName, TSharedPtr<FDeferredCleanupSlateBrush>> Brushes;
	void Add(FName Id, FName Key);
};
