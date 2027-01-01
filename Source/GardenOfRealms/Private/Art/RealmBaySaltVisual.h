#pragma once

#include "GameFramework/Actor.h"
#include "RealmBaySaltVisual.generated.h"

UCLASS()
class ARealmBaySaltVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBaySaltVisual();
	static void Install(UWorld* World);
};
