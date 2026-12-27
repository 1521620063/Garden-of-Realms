#pragma once

#include "GameFramework/HUD.h"
#include "RealmSelectionHUD.generated.h"

UCLASS()
class ARealmSelectionHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
