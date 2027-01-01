#pragma once

#include "GameFramework/Actor.h"
#include "RealmBayCausewayVisual.generated.h"

UCLASS()
class ARealmBayCausewayVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBayCausewayVisual();
	static void Install(UWorld* World);
};
