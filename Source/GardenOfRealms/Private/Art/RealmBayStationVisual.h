#pragma once

#include "GameFramework/Actor.h"
#include "RealmBayStationVisual.generated.h"

class UStaticMeshComponent;

UCLASS()
class ARealmBayStationVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBayStationVisual();
	static ARealmBayStationVisual* Install(UWorld* World);
	void Refresh(uint8 Seat);
	virtual void Tick(float DeltaTime) override;

private:
	bool Build();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> NearRoof;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Colonnade;
};
