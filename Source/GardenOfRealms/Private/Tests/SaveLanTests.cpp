#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "SaveGame/RealmSnapshotService.h"
#include "UI/RealmPause.h"
#include "UI/RealmSaveSlots.h"
#include "Widgets/SWidget.h"

namespace
{
bool HasOfflineAction(const TSharedRef<SWidget>& Widget)
{
	const auto Tag = Widget->GetTag();
	if (Tag == TEXT("SaveOffline") || Tag == TEXT("LoadCurrent") || Tag == TEXT("LoadPrevious"))
	{
		return true;
	}
	auto* Children = Widget->GetChildren();
	for (int32 I = 0; Children && I < Children->Num(); ++I)
	{
		if (HasOfflineAction(Children->GetChildAt(I)))
		{
			return true;
		}
	}
	return false;
}

void CheckNetworkSaveMenu(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE
		|| (World->GetNetMode() != NM_ListenServer && World->GetNetMode() != NM_Client))
	{
		return;
	}
	TArray<UUserWidget*> Menus, Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, URealmPause::StaticClass(), true);
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmSaveSlots::StaticClass(), true);
	const bool bMenu = Menus.Num() == 1 && Menus[0]->GetCachedWidget() && Panels.IsEmpty()
		&& !HasOfflineAction(Menus[0]->GetCachedWidget().ToSharedRef()) && !UGameplayStatics::IsGamePaused(World);

	// Exercise the service directly as well, even when no UI action exists.
	auto* Service = World->GetGameInstance()->GetSubsystem<URealmSnapshotService>();
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	FText Current, Backup;
	const bool bWrite = Service && Service->WriteSlot(Slot);
	const bool bRead = Service && Service->RestoreSlot(Slot, Current);
	const bool bPrevious = Service && Service->RestoreGeneration(Slot, Backup, true);
	const bool bCreated = UGameplayStatics::DoesSaveGameExist(Slot, 0);
	if (bCreated)
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
	}
	const TCHAR* Role = World->GetNetMode() == NM_ListenServer ? TEXT("host") : TEXT("guest");
	if (!bMenu || !Service || bWrite || bRead || bPrevious || bCreated || Current.IsEmpty() || Backup.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("GARDEN LAN save failed %s menu=%d write=%d read=%d backup=%d file=%d"),
			Role, bMenu, bWrite, bRead, bPrevious, bCreated);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("GARDEN LAN save passed %s no actions, write and both reads denied, no file"), Role);
}

FAutoConsoleCommandWithWorld NetworkSaveMenuProbe(TEXT("Realm.TestNetworkSaveMenu"),
	TEXT("Check offline save isolation in a local network PIE menu"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&CheckNetworkSaveMenu));
}

#endif
