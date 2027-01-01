#pragma once

#include "GameFramework/Actor.h"
#include "RealmBayPlazaVisual.generated.h"

UCLASS()
class ARealmBayPlazaVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBayPlazaVisual();
	static bool Install(UWorld* World);
	static double PavingHeight(UWorld* World, const FVector& Point);
};
