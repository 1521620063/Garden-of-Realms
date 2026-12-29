#pragma once

#include "SaveGame/RealmSaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RealmSnapshotService.generated.h"

UCLASS()
class GARDENOFREALMS_API URealmSnapshotService : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static FString MenuSlot();
	bool WriteSlot(const FString& SlotName);
	bool RestoreSlot(const FString& SlotName, FText& OutError);
	bool RestoreGeneration(const FString& SlotName, FText& OutError, bool bPrevious);
	TOptional<FRealmOfflineSnapshot> TakePending();

private:
	TOptional<FRealmOfflineSnapshot> Pending;
};
