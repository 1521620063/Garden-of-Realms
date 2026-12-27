#include "Network/RealmLobbyController.h"

#include "Engine/GameInstance.h"
#include "Network/RealmLanSessionService.h"

void ARealmLobbyController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController() && GetNetMode() == NM_Client)
	{
		GetGameInstance()->GetSubsystem<URealmLanSessionService>()->Arrived();
	}
}
