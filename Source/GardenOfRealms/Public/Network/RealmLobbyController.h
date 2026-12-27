#pragma once

#include "GameFramework/PlayerController.h"
#include "RealmLobbyController.generated.h"

UCLASS()
class GARDENOFREALMS_API ARealmLobbyController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
};
