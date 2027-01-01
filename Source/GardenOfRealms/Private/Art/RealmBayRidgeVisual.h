#pragma once

#include "GameFramework/Actor.h"
#include "RealmBayRidgeVisual.generated.h"

UCLASS()
class ARealmBayRidgeVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBayRidgeVisual();
	static void Install(UWorld* World);
};
