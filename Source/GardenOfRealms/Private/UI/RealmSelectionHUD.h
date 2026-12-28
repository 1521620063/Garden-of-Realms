#pragma once

#include "GameFramework/HUD.h"
#include "RealmSelectionHUD.generated.h"

UCLASS()
class ARealmSelectionHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	static FString ReconCaption(const struct FRealmObservedEntity& Scout, uint8 Seat);
#if WITH_DEV_AUTOMATION_TESTS
	TOptional<FVector2D> TestDashAim;
#endif
};
