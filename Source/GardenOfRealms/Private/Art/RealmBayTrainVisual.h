#pragma once

#include "GameFramework/Actor.h"
#include "RealmBayTrainVisual.generated.h"

class UStaticMeshComponent;

UCLASS()
class ARealmBayTrainVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBayTrainVisual();
	static bool Install(UWorld* World);
	static bool NearTrack(const FVector& Point, double Margin);
	static double TrackHeight(const FVector& Point);
	void Refresh(int64 Step, uint8 Seat);
	virtual void Tick(float DeltaSeconds) override;

private:
	bool Build();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cab;
	float LastFade = 0.f;
};
